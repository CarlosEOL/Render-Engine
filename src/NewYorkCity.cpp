#include <glad/glad.h>
#include "NewYorkCity.h"
#include "SanFranciscoBridges.h"
#include "Astronomy.h"
#include "PlanetTerrain.h"
#include "PlanetWeather.h"
#include "SurfaceMaterial.h"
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
#include <span>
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

template<class Emit>
void Roof(std::span<const Point> outline,std::vector<unsigned>& ring,Emit emit) {
    ring.resize(outline.size());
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
            emit(a,c,b);ring.erase(ring.begin()+i);found=true;break;
        }
        if(!found)break;
    }
    if(ring.size()==3)emit(ring[0],ring[2],ring[1]);
}

struct MeshBuilder {
    Point origin;
    std::vector<Vertex> vertices;
    // Reuse the footprint workspace across buildings in this tile.
    struct Corner {glm::vec3 bottom,top;};
    std::vector<Corner> corners;
    std::vector<unsigned> ring;

    double Sag(Point p) const {
        const glm::dvec2 offset=glm::dvec2(origin)+glm::dvec2(p);
        const double squared=glm::dot(offset,offset);
        return -squared/(earthMetres+std::sqrt(earthMetres*earthMetres-squared));
    }

    glm::vec3 Position(Point p,float elevation) const {
        return {p.x,static_cast<float>(elevation+Sag(p)),p.y};
    }

    void Triangle(glm::vec3 a,glm::vec3 b,glm::vec3 c,glm::vec3 normal,glm::vec4 building,glm::vec2 material) {
        vertices.push_back({a,normal,building,material});
        vertices.push_back({b,normal,building,material});
        vertices.push_back({c,normal,building,material});
    }

    void Extrude(std::span<const Point> outline,float ground,float height,glm::vec4 building,float shade,bool detailed,
                 float skirt=1.4f,bool plain=false) {
        const float roof=ground+height;
        corners.clear();
        corners.reserve(outline.size());
        for(const Point p:outline){
            // Both walls and the roof share the same curved-Earth correction.
            const double sag=Sag(p);
            corners.push_back({{p.x,float(ground-skirt+sag),p.y},{p.x,float(roof+sag),p.y}});
        }
        for(std::size_t i=0;i<outline.size();++i){
            const auto next=i+1==outline.size()?0:i+1;
            const auto a=outline[i],b=outline[next];
            const float span=glm::length(b-a);
            if(span<.05f)continue;
            const glm::vec3 normal((b.y-a.y)/span,0,(a.x-b.x)/span);
            const auto& [bottomA,topA]=corners[i];
            const auto& [bottomB,topB]=corners[next];
            const Point paint(plain?1.f:0.f,shade);
            Triangle(bottomA,topA,topB,normal,building,paint);
            Triangle(bottomA,topB,bottomB,normal,building,paint);
        }
        const auto emit=[&](unsigned a,unsigned b,unsigned c){
            Triangle(corners[a].top,corners[b].top,corners[c].top,{0,1,0},building,{1,shade});
        };
        if(detailed)Roof(outline,ring,emit);
        else {emit(0,2,1);emit(0,3,2);}
    }

    void Street(Point a,Point b,float start,float end) {
        const auto edge=b-a;
        if(glm::dot(edge,edge)<.01f)return;
        const auto side=glm::normalize(Point(-edge.y,edge.x))*4.0f;
        const auto first=Position(a+side,start),second=Position(b+side,end);
        const auto third=Position(b-side,end),fourth=Position(a-side,start);
        // Follow the surveyed road grade so highlights track San Francisco's hills.
        const glm::vec3 normal=glm::normalize(glm::cross(second-first,fourth-first));
        const glm::vec4 line(a,glm::normalize(edge));
        Triangle(first,second,third,normal,line,{2,.40f});
        Triangle(first,third,fourth,normal,line,{2,.40f});
    }
};

std::array<Point,4> Envelope(const std::vector<Point>& outline){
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
    if(lod>=4){
        // One oriented box per distant footprint, with the same roof
        // height and longest-edge orientation as the streamed block.
        vec2 axis=normalize(material.xy);
        vec2 across=vec2(-axis.y,axis.x);
        vec2 corner=position.xz;
        vec2 side=axis*normal.x+across*normal.z;
        // From above every roof, only the near wall of each parallel
        // pair can be visible. Rotate the pair's representative if needed.
        if(lod==5 && dot(cameraMetres.xz-building.xy,side)<0.0){
            corner=-corner;
            side=-side;
        }
        vec2 p=building.xy+material.xy*corner.x+across*(material.z*corner.y);
        facadePoint=vec3(p.x,building.z-5.0+position.y*(building.w+5.0),p.y);
        surfaceCoords=vec2(dot(p,axis),facadePoint.y-building.z);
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

const std::string fragment=std::string("#version 330 core\n")+SurfaceMaterial::GLSL+PlanetWeather::LightningShaderFunctions()+R"(
in vec3 relativeMetres,worldNormal,facadePoint;
in vec2 surfaceCoords;
in vec2 paint;
uniform vec3 sun,up;
uniform bool westCoast;
uniform int lod;
out vec4 color;
void main(){
    vec3 n=normalize(worldNormal);
    vec3 viewDir=normalize(-relativeMetres);
    float elevation=dot(up,sun);
    float daylight=smoothstep(-.16,.22,elevation);
    float sunlight=smoothstep(-.010,.025,elevation);
    float night=1.0-smoothstep(-.10,.015,elevation);
    vec3 stone=mix(vec3(.27,.22,.17),vec3(.64,.64,.60),paint.y);
    stone=mix(stone,vec3(.18,.25,.30),smoothstep(.72,1.0,paint.y)*.56);
    vec3 material=paint.x>.5?stone*.77:stone;
    float roughness=paint.x>.5?.86:.77;
    float metallic=0.0;
    float f0=.04;
    if(paint.x>1.5){
        material=vec3(.094,.088,.082);
        roughness=.93;
    }
    if(westCoast && paint.x>1.5 && paint.x<2.5){
        float edge=abs(surfaceCoords.x);
        float aa=clamp(fwidth(surfaceCoords.x),.01,1.0);
        float lane=1.0-smoothstep(.055,.055+aa,edge);
        float shoulder=1.0-smoothstep(.05,.05+aa,abs(edge-3.62));
        float markings=max(shoulder,lane*step(.65,fract(surfaceCoords.y/8.0)))*(1.0-smoothstep(.08,.34,aa));
        material=mix(vec3(.054,.057,.061),vec3(.64,.61,.49),markings);
        roughness=mix(.93,.57,markings);
    }
    if(paint.x>2.5){
        // BuildBridges order: orange enamel, steel, asphalt, concrete, cable, white paint.
        material=paint.y<.5?vec3(.62,.071,.026):paint.y<1.5?vec3(.41,.46,.49):
            paint.y<2.5?vec3(.085,.089,.094):paint.y<3.5?vec3(.42,.385,.33):
            paint.y<4.5?vec3(.15,.17,.18):vec3(.79,.79,.76);
        roughness=paint.y<.5?.47:paint.y<1.5?.49:paint.y<2.5?.93:paint.y<3.5?.85:paint.y<4.5?.61:.51;
        if(paint.y>.5 && paint.y<1.5)metallic=.91;
        if(paint.y>3.5 && paint.y<4.5)metallic=.62;
    }
    float emission=0.0;
    if(paint.x<.5){
        vec2 grid=vec2((facadePoint.x+facadePoint.z)*.48,facadePoint.y*.31);
        if(westCoast)grid=surfaceCoords*vec2(.45,.31);
        vec2 panel=abs(fract(grid)-.5);
        float windows=(1.0-smoothstep(.34,.41,panel.x))*(1.0-smoothstep(.22,.32,panel.y));
        float footprint=smoothstep(.25,.95,length(fwidth(grid)));
        // Filter glazing and finish together when panes shrink below a pixel.
        float glass=mix(windows,.28,footprint);
        bool curtain=westCoast && paint.y>.81;
        if(curtain)glass=.72+.28*glass;
        material=mix(material,curtain?vec3(.077,.155,.212):vec3(.068,.102,.133),glass);
        roughness=mix(roughness,mix(.17,.43,footprint),glass);
        f0=mix(.04,.043,glass);
        if(night>0.0){
            float occupied=step(.57,fract(sin(dot(floor(grid),vec2(27.2,21.4))+paint.y*87.0)*14752.13));
            emission=mix(windows*occupied,.11,footprint)*night*.66;
        }
        if(westCoast){
            float sill=smoothstep(.23,.27,panel.y)*(1.0-smoothstep(.27,.31,panel.y));
            material*=1.0-.21*sill*(1.0-footprint);
            material*=.66+.34*smoothstep(0.0,4.5,surfaceCoords.y);
            emission*=.32+.96*fract(paint.y*71.3);
        }
    }
    vec3 sky=vec3(.018,.021,.028)+daylight*vec3(.15,.18,.24);
    vec3 illumination=sky*pbrAmbient(material,roughness,metallic,f0,n,viewDir);
    if(sunlight>0.0)
        illumination+=sunlight*vec3(.84,.78,.68)*pbrDirect(material,roughness,metallic,f0,n,viewDir,sun);
    if(weatherLightning.w>.008){
        vec3 flash=normalize(weatherLightning.xyz-relativeMetres);
        illumination+=lightningIllumination(relativeMetres,flash)*pbrDirect(material,roughness,metallic,f0,n,viewDir,flash);
    }
    color=vec4(illumination+vec3(1.0,.65,.31)*emission,0);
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
        // Bound the actual oriented instances, including the shader's 5 m
        // skirt. The streaming margin also covers roads and tall landmarks.
        boxBounds.resize(entries.size());
        for(std::size_t i=0;i<entries.size();++i){
            const auto& tile=entries[i];
            if(tile.skyline || !tile.buildings)continue;
            const auto first=boxes[tile.firstBox].placement;
            glm::vec3 low(first.x,first.z,first.y),high=low;
            for(unsigned j=0;j<tile.buildings;++j){
                const auto& [p,orientation]=boxes[tile.firstBox+j];
                const Point axis(orientation);
                const Point half=glm::abs(axis)+glm::abs(Point(-axis.y,axis.x))*(orientation.z/glm::length(axis));
                low=glm::min(low,glm::vec3(p.x-half.x,p.z-5.f,p.y-half.y));
                high=glm::max(high,glm::vec3(p.x+half.x,p.z+p.w,p.y+half.y));
            }
            highestBoxRoof=std::max(highestBoxRoof,high.y);
            boxBounds[i]={(low+high)*.5f,(high-low)*.5f+glm::vec3(.1f)};
        }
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
    const auto location=[&](const char* name){return glGetUniformLocation(program,name);};
    uniforms={location("westCoast"),location("viewProjection"),location("cityFrame"),
        location("cameraMetres"),location("sun"),location("weatherLightning"),location("up"),
        location("lodDistanceSquared"),location("lod"),location("originMetres"),location("tileOffset")};
    if(city==City::SanFrancisco){
        BuildBridges(true);
        MeshBuilder cube{Point(0)};
        const Point square[]={{-1,-1},{1,-1},{1,1},{-1,1}};
        cube.Extrude(square,0,1,{},0,false,0);
        // Put two adjacent walls and the roof first for the overhead draw.
        std::rotate(cube.vertices.begin()+12,cube.vertices.end()-6,cube.vertices.end());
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
    if(!onlyDetail){
        block.vertices.reserve(tile.buildings*30u);
        roads.vertices.reserve(tile.roads*6u);
    }
    if(detail){
        // One 10-byte header per footprint, 4 bytes per point and 12 per road.
        // Each n-gon emits 2n wall and at most n-2 roof triangles.
        const auto headers=tile.buildings*10u+tile.roads*12u;
        if(unsigned(length)<headers+tile.buildings*12u)return;
        const auto points=(unsigned(length)-headers)/4u;
        fine.vertices.reserve(9u*points-6u*tile.buildings+(contactsOnly?tile.roads*6u:0u));
    }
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
        if(!onlyDetail){
            if(landmark)block.Extrude(polygon,ground,height,building,shade,true,skirt,plain);
            else block.Extrude(Envelope(polygon),ground,height,building,shade,false,skirt,plain);
        }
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

Renderer::Bounds Renderer::VertexBounds(const void* data,std::size_t count) {
    // Keep the archive's generous streaming margin, but submit only the
    // meshes that intersect the view. Include overhangs and curved ground.
    const auto* vertices=static_cast<const Vertex*>(data);
    auto low=vertices->position,high=low;
    for(std::size_t i=1;i<count;++i){
        low=glm::min(low,vertices[i].position);
        high=glm::max(high,vertices[i].position);
    }
    return {(low+high)*.5f,(high-low)*.5f+glm::vec3(.1f)};
}

void Renderer::Upload(Mesh& mesh,const void* data,std::size_t count) {
    if(!count)return;
    mesh.bounds=VertexBounds(data,count);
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
    int first=0;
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
    },[&]{
        if(!upload)return;
        const int end=static_cast<int>(mesh.vertices.size());
        if(end>first)crossings.push_back({VertexBounds(mesh.vertices.data()+first,end-first),first,end});
        first=end;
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
    const glm::dvec3& centreRelativeAu,double radiusAu,const glm::vec3& light,const glm::vec4& lightning,bool reducedFlightDetail) {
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
    const bool trace=NativeDX12::CapturingRayScene();
    const float night=trace?1.f-glm::smoothstep(-.10f,.015f,glm::dot(frameMatrix[1],light)):0.f;
#else
    constexpr bool trace=false;
#endif
    int viewport[4];
    glGetIntegerv(GL_VIEWPORT,viewport);
    const auto rows=glm::transpose(viewProjection);
    const glm::vec4 planes[]={rows[3]+rows[0],rows[3]-rows[0],rows[3]+rows[1],rows[3]-rows[1]};
    // All blocks, roads and bridges use the same city basis this frame.
    std::array<glm::vec3,4> extentWeights;
    const auto toLocal=glm::transpose(frameMatrix);
    for(std::size_t i=0;i<extentWeights.size();++i)
        extentWeights[i]=glm::abs(toLocal*glm::vec3(planes[i]));
    const auto visible=[&](const Bounds& bounds,glm::vec3 world){
        const auto centre=world+frameMatrix*bounds.centre;
        for(std::size_t i=0;i<extentWeights.size();++i){
            const auto& plane=planes[i];
            const glm::vec3 n(plane);
            const float distance=glm::dot(n,centre)+plane.w*float(Astronomy::metresPerAu);
            if(distance<0 && distance+glm::dot(extentWeights[i],bounds.extent)<0)return false;
        }
        return true;
    };
    const auto clipScale=glm::length(glm::vec3(viewProjection[0][1],viewProjection[1][1],viewProjection[2][1]));
    // At reduced resolution use SF's precomputed equivalent boxes beyond
    // the roads. Zoomed views still stream blocks at the original range.
    const float focalPixels=.5f*viewport[3]*clipScale;
    const bool reduced=reducedFlightDetail && focalPixels<900.f;
    const float blockRange=reduced?std::min(range,1800.f+tileMetres):range;
    const float margin=clipScale*((sf?720.f:490.f)/float(Astronomy::metresPerAu));
    const Point eye(camera.x,camera.z);
    const float tileRange=sf?19000.f:range;
    // Keep the full view radius inside an archive-order shortlist. Turning,
    // walking and changing LOD still use the exact per-frame tests below.
    // SF's 19 km radius covers almost the whole archive on a typical visit.
    if(!sf && (glm::distance(eye,rangeCentre)+tileRange+1.f>cachedRadius || cachedRadius>tileRange+4*tileMetres)){
        rangeCentre=eye;
        cachedRadius=tileRange+tileMetres;
        rangeTiles.clear();
        for(std::size_t i=0;i<tiles.size();++i){
            const auto& tile=tiles[i];
            const auto delta=Point(tile.column+.5f,tile.row+.5f)*tileMetres-eye;
            if(glm::dot(delta,delta)<=cachedRadius*cachedRadius)rangeTiles.push_back(i);
        }
    }
    const auto count=sf?tiles.size():rangeTiles.size();
    for(std::size_t k=0;k<count;++k){
        const auto i=sf?k:rangeTiles[k];
        const auto& tile=tiles[i];
        const auto offset=Point(tile.column+.5f,tile.row+.5f)*tileMetres;
        const auto delta=offset-eye;
        const float distanceSquared=glm::dot(delta,delta);
        if(distanceSquared>tileRange*tileRange)continue;
        if(sf && !tile.skyline){
            // Box-only tiles need no second projection for block streaming.
            if(tile.buildings && visible(boxBounds[i],worldOrigin))distant.push_back(i);
            if(distanceSquared>blockRange*blockRange || camera.y>3000)continue;
        }
        const auto position=worldOrigin+frameMatrix*glm::vec3(offset.x,60,offset.y);
        const auto projected=viewProjection*glm::vec4(position/float(Astronomy::metresPerAu),1);
        if(projected.w< -margin || std::abs(projected.x)>projected.w+margin || std::abs(projected.y)>projected.w+margin)continue;
        candidates.push_back({i,distanceSquared});
    }
    std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.distanceSquared<b.distanceSquared;});
    // Keep the skyline visible from across the bay even while nearby blocks stream.
    if(candidates.size()>220){
        candidates.erase(std::remove_if(candidates.begin()+220,candidates.end(),
            [&](const auto& entry){return !tiles[entry.index].skyline;}),candidates.end());
    }
    glUseProgram(program);
    glUniform1i(uniforms.westCoast,sf);
    glUniformMatrix4fv(uniforms.viewProjection,1,GL_FALSE,glm::value_ptr(viewProjection));
    glUniformMatrix3fv(uniforms.cityFrame,1,GL_FALSE,glm::value_ptr(frameMatrix));
    glUniform3fv(uniforms.cameraMetres,1,glm::value_ptr(camera));
    glUniform3fv(uniforms.sun,1,glm::value_ptr(light));
    glUniform4fv(uniforms.weatherLightning,1,glm::value_ptr(lightning));
    glUniform3fv(uniforms.up,1,glm::value_ptr(frameMatrix[1]));
    glUniform1f(uniforms.lodDistanceSquared,detailMetres*detailMetres);
    const int lod=uniforms.lod;
    const int position=uniforms.originMetres;
    const int tileOffset=uniforms.tileOffset;
    // Keep one draw for the visible crossings, and the entire original
    // vertex range for ray capture even when a bridge is behind the camera.
    int bridgeFirst=0,bridgeEnd=bridges.vertices;
    if(bridgeEnd && !trace){
        bridgeFirst=bridgeEnd;
        bridgeEnd=0;
        for(const auto& span:crossings)if(visible(span.bounds,worldOrigin)){
            bridgeFirst=std::min(bridgeFirst,span.first);
            bridgeEnd=span.end;
        }
    }
    if(bridgeEnd>bridgeFirst){
        glUniform1i(lod,3);
        glUniform2f(tileOffset,0,0);
        glUniform3fv(position,1,glm::value_ptr(worldOrigin));
        glBindVertexArray(bridges.vao);
#ifdef RENDER_ENGINE_DX12
        const bool rayBridge=trace && camera.y<1200;
        if(rayBridge)NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,{.36f,.24f,.19f},.02f});
#endif
        glDrawArrays(GL_TRIANGLES,bridgeFirst,bridgeEnd-bridgeFirst);
#ifdef RENDER_ENGINE_DX12
        if(rayBridge)NativeDX12::SetRayMaterial({});
#endif
    }
    // Extruded polygons and roads have outward winding. The procedural
    // bridge beams above are two-sided and ray capture needs the full mesh.
    const bool cullBacks=reduced && !trace && !glIsEnabled(GL_CULL_FACE);
    if(cullBacks)glEnable(GL_CULL_FACE);
    int loads=0;
    for(const auto& entry:candidates){
        auto& tile=tiles[entry.index];
        auto& meshes=resident[entry.index];
        meshes.seen=frame;
        const Point offset(tile.column*tileMetres,tile.row*tileMetres);
        const auto delta=eye-glm::clamp(eye,offset,offset+Point(tileMetres));
        const float distanceSquared=glm::dot(delta,delta);
        const bool wantDetail=distanceSquared<(detailMetres+45.f)*(detailMetres+45.f) &&
            camera.y<(meshes.ready?meshes.highest:640.f)+detailMetres;
        if(!meshes.ready || (wantDetail && !meshes.nearReady)){
            if(loads<(sf?12:8)){Build(tile,meshes,wantDetail);++loads;}
            else streaming=true;
        }
        if(!meshes.ready)continue;
        const auto world=worldOrigin+frameMatrix*glm::vec3(offset.x,0,offset.y);
        const bool traceTile=trace && distanceSquared<220.f*220.f;
        bool tileBound=false;
        const auto draw=[&](const Mesh& mesh,int level){
            if(!mesh.vertices || (!traceTile && !visible(mesh.bounds,world)))return;
            // The streaming margin includes tiles with no visible meshes.
            if(!tileBound){
                glUniform2f(tileOffset,offset.x,offset.y);
                glUniform3fv(position,1,glm::value_ptr(world));
                tileBound=true;
            }
            glUniform1i(lod,level);glBindVertexArray(mesh.vao);glDrawArrays(GL_TRIANGLES,0,mesh.vertices);
        };
#ifdef RENDER_ENGINE_DX12
        if(night>.005f && distanceSquared<170.f*170.f){
            for(const auto& facade:meshes.facades){
                if(facade.area<=0)continue;
                const auto lightPosition=world+frameMatrix*facade.position;
                if(glm::dot(lightPosition,lightPosition)>210.f*210.f)continue;
                NativeDX12::AddRayAreaLight({glm::vec4(lightPosition,std::sqrt(facade.area)*.42f),
                    glm::vec4(frameMatrix*facade.normal,65.f),glm::vec4(glm::vec3(1.f,.65f,.31f)*night*.66f,facade.area)});
            }
        }
        if(traceTile)
            NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,{.31f,.30f,.28f},.025f});
#endif
        if(distanceSquared<1800.f*1800.f)draw(meshes.roads,2);
        const bool drawDetail=wantDetail && meshes.nearReady && meshes.detail.vertices;
        draw(meshes.block,drawDetail?0:3);
        if(drawDetail){draw(meshes.detail,1);++detailedTiles;}
#ifdef RENDER_ENGINE_DX12
        if(traceTile)NativeDX12::SetRayMaterial({});
#endif
        tile.drawnFrame=frame;
        ++drawnTiles;
    }
    // Resolve LOD after streaming. A newly resident tile can replace its boxes
    // even if the camera has not moved. The archive order is stable.
    std::erase_if(distant,[&](std::size_t index){return tiles[index].drawnFrame==frame;});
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
        const bool nearWalls=cullBacks || camera.y>highestBoxRoof+1.f;
        glUniform1i(lod,nearWalls?5:4);
        glUniform3fv(position,1,glm::value_ptr(worldOrigin));
        glBindVertexArray(unit.vao);
        glDrawArraysInstanced(GL_TRIANGLES,0,nearWalls?18:unit.vertices,static_cast<int>(visibleBoxes.size()));
    }
    if(cullBacks)glDisable(GL_CULL_FACE);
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
    rangeTiles.clear();
    cachedRadius=highestBoxRoof=0;
    distant.clear();
    candidates.clear();
    std::vector<char>().swap(compressed);
    std::vector<char>().swap(bytes);
    std::vector<Box>().swap(boxes);
    std::vector<Box>().swap(visibleBoxes);
    std::vector<Bounds>().swap(boxBounds);
    ReleaseMesh(bridges);
    crossings.clear();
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
