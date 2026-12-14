// Run separately from the simulation suite. In a VS 2022 x64 Native Tools
// Command Prompt, start in build\interaction and run the following commands.
// set "deps=..\..\..\External_Lib"
// set "assimp=%deps%\build\assimp-5.4.3"
// set "PATH=%CD%\%assimp%\bin\Release;%PATH%"
// cl /nologo /EHsc /std:c++20 /MD /O1 /W3 /DNOMINMAX /I "..\..\src" /I "%deps%\include" ..\..\src\PropLoader.cpp ..\..\src\PropArchive.cpp ..\..\tests\PropLoaderChecks.cpp /Fe:prop-loader.exe /link /LIBPATH:"%assimp%\lib\Release" assimp-vc143-mt.lib
// prop-loader.exe
#include "PropLoader.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <windows.h>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

namespace {
namespace fs=std::filesystem;

void Check(bool ok,const std::string& reason){
    if(!ok)throw std::runtime_error(reason);
}

struct Fixtures {
    fs::path root=fs::temp_directory_path()/("prop-"+std::to_string(GetCurrentProcessId())+"-"+
                                            std::to_string(GetTickCount64()));
    std::vector<fs::path> files;
    Fixtures(){
        Check(fs::create_directory(root) && fs::create_directory(root/"pack"),"Cannot create test folder");
    }
    fs::path Write(const char* file,const std::string& bytes){
        auto path=root/file;
        files.push_back(path);
        std::ofstream out(path,std::ios::binary);
        out.write(bytes.data(),std::streamsize(bytes.size()));
        out.close();
        Check(bool(out),"Cannot create test asset");
        return path;
    }
    ~Fixtures(){
        for(const auto& file:files)DeleteFileW(file.c_str());
        RemoveDirectoryW((root/"pack").c_str());
        RemoveDirectoryW(root.c_str());
    }
};

// Small stored ZIP32 package with known contents, without a second ZIP library.
std::string Package(std::initializer_list<std::pair<std::string,std::string>> entries){
    const auto u16=[](size_t x){return std::string{char(x),char(x>>8)};};
    const auto u32=[&](size_t x){return u16(x)+u16(x>>16);};
    std::string data,dir;
    for(const auto& [path,bytes]:entries){
        unsigned crc=~0u;
        for(unsigned char b:bytes){
            crc^=b;
            for(int bit=0;bit<8;++bit)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
        }
        const auto header=u16(20)+std::string(8,0)+u32(crc^0xffffffffu)+u32(bytes.size())+u32(bytes.size())+
                          u16(path.size())+u16(0);
        dir+=u32(0x02014b50)+u16(20)+header+std::string(10,0)+u32(data.size())+path;
        data+=u32(0x04034b50)+header+path+bytes;
    }
    return data+dir+u32(0x06054b50)+u32(0)+u16(entries.size())+u16(entries.size())+
           u32(dir.size())+u32(data.size())+u16(0);
}

SharedProp::Model Load(const fs::path& file){
    SharedProp::Model model;
    std::string error;
    if(!PropLoader::Load(file,model,error))throw std::runtime_error(file.string()+" - "+error);
    Check(error.empty() && SharedProp::Valid(model),"Import returned an invalid model");
    const auto shared=SharedProp::Decode(SharedProp::Encode(model));
    Check(shared && shared->vertices.size()==model.vertices.size() && shared->name==model.name &&
          shared->hasTexture==model.hasTexture && shared->hasUV==model.hasUV &&
          shared->hasColor==model.hasColor,"Invalid shared model");
    return model;
}

void CheckPaint(const SharedProp::Model& model){
    Check(model.hasTexture && model.hasUV && model.hasColor && model.vertices.size()>6,
          "Missing UV texture or subdivision");
    bool red=false,blue=false,centre=false;
    for(const auto& v:model.vertices){
        Check(glm::distance(v.position,glm::vec3(v.uv.x-.5f,v.uv.y*.5f,0))<1.e-5f &&
              glm::distance(v.normal,glm::vec3(0,0,1))<1.e-5f,"Incorrect point, UV or normal");
        red|=v.uv==glm::vec2(0,1) && v.color==glm::vec3(1,0,0);
        blue|=v.uv==glm::vec2(0,0) && v.color==glm::vec3(0,0,1);
        centre|=v.uv==glm::vec2(.5f) && glm::distance(v.color,glm::vec3(.5f))<1.e-5f;
    }
    Check(red && blue && centre,"Texture orientation or interpolation is incorrect");
}
}

int main()try{
    Fixtures fixtures;
    const std::string plane="v 10 -5 3\nv 12 -5 3\nv 12 -4 3\nv 10 -4 3\n"
                            "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nusemtl paint\nf 1/1 2/2 3/3 4/4\n";
    const std::string obj="mtllib paint.mtl\n"+plane;
    const std::string mtl="newmtl paint\nKd 1 1 1\nmap_Kd swatch.tga\n";
    std::string tga(18,0);
    tga[2]=tga[12]=tga[14]=2;tga[16]=24;tga[17]=32;
    tga.append("\x00\x00\xff\x00\xff\x00\xff\x00\x00\xff\xff\xff",12);
    fixtures.Write("pack/swatch.tga",tga);
    fixtures.Write("pack/paint.mtl",mtl);
    stbi_set_flip_vertically_on_load(1); // The renderer must not alter import orientation.
    CheckPaint(Load(fixtures.Write("pack/plane.obj",obj)));
    const auto zip=Package({{"other.obj","invalid"},{"sub/plane.obj",obj},
                            {"sub/paint.mtl",mtl},{"sub/SWATCH.TGA",tga}});
    auto shared=Load(fixtures.Write("plane.zip",zip));
    Check(shared.name=="plane","ZIP did not prioritize the matching model");
    CheckPaint(shared);
    const auto bare=Package({{"plane.obj",obj}});
    Check(!Load(fixtures.Write("pack/bare.zip",bare)).hasTexture,"ZIP reached an external file");
    const auto colors=Load(fixtures.Write("pack/colors.obj",
        "v 0 0 0 1 0 0\nv 1 0 0 0 1 0\nv 0 1 0 0 0 1\nf 1 2 3\n"));
    Check(colors.hasColor && !colors.hasTexture && !colors.hasUV && colors.vertices.size()==3 &&
          colors.vertices[0].color==glm::vec3(1,0,0) && colors.vertices[2].color==glm::vec3(0,0,1),
          "OBJ vertex RGB was lost");
    fixtures.Write("pack/color.mtl","newmtl paint\nKd 0.25 0.5 1\n");
    const auto tint=Load(fixtures.Write("pack/color.obj","mtllib color.mtl\n"+plane));
    Check(tint.vertices[0].color==glm::vec3(.25f,.5f,1),"Material diffuse color was lost");
    fixtures.Write("outside.tga",tga);
    fixtures.Write("outside.mtl","newmtl paint\nKd 1 0 0\nmap_Kd swatch.tga\n");
    fixtures.Write("pack/link.mtl","newmtl paint\nKd 1 1 1\nmap_Kd ../outside.tga\n");
    const auto blocked=Load(fixtures.Write("pack/access.obj","mtllib ../outside.mtl\n"+plane));
    Check(!blocked.hasTexture && blocked.vertices[0].color!=glm::vec3(1,0,0),"External MTL read");
    Check(!Load(fixtures.Write("pack/link.obj","mtllib link.mtl\n"+plane)).hasTexture,"External texture read");

    const auto prior=SharedProp::Encode(shared);
    const auto reject=[&](const char* path,const std::string& bytes){
        std::string error;
        Check(!PropLoader::Load(fixtures.Write(path,bytes),shared,error) && !error.empty() &&
              SharedProp::Encode(shared)==prior,"Failed load replaced a valid model or accepted bad input");
    };
    reject("bad.txt",obj);
    reject("bad.fbx","Kaydara FBX Binary");
    reject("large.fbx","FBXHeaderExtension: {}\nVertices: *4294967295 { a: 1,2,3 }\n");
    reject("empty.obj","v 0 0 0\n");
    reject("line.obj","v 0 0 0\nv 1 0 0\nv 2 0 0\nf 1 2 3\n");
    std::string large="v 0 0 0\nv 0 1 0\nv 1 0 0\n";
    for(size_t i=0;i<SharedProp::maxTriangles;++i)large+="f 1 2 3\n";
    Check(Load(fixtures.Write("limit.obj",large)).vertices.size()==SharedProp::maxVertices,
          "Importer rejected or truncated a model exactly at the triangle limit");
    large+="f 1 2 3\n";
    reject("large.obj",large);
    std::cout<<"Passed OBJ, ZIP, UV, RGB, texture, path and validation checks.\n";

    const fs::path fbx="../../../External_Lib/src/assimp-5.4.3/test/models/FBX";
    Check(Load(fbx/"box.fbx").vertices.size()==36,"Unexpected FBX box");
    Check(Load(fbx/"cubes_with_mirroring_and_pivot.fbx").vertices.size()>36,"Lost FBX instances");
    for(const auto* file:{"embedded_ascii/box_embedded_texture_fragmented.fbx","box_orphant_embedded_texture.fbx"}){
        const auto model=Load(fbx/file);
        Check(model.hasUV && model.hasTexture && model.hasColor,"Embedded FBX texture lost");
    }
    std::cout<<"Passed binary and ASCII FBX, pivots, mirrored nodes and embedded textures.\n";
    return 0;
}catch(const std::exception& error){
    std::cerr<<error.what()<<'\n';
    return 1;
}
