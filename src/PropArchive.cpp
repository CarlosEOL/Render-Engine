#include "PropArchive.h"
#include "stb_image.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <windows.h>

namespace PropArchive {
namespace {
using Bytes=std::span<const unsigned char>;
constexpr unsigned MiB=1024u*1024u, maxArchive=64*MiB, maxFile=64*MiB, maxTotal=128*MiB;
constexpr unsigned maxEntries=256, maxName=512, maxRatio=256;

void Require(bool valid,const char* reason="Invalid or truncated ZIP archive."){
    if(!valid)throw std::runtime_error(reason);
}

Bytes Take(Bytes& bytes,size_t length){
    Require(length<=bytes.size());
    auto part=bytes.first(length);
    bytes=bytes.subspan(length);
    return part;
}

// Fixed-size headers are checked by Take before reading their fields.
unsigned U16(Bytes bytes,size_t offset){return bytes[offset]|(unsigned(bytes[offset+1])<<8);}
unsigned U32(Bytes bytes,size_t offset){return U16(bytes,offset)|(U16(bytes,offset+2)<<16);}
std::string_view Text(Bytes bytes){return {reinterpret_cast<const char*>(bytes.data()),bytes.size()};}

unsigned Crc32(Bytes bytes){
    static constexpr auto table=[]{
        std::array<unsigned,256> t{};
        for(unsigned i=0;i<t.size();++i){
            unsigned v=i;
            for(int bit=0;bit<8;++bit)v=(v>>1)^((v&1)?0xedb88320u:0u);
            t[i]=v;
        }
        return t;
    }();
    unsigned crc=0xffffffffu;
    for(auto byte:bytes)crc=(crc>>8)^table[(crc^byte)&255];
    return ~crc;
}

struct PathLess {
    bool operator()(const std::wstring& a,const std::wstring& b) const {
        return CompareStringOrdinal(a.data(),int(a.size()),b.data(),int(b.size()),TRUE)==CSTR_LESS_THAN;
    }
};
enum class Node { Parent, Folder, File };
using Names=std::map<std::wstring,Node,PathLess>;

bool DeviceName(std::wstring_view component){
    std::wstring base(component.substr(0,component.find(L'.')));
    while(!base.empty() && base.back()==L' ')base.pop_back();
    for(auto& ch:base)if(ch>=L'a' && ch<=L'z')ch-=L'a'-L'A';
    if(base==L"CON" || base==L"PRN" || base==L"AUX" || base==L"NUL" ||
       base==L"CONIN$" || base==L"CONOUT$")return true;
    return base.size()==4 && (base.starts_with(L"COM") || base.starts_with(L"LPT")) &&
           std::wstring_view(L"0123456789\u00b9\u00b2\u00b3").find(base[3])!=std::wstring_view::npos;
}

void CheckName(const std::string& name,Names& names){
    constexpr auto unsafe="Unsafe or ambiguous path in ZIP.";
    wchar_t wide[maxName];
    const int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.data(),int(name.size()),wide,maxName);
    Require(count>0,"ZIP paths must use UTF-8.");
    const std::wstring_view path(wide,count);
    Require(path.find_first_of(L":*?\"<>|")==path.npos,unsafe);
    for(auto ch:path)Require(ch>=32 && !(ch>=127 && ch<=159),unsafe);

    // Track implicit folders too, so a file cannot double as a directory.
    for(size_t begin=0;begin<path.size();){
        const auto end=path.find(L'/',begin);
        const auto part=path.substr(begin,end-begin);
        Require(!part.empty() && part.back()!=L'.' && part.back()!=L' ' && !DeviceName(part),unsafe);
        const auto type=end==path.npos?Node::File:end+1==path.size()?Node::Folder:Node::Parent;
        auto [it,added]=names.emplace(path.substr(0,end),type);
        if(!added){
            Require(it->second!=Node::File && type!=Node::File &&
                    (type==Node::Parent || it->second==Node::Parent),"Duplicate or conflicting ZIP paths.");
            if(type==Node::Folder)it->second=type;
        }
        if(end==path.npos)break;
        begin=end+1;
    }
}

bool Supported(std::string_view path){
    const auto dot=path.rfind('.');
    if(dot==path.npos)return false;
    std::string ext(path.substr(dot));
    for(auto& ch:ext)if(ch>='A' && ch<='Z')ch+='a'-'A';
    return ext==".obj" || ext==".fbx" || ext==".mtl" || ext==".png" ||
           ext==".jpg" || ext==".jpeg" || ext==".bmp" || ext==".tga";
}

void CheckExtra(Bytes extra,std::string_view name){
    while(!extra.empty()){
        const auto header=Take(extra,4);
        const auto id=U16(header,0);
        const auto field=Take(extra,U16(header,2));
        Require(id!=1 && id!=0x9901,"ZIP64 and encrypted archives are unsupported.");
        // UNIX link targets and alternative path spellings are never followed.
        if(id==0x000d)Require(field.size()<=12,"Links are not allowed in ZIP archives.");
        if(id==0x756e)Require(field.size()==14 && (U16(field,4)&0170000)!=0120000,
                             "Links are not allowed in ZIP archives.");
        if(id==0x7075)Require(field.size()>=5 && Text(field.subspan(5))==name,
                             "Conflicting ZIP path encodings.");
    }
}

struct Entry {
    std::string_view rawName;
    std::string name;
    unsigned flags,method,crc,packed,size,offset;
    Bytes data;
};

std::vector<Entry> Directory(Bytes archive){
    // Only single-disk ZIP32 with an optional comment and a complete central directory.
    size_t end=archive.size()-22;
    const auto last=end>65535?end-65535:0;
    while(U32(archive,end)!=0x06054b50 || end+22+U16(archive,end+20)!=archive.size()){
        Require(end>last,"Missing ZIP directory.");
        --end;
    }
    const auto footer=archive.subspan(end);
    const auto count=U16(footer,10), start=U32(footer,16);
    Require(U32(footer,4)==0 && U16(footer,8)==count,"Split ZIP archives are unsupported.");
    Require(count && count<=maxEntries,"ZIP must contain 1 to 256 entries.");
    Require(start<=end && U32(footer,12)==end-start);
    Bytes directory=archive.subspan(start,end-start);
    std::vector<Entry> entries;
    Names names;
    unsigned total=0;
    for(unsigned i=0;i<count;++i){
        const auto h=Take(directory,46);
        Require(U32(h,0)==0x02014b50 && U16(h,34)==0);
        const auto raw=Text(Take(directory,U16(h,28)));
        Require(!raw.empty() && raw.size()<=maxName,"Invalid or oversized ZIP path.");
        CheckExtra(Take(directory,U16(h,30)),raw);
        Take(directory,U16(h,32));
        Entry e{raw,std::string(raw),U16(h,8),U16(h,10),U32(h,16),U32(h,20),U32(h,24),U32(h,42),{}};
        std::replace(e.name.begin(),e.name.end(),'\\','/');
        CheckName(e.name,names);
        const auto attributes=U32(h,38), type=(attributes>>16)&0170000;
        const bool folder=e.name.back()=='/';
        Require(!(attributes&0x408) && (!type || type==(folder?0040000u:0100000u)) &&
                (folder || !(attributes&0x10)) && (!folder || e.size==0),
                "ZIP may contain only regular files and folders.");
        Require((e.method==0 || e.method==8) && !(e.flags&~(e.method==8?0x80eu:0x808u)),
                "ZIP must use unencrypted stored or Deflate entries.");
        Require(e.size<=maxFile && e.size<=maxTotal-total && e.size<=std::uint64_t(e.packed)*maxRatio,
                "ZIP exceeds file, total size or compression limits.");
        Require(e.method==0?e.packed==e.size:e.packed>=2);
        total+=e.size;
        entries.push_back(std::move(e));
    }
    Require(directory.empty());

    // Check local headers and bound each stream by the following record before decoding.
    std::sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){return a.offset<b.offset;});
    Require(entries.front().offset==0);
    for(size_t i=0;i<entries.size();++i){
        auto& e=entries[i];
        const auto next=i+1==entries.size()?start:entries[i+1].offset;
        Require(e.offset<next && next<=start);
        Bytes record=archive.subspan(e.offset,next-e.offset);
        const auto h=Take(record,30);
        Require(U32(h,0)==0x04034b50 && U16(h,6)==e.flags && U16(h,8)==e.method);
        Require(Text(Take(record,U16(h,26)))==e.rawName,"Mismatched ZIP paths.");
        CheckExtra(Take(record,U16(h,28)),e.rawName);
        e.data=Take(record,e.packed);
        const bool descriptor=(e.flags&8)!=0;
        auto matches=[&](unsigned value,unsigned expected){return value==expected || (descriptor && !value);};
        Require(matches(U32(h,14),e.crc) && matches(U32(h,18),e.packed) && matches(U32(h,22),e.size));
        if(descriptor){
            if(record.size()==16)Require(U32(Take(record,4),0)==0x08074b50);
            const auto fields=Take(record,12);
            Require(U32(fields,0)==e.crc && U32(fields,4)==e.packed && U32(fields,8)==e.size);
        }
        Require(record.empty());
    }
    return entries;
}
}

bool Read(const std::filesystem::path& path,Files& files,std::string& error){
    files.clear();
    error.clear();
    try{
        std::ifstream input(path,std::ios::binary|std::ios::ate);
        const std::streamoff length=input.tellg();
        Require(length>=22,"Cannot open ZIP or archive is incomplete.");
        Require(length<=maxArchive,"ZIP archive exceeds 64 MiB.");
        std::vector<unsigned char> archive(static_cast<size_t>(length));
        Require(bool(input.seekg(0).read(reinterpret_cast<char*>(archive.data()),length)),"Cannot read ZIP.");
        Files result;
        for(const auto& entry:Directory(archive)){
            std::vector<unsigned char> bytes(entry.size);
            if(entry.method==0)std::copy(entry.data.begin(),entry.data.end(),bytes.begin());
            else{
                char empty;
                const int decoded=stbi_zlib_decode_noheader_buffer(
                    bytes.empty()?&empty:reinterpret_cast<char*>(bytes.data()),int(entry.size),
                    reinterpret_cast<const char*>(entry.data.data()),int(entry.packed));
                Require(decoded==int(entry.size),"Invalid Deflate data or wrong ZIP file size.");
            }
            Require(Crc32(bytes)==entry.crc,"ZIP checksum mismatch.");
            if(Supported(entry.name))result.emplace(entry.name,std::move(bytes));
        }
        Require(!result.empty(),"ZIP has no supported model or texture files.");
        files.swap(result);
        return true;
    }catch(const std::exception& ex){
        error=ex.what();
        return false;
    }
}
}
