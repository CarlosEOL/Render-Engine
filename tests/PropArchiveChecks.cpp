#include "PropArchive.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <windows.h>

namespace {
void Check(bool ok,const char* reason){
    if(!ok)throw std::runtime_error(reason);
}

struct Fixture {
    wchar_t path[MAX_PATH]{};
    Fixture(){
        Check(GetTempFileNameW(std::filesystem::temp_directory_path().c_str(),L"zip",0,path)!=0,
              "Cannot create ZIP fixture");
    }
    ~Fixture(){DeleteFileW(path);}
};

// Minimal ZIP32 writer independent of the reader. Each regular file contains "abc".
struct Member {
    std::string name;
    unsigned method=0,flags=0,attributes=0;
};
std::string Zip(std::initializer_list<Member> files){
    const auto word=[](unsigned v){return std::string{char(v),char(v>>8)};};
    const auto dword=[&](unsigned v){return word(v)+word(v>>16);};
    std::string zip,directory;
    for(const auto& file:files){
        const bool folder=file.name.ends_with('/');
        const std::string data=folder?"":file.method==8?std::string("KLJ\x06\0",5):"abc";
        const auto header=word(20)+word(file.flags)+word(file.method)+dword(0);
        const auto sizes=dword(folder?0:0x352441c2)+dword(unsigned(data.size()))+dword(folder?0:3);
        const auto nameLength=word(unsigned(file.name.size()))+word(0);
        directory+=dword(0x02014b50)+word(0x0314)+header+sizes+nameLength+std::string(6,0)+
                   dword(file.attributes)+dword(unsigned(zip.size()))+file.name;
        const bool descriptor=(file.flags&8)!=0;
        zip+=dword(0x04034b50)+header+(descriptor?std::string(12,0):sizes)+nameLength+file.name+data;
        if(descriptor)zip+=dword(0x08074b50)+sizes;
    }
    const auto count=word(unsigned(files.size()));
    return zip+directory+dword(0x06054b50)+dword(0)+count+count+dword(unsigned(directory.size()))+
           dword(unsigned(zip.size()))+word(2)+"OK";
}
}

void CheckPropArchive(){
    Fixture fixture;
    PropArchive::Files files;
    std::string error;
    const auto read=[&](const std::string& zip){
        std::ofstream out(std::filesystem::path(fixture.path),std::ios::binary);
        out.write(zip.data(),std::streamsize(zip.size()));
        out.close();
        Check(bool(out),"Could not write test ZIP");
        return PropArchive::Read(fixture.path,files,error);
    };
    const auto reject=[&](const std::string& zip){
        files["previous.obj"]={1};
        Check(!read(zip) && files.empty() && !error.empty(),"Bad ZIP accepted or stale files returned");
    };
    const std::vector<unsigned char> abc{'a','b','c'};
    const auto valid=Zip({{"asset/",0,0,0x10},{"asset/a.OBJ",8,8},{"asset\\b.mtl"},
                          {"asset/c.fbx",8},{"asset/\xc3\xa9.PNG",8,0x800},{"a.JPG"},
                          {"a.jpeg"},{"a.bmp"},{"a.tga"},{"README.txt"}});
    Check(read(valid) && error.empty() && files.size()==8 && files.at("asset/a.OBJ")==abc &&
          files.at("asset/b.mtl")==abc && files.at("asset/\xc3\xa9.PNG")==abc && !files.contains("README.txt"),
          "ZIP lost model, material, texture or UTF-8 path");

    for(auto name:{"../bad.obj","..\\bad.obj","/bad.obj","C:\\bad.obj","\\\\host\\bad.obj",
                   "bad.obj:stream","a/./b.obj","a//b.obj","a. /bad.obj","a/CON.obj","bad\xff.obj",
                   "A.OBJ","a.obj/child.png","../README.txt"})
        reject(Zip({{"a.obj"},{name}}));
    reject(Zip({{"a/b.obj"},{"A\\B.OBJ"}}));
    reject(Zip({{"a.obj",0,0,0120777u<<16}})); // UNIX symlink
    reject(Zip({{"a.obj",0,0,0x400}})); // Windows reparse point
    reject(Zip({{"a.obj",8,1}})); // encrypted
    reject(Zip({{"a.obj",12}})); // unsupported compression
    reject(Zip({{"README.txt"}}));
    const auto plain=Zip({{"a.obj"}});
    auto corrupt=plain;
    corrupt[35]^=1; // wrong CRC
    reject(corrupt);
    corrupt=plain;
    corrupt[30]='x'; // local and central names disagree
    reject(corrupt);
    corrupt=Zip({{"a.obj",8,8}});
    corrupt[44]^=1; // descriptor CRC
    reject(corrupt);
    corrupt=Zip({{"a.obj",8}});
    corrupt[22]=corrupt[40+24]=2; // smaller than the decoded data
    reject(corrupt);
    corrupt[25]=corrupt[40+27]=1; // extreme expansion ratio
    reject(corrupt);
    for(size_t i=0;i<plain.size();++i)reject(plain.substr(0,i));
    Check(read(valid) && error.empty(),"A previous ZIP failure contaminated valid input");
    std::cout<<"Checked stored and Deflate ZIP models, paths, metadata, limits and CRCs.\n";
}
