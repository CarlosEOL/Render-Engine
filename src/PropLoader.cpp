#include "PropLoader.h"
#include "PropArchive.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <assimp/cfileio.h>
#include <assimp/cimport.h>
#include <assimp/config.h>
#include <assimp/material.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <stdexcept>
#include <tuple>

// Keep decoding independent of the renderer's global image-flip setting.
// Only in-memory raster formats are needed for imported props.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 8192
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#include <stb_image.h>

namespace PropLoader {
namespace {
namespace fs=std::filesystem;
using Bytes=std::vector<unsigned char>;
using SharedProp::Vertex;
using SharedProp::Model;
constexpr size_t MiB=1024*1024, maxInput=64*MiB, maxSidecars=128*MiB;

std::string Utf8(const fs::path& path){
    const auto u=path.generic_u8string();
    return {reinterpret_cast<const char*>(u.data()),u.size()};
}
std::string Lower(std::string s){
    for(auto& c:s)if(c>='A' && c<='Z')c=char(c-'A'+'a');
    return s;
}
std::string Extension(const std::string& name){
    const auto dot=name.find_last_of('.');
    return dot==std::string::npos?"":Lower(name.substr(dot));
}
bool MeshFile(const std::string& name){
    const auto ext=Extension(name);
    return ext==".obj" || ext==".fbx";
}
std::string Folder(const std::string& name){return name.substr(0,name.find_last_of('/')+1);}
std::string Stem(const std::string& name){
    const auto first=name.find_last_of('/')+1;
    return name.substr(first,name.find_last_of('.')-first);
}

// Names inside the virtual model folder never designate Windows paths,
// alternate data streams, parent directories or special device names.
std::string Relative(std::string name){
    if(name.empty() || name.size()>1024 || name.find_first_of(":*?\"<>|")!=std::string::npos)return {};
    std::replace(name.begin(),name.end(),'\\','/');
    if(name.front()=='/' || name.back()=='/')return {};
    std::string result;
    for(size_t at=0;at<name.size();){
        const auto end=name.find('/',at);
        auto part=name.substr(at,end-at);
        at=end==std::string::npos?name.size():end+1;
        if(part.empty() || part==".")continue;
        if(part.back()=='.' || part.back()==' ' || part.size()>255)return {};
        for(unsigned char c:part)if(c<32 || c==127)return {};
        auto base=Lower(part.substr(0,part.find('.')));
        while(!base.empty() && base.back()==' ')base.pop_back();
        if(base=="con" || base=="prn" || base=="aux" || base=="nul" ||
           base=="conin$" || base=="conout$" || ((base.starts_with("com") || base.starts_with("lpt")) &&
           ((base.size()==4 && base[3]>='0' && base[3]<='9') || base.substr(3)=="\xc2\xb9" ||
            base.substr(3)=="\xc2\xb2" || base.substr(3)=="\xc2\xb3")))return {};
        if(!result.empty())result+='/';
        result+=part;
    }
    return result;
}

bool PlainPath(const fs::path& path){
    auto current=path.root_path();
    for(const auto& component:path.relative_path()){
        current/=component;
        const auto a=GetFileAttributesW(current.c_str());
        if(a==INVALID_FILE_ATTRIBUTES || a&FILE_ATTRIBUTE_REPARSE_POINT)return false;
    }
    return true;
}

Bytes ReadFileBytes(const fs::path& path,size_t limit){
    if(!PlainPath(path))return {};
    const auto file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                                 FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if(file==INVALID_HANDLE_VALUE)return {};
    const std::unique_ptr<void,decltype(&CloseHandle)> guard(file,&CloseHandle);
    BY_HANDLE_FILE_INFORMATION info{};
    if(GetFileType(file)!=FILE_TYPE_DISK || !GetFileInformationByHandle(file,&info) ||
       (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) ||
       info.nFileSizeHigh || !info.nFileSizeLow || info.nFileSizeLow>limit)return {};
    Bytes data(info.nFileSizeLow);
    DWORD count=0;
    if(!ReadFile(file,data.data(),info.nFileSizeLow,&count,nullptr) || count!=data.size())return {};
    return data;
}

struct Source {
    fs::path root;
    PropArchive::Files files;
    std::string name,prefix;
    std::vector<std::string> materialFolders;
    size_t remaining=maxSidecars,attempts=0,materialBytes=0;
    bool archive=false;

    const Bytes* Read(const std::string& local){
        if(local.empty())return nullptr;
        const auto key=prefix+local;
        if(auto it=files.find(key);it!=files.end())return &it->second;
        if(++attempts>512)return nullptr;
        if(archive){
            const auto folded=Lower(key);
            for(const auto& [path,bytes]:files)if(Lower(path)==folded)return &bytes;
            return nullptr;
        }
        if(files.size()>=256 || !remaining)return nullptr;
        const auto limit=Extension(local)==".mtl"?4*MiB:maxInput;
        auto data=ReadFileBytes(root/fs::path(std::u8string(local.begin(),local.end())),std::min(limit,remaining));
        if(data.empty())return nullptr;
        remaining-=data.size();
        return &files.emplace(key,std::move(data)).first->second;
    }

    bool Select(const fs::path& input,std::string& error){
        const auto absolute=fs::absolute(input).lexically_normal();
        root=absolute.parent_path();
        name=Relative(Utf8(absolute.filename()));
        if(Extension(name)==".zip"){
            archive=true;
            if(!PlainPath(absolute)){error="Choose a local ZIP without links";return false;}
            if(!PropArchive::Read(absolute,files,error))return false;
            const auto stem=Lower(Stem(name));
            std::string selected;
            auto rank=[&](const std::string& key){
                return std::tuple{Lower(Stem(key))!=stem,std::count(key.begin(),key.end(),'/'),
                                  Extension(key)!=".fbx",Lower(key)};
            };
            for(const auto& [key,data]:files)if(MeshFile(key) && !data.empty() && Relative(key)==key &&
               (selected.empty() || rank(key)<rank(selected)))selected=key;
            if(selected.empty()){error="No OBJ or FBX found in ZIP";return false;}
            prefix=Folder(selected);
            name=selected.substr(prefix.size());
        }
        if(!MeshFile(name)){error="Choose an OBJ, FBX or ZIP";return false;}
        const auto* data=Read(name);
        if(!data || data->empty() || data->size()>maxInput){
            error="Unable to read model (64 MiB maximum, no links)";return false;
        }
        return true;
    }

    const Bytes* Texture(const std::string& path){
        const auto local=Relative(path);
        const auto ext=Extension(local);
        if(ext!=".png" && ext!=".jpg" && ext!=".jpeg" && ext!=".tga" && ext!=".bmp")return nullptr;
        if(auto data=Read(local))return data;
        for(const auto& dir:materialFolders)if(auto data=Read(dir+local))return data;
        return nullptr;
    }
};

// Assimp's C interface avoids crossing the installed DLL's STL boundary.
// Serve only the selected mesh and material libraries, never arbitrary files.
struct Stream:aiFile {
    const Bytes& data;
    size_t cursor=0;
    explicit Stream(const Bytes& source):data(source){
        ReadProc=[](aiFile* f,char* dst,size_t size,size_t count){
            auto& s=*static_cast<Stream*>(f);
            if(!size || !dst)return size_t(0);
            count=std::min(count,(s.data.size()-s.cursor)/size);
            std::memcpy(dst,s.data.data()+s.cursor,size*count);
            s.cursor+=size*count;
            return count;
        };
        TellProc=[](aiFile* f){return static_cast<Stream*>(f)->cursor;};
        FileSizeProc=[](aiFile* f){return static_cast<Stream*>(f)->data.size();};
        SeekProc=[](aiFile* f,size_t offset,aiOrigin origin){
            auto& s=*static_cast<Stream*>(f);
            const auto limit=s.data.size();
            if(origin==aiOrigin_END){
                if(offset>limit)return aiReturn_FAILURE;
                s.cursor=limit-offset;
            }else{
                const size_t start=origin==aiOrigin_CUR?s.cursor:0;
                if(offset>limit-start)return aiReturn_FAILURE;
                s.cursor=start+offset;
            }
            return aiReturn_SUCCESS;
        };
        WriteProc=[](aiFile*,const char*,size_t,size_t){return size_t(0);};
        FlushProc=[](aiFile*){};
        UserData=nullptr;
    }
};

aiFile* Open(aiFileIO* io,const char* path,const char* mode)noexcept{
    try{
        if(!path || !mode || (std::strcmp(mode,"r") && std::strcmp(mode,"rb")))return nullptr;
        auto& src=*reinterpret_cast<Source*>(io->UserData);
        const auto local=Relative(path);
        const bool material=Extension(local)==".mtl";
        if(local!=src.name && !material)return nullptr;
        const auto* bytes=src.Read(local);
        if(!bytes || bytes->empty() || (material && bytes->size()>4*MiB))return nullptr;
        if(material){
            src.materialBytes+=bytes->size();
            if(src.materialBytes>16*MiB)return nullptr;
            auto dir=Folder(local);
            if(!dir.empty() && src.materialFolders.size()<32 &&
               std::find(src.materialFolders.begin(),src.materialFolders.end(),dir)==src.materialFolders.end())
                src.materialFolders.push_back(std::move(dir));
        }
        return new Stream(*bytes);
    }catch(...){return nullptr;}
}

using Vec=glm::vec3;
struct Image {
    int width=0,height=0;
    std::vector<unsigned char> rgb;
    bool Valid()const{return !rgb.empty();}
    bool Allocate(int w,int h,size_t& pixels){
        if(w<=0 || h<=0 || w>8192 || h>8192 || size_t(w)*h>std::min(16*MiB,pixels))return false;
        pixels-=size_t(w)*h;
        width=w;height=h;
        rgb.resize(3*size_t(w)*h);
        return true;
    }
    void Decode(const unsigned char* bytes,size_t size,size_t& pixels){
        int w,h,c;
        if(!bytes || !size || size>maxInput || !stbi_info_from_memory(bytes,int(size),&w,&h,&c) ||
           !Allocate(w,h,pixels))return;
        const std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> data(
            stbi_load_from_memory(bytes,int(size),&w,&h,&c,3),&stbi_image_free);
        if(!data || w!=width || h!=height){rgb.clear();return;}
        std::memcpy(rgb.data(),data.get(),rgb.size());
    }
    void Embedded(const aiTexture& t,size_t& pixels){
        if(!t.pcData)return;
        if(!t.mHeight){Decode(reinterpret_cast<const unsigned char*>(t.pcData),t.mWidth,pixels);return;}
        if(!Allocate(int(t.mWidth),int(t.mHeight),pixels))return;
        for(size_t i=0;i<rgb.size()/3;++i){
            const auto& p=t.pcData[i];
            rgb[3*i]=p.r;rgb[3*i+1]=p.g;rgb[3*i+2]=p.b;
        }
    }
    Vec Sample(glm::vec2 uv)const{
        for(int axis=0;axis<2;++axis)if(uv[axis]<0 || uv[axis]>1)uv[axis]-=std::floor(uv[axis]);
        const float x=uv.x*(width-1),y=(1.f-uv.y)*(height-1);
        const int i=int(x),j=int(y),ii=std::min(i+1,width-1),jj=std::min(j+1,height-1);
        auto pixel=[&](int col,int row){
            const auto* p=rgb.data()+3*(row*width+col);
            return Vec(p[0],p[1],p[2])/255.f;
        };
        return glm::mix(glm::mix(pixel(i,j),pixel(ii,j),x-i),
                        glm::mix(pixel(i,jj),pixel(ii,jj),x-i),y-j);
    }
};
struct Paint {
    Vec tint{1};
    bool colored=false;
    unsigned channel=0;
    const Image* image=nullptr;
};
struct Face {
    Vertex v[3];
    const Image* image=nullptr;
    int level=0;
};

Vec Unit(Vec n,Vec fallback){
    const auto length2=glm::dot(n,n);
    return length2>0 && std::isfinite(length2)?n/std::sqrt(length2):fallback;
}
Vec Rgb(float r,float g,float b){
    if(!std::isfinite(r) || !std::isfinite(g) || !std::isfinite(b))throw std::runtime_error("Invalid model colour");
    return glm::clamp(Vec(r,g,b),0.f,1.f);
}

struct Builder {
    Source& src;
    const aiScene& scene;
    Model output;
    std::vector<Face> faces;
    std::map<std::string,Image> images;
    std::map<unsigned,Paint> materials;
    size_t pixels=32*MiB,nodes=0,triangles=0;
    glm::dvec3 origin{};
    Vec low{1.e30f},high{-1.e30f};
    Builder(Source& source,const aiScene& model):src(source),scene(model){}

    const Paint& Material(unsigned index){
        auto [it,created]=materials.try_emplace(index);
        auto& p=it->second;
        if(!created || index>=scene.mNumMaterials)return p;
        const auto* mat=scene.mMaterials[index];
        if(!mat)return p;
        aiString name,path;
        aiColor4D color;
        const bool fallback=aiGetMaterialString(mat,AI_MATKEY_NAME,&name)==AI_SUCCESS &&
                            !std::strcmp(name.C_Str(),AI_DEFAULT_MATERIAL_NAME);
        if(!fallback && (aiGetMaterialColor(mat,AI_MATKEY_BASE_COLOR,&color)==AI_SUCCESS ||
                         aiGetMaterialColor(mat,AI_MATKEY_COLOR_DIFFUSE,&color)==AI_SUCCESS)){
            p.colored=true;
            p.tint=Rgb(color.r,color.g,color.b);
        }
        for(auto type:{aiTextureType_BASE_COLOR,aiTextureType_DIFFUSE}){
            if(aiGetMaterialTexture(mat,type,0,&path,nullptr,&p.channel)!=AI_SUCCESS || !path.length)continue;
            if(p.channel>=AI_MAX_NUMBER_OF_TEXTURECOORDS)p.channel=0;
            const std::string key(path.C_Str(),path.length);
            if(images.size()>=256 && !images.contains(key))continue;
            auto [entry,fresh]=images.try_emplace(key);
            auto& image=entry->second;
            if(fresh && pixels){
                if(auto* embedded=scene.GetEmbeddedTexture(path.C_Str()))image.Embedded(*embedded,pixels);
                else if(auto* bytes=src.Texture(key))image.Decode(bytes->data(),bytes->size(),pixels);
            }
            if(image.Valid()){p.image=&image;break;}
        }
        return p;
    }

    void Mesh(const aiMesh& mesh,const glm::dmat4& world){
        const glm::dmat3 basis(world);
        const auto det=glm::determinant(basis);
        const auto inverse=det!=0?glm::transpose(glm::inverse(basis)):glm::dmat3(0);
        const auto& material=Material(mesh.mMaterialIndex);
        const unsigned channel=mesh.HasTextureCoords(material.channel)?material.channel:0;
        const bool uv=mesh.HasTextureCoords(channel),colors=mesh.HasVertexColors(0);
        for(unsigned i=0;i<mesh.mNumFaces;++i){
            const auto& face=mesh.mFaces[i];
            if(face.mNumIndices!=3)continue;
            if(++triangles>SharedProp::maxTriangles)throw std::runtime_error("Model exceeds 100,000 triangles");
            Face f{};
            f.image=uv?material.image:nullptr;
            for(unsigned j=0;j<3;++j){
                const unsigned k=face.mIndices[det<0 && j?3-j:j];
                if(k>=mesh.mNumVertices)throw std::runtime_error("Invalid triangle index");
                const auto& point=mesh.mVertices[k];
                const auto position=glm::dvec3(world*glm::dvec4(point.x,point.y,point.z,1));
                if(faces.empty() && !j)origin=position;
                auto& v=f.v[j];
                v.position=Vec(position-origin);
                if(!std::isfinite(glm::dot(v.position,v.position)))throw std::runtime_error("Invalid model position");
                if(mesh.HasNormals()){
                    const auto& n=mesh.mNormals[k];
                    v.normal=Vec(inverse*glm::dvec3(n.x,n.y,n.z));
                }
                if(uv){
                    const auto& t=mesh.mTextureCoords[channel][k];
                    if(!(std::abs(t.x)<=1.e6 && std::abs(t.y)<=1.e6))throw std::runtime_error("Invalid UV coordinates");
                    v.uv={t.x,t.y};
                }
                v.color=material.tint;
                if(colors){
                    const auto& c=mesh.mColors[0][k];
                    v.color*=Rgb(c.r,c.g,c.b);
                }else if(!material.colored && !f.image)v.color=Vec(.76f);
            }
            const auto n=Unit(glm::cross(f.v[1].position-f.v[0].position,f.v[2].position-f.v[0].position),Vec(0));
            if(n==Vec(0))continue;
            for(auto& v:f.v){
                v.normal=Unit(v.normal,n);
                low=glm::min(low,v.position);high=glm::max(high,v.position);
            }
            output.hasUV|=uv;
            output.hasTexture|=f.image!=nullptr;
            output.hasColor|=colors || material.colored || f.image!=nullptr;
            faces.push_back(f);
        }
    }

    void Visit(const aiNode& node,const glm::dmat4& parent,int depth){
        if(depth>128 || ++nodes>32768)throw std::runtime_error("Model hierarchy is too complex");
        glm::dmat4 local(1);
        for(int i=0;i<4;++i)for(int j=0;j<4;++j)local[j][i]=node.mTransformation[i][j];
        const auto world=parent*local;
        for(unsigned i=0;i<node.mNumMeshes;++i){
            const auto index=node.mMeshes[i];
            if(index>=scene.mNumMeshes || !scene.mMeshes[index])throw std::runtime_error("Missing model mesh");
            Mesh(*scene.mMeshes[index],world);
        }
        for(unsigned i=0;i<node.mNumChildren;++i)Visit(*node.mChildren[i],world,depth+1);
    }

    static Vertex Mid(const Vertex& a,const Vertex& b){
        return {(a.position+b.position)*.5f,Unit(a.normal+b.normal,a.normal),(a.color+b.color)*.5f,(a.uv+b.uv)*.5f};
    }
    void Emit(const Vertex& a,const Vertex& b,const Vertex& c,const Image* image,int level){
        if(level){
            const auto ab=Mid(a,b),bc=Mid(b,c),ca=Mid(c,a);
            Emit(a,ab,ca,image,level-1);Emit(ab,b,bc,image,level-1);
            Emit(ca,bc,c,image,level-1);Emit(ab,bc,ca,image,level-1);
            return;
        }
        for(auto v:{a,b,c}){
            if(image)v.color=glm::clamp(v.color*image->Sample(v.uv),0.f,1.f);
            output.vertices.push_back(v);
        }
    }

    void Bake(){
        if(faces.empty())throw std::runtime_error("Model has no usable triangles");
        const auto extent=high-low;
        const float size=std::max({extent.x,extent.y,extent.z});
        const Vec base((high.x+low.x)*.5f,low.y,(high.z+low.z)*.5f);
        for(auto& f:faces)for(auto& v:f.v)v.position=(v.position-base)/size;
        // Refine broad textured faces in passes. Preserve every original
        // triangle, even when the transfer limit leaves no room for detail.
        size_t total=faces.size()*3;
        for(int level=0;level<6;++level){
            const int steps=1<<level;
            const size_t cost=9u*steps*steps;
            for(auto& f:faces)if(f.image && f.level==level){
                if(cost>SharedProp::maxVertices-total)break;
                float span=0;
                for(int j=0;j<3;++j){
                    const auto& a=f.v[j];const auto& b=f.v[(j+1)%3];
                    const auto texels=(a.uv-b.uv)*glm::vec2(f.image->width,f.image->height);
                    span=std::max(span,std::min(64.f*glm::distance(a.position,b.position),glm::length(texels)));
                }
                if(span>steps){++f.level;total+=cost;}
            }
        }
        output.vertices.reserve(total);
        for(const auto& f:faces)Emit(f.v[0],f.v[1],f.v[2],f.image,f.level);
    }
};

// Binary FBX stores its own compressed arrays. Bound their declared decoded
// sizes before the importer allocates memory, independently of the ZIP cap.
void CheckBinaryFbx(const Bytes& bytes){
    size_t cursor=23, budget=128*MiB, records=0;
    const auto require=[](bool ok){if(!ok)throw std::runtime_error("Invalid or oversized FBX data");};
    auto take=[&](size_t n){
        require(cursor<=bytes.size() && n<=bytes.size()-cursor);
        cursor+=n;
        return bytes.data()+cursor-n;
    };
    auto integer=[&](size_t n){
        std::uint64_t value=0;
        std::memcpy(&value,take(n),n);
        return size_t(value);
    };
    const size_t word=integer(4)>=7500?8:4;
    std::vector<size_t> ends;
    while(cursor<bytes.size()){
        while(!ends.empty() && ends.back()==cursor)ends.pop_back();
        const size_t end=integer(word),count=integer(word),length=integer(word);
        take(integer(1));
        if(!end){
            if(ends.empty())return; // Footer follows the final null record.
            require(cursor==ends.back());
            continue;
        }
        require(++records<=100000 && ends.size()<128 && end<=(ends.empty()?bytes.size():ends.back()));
        require(cursor<=end && length<=end-cursor && count<=length);
        const size_t next=cursor+length;
        for(size_t i=0;i<count;++i){
            const char t=char(integer(1));
            switch(t){
            case 'Y':take(2);break;
            case 'C':take(1);break;
            case 'I':case 'F':take(4);break;
            case 'D':case 'L':take(8);break;
            case 'R':case 'S':take(integer(4));break;
            case 'i':case 'l':case 'f':case 'd':case 'b':case 'c':{
                const size_t n=integer(4),encoding=integer(4),packed=integer(4);
                const size_t stride=t=='d' || t=='l'?8:t=='i' || t=='f'?4:1;
                require(n<=budget/stride && (encoding==1 || (!encoding && packed==n*stride)));
                budget-=n*stride;
                take(packed);
                break;
            }
            default:require(false);
            }
        }
        require(cursor==next);
        if(cursor<end)ends.push_back(end);
    }
    require(ends.empty());
}

// ASCII arrays declare an element count after '*'. The FBX parser reserves
// this count even for a short, truncated file. Ignore strings and comments.
void CheckTextFbx(std::string_view text){
    if(text.substr(0,8192).find("FBXHeaderExtension:")==std::string_view::npos)
        throw std::runtime_error("Invalid FBX header");
    size_t remaining=8*MiB,depth=0,values=0;
    const auto require=[](bool ok){if(!ok)throw std::runtime_error("Invalid or oversized FBX data");};
    for(size_t i=0;i<text.size();++i){
        switch(text[i]){
        case '"':
            i=text.find('"',i+1);
            require(i!=text.npos);
            break;
        case ';':
            i=text.find_first_of("\r\n",i+1);
            if(i==text.npos)return;
            break;
        case '{':require(++depth<=128);break;
        case '}':require(depth>0);--depth;break;
        case ',':require(++values<=8*MiB);break;
        case '*':{
            size_t count=0;
            const auto begin=i+1;
            while(i+1<text.size() && text[i+1]>='0' && text[i+1]<='9'){
                count=count*10+size_t(text[++i]-'0');
                require(count<=remaining);
            }
            require(i>=begin);
            remaining-=count;
            break;
        }
        }
    }
}

// Reject obviously wrong formats and excessive OBJ geometry before handing
// the file to Assimp. Its format detection can otherwise try other parsers.
void CheckInput(const Source& src){
    const auto& bytes=src.files.at(src.prefix+src.name);
    std::string_view text(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    if(Extension(src.name)==".fbx"){
        if(text.starts_with("Kaydara FBX Binary"))CheckBinaryFbx(bytes);
        else CheckTextFbx(text);
        return;
    }
    size_t positions=0,faces=0,materials=0;
    if(text.find('\0')!=text.npos)throw std::runtime_error("Invalid OBJ text");
    while(!text.empty()){
        const auto end=text.find_first_of("\r\n");
        const auto line=text.substr(0,end);
        text.remove_prefix(end==text.npos?text.size():end+1);
        if(line.size()>65536)throw std::runtime_error("OBJ line too long");
        const auto start=line.find_first_not_of(" \t");
        if(start==line.npos)continue;
        const auto tag=line.substr(start,line.find_first_of(" \t",start)-start);
        if(tag=="v")++positions;
        else if(tag=="mtllib")++materials;
        else if(tag=="f"){
            size_t count=0;
            for(auto i=start+1;i<line.size();){
                i=line.find_first_not_of(" \t",i);
                if(i==line.npos || line[i]=='#')break;
                ++count;
                i=line.find_first_of(" \t",i);
            }
            if(count>4096)throw std::runtime_error("OBJ polygon too complex");
            if(count>=3)faces+=count-2;
        }
        if(faces>SharedProp::maxTriangles)throw std::runtime_error("Model exceeds 100,000 triangles");
        if(positions>SharedProp::maxVertices)throw std::runtime_error("OBJ exceeds 300,000 vertex positions");
        if(materials>64)throw std::runtime_error("OBJ exceeds 64 material libraries");
    }
    if(!positions || !faces)throw std::runtime_error("OBJ has no usable faces");
}
}

bool Load(const fs::path& path,Model& result,std::string& error){
    error.clear();
    try{
        Source source;
        if(!source.Select(path,error))return false;
        CheckInput(source);
        aiFileIO io{Open,[](aiFileIO*,aiFile* stream){delete static_cast<Stream*>(stream);},
                    reinterpret_cast<aiUserData>(&source)};
        const std::unique_ptr<aiPropertyStore,decltype(&aiReleasePropertyStore)> settings(
            aiCreatePropertyStore(),&aiReleasePropertyStore);
        if(!settings)throw std::runtime_error("Could not initialize model importer");
        for(const auto key:{AI_CONFIG_IMPORT_FBX_READ_CAMERAS,AI_CONFIG_IMPORT_FBX_READ_LIGHTS,
                            AI_CONFIG_IMPORT_FBX_READ_ANIMATIONS,AI_CONFIG_IMPORT_FBX_READ_WEIGHTS})
            aiSetImportPropertyInteger(settings.get(),key,0);
        const std::unique_ptr<const aiScene,decltype(&aiReleaseImport)> scene(
            aiImportFileExWithProperties(source.name.c_str(),aiProcess_Triangulate|aiProcess_ValidateDataStructure,
                                         &io,settings.get()),&aiReleaseImport);
        if(!scene || !scene->mRootNode || !scene->HasMeshes())throw std::runtime_error("Unable to read OBJ or FBX geometry");
        if(scene->mNumMeshes>8192 || scene->mNumMaterials>4096 || scene->mNumTextures>256)
            throw std::runtime_error("Too many meshes, materials or textures");
        Builder builder(source,*scene);
        auto& model=builder.output;
        model.name=Stem(source.name);
        if(model.name.size()>96){
            size_t end=96;
            while(end && (static_cast<unsigned char>(model.name[end])&0xc0)==0x80)--end;
            model.name.resize(end);
        }
        if(!SharedProp::ValidName(model.name))model.name="Custom prop";
        builder.Visit(*scene->mRootNode,glm::dmat4(1),0);
        builder.Bake();
        if(!SharedProp::Valid(model))throw std::runtime_error("Model did not pass geometry validation");
        result=std::move(model);
        return true;
    }catch(const std::bad_alloc&){error="Model exceeds available memory";}
    catch(const std::runtime_error& ex){error=ex.what();}
    catch(...){error="Could not import this model";}
    return false;
}
}
