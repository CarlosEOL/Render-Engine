#include <glad/glad.h>
#include "NewYorkCity.h"
#include "SanFranciscoBridges.h"
#include "Astronomy.h"
#include "PlanetTerrain.h"
#include "PlanetWeather.h"
#include "stb_image.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <memory>
#include <numeric>
#include <string_view>
#include <glm/gtc/type_ptr.hpp>

unsigned int compileShaderProgram(const char*,const char*);

namespace NewYorkCity {
namespace {

constexpr float tileMetres=256.f;
constexpr double earthMetres=6371000.0;

std::uint16_t Read16(const unsigned char* bytes) {
    return std::uint16_t(bytes[0]|(unsigned(bytes[1])<<8));
}

std::uint32_t Read32(const unsigned char* bytes) {
    return std::uint32_t(Read16(bytes))|(std::uint32_t(Read16(bytes+2))<<16);
}

float Signed16(const unsigned char* bytes) {
    const auto value=Read16(bytes);
    return static_cast<float>(value<32768?int(value):int(value)-65536);
}

using Point=glm::vec2;
struct Vertex {
    glm::vec3 position,normal;
    glm::vec4 building; // East and south centre, ground and roof level.
    glm::vec2 material; // Face type and stable building tint.
};

float Cross(Point a,Point b) { return a.x*b.y-a.y*b.x; }

std::vector<unsigned> Roof(const std::vector<Point>& outline) {
    std::vector<unsigned> ring(outline.size()),roof;
    std::iota(ring.begin(),ring.end(),0u);
    while(ring.size()>3){
        bool found=false;
        for(std::size_t i=0;i<ring.size();++i){
            const unsigned a=ring[(i+ring.size()-1)%ring.size()],b=ring[i],c=ring[(i+1)%ring.size()];
            const auto p=outline[a],q=outline[b],r=outline[c];
            if(Cross(q-p,r-p)<=.0001f)continue;
            bool occupied=false;
            for(const auto index:ring){
                if(index==a || index==b || index==c)continue;
                const auto point=outline[index];
                if(Cross(q-p,point-p)>.0001f && Cross(r-q,point-q)>.0001f && Cross(p-r,point-r)>.0001f){
                    occupied=true;break;
                }
            }
            if(occupied)continue;
            roof.insert(roof.end(),{a,c,b});ring.erase(ring.begin()+i);found=true;break;
        }
        if(!found)break;
    }
    if(ring.size()==3)roof.insert(roof.end(),{ring[0],ring[2],ring[1]});
    return roof;
}

struct MeshBuilder {
    Point origin;
    std::vector<Vertex> vertices;

    glm::vec3 Position(Point p,float elevation) const {
        const glm::dvec2 offset=glm::dvec2(origin)+glm::dvec2(p);
        const double squared=glm::dot(offset,offset);
        const double sag=-squared/(earthMetres+std::sqrt(earthMetres*earthMetres-squared));
        return {p.x,static_cast<float>(elevation+sag),p.y};
    }

    void Triangle(glm::vec3 a,glm::vec3 b,glm::vec3 c,glm::vec3 normal,glm::vec4 building,glm::vec2 material) {
        vertices.insert(vertices.end(),{{a,normal,building,material},{b,normal,building,material},{c,normal,building,material}});
    }

    void Extrude(const std::vector<Point>& outline,float ground,float height,glm::vec4 building,float shade,bool detailed,
                 float skirt=1.4f,bool plain=false) {
        const float roof=ground+height;
        for(std::size_t i=0;i<outline.size();++i){
            const auto a=outline[i],b=outline[(i+1)%outline.size()];
            const float span=glm::length(b-a);
            if(span<.05f)continue;
            const glm::vec3 normal((b.y-a.y)/span,0,(a.x-b.x)/span);
            const auto bottomA=Position(a,ground-skirt),bottomB=Position(b,ground-skirt);
            const auto topA=Position(a,roof),topB=Position(b,roof);
            const Point paint(plain?1.f:0.f,shade);
            Triangle(bottomA,topA,topB,normal,building,paint);
            Triangle(bottomA,topB,bottomB,normal,building,paint);
        }
        const auto triangles=detailed?Roof(outline):std::vector<unsigned>{0,2,1,0,3,2};
        for(std::size_t i=0;i+2<triangles.size();i+=3)
            Triangle(Position(outline[triangles[i]],roof),Position(outline[triangles[i+1]],roof),
                Position(outline[triangles[i+2]],roof),{0,1,0},building,{1,shade});
    }

    void Street(Point a,Point b,float start,float end) {
        const auto edge=b-a;
        if(glm::dot(edge,edge)<.01f)return;
        const auto side=glm::normalize(Point(-edge.y,edge.x))*4.0f;
        const auto first=Position(a+side,start),second=Position(b+side,end);
        const auto third=Position(b-side,end),fourth=Position(a-side,start);
        const glm::vec3 normal(0,1,0);
        const glm::vec4 line(a,glm::normalize(edge));
        Triangle(first,second,third,normal,line,{2,.40f});
        Triangle(first,third,fourth,normal,line,{2,.40f});
    }
};

std::vector<Point> Envelope(const std::vector<Point>& outline){
    Point tangent(1,0);
    float longest=0;
    for(std::size_t i=0;i<outline.size();++i){
        const auto side=outline[(i+1)%outline.size()]-outline[i];
        const float length=glm::dot(side,side);
        if(length>longest){longest=length;tangent=glm::normalize(side);}
    }
    const Point perpendicular(-tangent.y,tangent.x);
    Point low(1e5f),high(-1e5f);
    for(const auto p:outline){
        const Point coordinates(glm::dot(p,tangent),glm::dot(p,perpendicular));
        low=glm::min(low,coordinates);high=glm::max(high,coordinates);
    }
    return {tangent*low.x+perpendicular*low.y,tangent*high.x+perpendicular*low.y,
        tangent*high.x+perpendicular*high.y,tangent*low.x+perpendicular*high.y};
}

const char* vertex=R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 building;
layout(location=3) in vec4 material;
uniform mat4 viewProjection;
uniform mat3 cityFrame;
uniform vec3 originMetres,cameraMetres;
uniform vec2 tileOffset;
uniform int lod;
uniform float lodDistanceSquared;
out vec3 relativeMetres,worldNormal,facadePoint;
out vec2 surfaceCoords;
out vec2 paint;
void main(){
    surfaceCoords=vec2(0);
    if(lod==4){
        // One oriented box per distant footprint, with the same roof
        // height and longest-edge orientation as the streamed block.
        vec2 axis=normalize(material.xy);
        vec2 across=vec2(-axis.y,axis.x);
        vec2 p=building.xy+material.xy*position.x+across*(material.z*position.z);
        facadePoint=vec3(p.x,building.z-5.0+position.y*(building.w+5.0),p.y);
        surfaceCoords=vec2(dot(p,axis),facadePoint.y-building.z);
        vec2 side=axis*normal.x+across*normal.z;
        worldNormal=cityFrame*vec3(side.x,normal.y,side.y);
        paint=vec2(normal.y,material.w);
        relativeMetres=originMetres+cityFrame*facadePoint;
        gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1);
        return;
    }
    vec2 horizontal=cameraMetres.xz-(tileOffset+building.xy);
    float vertical=cameraMetres.y-clamp(cameraMetres.y,building.z,building.w);
    bool close=dot(horizontal,horizontal)+vertical*vertical<lodDistanceSquared;
    bool visible=lod>=2 || close==(lod==1);
    paint=material.xy;
    surfaceCoords=vec2(dot(position.xz,vec2(-normal.z,normal.x)),position.y-building.z);
    if(material.x>1.5 && material.x<2.5)
        surfaceCoords=vec2(dot(position.xz-building.xy,vec2(-building.w,building.z)),dot(position.xz,building.zw));
    facadePoint=position+vec3(tileOffset.x,0,tileOffset.y);
    worldNormal=cityFrame*normal;
    relativeMetres=visible?originMetres+cityFrame*position:vec3(0);
    gl_Position=visible?viewProjection*vec4(relativeMetres/149597870700.0,1):vec4(3,3,3,1);
}
)";

const std::string fragment=std::string("#version 330 core\n")+PlanetWeather::LightningShaderFunctions()+R"(
in vec3 relativeMetres,worldNormal,facadePoint;
in vec2 surfaceCoords;
in vec2 paint;
uniform vec3 sun,up;
uniform bool westCoast;
uniform int lod;
out vec4 color;
void main(){
    vec3 n=normalize(worldNormal);
    float elevation=dot(up,sun);
    float daylight=smoothstep(-.16,.22,elevation);
    float sunlight=smoothstep(-.010,.025,elevation);
    float night=1.0-smoothstep(-.10,.015,elevation);
    vec3 stone=mix(vec3(.27,.22,.17),vec3(.64,.64,.60),paint.y);
    stone=mix(stone,vec3(.18,.25,.30),smoothstep(.72,1.0,paint.y)*.56);
    vec3 material=paint.x>.5?stone*.77:stone;
    if(paint.x>1.5)material=vec3(.094,.088,.082);
    if(westCoast && paint.x>1.5 && paint.x<2.5){
        float edge=abs(surfaceCoords.x);
        float aa=clamp(fwidth(surfaceCoords.x),.01,1.0);
        float lane=1.0-smoothstep(.055,.055+aa,edge);
        float shoulder=1.0-smoothstep(.05,.05+aa,abs(edge-3.62));
        float markings=max(shoulder,lane*step(.65,fract(surfaceCoords.y/8.0)));
        material=mix(vec3(.054,.057,.061),vec3(.64,.61,.49),markings*(1.0-smoothstep(.08,.34,aa)));
    }
    if(paint.x>2.5){
        material=paint.y<.5?vec3(.62,.071,.026):paint.y<1.5?vec3(.41,.46,.49):
            paint.y<2.5?vec3(.085,.089,.094):paint.y<3.5?vec3(.42,.385,.33):
            paint.y<4.5?vec3(.15,.17,.18):vec3(.79,.79,.76);
    }
    float emission=0.0;
    if(paint.x<.5){
        vec2 grid=vec2((facadePoint.x+facadePoint.z)*.48,facadePoint.y*.31);
        if(westCoast)grid=surfaceCoords*vec2(.45,.31);
        vec2 panel=abs(fract(grid)-.5);
        float windows=(1.0-smoothstep(.34,.41,panel.x))*(1.0-smoothstep(.22,.32,panel.y));
        float occupied=step(.57,fract(sin(dot(floor(grid),vec2(27.2,21.4))+paint.y*87.0)*14752.13));
        float footprint=smoothstep(.25,.95,length(fwidth(grid)));
        material=mix(material,vec3(.068,.102,.133),mix(windows,.28,footprint)*.77);
        if(westCoast && paint.y>.81){
            float rim=pow(1.0-clamp(dot(n,normalize(-relativeMetres)),0.0,1.0),3.0);
            vec3 glass=mix(vec3(.077,.155,.212),vec3(.41,.55,.66),rim);
            material=mix(material,glass,.69+.20*windows);
        }
        emission=mix(windows*occupied,.11,footprint)*night*.66;
        if(westCoast){
            float sill=smoothstep(.23,.27,panel.y)*(1.0-smoothstep(.27,.31,panel.y));
            material*=1.0-.21*sill*(1.0-footprint);
            material*=.66+.34*smoothstep(0.0,4.5,surfaceCoords.y);
            emission*=.32+.96*fract(paint.y*71.3);
        }
    }
    float direct=max(0.0,dot(n,sun))*sunlight;
    vec3 illumination=vec3(.018,.021,.028)+daylight*vec3(.15,.18,.24)+direct*vec3(.84,.78,.68);
    illumination+=lightningIllumination(relativeMetres,n);
    color=vec4(material*illumination+vec3(1.0,.65,.31)*emission,0);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
}
)";
}

glm::dmat3 Frame(City city) {
    const bool sf=city==City::SanFrancisco;
    const auto lat=glm::radians(sf?37.7749:latitude),lon=glm::radians(sf?-122.4194:longitude);
    const glm::dvec3 up(std::cos(lat)*std::cos(lon),std::sin(lat),-std::cos(lat)*std::sin(lon));
    const glm::dvec3 east(-std::sin(lon),0,-std::cos(lon));
    return {east,up,glm::cross(east,up)};
}

std::filesystem::path AssetPath(const char* name,City city) {
    return PlanetTerrain::EarthAssetPath((std::string(city==City::SanFrancisco?"../sf/":"../nyc/")+name).c_str());
}

bool HasCity(City city) {
    if(city==City::SanFrancisco){
        static const bool sf=std::filesystem::is_regular_file(AssetPath("city.bin",city)) &&
            std::filesystem::is_regular_file(AssetPath("relief.png",city));
        return sf;
    }
    static const bool present=std::filesystem::is_regular_file(AssetPath("city.bin"));
    return present;
}

bool Renderer::ReadArchive() {
    if(archive.is_open())return !tiles.empty();
    const bool sf=city==City::SanFrancisco;
    archive.open(AssetPath("city.bin",city),std::ios::binary|std::ios::ate);
    if(!archive)return false;
    const auto fileSize=static_cast<std::uint64_t>(archive.tellg());
    archive.seekg(0);
    std::array<unsigned char,12> header{};
    if(!archive.read(reinterpret_cast<char*>(header.data()),header.size()) ||
        std::string_view(reinterpret_cast<const char*>(header.data()),4)!=(sf?"SF02":"NYC1") || Read32(header.data()+8)!=tileMetres)return false;
    const unsigned count=Read32(header.data()+4);
    if(!count || count>30000 || fileSize<12u+20u*count)return false;
    std::vector<Tile> entries;
    entries.reserve(count);
    unsigned boxCount=0;
    for(unsigned i=0;i<count;++i){
        std::array<unsigned char,20> record{};
        if(!archive.read(reinterpret_cast<char*>(record.data()),record.size()))return false;
        const auto* p=record.data();
        const unsigned skyline=sf?Read32(p+4)&0x80000000u:0;
        const Tile tile{int(Signed16(p)),int(Signed16(p+2)),Read32(p+4)^skyline,Read32(p+8),Read32(p+12),Read32(p+16),skyline!=0,boxCount};
        if(!tile.bytes || tile.bytes>2000000 || tile.offset<12u+20u*count || std::uint64_t(tile.offset)+tile.bytes>fileSize ||
            tile.buildings>6000 || tile.roads>5000)return false;
        footprintCount+=tile.buildings;
        if(sf && !skyline)boxCount+=tile.buildings;
        entries.push_back(tile);
    }
    if(sf){
        static_assert(sizeof(Box)==32);
        const auto end=std::uint64_t(entries.back().offset)+entries.back().bytes;
        if(!boxCount || boxCount>500000 || end>=fileSize || fileSize-end>20000000)return false;
        std::vector<char> packed(fileSize-end);
        archive.seekg(end);
        if(!archive.read(packed.data(),packed.size()))return false;
        boxes.resize(boxCount);
        const int expected=int(boxCount*sizeof(Box));
        if(stbi_zlib_decode_buffer(reinterpret_cast<char*>(boxes.data()),expected,packed.data(),int(packed.size()))!=expected)return false;
    }
    tiles=std::move(entries);
    return true;
}

bool Renderer::Open() {
    attempted=true;
    if(!ReadArchive())return false;
    program=compileShaderProgram(vertex,fragment.c_str());
    GLint linked=0;
    glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked){if(program)glDeleteProgram(program);program=0;return false;}
    if(city==City::SanFrancisco){
        BuildBridges(true);
        MeshBuilder cube{Point(0)};
        cube.Extrude({{-1,-1},{1,-1},{1,1},{-1,1}},0,1,{},0,false,0);
        Upload(unit,cube.vertices.data(),cube.vertices.size());
        glGenBuffers(1,&instanceBuffer);
        glBindBuffer(GL_ARRAY_BUFFER,instanceBuffer);
        for(unsigned i=0;i<2;++i){
            glVertexAttribPointer(2+i,4,GL_FLOAT,GL_FALSE,sizeof(Box),reinterpret_cast<void*>(i*sizeof(glm::vec4)));
            glVertexAttribDivisor(2+i,1);
        }
        glBindVertexArray(0);
    }
    return true;
}

void Renderer::Build(const Tile& tile,TileMeshes& meshes,bool detail,bool contactsOnly) {
    const bool onlyDetail=meshes.ready || contactsOnly;
    meshes.ready=true;
    meshes.nearReady=detail;
    archive.clear();
    archive.seekg(tile.offset);
    compressed.resize(tile.bytes);
    if(!archive.read(compressed.data(),compressed.size()))return;
    // Decoding is serial. Reuse the workspace and read only the returned length.
    bytes.resize(1024*1024);
    const int length=stbi_zlib_decode_buffer(bytes.data(),static_cast<int>(bytes.size()),compressed.data(),static_cast<int>(compressed.size()));
    if(length<0)return;
    const auto* cursor=reinterpret_cast<const unsigned char*>(bytes.data());
    const auto* finish=cursor+length;
    const Point origin(tile.column*tileMetres,tile.row*tileMetres);
    MeshBuilder block{origin},fine{origin},roads{origin};
    std::vector<Point> polygon;
    for(unsigned i=0;i<tile.buildings;++i){
        if(finish-cursor<10)return;
        const auto key=Read32(cursor);
        const float ground=Signed16(cursor+4)*.1f,height=Read16(cursor+6)*.01f;
        const unsigned count=Read16(cursor+8);
        cursor+=10;
        if(count<3 || count>2048 || finish-cursor<4*static_cast<ptrdiff_t>(count))return;
        polygon.clear();
        polygon.reserve(count);
        Point center(0);
        for(unsigned j=0;j<count;++j){
            const Point point(Signed16(cursor)*.125f,Signed16(cursor+2)*.125f);
            polygon.push_back(point);center+=point;cursor+=4;
        }
        // EarthWonders supplies the statue and pedestal at this city footprint.
        constexpr unsigned libertyBuildingId=1000002;
        if(city==City::NewYork && key==libertyBuildingId && tile.column==-13 && tile.row==10)continue;
        const bool landmark=city==City::SanFrancisco && (key&0x80000000u);
        const bool plain=landmark && (key&0x40000000u);
        center/=float(count);
        float area=0;
        for(unsigned j=0;j<count;++j)area+=Cross(polygon[j]-center,polygon[(j+1)%count]-center);
        if(std::abs(area)<.04f)continue;
        if(area<0)std::reverse(polygon.begin(),polygon.end());
        const glm::vec4 building(center,ground,ground+height);
        meshes.highest=std::max(meshes.highest,ground+height);
#ifdef RENDER_ENGINE_DX12
        if(!onlyDetail && height>4.f && !plain){
            // Keep representative low-floor windows in each tile quadrant.
            // The emitter lies just outside its façade and survives camera turns.
            const unsigned quadrant=(center.x>tileMetres*.5f?1u:0u)+(center.y>tileMetres*.5f?2u:0u);
            for(unsigned j=0;j<count;++j){
                const auto start=polygon[j],end=polygon[(j+1)%count],span=end-start;
                const float length=glm::length(span);
                const float litArea=length*std::min(height,12.f)*.12f;
                if(length<3.f)continue;
                const auto normal=Point(span.y,-span.x)/length;
                auto& facade=meshes.facades[quadrant*2+(std::abs(normal.x)>std::abs(normal.y)?0:1)];
                if(litArea<=facade.area)continue;
                facade={block.Position((start+end)*.5f+normal*.34f,ground+std::min(height*.54f,7.f)),
                    {normal.x,0,normal.y},litArea};
            }
        }
#endif
        const float shade=landmark?float(key&255)/255.f:float(((key+tile.row*733u)*1664525u+1013904223u)>>24)/255.f;
        const float skirt=landmark?.04f:city==City::SanFrancisco?5.f:1.4f;
        if(!onlyDetail)block.Extrude(landmark?polygon:Envelope(polygon),ground,height,building,shade,landmark,skirt,plain);
        if(detail)fine.Extrude(polygon,ground,height,building,shade,true,skirt,plain);
    }
    if(!onlyDetail || contactsOnly)for(unsigned i=0;i<tile.roads;++i){
        if(finish-cursor<12)return;
        (contactsOnly?fine:roads).Street({Signed16(cursor)*.125f,Signed16(cursor+2)*.125f},{Signed16(cursor+4)*.125f,Signed16(cursor+6)*.125f},
            Signed16(cursor+8)*.25f+.48f,Signed16(cursor+10)*.25f+.48f);
        cursor+=12;
    }
    if(!onlyDetail){
        Upload(meshes.block,block.vertices.data(),block.vertices.size());
        Upload(meshes.roads,roads.vertices.data(),roads.vertices.size());
    }
    if(detail){
        if(!contactsOnly)Upload(meshes.detail,fine.vertices.data(),fine.vertices.size());
        meshes.walls.Build(fine.vertices.data(),fine.vertices.size());
    }
}

void Renderer::Upload(Mesh& mesh,const void* data,std::size_t count) {
    if(!count)return;
    glGenVertexArrays(1,&mesh.vao);glBindVertexArray(mesh.vao);
    glGenBuffers(1,&mesh.buffer);glBindBuffer(GL_ARRAY_BUFFER,mesh.buffer);
    glBufferData(GL_ARRAY_BUFFER,count*sizeof(Vertex),data,GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void*>(offsetof(Vertex,position)));
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void*>(offsetof(Vertex,normal)));
    glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void*>(offsetof(Vertex,building)));
    glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void*>(offsetof(Vertex,material)));
    for(unsigned attribute=0;attribute<4;++attribute)glEnableVertexAttribArray(attribute);
    mesh.vertices=static_cast<int>(count);
}

void Renderer::BuildBridges(bool upload){
    MeshBuilder mesh{Point(0)};
    SanFrancisco::BuildBridges([&](glm::dvec3 a,glm::dvec3 b,double width,double depth,int paint){
        const auto direction=glm::normalize(b-a);
        const auto reference=std::abs(direction.y)>.9999?glm::dvec3(0,0,1):glm::dvec3(0,1,0);
        const auto right=glm::normalize(glm::cross(direction,reference));
        const auto vertical=glm::cross(right,direction);
        const auto side=right*(.5*width),up=vertical*(.5*depth);
        const auto point=[&](glm::dvec3 p){return mesh.Position({float(p.x),float(p.z)},float(p.y));};
        const auto quad=[&](glm::dvec3 p,glm::dvec3 q,glm::dvec3 r,glm::dvec3 s,glm::dvec3 n){
            const Point material(3,float(paint));
            mesh.Triangle(point(p),point(q),point(r),glm::vec3(n),{},material);
            mesh.Triangle(point(p),point(r),point(s),glm::vec3(n),{},material);
        };
        for(double sign:{-1.,1.}){
            const auto x=side*sign,y=up*sign;
            quad(a+x-up,b+x-up,b+x+up,a+x+up,sign*right);
            quad(a-side+y,b-side+y,b+side+y,a+side+y,sign*vertical);
            const auto end=sign>0?b:a;
            quad(end-side-up,end+side-up,end+side+up,end-side+up,sign*direction);
        }
    });
    if(upload)Upload(bridges,mesh.vertices.data(),mesh.vertices.size());
    if(!bridgeContacts)bridgeWalls.Build(mesh.vertices.data(),mesh.vertices.size());
    bridgeContacts=true;
}

void Renderer::PrepareContacts(glm::dvec3 direction,double radius){
    // Contact tiles follow the suit even before the first frame, behind the
    // camera, or while the visible city is still streaming its facades.
    const auto point=direction*radius;
    if(glm::distance(point,lastContactPoint)<24.)return;
    lastContactPoint=point;
    const auto frame=Frame(city);
    if(glm::length(point-frame[1]*radius)>48000 || !HasCity(city) || !ReadArchive()){
        nearby.clear();
        return;
    }
    if(city==City::SanFrancisco && !bridgeContacts)BuildBridges(false);
    const auto local=glm::transpose(frame)*point;
    // Tiles store buildings by centre. The largest measured overhang is
    // 417 m in NYC and 231.375 m in SF. Include travel to the next refresh.
    const double margin=(city==City::SanFrancisco?232.:417.)+48.;
    for(std::size_t i=0;i<tiles.size();++i){
        const auto& tile=tiles[i];
        if(std::abs(local.x-(tile.column+.5)*tileMetres)>tileMetres*.5+margin ||
           std::abs(local.z-(tile.row+.5)*tileMetres)>tileMetres*.5+margin){
            nearby.erase(i);
            continue;
        }
        auto [entry,inserted]=nearby.try_emplace(i);
        if(!inserted)continue;
        TileMeshes cpu;
        Build(tile,cpu,true,true);
        entry->second=std::move(cpu.walls);
    }
}

void Renderer::WallContacts(SurfaceCollision& contacts,double radius) const {
    if(resident.empty() && nearby.empty() && !bridgeContacts)return;
    const auto basis=Frame(city);
    const auto origin=basis[1]*radius;
    if(glm::length(contacts.centre-origin)>48000)return;
    bridgeWalls.Collect(contacts,basis,origin);
    const auto collect=[&](std::size_t index,const SurfaceWalls& walls){
        const auto& tile=tiles[index];
        const auto offset=glm::dvec3(tile.column,0,tile.row)*double(tileMetres);
        walls.Collect(contacts,basis,origin+basis*offset);
    };
    for(const auto& [index,walls]:nearby)collect(index,walls);
    for(const auto& [index,mesh]:resident)
        if(mesh.nearReady && !nearby.contains(index))collect(index,mesh.walls);
}

void Renderer::Render(const glm::mat4& viewProjection,const glm::dmat3& rotation,
    const glm::dvec3& centreRelativeAu,double radiusAu,const glm::vec3& light,const glm::vec4& lightning) {
    const bool sf=city==City::SanFrancisco;
    const auto basis=rotation*Frame(city);
    const auto centre=centreRelativeAu*Astronomy::metresPerAu;
    const auto origin=centre+basis[1]*(radiusAu*Astronomy::metresPerAu);
    if(glm::length(origin)>48000){
        if(sf && program)Release();
        return;
    }
    const auto camera=glm::vec3(glm::transpose(basis)*-origin);
    if(camera.y>19500)return;
    if(!attempted && !Open())return;
    if(!program)return;
    ++frame;
    candidates.clear();
    distant.clear();
    const float range=2500.f+std::clamp(camera.y,0.f,3000.f)*1.3f;
    const auto frameMatrix=glm::mat3(basis);
    const auto worldOrigin=glm::vec3(origin);
#ifdef RENDER_ENGINE_DX12
    const float night=NativeDX12::CapturingRayScene()?1.f-glm::smoothstep(-.10f,.015f,glm::dot(frameMatrix[1],light)):0.f;
#endif
    const auto clipScale=glm::length(glm::vec3(viewProjection[0][1],viewProjection[1][1],viewProjection[2][1]));
    for(std::size_t i=0;i<tiles.size();++i){
        const auto& tile=tiles[i];
        const auto offset=Point(tile.column+.5f,tile.row+.5f)*tileMetres;
        const float distance=glm::length(offset-Point(camera.x,camera.z));
        if(distance>(sf?19000.f:range))continue;
        const auto position=worldOrigin+frameMatrix*glm::vec3(offset.x,60,offset.y);
        const auto projected=viewProjection*glm::vec4(position/float(Astronomy::metresPerAu),1);
        const float margin=clipScale*((sf?720.f:490.f)/float(Astronomy::metresPerAu));
        if(projected.w< -margin || std::abs(projected.x)>projected.w+margin || std::abs(projected.y)>projected.w+margin)continue;
        if(sf && !tile.skyline){
            distant.push_back(i);
            if(distance>range || camera.y>3000)continue;
        }
        candidates.push_back({i,distance});
    }
    std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.distance<b.distance;});
    // Keep the skyline visible from across the bay even while nearby blocks stream.
    if(candidates.size()>220){
        candidates.erase(std::remove_if(candidates.begin()+220,candidates.end(),
            [&](const auto& entry){return !tiles[entry.index].skyline;}),candidates.end());
    }
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program,"westCoast"),sf);
    glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(viewProjection));
    glUniformMatrix3fv(glGetUniformLocation(program,"cityFrame"),1,GL_FALSE,glm::value_ptr(frameMatrix));
    glUniform3fv(glGetUniformLocation(program,"cameraMetres"),1,glm::value_ptr(camera));
    glUniform3fv(glGetUniformLocation(program,"sun"),1,glm::value_ptr(light));
    glUniform4fv(glGetUniformLocation(program,"weatherLightning"),1,glm::value_ptr(lightning));
    glUniform3fv(glGetUniformLocation(program,"up"),1,glm::value_ptr(frameMatrix[1]));
    glUniform1f(glGetUniformLocation(program,"lodDistanceSquared"),detailMetres*detailMetres);
    const int lod=glGetUniformLocation(program,"lod");
    const int position=glGetUniformLocation(program,"originMetres");
    const int tileOffset=glGetUniformLocation(program,"tileOffset");
    if(bridges.vertices){
        glUniform1i(lod,3);
        glUniform2f(tileOffset,0,0);
        glUniform3fv(position,1,glm::value_ptr(worldOrigin));
        glBindVertexArray(bridges.vao);
#ifdef RENDER_ENGINE_DX12
        const bool rayBridge=NativeDX12::CapturingRayScene() && camera.y<1200;
        if(rayBridge)NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,{.36f,.24f,.19f},.02f});
#endif
        glDrawArrays(GL_TRIANGLES,0,bridges.vertices);
#ifdef RENDER_ENGINE_DX12
        if(rayBridge)NativeDX12::SetRayMaterial({});
#endif
    }
    int loads=0;
    for(const auto& entry:candidates){
        const auto& tile=tiles[entry.index];
        auto& meshes=resident[entry.index];
        meshes.seen=frame;
        const Point offset(tile.column*tileMetres,tile.row*tileMetres);
        const Point eye(camera.x,camera.z);
        const float distance=glm::length(eye-glm::clamp(eye,offset,offset+Point(tileMetres)));
        const bool wantDetail=distance<detailMetres+45.f && camera.y<(meshes.ready?meshes.highest:640.f)+detailMetres;
        if(!meshes.ready || (wantDetail && !meshes.nearReady)){
            if(loads<(sf?12:8)){Build(tile,meshes,wantDetail);++loads;}
            else streaming=true;
        }
        if(!meshes.ready)continue;
        const auto world=worldOrigin+frameMatrix*glm::vec3(offset.x,0,offset.y);
        glUniform2f(tileOffset,offset.x,offset.y);
        glUniform3fv(position,1,glm::value_ptr(world));
        const auto draw=[&](const Mesh& mesh,int level){
            if(!mesh.vertices)return;
            glUniform1i(lod,level);glBindVertexArray(mesh.vao);glDrawArrays(GL_TRIANGLES,0,mesh.vertices);
        };
#ifdef RENDER_ENGINE_DX12
        if(night>.005f && distance<170.f){
            for(const auto& facade:meshes.facades){
                if(facade.area<=0)continue;
                const auto lightPosition=world+frameMatrix*facade.position;
                if(glm::length(lightPosition)>210.f)continue;
                NativeDX12::AddRayAreaLight({glm::vec4(lightPosition,std::sqrt(facade.area)*.42f),
                    glm::vec4(frameMatrix*facade.normal,65.f),glm::vec4(glm::vec3(1.f,.65f,.31f)*night*.66f,facade.area)});
            }
        }
        if(distance<220 && NativeDX12::HardwareRaysEnabled())
            NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,{.31f,.30f,.28f},.025f});
#endif
        if(distance<1800)draw(meshes.roads,2);
        const bool drawDetail=wantDetail && meshes.nearReady && meshes.detail.vertices;
        draw(meshes.block,drawDetail?0:3);
        if(drawDetail){draw(meshes.detail,1);++detailedTiles;}
#ifdef RENDER_ENGINE_DX12
        if(distance<220 && NativeDX12::HardwareRaysEnabled())NativeDX12::SetRayMaterial({});
#endif
        ++drawnTiles;
    }
    // Resolve LOD after streaming. A newly resident tile can replace its boxes
    // even if the camera has not moved. The archive order is stable.
    std::erase_if(distant,[&](std::size_t index){
        const auto found=resident.find(index);
        return found!=resident.end() && found->second.seen==frame && found->second.ready;
    });
    if(distant!=uploadedTiles){
        visibleBoxes.clear();
        for(const auto index:distant){
            const auto& tile=tiles[index];
            const auto first=boxes.begin()+tile.firstBox;
            visibleBoxes.insert(visibleBoxes.end(),first,first+tile.buildings);
        }
        if(!visibleBoxes.empty()){
            glBindBuffer(GL_ARRAY_BUFFER,instanceBuffer);
            glBufferData(GL_ARRAY_BUFFER,visibleBoxes.size()*sizeof(Box),visibleBoxes.data(),GL_DYNAMIC_DRAW);
            ++instanceUploads;
        }
        uploadedTiles.swap(distant);
    }
    if(!visibleBoxes.empty()){
        glUniform1i(lod,4);
        glUniform3fv(position,1,glm::value_ptr(worldOrigin));
        glBindVertexArray(unit.vao);
        glDrawArraysInstanced(GL_TRIANGLES,0,unit.vertices,static_cast<int>(visibleBoxes.size()));
    }
    glBindVertexArray(0);
    for(auto it=resident.begin();it!=resident.end();){
        if(frame-it->second.seen>72){
            ReleaseMesh(it->second.block);ReleaseMesh(it->second.detail);ReleaseMesh(it->second.roads);
            it=resident.erase(it);
        }else ++it;
    }
}

void Renderer::ReleaseMesh(Mesh& mesh) {
    if(mesh.vao)glDeleteVertexArrays(1,&mesh.vao);
    if(mesh.buffer)glDeleteBuffers(1,&mesh.buffer);
    mesh={};
}

void Renderer::Release() {
    ReleaseMesh(unit);
    if(instanceBuffer)glDeleteBuffers(1,&instanceBuffer);
    instanceBuffer=instanceUploads=0;
    uploadedTiles.clear();
    distant.clear();
    candidates.clear();
    std::vector<char>().swap(compressed);
    std::vector<char>().swap(bytes);
    std::vector<Box>().swap(boxes);
    std::vector<Box>().swap(visibleBoxes);
    ReleaseMesh(bridges);
    bridgeWalls={};
    bridgeContacts=false;
    lastContactPoint=glm::dvec3(0);
    nearby.clear();
    for(auto& [key,meshes]:resident){
        ReleaseMesh(meshes.block);ReleaseMesh(meshes.detail);ReleaseMesh(meshes.roads);
    }
    resident.clear();tiles.clear();archive.close();attempted=false;
    if(program)glDeleteProgram(program);
    program=frame=drawnTiles=detailedTiles=0;footprintCount=0;streaming=false;
}

}
