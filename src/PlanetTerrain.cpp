#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include "PlanetTerrain.h"
#include "EarthExcavation.h"
#include "EarthLandforms.h"
#include "EarthWonders.h"
#include "RaceCircuits.h"
#include "CoastalRelief.h"
#include "Astronomy.h"
#include "PlanetWeather.h"
#include "NewYorkCity.h"
#include <string>
#include "glad/glad.h"
#include "stb_image.h"
#include <iostream>
#include <memory>
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>
#include <glm/glm.hpp>
#include <cmath>
#include <cstdint>
#include <array>
#include <algorithm>
#include <fstream>
#include <optional>
#include <glm/gtc/constants.hpp>

namespace {
    constexpr float earthReliefMetres=.003f*6371008.4f;
    constexpr int elevationTileSize=900,elevationWidth=21600,elevationHeight=10800;

    float ShoreDepthWeight(float waterMask) {
        const float t=glm::clamp((waterMask-.5f)/.12f,0.f,1.f);
        return t*(2.f-t);
    }

    float CoastalShelfDepth(float sampledDepth,float waterMask) {
        const float depth=sampledDepth*ShoreDepthWeight(waterMask);
        const float shelf=1150.f*std::max(0.f,waterMask-.5f);
        return glm::mix(std::min(depth,shelf),depth,glm::smoothstep(.53f,.62f,waterMask));
    }

    float MappedWaterDepth(glm::vec3 geography) {
        const float ocean=CoastalShelfDepth(std::max(.25f,-geography.x),geography.y);
        const float lake=CoastalShelfDepth(glm::mix(.5f,18.f,glm::smoothstep(.5f,1.f,geography.z)),geography.z);
        return std::max(ocean,lake);
    }

    float MappedLandElevation(glm::vec3 geography) {
        const float height=glm::mix(geography.x,std::max(0.f,geography.x),glm::smoothstep(.03f,.18f,geography.y));
        return height*(1.f-glm::smoothstep(.05f,.5f,geography.y));
    }

    glm::dvec2 EarthCoordinates(const glm::dvec3& n,int width,int height){
        const double horizontal=std::hypot(n.x,n.z);
        const double longitude=horizontal>1e-6?std::atan2(-n.z,n.x):0;
        return glm::dvec2((longitude/glm::two_pi<double>()+.5)*width,
            std::atan2(horizontal,-n.y)/glm::pi<double>()*height)-.5;
    }

    struct EarthMap {
        int width=0,height=0;
        std::unique_ptr<unsigned char,decltype(&stbi_image_free)> pixels{nullptr,stbi_image_free};

        EarthMap(){
            const auto path=PlanetTerrain::EarthAssetPath("earth-relief.png");
            stbi_set_flip_vertically_on_load(true);
            int channels=0;
            pixels.reset(stbi_load(path.string().c_str(),&width,&height,&channels,4));
            if(!pixels)std::cerr<<"Could not load Earth relief from "<<path<<"\n";
        }

        glm::vec3 Sample(const glm::vec3& n) const {
            if(!pixels)return glm::vec3(0);
            const auto coordinate=EarthCoordinates(n,width,height);
            const double x=coordinate.x,y=coordinate.y;
            const int left=static_cast<int>(std::floor(x)),bottom=static_cast<int>(std::floor(y));
            const auto texel=[&](int column,int row){
                const auto offset=(static_cast<size_t>(glm::clamp(row,0,height-1))*width+(column+width)%width)*4;
                const auto* p=pixels.get()+offset;
                return glm::vec3(float(p[0]*256+p[1])-12000.f,p[2]/255.f,p[3]/255.f);
            };
            const float u=static_cast<float>(x-left),v=static_cast<float>(y-bottom);
            return glm::mix(glm::mix(texel(left,bottom),texel(left+1,bottom),u),
                            glm::mix(texel(left,bottom+1),texel(left+1,bottom+1),u),v);
        }
    };

    const EarthMap& Geography(){
        static const EarthMap map;
        return map;
    }

    struct CityMap {
        int width=0,height=0;
        std::unique_ptr<unsigned char,decltype(&stbi_image_free)> pixels{nullptr,stbi_image_free};

        glm::dvec4 bounds;
        CityMap(bool sf):bounds(sf?NewYorkCity::sfBounds:NewYorkCity::reliefBounds){
            const auto path=NewYorkCity::AssetPath("relief.png",sf?NewYorkCity::City::SanFrancisco:NewYorkCity::City::NewYork);
            stbi_set_flip_vertically_on_load(true);
            int channels=0;
            pixels.reset(stbi_load(path.string().c_str(),&width,&height,&channels,4));
        }

        glm::vec3 Sample(const glm::vec3& n) const {
            if(!pixels)return glm::vec3(0);
            const auto b=bounds;
            const auto degrees=glm::degrees(glm::dvec2(std::atan2(-double(n.z),double(n.x)),std::asin(glm::clamp(double(n.y),-1.0,1.0))));
            const auto uv=(degrees-glm::dvec2(b))/glm::dvec2(b.z-b.x,b.w-b.y);
            if(uv.x<=0 || uv.y<=0 || uv.x>=1 || uv.y>=1)return glm::vec3(0);
            const auto p=uv*glm::dvec2(width,height)-.5;
            const glm::ivec2 base(glm::floor(p));
            const glm::vec2 fraction(p-glm::dvec2(base));
            const auto read=[&](int x,int y){
                const auto index=(static_cast<std::size_t>(glm::clamp(y,0,height-1))*width+glm::clamp(x,0,width-1))*4;
                const auto* q=pixels.get()+index;
                return glm::vec3((int(q[0])*256+q[1]-12000)*.25f,q[2]/255.f,q[3]/255.f);
            };
            return glm::mix(glm::mix(read(base.x,base.y),read(base.x+1,base.y),fraction.x),
                glm::mix(read(base.x,base.y+1),read(base.x+1,base.y+1),fraction.x),fraction.y);
        }
    };

    const CityMap& CityGeography(bool sf){
        if(sf){static const CityMap west(true);return west;}
        static const CityMap city(false);
        return city;
    }

    // Cache one terrain classification per 0.2-degree district in the unused
    // blue channel of the elevation texture. Zero preserves measured terrain.
    constexpr int district=12,districts=elevationTileSize/district;
    static_assert(districts*district==elevationTileSize);
    bool ProtectedDistrict(int x,int y){
        constexpr int columns=elevationWidth/district,rows=elevationHeight/district;
        static const auto preserve=[]{
            std::vector<bool> mask(columns*rows);
            const auto protect=[&](double lat,double lon){
                const int cx=int((lon+180)*5),cy=int((lat+90)*5);
                for(int j=cy-1;j<=cy+1;++j)for(int i=cx-1;i<=cx+1;++i)
                    if(j>=0 && j<rows)mask[j*columns+(i+columns)%columns]=true;
            };
            for(unsigned i=0;i<EarthWonders::destinationCount;++i){
                const auto& s=EarthWonders::Destination(i);
                protect(s.latitude,s.longitude);
            }
            protect(40.71,-74.01); protect(37.77,-122.42);
            protect(27.9881,86.9253); protect(45.8326,6.8652); protect(39.74,-104.99);
            protect(65,-18); protect(43.866,-103.532); protect(36.25,-116.825);
            return mask;
        }();
        return preserve[y*columns+x] || (y>=610 && y<=704 && x>=1274 && x<=1556);
    }
    unsigned char DistrictCode(int x,int y,const stbi_us* centre){
        const int lat=y-450,lon=x-900;
        const int h=int(*centre)-12000;
        if(h<120 || h>4550 || std::abs(lat)>335 || ProtectedDistrict(x,y))return 0;
        const bool desert=(lon>=-570 && lon< -520 && lat>=170 && lat<200) ||
            (lon>=-50 && lon<250 && lat>=80 && lat<151) ||
            (lon>=600 && lon<695 && lat>=-145 && lat< -95);
        if(desert)return 2;
        const auto id=EarthLandforms::districtHash({x,y});
        if(h<2950 && std::abs(lat)>160 && id<.12f){
            int low=h,high=h;
            for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){
                const int z=int(centre[j*elevationTileSize+i])-12000;
                low=std::min(low,z);high=std::max(high,z);
            }
            if(low>220 && high-low<950 && h-low<210)return static_cast<unsigned char>((h+6)/12);
        }
        return 1;
    }
    struct ElevationTile {
        std::array<unsigned char,districts*districts> codes{};
        int key=-1;
        unsigned age=0;
        std::unique_ptr<stbi_us,decltype(&stbi_image_free)> pixels{nullptr,stbi_image_free};

        void Load(int column,int band){
            key=band*24+column;
            pixels.reset();
            const std::string file=std::string("elevation-")+(band<10?"0":"")+std::to_string(band)+".bin";
            std::ifstream data(PlanetTerrain::EarthAssetPath(file.c_str()),std::ios::binary|std::ios::ate);
            if(!data)return;
            const auto end=static_cast<std::streamoff>(data.tellg());
            data.seekg(column*4);
            std::array<unsigned char,8> index{};
            if(!data.read(reinterpret_cast<char*>(index.data()),index.size()))return;
            const auto offset=[&](int i){
                return static_cast<std::uint32_t>(index[i])|(static_cast<std::uint32_t>(index[i+1])<<8)
                    |(static_cast<std::uint32_t>(index[i+2])<<16)|(static_cast<std::uint32_t>(index[i+3])<<24);
            };
            const std::uint32_t start=offset(0),finish=offset(4);
            if(start<100 || finish<=start || finish>end || finish-start>4*elevationTileSize*elevationTileSize)return;
            std::vector<unsigned char> png(finish-start);
            data.seekg(start);
            if(!data.read(reinterpret_cast<char*>(png.data()),png.size()))return;
            int width=0,height=0,channels=0;
            stbi_set_flip_vertically_on_load(true);
            pixels.reset(stbi_load_16_from_memory(png.data(),static_cast<int>(png.size()),&width,&height,&channels,1));
            if(width!=elevationTileSize || height!=elevationTileSize || channels!=1)pixels.reset();
            if(pixels)for(int y=0;y<districts;++y)for(int x=0;x<districts;++x){
                const auto* centre=pixels.get()+(y*district+6)*elevationTileSize+x*district+6;
                codes[y*districts+x]=DistrictCode(column*districts+x,band*districts+y,centre);
            }
        }
    };

    const ElevationTile& NativeElevationTile(int column,int band){
        const int key=band*24+column;
        static thread_local std::array<ElevationTile,8> tiles;
        static thread_local unsigned age=0;
        auto tile=std::find_if(tiles.begin(),tiles.end(),[&](const auto& entry){return entry.key==key;});
        if(tile==tiles.end()){
            tile=std::min_element(tiles.begin(),tiles.end(),[](const auto& a,const auto& b){return a.age<b.age;});
            tile->Load(column,band);
        }
        tile->age=++age;
        return *tile;
    }

    std::optional<int> NativeElevation(int x,int y,float& code){
        x=(x+elevationWidth)%elevationWidth;
        y=glm::clamp(y,0,elevationHeight-1);
        const auto& tile=NativeElevationTile(x/elevationTileSize,y/elevationTileSize);
        if(!tile.pixels)return std::nullopt;
        code=tile.codes[(y%elevationTileSize)/district*districts+(x%elevationTileSize)/district];
        return static_cast<int>(tile.pixels.get()[(y%elevationTileSize)*elevationTileSize+x%elevationTileSize])-12000;
    }

    void DetailedEarthElevation(const glm::vec3& direction,glm::vec3& geography,bool detailed){
        // DistrictCode cannot add lakes above 67.2 degrees in either
        // hemisphere. Water-only queries need no native tile there.
        if(!detailed && (std::abs(direction.y)>.93f || geography.x<0 || std::max(geography.y,geography.z)>.24f))return;
        const auto position=EarthCoordinates(direction,elevationWidth,elevationHeight);
        glm::ivec2 cell(glm::floor(position));
        const glm::vec2 f(position-glm::dvec2(cell));
        glm::vec4 codes(0);
        const auto a=NativeElevation(cell.x,cell.y,codes.x);
        if(!a || (!detailed && codes.x<3.f))return;
        const auto b=NativeElevation(cell.x+1,cell.y,codes.y);
        const auto c=NativeElevation(cell.x,cell.y+1,codes.z),d=NativeElevation(cell.x+1,cell.y+1,codes.w);
        if(!b || !c || !d)return;
        const float height=glm::mix(glm::mix(float(*a),float(*b),f.x),glm::mix(float(*c),float(*d),f.x),f.y);
        cell.x=(cell.x+elevationWidth)%elevationWidth;
        const auto land=EarthLandforms::sculptEarth(cell,f,codes,height,std::max(geography.y,geography.z));
        if(detailed || land.y>0)geography.x=glm::mix(land.x,geography.x,glm::smoothstep(.25f,.5f,geography.z));
        geography.z=std::max(geography.z,land.y);
    }
    float Hash(glm::vec3 cell, unsigned int seed) {
        std::uint32_t hash = seed ^ static_cast<std::uint32_t>(static_cast<int>(cell.x)) * 374761393u
            ^ static_cast<std::uint32_t>(static_cast<int>(cell.y)) * 668265263u
            ^ static_cast<std::uint32_t>(static_cast<int>(cell.z)) * 2246822519u;
        hash = (hash ^ (hash >> 13)) * 1274126177u;
        hash ^= hash >> 16;
        return static_cast<float>(hash & 0x00ffffffu) / 16777215.0f;
    }

    float Noise(const glm::vec3& position, unsigned int seed) {
        const auto cell = glm::floor(position);
        const auto f = glm::fract(position);
        const auto b = f * f * f * (f * (f * 6.0f - 15.0f) + 10.0f);
        const float lower = glm::mix(
            glm::mix(Hash(cell, seed), Hash(cell + glm::vec3(1, 0, 0), seed), b.x),
            glm::mix(Hash(cell + glm::vec3(0, 1, 0), seed), Hash(cell + glm::vec3(1, 1, 0), seed), b.x), b.y);
        const float upper = glm::mix(
            glm::mix(Hash(cell + glm::vec3(0, 0, 1), seed), Hash(cell + glm::vec3(1, 0, 1), seed), b.x),
            glm::mix(Hash(cell + glm::vec3(0, 1, 1), seed), Hash(cell + glm::vec3(1, 1, 1), seed), b.x), b.y);
        return 2.0f * glm::mix(lower, upper, b.z) - 1.0f;
    }

    float EllipseInterior(glm::vec2 point,glm::vec2 centre,glm::vec2 axes) {
        return (1-glm::length((point-centre)/axes))*std::min(axes.x,axes.y);
    }

    float AntarcticCoast(const glm::vec3& n,unsigned seed) {
        // Polar projection uses the planet's +X meridian and -Z east.
        const glm::vec2 p(n.x,-n.z);
        const float east=EllipseInterior(p,{.045f,.083f},{.337f,.329f});
        const float west=EllipseInterior(p,{.016f,-.151f},{.185f,.135f});
        const glm::vec2 root(.067f,-.205f),tip(.222f,-.395f),arm=tip-root;
        const float t=glm::clamp(glm::dot(p-root,arm)/glm::dot(arm,arm),0.f,1.f);
        const float peninsula=glm::mix(.052f,.015f,t)-glm::length(p-root-arm*t);
        const float ross=EllipseInterior(p,{-.302f,-.081f},{.145f,.117f});
        const float weddell=EllipseInterior(p,{.244f,-.222f},{.113f,.100f});
        const float shore=std::min(std::max({east,west,peninsula}),-std::max(ross,weddell));
        return shore+.012f*Noise(n*48.f,seed)+.005f*Noise(n*120.f,seed);
    }

    float EarthPolarHeight(const glm::vec3& n,unsigned seed,float height,float seaLevel) {
        if(n.y<-.80f){
            const float coast=AntarcticCoast(n,seed);
            const float plateau=glm::smoothstep(.006f,.18f,coast);
            const float relief=glm::clamp(coast*2.2f,-.18f,.025f)+plateau*(.13f+.045f*Noise(n*25.f,seed));
            return glm::mix(height,seaLevel+relief,glm::smoothstep(.80f,.865f,-n.y));
        }
        const float basin=glm::smoothstep(.925f,.975f,n.y+.034f*n.z);
        return glm::mix(height,seaLevel-.13f,basin);
    }

    float TerrainHeight(const glm::vec3& direction,unsigned seed,float seaLevel,bool earth,bool layered) {
        auto position=direction*2.6f;
        float continents=0,amplitude=.5f;
        for(int octave=0;octave<5;++octave){
            continents+=amplitude*Noise(position,seed);
            position=position*2.03f+glm::vec3(7.1f,3.7f,1.9f);
            amplitude*=.5f;
        }
        continents/=.96875f;
        const float ridges=1-std::abs(Noise(direction*11.f+glm::vec3(13.f),seed));
        float height=.75f*continents+.22f*(ridges*ridges-.5f)*glm::smoothstep(-.1f,.25f,continents);
        if(layered){
            const auto n=direction;
            const glm::vec3 warp(Noise(n*4.4f+glm::vec3(13,35,9),seed),
                Noise(n*4.4f+glm::vec3(51,7,29),seed),Noise(n*4.4f+glm::vec3(27,18,61),seed));
            const float ranges=glm::smoothstep(-.13f,.38f,continents)*
                glm::smoothstep(-.36f,.38f,Noise(n*6.3f+glm::vec3(29,12,53),seed));
            auto ridgePoint=n*13.f+warp*1.85f+glm::vec3(7,43,18);
            float ridgeStack=0,weight=.61f;
            for(int octave=0;octave<4;++octave){
                const float crest=1-std::abs(Noise(ridgePoint,seed));
                ridgeStack+=weight*crest*crest*crest;
                ridgePoint=ridgePoint*2.07f+glm::vec3(21,3,16);
                weight*=.43f;
            }
            const float hills=.68f*Noise(n*27.f+warp*1.2f+glm::vec3(18,11,6),seed)
                +.23f*Noise(n*58.f+glm::vec3(8,17,41),seed)+.09f*Noise(n*124.f+glm::vec3(31,4,17),seed);
            const float localHills=.017f*Noise(n*320.f+glm::vec3(3,81,42),seed)
                +.0055f*Noise(n*960.f+glm::vec3(14,31,7),seed);
            height=.75f*continents+.44f*ranges*(ridgeStack-.23f)+(.047f+.055f*ranges)*hills+localHills;
        }
        return earth?EarthPolarHeight(direction,seed,height,seaLevel):height;
    }
}

std::filesystem::path PlanetTerrain::AssetPath(const std::filesystem::path& relative){
#ifdef _WIN32
    wchar_t executable[32768];
    const auto length=GetModuleFileNameW(nullptr,executable,32768);
    if(length>0 && length<32768){
        const auto bundled=std::filesystem::path(executable).parent_path()/relative;
        if(std::filesystem::is_regular_file(bundled))return bundled;
    }
#endif
    return relative;
}

std::filesystem::path PlanetTerrain::EarthAssetPath(const char* filename){
    return AssetPath(std::filesystem::path("assets/earth")/filename);
}

std::filesystem::path PlanetTerrain::MarsAssetPath(const char* filename){
    return AssetPath(std::filesystem::path("assets/mars")/filename);
}

std::filesystem::path PlanetTerrain::MoonAssetPath(const char* filename){
    return AssetPath(std::filesystem::path("assets/moon")/filename);
}

std::filesystem::path PlanetTerrain::MercuryAssetPath(const char* filename){
    return AssetPath(std::filesystem::path("assets/mercury")/filename);
}

namespace {
struct MappedRelief {
    int width=0,height=0;
    std::unique_ptr<stbi_us,decltype(&stbi_image_free)> samples{nullptr,stbi_image_free};

    explicit MappedRelief(const std::filesystem::path& path){
        stbi_set_flip_vertically_on_load(true);
        int channels=0;
        samples.reset(stbi_load_16(path.string().c_str(),&width,&height,&channels,1));
    }
};

const MappedRelief& MarsMap(){
    static const MappedRelief relief(PlanetTerrain::MarsAssetPath("mola-elevation.png"));
    return relief;
}
const MappedRelief& MoonMap(){
    static const MappedRelief relief(PlanetTerrain::MoonAssetPath("lola.png"));
    return relief;
}

float Elevation(const MappedRelief& relief,const glm::dvec3& direction,float scale,float offset){
    if(!relief.samples)return 0.f;
    const double longitude=std::atan2(-direction.z,direction.x)/glm::two_pi<double>()+.5;
    const double latitude=std::asin(glm::clamp(direction.y,-1.,1.))/glm::pi<double>()+.5;
    const double x=longitude*relief.width-.5;
    const double y=glm::clamp(latitude*relief.height-.5,0.,static_cast<double>(relief.height-1));
    const int column=static_cast<int>(std::floor(x)),row=static_cast<int>(y);
    const auto sample=[&](int i,int j){
        return relief.samples.get()[j*relief.width+(i+relief.width)%relief.width]*scale-offset;
    };
    const int nextRow=std::min(row+1,relief.height-1);
    const float u=static_cast<float>(x-column),v=static_cast<float>(y-row);
    return glm::mix(glm::mix(sample(column,row),sample(column+1,row),u),
        glm::mix(sample(column,nextRow),sample(column+1,nextRow),u),v);
}

unsigned UploadRelief(const MappedRelief& relief){
    if(!relief.samples)return 0;
    // The two channels retain the signed metre samples across both graphics
    // backends. Decode after interpolation since the encoding is linear.
    const size_t texels=static_cast<size_t>(relief.width)*relief.height;
    std::vector<std::array<unsigned char,4>> pixels(texels,{0,0,0,255});
    for(size_t i=0;i<texels;++i){
        const auto sample=relief.samples.get()[i];
        pixels[i][0]=static_cast<unsigned char>(sample>>8);
        pixels[i][1]=static_cast<unsigned char>(sample&255);
    }
    unsigned texture=0;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,relief.width,relief.height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return texture;
}

}
float PlanetTerrain::MarsElevationMetres(const glm::dvec3& direction){return Elevation(MarsMap(),direction,1,32768);}
float PlanetTerrain::MoonElevationMetres(const glm::dvec3& direction){return Elevation(MoonMap(),direction,.5f,10000);}
unsigned PlanetTerrain::LoadMarsReliefTexture(){return UploadRelief(MarsMap());}
unsigned PlanetTerrain::LoadMoonReliefTexture(){return UploadRelief(MoonMap());}

bool PlanetTerrain::HasEarthMap(){return bool(Geography().pixels);}
float PlanetTerrain::EarthHeight(glm::vec3 geography){
    return MappedLandElevation(geography)/earthReliefMetres;
}

glm::vec3 PlanetTerrain::EarthGeography(const glm::vec3& direction,bool detailed){
    const auto* pad=Racing::Nearby(direction);
    const double edge=pad?pad->Edge(direction):1000.;
    if(edge<=0)return {float(pad->elevation),0,0};
    auto geography=Geography().Sample(direction);
    if(geography.z<.5f)DetailedEarthElevation(direction,geography,detailed);
    // Most Earth terrain samples are far outside the city.
    const bool sf=direction.x>-.43f && direction.x<-.415f && direction.y>.609f && direction.y<.616f && direction.z>0;
    if(sf || (direction.y>.647f && direction.y<.658f && direction.x>.202f && direction.x<.219f && direction.z>0)){
        const auto city=CityGeography(sf).Sample(direction);
        // NYC's global elevation can resolve a river as land. SF's coastal
        // shelf can also span a whole narrow inlet. Keep deeper soundings,
        // but give fully wet cells room to dive and taper to zero at shore.
        // Match cityElevation below so the rendered bed and suit agree.
        float sampled=sf?city.x:glm::mix(city.x,std::min(-.25f,geography.x),glm::smoothstep(.35f,.65f,city.y));
        if(city.y>.5f)sampled=std::min(sampled,-3.5f*glm::smoothstep(.5f,.95f,city.y));
        geography=glm::mix(geography,glm::vec3(sampled,city.y,0),city.z);
    }
    if(const auto* coast=CoastalRelief::Nearby(direction,3300)){
        // Preserve surveyed elevations beneath the San Francisco buildings.
        if(!coast->northFacing || !NewYorkCity::HasCity(NewYorkCity::City::SanFrancisco))
            geography=CoastalRelief::Sample(*coast,coast->Project((glm::dvec3(direction)-coast->up)*6371008.4),geography);
    }
    if(edge<420.)geography=glm::mix(glm::vec3(float(pad->elevation),0,0),geography,
                                     glm::smoothstep(0.f,420.f,float(edge)));
    return geography;
}

unsigned PlanetTerrain::LoadEarthReliefTexture(){
    const auto& map=Geography();
    if(!map.pixels)return 0;
    unsigned texture=0;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,map.width,map.height,0,GL_RGBA,GL_UNSIGNED_BYTE,map.pixels.get());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return texture;
}

unsigned PlanetTerrain::LoadCityReliefTexture(bool sanFrancisco){
    const auto& city=CityGeography(sanFrancisco);
    if(!city.pixels)return 0;
    unsigned texture=0;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,city.width,city.height,0,GL_RGBA,GL_UNSIGNED_BYTE,city.pixels.get());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return texture;
}

void PlanetTerrain::BindEarthReliefDetail(const glm::vec3& direction,unsigned& texture,glm::ivec2& origin){
    constexpr int window=384, stride=128;
    const glm::dvec2 coords=EarthCoordinates(direction,elevationWidth,elevationHeight);
    glm::ivec2 next(glm::floor(coords/static_cast<double>(stride))*static_cast<double>(stride)-static_cast<double>(stride));
    next.y=glm::clamp(next.y,0,elevationHeight-window);
    glActiveTexture(GL_TEXTURE6);
    if(!texture || next!=origin){
        if(!texture)glGenTextures(1,&texture);
        origin=next;
        std::vector<unsigned char> rgba(window*window*4,0);
        // Fetch each source tile once per intersecting rectangle. Near the
        // poles, a small camera movement can cross a large longitude span.
        for(int y=0;y<window;){
            const int row=origin.y+y, rowInTile=row%elevationTileSize;
            const int rows=std::min(window-y,elevationTileSize-rowInTile);
            for(int x=0;x<window;){
                const int column=(origin.x+x+elevationWidth)%elevationWidth;
                const int columnInTile=column%elevationTileSize;
                const int columns=std::min(window-x,elevationTileSize-columnInTile);
                const auto& tile=NativeElevationTile(column/elevationTileSize,row/elevationTileSize);
                if(tile.pixels)for(int dy=0;dy<rows;++dy){
                    const auto* source=tile.pixels.get()+(rowInTile+dy)*elevationTileSize+columnInTile;
                    auto* destination=rgba.data()+(static_cast<size_t>(y+dy)*window+x)*4;
                    for(int dx=0;dx<columns;++dx){
                        const auto encoded=source[dx];
                        destination[0]=static_cast<unsigned char>(encoded>>8);
                        destination[1]=static_cast<unsigned char>(encoded&255);
                        destination[2]=tile.codes[(rowInTile+dy)/district*districts+(columnInTile+dx)/district];
                        destination[3]=255;
                        destination+=4;
                    }
                }
                x+=columns;
            }
            y+=rows;
        }
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,window,window,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    }else glBindTexture(GL_TEXTURE_2D,texture);
    glActiveTexture(GL_TEXTURE0);
}

float PlanetTerrain::ArcticWinter(double seconds) {
    const double year=365.2422*Astronomy::secondsPerDay;
    return static_cast<float>(.5+.5*std::cos(glm::two_pi<double>()*std::remainder(seconds/year-.20,1.0)));
}

float PlanetTerrain::WaterCoverage(const glm::vec3& n,unsigned seed,float height,float seaLevel,bool earth,float winter) {
    const auto map=earth && HasEarthMap()?EarthGeography(n,false):glm::vec3(0);
    const float water=earth && HasEarthMap()?glm::smoothstep(.35f,.65f,std::max(map.y,map.z)):
        1-glm::smoothstep(seaLevel-.008f,seaLevel+.008f,height);
    if(!earth || n.y<=.90f || water==0.f)return water;
    // Noise displaces the edge by at most .007. Only sample the transition band.
    const float boundary=glm::mix(.977f,.944f,winter)+.026f*n.x-.016f*n.z;
    if(n.y>boundary+.0161f)return 0.f;
    if(n.y<boundary-.0171f)return water;
    const float edge=boundary+.007f*Noise(n*58.f,seed);
    return water*(1-glm::smoothstep(edge-.010f,edge+.009f,n.y));
}

float PlanetTerrain::WaterDepthMetres(const glm::vec3& direction,unsigned seed,float seaLevel,double radiusMetres,
    bool earth,float winter,bool layeredTerrain) {
    if(earth && HasEarthMap()){
        const auto map=EarthGeography(direction);
        if(std::max(map.y,map.z)<=.5f || (direction.y>.90f && WaterCoverage(direction,seed,0,seaLevel,true,winter)<=.5f))return 0;
        return MappedWaterDepth(map);
    }
    if(seaLevel<=-1)return 0;
    const float height=TerrainHeight(direction,seed,seaLevel,earth,layeredTerrain);
    if(height>=seaLevel || WaterCoverage(direction,seed,height,seaLevel,earth,winter)<=.5f)return 0;
    return static_cast<float>((seaLevel-height)*.003f*radiusMetres);
}

std::vector<glm::vec3> PlanetTerrain::SpherePatch(const glm::vec3& direction,int segments) {
    const auto reference=std::abs(direction.y)<.9f?glm::vec3(0,1,0):glm::vec3(1,0,0);
    const auto right=glm::normalize(glm::cross(reference,direction)),up=glm::cross(direction,right);
    const auto point=[&](int x,int y) {
        return glm::normalize(direction+right*(.025f*(2.0f*x/segments-1))+up*(.025f*(2.0f*y/segments-1)));
    };
    std::vector<glm::vec3> vertices;vertices.reserve(segments*segments*6);
    for(int y=0;y<segments;++y)for(int x=0;x<segments;++x)
        vertices.insert(vertices.end(),{point(x,y),point(x+1,y),point(x+1,y+1),point(x,y),point(x+1,y+1),point(x,y+1)});
    return vertices;
}

float PlanetTerrain::SurfaceElevation(const glm::vec3& direction,unsigned int seed,float wavePhase,
    float seaLevel,float relief,float waves,bool oceanOnly,const PlanetWeather::State* weather,bool earth,float arcticWinter,bool layeredTerrain) {
    // Frozen seas and dry ground need no wind or wave spectrum evaluation.
    const auto waveElevation=[&](){
        if(weather && weather->parameters.w>0)
            return static_cast<float>(PlanetWeather::WaveHeight(*weather,glm::dvec3(direction)*static_cast<double>(weather->parameters.w),direction)/weather->parameters.w);
        const float wave=(std::sin(35.0f * direction.y + 4.0f * std::sin(10.0f * direction.x) + wavePhase)
            + 0.35f * std::sin(80.0f * direction.y + 8.0f * direction.x - wavePhase)) / 1.35f;
        return waves*wave;
    };
    if(oceanOnly)return waveElevation();
    if(earth && HasEarthMap()){
        const auto map=EarthGeography(direction);
        const float height=EarthHeight(map);
        const float water=direction.y>.90f?WaterCoverage(direction,seed,height,seaLevel,true,arcticWinter):
            glm::smoothstep(.35f,.65f,std::max(map.y,map.z));
        if(water<=.5f)return relief*height;
        return relief*height+water*glm::smoothstep(.5f,.96f,water)*waveElevation();
    }
    const float height=TerrainHeight(direction,seed,seaLevel,earth,layeredTerrain);
    const float water=WaterCoverage(direction,seed,height,seaLevel,earth,arcticWinter);
    return relief * glm::max(height, seaLevel) + (water>0.f?water*waveElevation():0.f);
}

float PlanetTerrain::SurfaceRadius(const glm::vec3& direction,unsigned int seed,float phase,
    float seaLevel,float relief,float waves) {
    return 1+SurfaceElevation(direction,seed,phase,seaLevel,relief,waves);
}

PlanetTerrain::IndexedMesh<glm::vec2> PlanetTerrain::SurfaceLodVertices(double radiusMetres,bool cliffDetail) {
    if(!std::isfinite(radiusMetres) || radiusMetres<1000)throw std::invalid_argument("Invalid terrain radius");
    const int halfWidth=cliffDetail?48:16, inner=halfWidth/2;
    const float fineStep=25.f/halfWidth;
    const double outer=radiusMetres*std::tan(.020)*1.03;
    const double outerSquared=outer*outer;
    const int layers=1+std::max(0,static_cast<int>(std::ceil(std::log2(outer/(fineStep*halfWidth)))));
    IndexedMesh<glm::vec2> mesh;
    const int baseTriangles=8*halfWidth*halfWidth;
    const int ringTriangles=baseTriangles-8*inner*inner+8*inner;
    const int triangleCount=baseTriangles+(layers-1)*ringTriangles;
    mesh.indices.reserve(3*triangleCount);
    mesh.vertices.reserve(triangleCount/2+layers*8*halfWidth);
    const auto triangle=[&](unsigned a,unsigned b,unsigned c){mesh.indices.insert(mesh.indices.end(),{a,b,c});};
    // A grid address gives constant-time reuse without welding across LOD
    // boundaries. Preserve the original rounded cliff and stitch coordinates.
    const int width=2*halfWidth+1;
    std::vector<unsigned> slots(width*width);
    const auto vertex=[&](glm::vec2 point,int slot){
        if(cliffDetail)point=glm::round(point*4096.f)/4096.f;
        if(slot>=0 && slots[slot]!=~0u && mesh.vertices[slots[slot]]==point)return slots[slot];
        const auto id=static_cast<unsigned>(mesh.vertices.size());
        mesh.vertices.push_back(point);
        if(slot>=0)slots[slot]=id;
        return id;
    };
    float spacing=fineStep;
    for(int layer=0;layer<layers;++layer,spacing*=2.f){
        std::fill(slots.begin(),slots.end(),~0u);
        for(int y=-halfWidth;y<halfWidth;++y)
            for(int x=-halfWidth;x<halfWidth;++x){
                const bool innerX=x>=-inner && x<inner,innerY=y>=-inner && y<inner;
                if(layer>0 && innerX && innerY)continue;
                const glm::dvec2 nearest=glm::dvec2(std::max({x,-x-1,0}),std::max({y,-y-1,0}))*double(spacing);
                if(glm::dot(nearest,nearest)>outerSquared)continue;
                const glm::vec2 a=glm::vec2(x,y)*spacing;
                const std::array<glm::vec2,4> points{
                    a,a+glm::vec2(spacing,0),a+glm::vec2(spacing),a+glm::vec2(0,spacing)};
                const int slot=(y+halfWidth)*width+x+halfWidth;
                const std::array<unsigned,4> corners{
                    vertex(points[0],slot),vertex(points[1],slot+1),
                    vertex(points[2],slot+width+1),vertex(points[3],slot+width)};
                // Add the finer grid's midpoint to the inner edge of a
                // coarse cell, so both levels interpolate the same edge.
                int edge=-1;
                if(layer>0){
                    if(innerX && y==inner)edge=0;
                    else if(innerY && x==-inner-1)edge=1;
                    else if(innerX && y==-inner-1)edge=2;
                    else if(innerY && x==inner)edge=3;
                }
                if(edge>=0){
                    const auto p=corners[edge],q=corners[(edge+1)%4],r=corners[(edge+2)%4],s=corners[(edge+3)%4];
                    const auto mid=vertex((points[edge]+points[(edge+1)%4])*.5f,-1);
                    triangle(p,mid,s);triangle(mid,r,s);triangle(mid,q,r);
                }else{
                    const int diagonal=(x+y)&1;
                    triangle(corners[diagonal],corners[diagonal+1],corners[diagonal+2]);
                    triangle(corners[diagonal],corners[diagonal+2],corners[(diagonal+3)%4]);
                }
            }
    }
    return mesh;
}

void PlanetTerrain::SurfaceGrid::Track(glm::dvec3 direction,double radiusMetres,bool reset){
    direction=glm::normalize(direction);
    // A 12.5 m shift is 8, 4 and 2 cells on the first three rings
    // (24, 12 and 6 on cliffs). Even counts preserve checkerboard diagonals.
    constexpr double stride=12.5;
    const double facing=glm::dot(direction,anchor);
    if(reset || facing<.99995){
        anchor=direction;
        const auto reference=std::abs(anchor.y)<.9?glm::dvec3(0,1,0):glm::dvec3(1,0,0);
        right=glm::normalize(glm::cross(reference,anchor));
        eye=offset=glm::dvec2(0);
        return;
    }
    const auto up=glm::cross(anchor,right);
    eye=glm::dvec2(glm::dot(direction,right),glm::dot(direction,up))*(radiusMetres/facing);
    for(int i=0;i<2;++i)
        if(std::abs(eye[i]-offset[i])>stride*.60)
            offset[i]=std::round(eye[i]/stride)*stride;
    // Keep the original spherical cutout inside the mesh's 3% apron.
    // Transport the axes at rebase so crossing a pole cannot flip the grid.
    if(glm::length(offset)>std::min(800.,radiusMetres*.0004)){
        anchor=glm::normalize(anchor+(right*offset.x+up*offset.y)/radiusMetres);
        right=glm::normalize(right-anchor*glm::dot(right,anchor));
        eye-=offset;
        offset={};
    }
}

void PlanetTerrain::PatchUniforms::Resolve(unsigned program){
    const auto loc=[program](const char* name){return glGetUniformLocation(program,name);};
    gridOffset=loc("patchGrid");center=loc("patchCenter");rightAxis=loc("patchRight");upAxis=loc("patchUp");
    relativeOrigin=loc("patchRelativeOrigin");textureAnchor=loc("patchTextureOrigin");worldFrame=loc("patchWorldFrame");
    radius=loc("patchRadiusMetres");anchorElevation=loc("patchAnchorElevation");
    circuitBasis=loc("circuitBasis");circuitHeight=loc("circuitHeight");circuitPad=loc("circuitPad");
    cliffBasis=loc("cliffBasis");cliffShape=loc("cliffShape");
    reliefOrigin=loc("earthPatchReliefOrigin");detailOrigin=loc("earthPatchDetailOrigin");
    eastNorth=loc("earthPatchEastNorth");cityUv=loc("cityPatchUv");
    cavityCount=loc("cavityCount");drawingInterior=loc("drawingInterior");cavities=loc("cavities");
    cavityMin=loc("cavityMin");cavityMax=loc("cavityMax");
}

int PlanetTerrain::PatchUniforms::Upload(const SurfaceGrid& grid,const glm::dmat3& rotation,
    const glm::dvec3& centerRelativeAu,double radiusMetres,float elevation,const EarthExcavation::Field& field,
    bool mappedEarth)const{
    const auto anchor=grid.anchor,right=grid.right,up=glm::cross(anchor,right);
    glUniform4f(gridOffset,float(grid.offset.x),float(grid.offset.y),
        float(grid.eye.x),float(grid.eye.y));
    const auto frame=glm::mat3(rotation*glm::dmat3(right,up,anchor));
    const auto origin=glm::vec3(centerRelativeAu+rotation*anchor*(radiusMetres*(1.0+elevation)/Astronomy::metresPerAu));
    const auto localOrigin=anchor*(radiusMetres*(1.0+elevation));
    const auto textureOrigin=glm::vec3(glm::mod(localOrigin,glm::dvec3(4096)));
    const auto v3=[](int location,const glm::vec3& value){glUniform3fv(location,1,glm::value_ptr(value));};
    v3(center,glm::vec3(anchor));v3(rightAxis,glm::vec3(right));v3(upAxis,glm::vec3(up));
    v3(relativeOrigin,origin);v3(textureAnchor,textureOrigin);
    glUniformMatrix3fv(worldFrame,1,GL_FALSE,glm::value_ptr(frame));
    glUniform1f(radius,static_cast<float>(radiusMetres));
    glUniform1f(anchorElevation,elevation);
    glm::vec4 paddock(0);
    if(mappedEarth)if(const auto* pad=Racing::Nearby(anchor,32000)){
        const auto offset=pad->Project((anchor-pad->up)*radiusMetres);
        paddock={offset,pad->half};
        const glm::vec4 basis(pad->Project(right),pad->Project(up));
        glUniform4fv(circuitBasis,1,glm::value_ptr(basis));
        glUniform1f(circuitHeight,float(pad->elevation));
    }
    glUniform4fv(circuitPad,1,glm::value_ptr(paddock));
    glm::vec4 shape(0);
    if(mappedEarth){
        if(const auto* cliff=CoastalRelief::Nearby(anchor,32000)){
            const auto offset=cliff->Project((anchor-cliff->up)*radiusMetres);
            const glm::vec4 basis(cliff->Project(right),cliff->Project(up));
            shape={offset,cliff->height,cliff->rise};
            glUniform4fv(cliffBasis,1,glm::value_ptr(basis));
        }
    }
    glUniform4fv(cliffShape,1,glm::value_ptr(shape));
    const double horizontal=glm::length(glm::dvec2(anchor.x,anchor.z));
    if(mappedEarth && horizontal>.001){
        const glm::dvec3 east(anchor.z/horizontal,0,-anchor.x/horizontal);
        const auto north=glm::cross(anchor,east);
        const auto& map=Geography();
        const auto setTexelOrigin=[&](int location,glm::dvec2 size){
            const auto pixel=EarthCoordinates(anchor,static_cast<int>(size.x),static_cast<int>(size.y));
            const auto base=glm::floor(pixel),fraction=pixel-base;
            glUniform4f(location,float(base.x),float(base.y),float(fraction.x),float(fraction.y));
        };
        setTexelOrigin(reliefOrigin,{map.width,map.height});
        setTexelOrigin(detailOrigin,{elevationWidth,elevationHeight});
        glUniform4f(eastNorth,
            float(glm::dot(east,right)),float(glm::dot(east,up)),
            float(glm::dot(north,right)),float(glm::dot(north,up)));
        const auto b=anchor.x<0?NewYorkCity::sfBounds:NewYorkCity::reliefBounds;
        const auto geoDegrees=glm::degrees(glm::dvec2(std::atan2(-anchor.z,anchor.x),std::asin(anchor.y)));
        const auto uv=(geoDegrees-glm::dvec2(b))/glm::dvec2(b.z-b.x,b.w-b.y);
        glUniform2f(cityUv,float(uv.x),float(uv.y));
    }
    // Keep the subtraction in planet-fixed double precision until both the
    // surface and the walls share the same metre-scale patch coordinates.
    int count=0;
    if(!field.Volumes().empty()){
        const auto eye=glm::transpose(rotation)*(-centerRelativeAu*Astronomy::metresPerAu);
        std::array<glm::vec4,EarthExcavation::maxCuts> cuts;
        glm::vec3 low(1.e9f),high(-1.e9f);
        for(const auto& cut:field.Volumes()){
            if(count>=int(cuts.size()))break;
            if(glm::distance(cut.centre,eye)>240.)continue;
            const glm::vec3 p(cut.centre-localOrigin),size(float(cut.radius)+.1f);
            low=glm::min(low,p-size);high=glm::max(high,p+size);
            cuts[count++]=glm::vec4(p,float(cut.radius));
        }
        if(count){
            glUniform4fv(cavities,count,glm::value_ptr(cuts[0]));
            v3(cavityMin,low);v3(cavityMax,high);
        }
    }
    glUniform1i(drawingInterior,false);
    glUniform1i(cavityCount,count);
    return count;
}

void PlanetTerrain::PatchUniforms::DrawInteriors(RenderMesh& mesh,int count)const{
    if(!count)return;
    if(mesh.Empty())mesh.UploadInteriorSphere();
    glUniform1i(drawingInterior,true);
    mesh.DrawInteriors(count);
    glUniform1i(drawingInterior,false);
    glUniform1i(cavityCount,0);
}

PlanetTerrain::IndexedMesh<glm::vec3> PlanetTerrain::SphereVertices(int latitudeSegments, int longitudeSegments) {
    const auto point = [](float latitude, float longitude) {
        const float ring = std::cos(latitude);
        return glm::vec3(ring * std::cos(longitude), ring * std::sin(longitude), std::sin(latitude));
    };
    IndexedMesh<glm::vec3> mesh;
    mesh.vertices.reserve(latitudeSegments * (longitudeSegments+1) * 2);
    mesh.indices.reserve(latitudeSegments * longitudeSegments * 6);
    for (int row = 0; row < latitudeSegments; ++row) {
        const float lower = -glm::half_pi<float>() + glm::pi<float>() * row / latitudeSegments;
        const float upper = lower + glm::pi<float>() / latitudeSegments;
        // Keep the same floating-point seam and latitude calculations as the
        // original triangles. Adjacent quads reuse the last longitude pair.
        for (int col = 0; col <= longitudeSegments; ++col) {
            const float longitude = glm::two_pi<float>() * col / longitudeSegments;
            mesh.vertices.push_back(point(lower,longitude));
            mesh.vertices.push_back(point(upper,longitude));
            if(col){
                const unsigned a=static_cast<unsigned>(mesh.vertices.size())-4;
                mesh.indices.insert(mesh.indices.end(),{a,a+2,a+3,a,a+3,a+1});
            }
        }
    }
    return mesh;
}

template<class Point>
void PlanetTerrain::RenderMesh::Upload(const IndexedMesh<Point>& mesh){
    if(!vao){
        glGenVertexArrays(1,&vao);
        glGenBuffers(1,&positions);
        glGenBuffers(1,&elements);
    }
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,positions);
    glBufferData(GL_ARRAY_BUFFER,mesh.vertices.size()*sizeof(Point),mesh.vertices.data(),GL_STATIC_DRAW);
    glVertexAttribPointer(0,Point::length(),GL_FLOAT,GL_FALSE,sizeof(Point),nullptr);
    glEnableVertexAttribArray(0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,elements);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,mesh.indices.size()*sizeof(unsigned),mesh.indices.data(),GL_STATIC_DRAW);
    count=static_cast<int>(mesh.indices.size());
}
template void PlanetTerrain::RenderMesh::Upload(const PlanetTerrain::IndexedMesh<glm::vec2>&);
template void PlanetTerrain::RenderMesh::Upload(const PlanetTerrain::IndexedMesh<glm::vec3>&);

void PlanetTerrain::RenderMesh::Draw() const {
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES,count,GL_UNSIGNED_INT,nullptr);
}

// The DX12 bridge exposes instancing for array draws. Expand one reversed
// sphere once, then issue one draw for all the exposed walls in the patch.
void PlanetTerrain::RenderMesh::UploadInteriorSphere(){
    const auto sphere=SphereVertices(20,40);
    std::vector<glm::vec3> points;
    points.reserve(sphere.indices.size());
    for(auto i=sphere.indices.rbegin();i!=sphere.indices.rend();++i)
        points.push_back(sphere.vertices[*i]);
    if(!vao)glGenVertexArrays(1,&vao);
    if(!positions)glGenBuffers(1,&positions);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,positions);
    glBufferData(GL_ARRAY_BUFFER,points.size()*sizeof(glm::vec3),points.data(),GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(glm::vec3),nullptr);
    glEnableVertexAttribArray(0);
    count=static_cast<int>(points.size());
}

void PlanetTerrain::RenderMesh::DrawInteriors(int instances)const{
    glBindVertexArray(vao);
    glDrawArraysInstanced(GL_TRIANGLES,0,count,instances);
}

void PlanetTerrain::RenderMesh::Release(){
    if(vao)glDeleteVertexArrays(1,&vao);
    if(positions)glDeleteBuffers(1,&positions);
    if(elements)glDeleteBuffers(1,&elements);
    *this={};
}

const char* PlanetTerrain::ShaderFunctions() {
    static const std::string source=std::string(PlanetWeather::ShaderFunctions())+R"(
uniform float terrainSeed;
uniform float seaLevel;
uniform bool earthPoles;
uniform bool earthMapped;
uniform sampler2D earthReliefMap;
uniform sampler2D earthDetailMap;
#ifdef RENDER_EARTH_CITY
uniform sampler2D cityReliefMap;
uniform bool cityMapped;
uniform vec4 cityExtent;
uniform vec2 cityPatchUv;
#endif
uniform bool earthDetailed;
uniform vec2 earthDetailOrigin;
uniform vec4 earthPatchReliefOrigin,earthPatchDetailOrigin,earthPatchEastNorth;
uniform bool layeredTerrain;
uniform float arcticWinter;
uniform float terrainRelief;
uniform float waterWaveHeight;
uniform bool patchDrawing;
uniform vec3 patchCenter,patchRight,patchUp,patchRelativeOrigin,patchTextureOrigin;
uniform vec4 patchGrid;
uniform mat3 patchWorldFrame;
uniform float patchRadiusMetres,patchAnchorElevation;
uniform int cavityCount;
uniform bool drawingInterior;
uniform vec4 cavities[96];
uniform vec3 cavityMin,cavityMax;

vec3 cavityVertex(int index,vec3 point,out vec2 tangent){
    vec4 cut=cavities[index];
    vec3 delta=cut.xyz+point*cut.w;
    float scale=1.0+patchAnchorElevation+dot(delta,patchCenter)/patchRadiusMetres;
    tangent=vec2(dot(delta,patchRight),dot(delta,patchUp))/scale;
    return delta;
}
vec3 surfacePatchDirection(vec2 metres){
    return normalize(patchCenter+(patchRight*metres.x+patchUp*metres.y)/patchRadiusMetres);
}
vec3 surfacePatchDelta(vec2 metres,float elevation){
    float r=patchRadiusMetres;
    float squared=dot(metres,metres);
    float scale=sqrt(1.0+squared/(r*r));
    vec2 tangent=metres*(1.0+elevation)/scale;
    float radial=-squared*(1.0+elevation)/(r*scale*(scale+1.0))+(elevation-patchAnchorElevation)*r;
    return patchRight*tangent.x+patchUp*tangent.y+patchCenter*radial;
}
vec3 surfacePatchRelative(vec3 delta){
    return patchRelativeOrigin+patchWorldFrame*vec3(dot(delta,patchRight),dot(delta,patchUp),dot(delta,patchCenter))/149597870700.0;
}

float terrainHash(vec3 cell) {
    uvec3 coordinate = uvec3(ivec3(cell));
    uint hash = uint(terrainSeed) ^ coordinate.x * 374761393u
        ^ coordinate.y * 668265263u ^ coordinate.z * 2246822519u;
    hash = (hash ^ (hash >> 13)) * 1274126177u;
    hash ^= hash >> 16;
    return float(hash & 0x00ffffffu) / 16777215.0;
}

float terrainNoise(vec3 position) {
    vec3 cell = floor(position);
    vec3 fraction = fract(position);
    vec3 blend = fraction * fraction * fraction * (fraction * (fraction * 6.0 - 15.0) + 10.0);
    float lower = mix(
        mix(terrainHash(cell), terrainHash(cell + vec3(1, 0, 0)), blend.x),
        mix(terrainHash(cell + vec3(0, 1, 0)), terrainHash(cell + vec3(1, 1, 0)), blend.x), blend.y);
    float upper = mix(
        mix(terrainHash(cell + vec3(0, 0, 1)), terrainHash(cell + vec3(1, 0, 1)), blend.x),
        mix(terrainHash(cell + vec3(0, 1, 1)), terrainHash(cell + vec3(1, 1, 1)), blend.x), blend.y);
    return 2.0 * mix(lower, upper, blend.z) - 1.0;
}

float terrainFbm(vec3 position) {
    float height = 0.0;
    float amplitude = 0.5;
    for (int octave = 0; octave < 5; ++octave) {
        height += amplitude * terrainNoise(position);
        position = position * 2.03 + vec3(7.1, 3.7, 1.9);
        amplitude *= 0.5;
    }
    return height / 0.96875;
}

float ellipseInterior(vec2 point,vec2 centre,vec2 axes){
    return (1.0-length((point-centre)/axes))*min(axes.x,axes.y);
}

float antarcticCoast(vec3 n){
    vec2 p=vec2(n.x,-n.z);
    float east=ellipseInterior(p,vec2(.045,.083),vec2(.337,.329));
    float west=ellipseInterior(p,vec2(.016,-.151),vec2(.185,.135));
    vec2 root=vec2(.067,-.205),arm=vec2(.222,-.395)-root;
    float t=clamp(dot(p-root,arm)/dot(arm,arm),0.0,1.0);
    float peninsula=mix(.052,.015,t)-length(p-root-arm*t);
    float ross=ellipseInterior(p,vec2(-.302,-.081),vec2(.145,.117));
    float weddell=ellipseInterior(p,vec2(.244,-.222),vec2(.113,.100));
    float shore=min(max(max(east,west),peninsula),-max(ross,weddell));
    return shore+.012*terrainNoise(n*48.0)+.005*terrainNoise(n*120.0);
}

float earthMapAtan2(float y,float x){
    vec2 firstQuadrant=abs(vec2(x,y));
    float angle=atan(firstQuadrant.y/max(firstQuadrant.x,1e-20));
    // Correct the backend's initial angle with the sine of its residual.
    // Even a small error can move a sample several metres on steep terrain.
    float inverseLength=inversesqrt(max(dot(firstQuadrant,firstQuadrant),1e-20));
    angle+=(firstQuadrant.y*cos(angle)-firstQuadrant.x*sin(angle))*inverseLength;
    angle=mix(angle,3.14159265359-angle,float(x<0.0));
    return mix(angle,-angle,float(y<0.0));
}

vec2 earthMapUv(vec3 n){
    float horizontal=length(n.xz);
    float longitude=horizontal>1e-6?earthMapAtan2(-n.z,n.x):0.0;
    return vec2(longitude/6.28318530718+.5,earthMapAtan2(horizontal,-n.y)/3.14159265359);
}

vec4 samplePackedRelief(sampler2D reliefMap,ivec2 lower,vec2 f,ivec2 size){
    ivec2 upper=lower+1;
    lower.x=(lower.x+size.x)%size.x;
    upper.x=(upper.x+size.x)%size.x;
    lower.y=clamp(lower.y,0,size.y-1);
    upper.y=clamp(upper.y,0,size.y-1);
    // Interpolate in full precision. Filtering the packed bytes in UNORM can
    // round the high byte before height decoding and shift the ground.
    return mix(mix(texelFetch(reliefMap,lower,0),texelFetch(reliefMap,ivec2(upper.x,lower.y),0),f.x),
               mix(texelFetch(reliefMap,ivec2(lower.x,upper.y),0),texelFetch(reliefMap,upper,0),f.x),f.y);
}

vec4 earthGeography(vec3 n){
    ivec2 size=textureSize(earthReliefMap,0);
    vec2 coordinate=earthMapUv(n)*vec2(size)-.5;
    return samplePackedRelief(earthReliefMap,ivec2(floor(coordinate)),fract(coordinate),size);
}

bool preciseEarthPatch(){
    return earthMapped && patchDrawing && length(patchCenter.xz)>.001;
}

vec2 earthPatchMapOffset(vec2 metres){
    vec2 offset=vec2(dot(earthPatchEastNorth.xy,metres),dot(earthPatchEastNorth.zw,metres))/patchRadiusMetres;
    float sine=patchCenter.y,cosine=length(patchCenter.xz);
    float dx=-offset.y*sine,dy=offset.y*cosine;
    float horizontal=length(vec2(cosine+dx,offset.x));
    // Resolve the latitude shift without subtracting nearby large angles.
    float dh=(2.0*cosine*dx+dx*dx+offset.x*offset.x)/max(horizontal+cosine,1e-8);
    float latitude=earthMapAtan2(cosine*dy-sine*dh,cosine*horizontal+sine*(sine+dy));
    float longitude=earthMapAtan2(offset.x,cosine+dx);
    return vec2(longitude/6.28318530718,latitude/3.14159265359);
}

vec4 earthPatchGeography(vec2 uvOffset){
    ivec2 size=textureSize(earthReliefMap,0);
    vec2 pixel=earthPatchReliefOrigin.zw+uvOffset*vec2(size);
    return samplePackedRelief(earthReliefMap,ivec2(earthPatchReliefOrigin.xy)+ivec2(floor(pixel)),fract(pixel),size);
}

#ifdef RENDER_EARTH_CITY
vec4 cityRelief(vec3 direction,vec2 offset,bool useLocalCoordinates){
    if(!cityMapped || direction.z<0.0 || direction.y<.609 || direction.y>.658)return vec4(0);
    vec2 geographic=earthMapUv(direction)*vec2(360.0,180.0)-vec2(180.0,90.0);
    vec2 uv=useLocalCoordinates?cityPatchUv+offset*vec2(360.0,180.0)/cityExtent.zw:
        (geographic-cityExtent.xy)/cityExtent.zw;
    if(any(lessThanEqual(uv,vec2(0))) || any(greaterThanEqual(uv,vec2(1))))return vec4(0);
    ivec2 size=textureSize(cityReliefMap,0);
    vec2 pixel=uv*vec2(size)-.5;
    ivec2 a=clamp(ivec2(floor(pixel)),ivec2(0),size-1);
    ivec2 b=clamp(ivec2(floor(pixel))+1,ivec2(0),size-1);
    vec2 f=fract(pixel);
    return mix(mix(texelFetch(cityReliefMap,a,0),texelFetch(cityReliefMap,ivec2(b.x,a.y),0),f.x),
        mix(texelFetch(cityReliefMap,ivec2(a.x,b.y),0),texelFetch(cityReliefMap,b,0),f.x),f.y);
}
#else
vec4 cityRelief(vec3 direction,vec2 offset,bool useLocalCoordinates){return vec4(0);}
#endif

vec4 cityWaterMask(vec4 geography,vec4 city){
    geography.ba=mix(geography.ba,vec2(city.b,0),city.a);
    return geography;
}

float cityElevation(float sampled,vec4 city){
    float cityHeight=(dot(city.rg,vec2(65280.0,255.0))-12000.0)*.25;
#ifdef RENDER_EARTH_CITY
    if(cityExtent.x>=-120.0)
        cityHeight=mix(cityHeight,min(-.25,sampled),smoothstep(.35,.65,city.b));
#endif
    if(city.b>.5)cityHeight=min(cityHeight,-3.5*smoothstep(.5,.95,city.b));
    return mix(sampled,cityHeight,city.a);
}

float earthElevationMetres(vec4 geography){
    return dot(geography.rg,vec2(65280.0,255.0))-12000.0;
}

)"+std::string(EarthLandforms::shader)+R"(
float earthElevationSample(vec2 p,inout vec4 geography,out float geology){
    geology=0.0;
    float coarse=earthElevationMetres(geography);
    if(!earthDetailed || geography.a>=.5)return coarse;
    p.y=clamp(p.y,-earthDetailOrigin.y,10799.0-earthDetailOrigin.y);
    p.x=mod(p.x,21600.0);
    vec2 limit=vec2(textureSize(earthDetailMap,0))-1.0;
    if(any(lessThan(p,vec2(0))) || any(greaterThan(p,limit)))return coarse;
    ivec2 cell=ivec2(p);
    ivec2 next=min(cell+1,ivec2(limit));
    vec4 a=texelFetch(earthDetailMap,cell,0),b=texelFetch(earthDetailMap,ivec2(next.x,cell.y),0);
    vec4 c=texelFetch(earthDetailMap,ivec2(cell.x,next.y),0),d=texelFetch(earthDetailMap,next,0);
    if(min(min(a.a,b.a),min(c.a,d.a))<.5)return coarse;
    vec2 f=fract(p);
    float detail=mix(mix(earthElevationMetres(a),earthElevationMetres(b),f.x),
        mix(earthElevationMetres(c),earthElevationMetres(d),f.x),f.y);
    vec2 edge=min(p,limit-p);
    // Fade the streamed window into the orbital surface. At the poles, retain
    // the last latitude row instead of introducing an artificial map border.
    if((earthDetailOrigin.y==0.0 && p.y<24.0) ||
       (earthDetailOrigin.y+limit.y>=10799.0 && limit.y-p.y<24.0))edge.y=24.0;
    float detailWeight=smoothstep(0.0,24.0,min(edge.x,edge.y))*(1.0-smoothstep(.25,.5,geography.a));
    ivec2 address=ivec2(earthDetailOrigin)+cell;
    address.x=(address.x+21600)%21600;
    vec4 codes=floor(vec4(a.b,b.b,c.b,d.b)*255.0+.5);
    vec3 land=sculptEarth(address,f,codes,detail,max(geography.b,geography.a));
    geology=land.z*detailWeight;
    geography.a=max(geography.a,land.y*detailWeight);
    return mix(coarse,land.x,detailWeight);
}

float earthTerrainSample(vec3 n,vec2 offset,bool onPatch,inout vec4 geography,out float geology){
    vec2 p;
    if(onPatch){
        vec2 relative=earthPatchDetailOrigin.xy-earthDetailOrigin;
        relative.x=mod(relative.x+10800.0,21600.0)-10800.0;
        p=relative+earthPatchDetailOrigin.zw+offset*vec2(21600.0,10800.0);
    }else p=earthMapUv(n)*vec2(21600.0,10800.0)-.5-earthDetailOrigin;
    return earthElevationSample(p,geography,geology);
}
float earthMappedElevation(vec3 n,vec4 geography){
    float geology;
    return earthTerrainSample(n,vec2(0),false,geography,geology);
}

float shoreDepthWeight(float waterMask){
    float t=clamp((waterMask-.5)/.12,0.0,1.0);
    return t*(2.0-t);
}

float coastalShelfDepth(float sampledDepth,float waterMask){
    float depth=sampledDepth*shoreDepthWeight(waterMask);
    float shelf=1150.0*max(0.0,waterMask-.5);
    return mix(min(depth,shelf),depth,smoothstep(.53,.62,waterMask));
}

float mappedWaterDepth(vec4 geography,float sampled){
    float ocean=coastalShelfDepth(max(.25,-sampled),geography.b);
    float lake=coastalShelfDepth(mix(.5,18.0,smoothstep(.5,1.0,geography.a)),geography.a);
    return max(ocean,lake);
}

float mappedLandHeight(vec4 geography,float sampled){
    float height=mix(sampled,max(0.0,sampled),smoothstep(.03,.18,geography.b));
    return height*(1.0-smoothstep(.05,.5,geography.b))/(.003*6371008.4);
}

float liquidDepthMetres(vec3 direction,float height,float radiusMetres){
    if(earthMapped){
        vec4 geography=earthGeography(direction);
        vec4 city=cityRelief(direction,vec2(0),false);
        float geology;
        float sampled=cityElevation(earthTerrainSample(direction,vec2(0),false,geography,geology),city);
        geography=cityWaterMask(geography,city);
        if(max(geography.b,geography.a)<=.5)return 0.0;
        // The atlas preserves lake surface heights. Taper reconstructed lake
        // depths and measured ocean depths to the same mesh at the shore.
        return mappedWaterDepth(geography,sampled);
    }
    return max(0.0,(seaLevel-height)*terrainRelief*radiusMetres);
}

float terrainHeight(vec3 direction) {
    if(earthMapped){
        vec4 earth=earthGeography(direction);
        vec4 city=cityRelief(direction,vec2(0),false);
        float geology;
        float sampled=earthTerrainSample(direction,vec2(0),false,earth,geology);
        return mappedLandHeight(cityWaterMask(earth,city),cityElevation(sampled,city));
    }
    float continents = terrainFbm(direction * 2.6);
    float ridges = 1.0 - abs(terrainNoise(direction * 11.0 + vec3(13.0)));
    float height=0.75 * continents + 0.22 * (ridges * ridges - 0.5)
        * smoothstep(-0.1, 0.25, continents);
    if(layeredTerrain){
        vec3 n=direction;
        vec3 warp=vec3(terrainNoise(n*4.4+vec3(13,35,9)),terrainNoise(n*4.4+vec3(51,7,29)),
            terrainNoise(n*4.4+vec3(27,18,61)));
        float ranges=smoothstep(-.13,.38,continents)*smoothstep(-.36,.38,terrainNoise(n*6.3+vec3(29,12,53)));
        vec3 ridgePoint=n*13.0+warp*1.85+vec3(7,43,18);
        float ridgeStack=0.0,weight=.61;
        for(int octave=0;octave<4;++octave){
            float crest=1.0-abs(terrainNoise(ridgePoint));
            ridgeStack+=weight*crest*crest*crest;
            ridgePoint=ridgePoint*2.07+vec3(21,3,16);
            weight*=.43;
        }
        float hills=.68*terrainNoise(n*27.0+warp*1.2+vec3(18,11,6))
            +.23*terrainNoise(n*58.0+vec3(8,17,41))+.09*terrainNoise(n*124.0+vec3(31,4,17));
        float localHills=.017*terrainNoise(n*320.0+vec3(3,81,42))+.0055*terrainNoise(n*960.0+vec3(14,31,7));
        height=.75*continents+.44*ranges*(ridgeStack-.23)+(.047+.055*ranges)*hills+localHills;
    }
    if(!earthPoles)return height;
    if(direction.y<-.80){
        float coast=antarcticCoast(direction);
        float plateau=smoothstep(.006,.18,coast);
        float relief=clamp(coast*2.2,-.18,.025)+plateau*(.13+.045*terrainNoise(direction*25.0));
        return mix(height,seaLevel+relief,smoothstep(.80,.865,-direction.y));
    }
    return mix(height,seaLevel-.13,smoothstep(.925,.975,direction.y+.034*direction.z));
}

float surfaceWaterCoverage(vec3 n,float height){
    if(earthMapped){
        vec4 geography=earthGeography(n);
        float geology;
        if(earthDetailed && abs(n.y)<=.93)earthTerrainSample(n,vec2(0),false,geography,geology);
        vec2 water=cityWaterMask(geography,cityRelief(n,vec2(0),false)).ba;
        return smoothstep(.35,.65,max(water.x,water.y));
    }
    return 1.0-smoothstep(seaLevel-.008,seaLevel+.008,height);
}

float temperateWater(vec3 n,float water){
    if(!earthPoles || n.y<=.90 || water==0.)return water;
    float boundary=mix(.977,.944,arcticWinter)+.026*n.x-.016*n.z;
    if(n.y>boundary+.0161)return 0.;
    if(n.y<boundary-.0171)return water;
    float edge=boundary+.007*terrainNoise(n*58.0);
    return water*(1.0-smoothstep(edge-.010,edge+.009,n.y));
}

float liquidCoverage(vec3 n,float height){
    return temperateWater(n,surfaceWaterCoverage(n,height));
}

float oceanWave(vec3 direction, float phase) {
    if(weatherParameters.w>0.0)return weatherWaveHeight(direction*weatherParameters.w,direction)/max(waterWaveHeight*weatherParameters.w,1e-9);
    return (sin(35.0 * direction.y + 4.0 * sin(10.0 * direction.x) + phase)
        + 0.35 * sin(80.0 * direction.y + 8.0 * direction.x - phase)) / 1.35;
}

float surfaceElevation(vec3 direction,float height,float phase,bool oceanOnly){
    float water=oceanOnly?1.0:liquidCoverage(direction,height);
    if(earthMapped && !oceanOnly)water*=smoothstep(.5,.96,water);
    float base=oceanOnly?0.0:terrainRelief*(earthMapped?height:max(height,seaLevel));
    if(water==0.0)return base;
    return base+water*waterWaveHeight*oceanWave(direction,phase);
}

float mappedSurfaceElevation(vec3 direction,float height,float phase,float water){
    if(water<=.5)return terrainRelief*height;
    return terrainRelief*height+water*smoothstep(.5,.96,water)*waterWaveHeight*oceanWave(direction,phase);
}

vec3 planetSurface(vec3 direction, float height, float phase) {
    return direction*(1.0+surfaceElevation(direction,height,phase,false));
}

float seabedElevation(vec3 direction,float height,float radiusMetres){
    float elevation=terrainRelief*(earthMapped?height:max(height,seaLevel));
    return elevation-liquidDepthMetres(direction,height,radiusMetres)/radiusMetres;
}
)";
    return source.c_str();
}
const char* PlanetTerrain::SurfaceDetailShaderFunctions(){
    static const std::string source=std::string(PlanetWeather::SurfaceShaderFunctions())+R"(
uniform float groundClearanceMetres;
uniform vec3 explorerBootA;
uniform vec3 explorerBootB;
uniform int suitShadowLevel;
uniform vec4 suitShadowSegments[20];
// Contact patches fade independently with each sole's clearance.
float explorerShadow(vec3 position,vec3 up,vec3 light){
    if(suitShadowLevel<0)return 1.0;
    vec3 a=position*149597870700.0-explorerBootA;
    vec3 b=position*149597870700.0-explorerBootB;
    vec3 p=(a+b)*.5;
    if(dot(p,p)>256.)return 1.0;
    float contact=1.-smoothstep(.05,.29,min(length(a),length(b)));
    float visibility=1.-.52*contact;
    float elevation=dot(light,up);
    if(suitShadowLevel==0 || elevation<=0.)return visibility;
    if(suitShadowLevel==2){
        // Project posed capsules perpendicular to incoming light. Union their
        // silhouettes so overlapping limbs never darken the same pixel twice.
        float coverage=0.;
        for(int i=0;i<20;i+=2){
            vec3 start=suitShadowSegments[i].xyz-position*149597870700.0;
            vec3 axis=suitShadowSegments[i+1].xyz-suitShadowSegments[i].xyz;
            vec3 span=axis-light*dot(axis,light);
            float t=clamp(-dot(start,span)/max(dot(span,span),1e-7),0.,1.);
            vec3 delta=start+axis*t;
            float depth=dot(delta,light);
            float radius=suitShadowSegments[i].w;
            float blur=.018+.006*max(depth,0.);
            float edge=length(delta-depth*light)-radius;
            coverage=max(coverage,smoothstep(-radius,0.,depth)*(1.-smoothstep(-blur,blur,edge)));
        }
        return visibility*(1.-.49*coverage*smoothstep(.0,.19,elevation));
    }
    vec3 projection=(up*elevation-light)/max(elevation,.21);
    p-=up*dot(p,up)+projection*max(0.,-dot(p,up));
    vec3 end=projection*1.73;
    vec3 closest=end*clamp(dot(p,end)/max(dot(end,end),.001),0.,1.);
    float shade=(1.-smoothstep(.15,.49,length(p-closest)))*smoothstep(.0,.19,elevation);
    return (1.-.49*shade)*visibility;
}
vec3 terrainNormal(vec3 point,vec3 radial){
    vec3 slope=cross(dFdx(point),dFdy(point));
    float magnitude=length(slope);
    if(magnitude<1e-12)return radial;
    slope/=magnitude;
    return dot(slope,radial)<0.0?-slope:slope;
}
// Analytic XYZ slope and value from the same eight samples. Differentiating
// the filtered height in screen space would also differentiate LOD fades.
vec4 groundField(vec3 p){
    vec3 a=mod(floor(p),256.0),b=mod(a+1.0,256.0),f=fract(p);
    vec3 t=f*f*(3.0-2.0*f);
    vec4 lo=vec4(terrainHash(a),terrainHash(vec3(b.x,a.yz)),
                 terrainHash(vec3(a.x,b.y,a.z)),terrainHash(vec3(b.xy,a.z)));
    vec4 hi=vec4(terrainHash(vec3(a.xy,b.z)),terrainHash(vec3(b.x,a.y,b.z)),
                 terrainHash(vec3(a.x,b.yz)),terrainHash(b));
    vec4 plane=mix(lo,hi,t.z);
    vec2 row=mix(plane.xz,plane.yw,t.x);
    vec4 dz=hi-lo;
    vec2 rise=mix(dz.xz,dz.yw,t.x);
    vec3 slope=vec3(mix(plane.y-plane.x,plane.w-plane.z,t.y),row.y-row.x,mix(rise.x,rise.y,t.y));
    return vec4(slope*6.0*f*(1.0-f),mix(row.x,row.y,t.y));
}
float groundNoise(vec3 p){return groundField(p).w;}
// Frequencies are multiples of 1/16 so the 256-cell field repeats exactly
// when the planet-fixed texture origin wraps at 4096 metres.
vec4 groundLayer(vec3 p,float frequency,float footprint,vec3 offset){
    float weight=1.0-smoothstep(.24,.62,footprint*frequency);
    if(weight<=0.0)return vec4(0);
    vec4 layer=groundField(p*frequency+offset);
    return vec4(layer.xyz*frequency,layer.w-.5)*weight;
}
// Clip both the original surface and overlapping interior faces. A small
// overlap covers the chord error of the wall mesh.
void clipCavities(vec3 delta,int index){
    if(!patchDrawing || cavityCount==0 || any(lessThan(delta,cavityMin)) || any(greaterThan(delta,cavityMax)))return;
    for(int i=0;i<cavityCount;++i){
        if(i==index)continue;
        vec4 cut=cavities[i];
        vec3 d=delta-cut.xyz;
        if(dot(d,d)<.985*cut.w*cut.w)discard;
    }
}
vec4 cavityWall(int index,vec3 delta,vec3 relative,vec3 fieldPoint,vec3 radial,
                mat3 frame,vec3 light,vec3 sunlight,vec3 mineral){
    float burial=dot(fieldPoint-delta,radial);
    vec3 inward=normalize(frame*(cavities[index].xyz-delta));
    if(burial<-.045 || dot(inward,relative)>0.0)discard;
    vec3 p=patchTextureOrigin+delta;
    float pixel=max(length(dFdx(p)),length(dFdy(p)));
    float seam=groundLayer(p,.5,pixel,vec3(7,11,2)).w;
    vec4 grain=groundLayer(p,3.0,pixel,vec3(3,8,12));
    float h=patchAnchorElevation*patchRadiusMetres+dot(patchCenter,delta);
    float bed=.5+.5*sin(h*5.7+seam*4.3+sin(.93*h));
    mineral*=max(.26,.74+.29*bed+.48*seam+.72*grain.w);
    float sky=exp(-.46*max(0.0,burial))*max(0.0,dot(normalize(frame*radial),light));
    float direct=max(0.0,dot(inward,light));
    float cameraDistance=length(relative)*149597870700.0;
    float lamp=.52/(1.0+.085*cameraDistance*cameraDistance);
    return vec4(mineral*(vec3(.032+lamp)+sunlight*sky*(.28+.72*direct)),0);
}
vec2 groundMicrostructure(vec3 p,float footprint,float clearance,out vec3 slope){
    slope=vec3(0);
    float nearWeight=1.0-smoothstep(18.0,25.0,clearance);
    if(nearWeight<=0.0 || footprint>=.10)return vec2(0);
    // Rotate the fine lattice away from the larger rock layers. The matrix
    // has orthogonal columns of length three and preserves the wrap period.
    const mat3 frame=mat3(2,-2,1, 1,2,2, -2,-1,2);
    vec3 q=frame*p;
    vec4 grit=groundLayer(q,2.625,3.0*footprint,vec3(29,7,61));
    vec4 sand=groundLayer(q,10.75,3.0*footprint,vec3(4,57,18));
    vec4 dust=groundLayer(q,21.125,3.0*footprint,vec3(19,3,35));
    vec4 relief=(.013*grit+.0045*sand+.0012*dust)*nearWeight;
    slope=transpose(frame)*relief.xyz;
    return vec2(relief.w,(.29*grit.w+.25*sand.w+.14*dust.w)*nearWeight);
}
vec2 groundMicrostructure(vec3 p,float footprint,float clearance){
    vec3 slope;
    return groundMicrostructure(p,footprint,clearance,slope);
}
void groundDetail(inout vec3 material,inout vec3 normal,vec3 delta,float water,float cameraDistance,float phase){
    if(!patchDrawing)return;
    vec3 dx=dFdx(delta),dy=dFdy(delta);
    if(cameraDistance>=100.0)return;
    float fade=1.0-smoothstep(80.0,100.0,cameraDistance);
    vec3 p=patchTextureOrigin+delta;
    float footprint=max(length(dx),length(dy));
    if(water>.5 && weatherParameters.w>0.0){
        normal=normalize(normal-weatherWaveGradient(p,normal,true)*fade);
        return;
    }
    vec4 strata=groundLayer(p,.25,footprint,vec3(0));
    vec4 stones=groundLayer(p,2.0,footprint,vec3(0));
    vec4 grain=groundLayer(p,16.0,footprint,vec3(0));
    vec3 fineSlope;
    vec2 micro=groundMicrostructure(p,footprint,groundClearanceMetres,fineSlope);
    vec3 chroma=material/max(max(material.r,material.g),max(material.b,.025));
    float turf=smoothstep(.04,.32,chroma.g-max(chroma.r,chroma.b));
    float oxide=smoothstep(.21,.56,chroma.r-chroma.g);
    // Rounded clasts break through the soil. Grass softens the bedrock
    // relief while preserving the tighter clumps in the top layer.
    float clast=clamp((stones.w+.08)*3.0,0.0,1.0);
    float rise=clast*(1.0-clast)*18.0;
    vec3 gradient=(.11*strata.xyz+(.022+.014*rise)*stones.xyz)*(1.0-.63*turf);
    gradient+=.005*grain.xyz+fineSlope;
    float variation=.95+.20*strata.w+.23*stones.w+.08*grain.w+micro.y;
    variation+=.09*(smoothstep(-.08,.253,stones.w)-.5);
    // Fine wind ripples in iron-rich dust, broken up by larger deposits.
    if(oxide>0.0 && footprint<.25){
        const vec3 k=vec3(1.75,.4375,2.625);
        float ripple=6.2831853*fract(dot(p,k))+4.0*strata.w+1.25*stones.w;
        float strength=oxide*(1.0-smoothstep(.06,.19,footprint))*(.6-.8*stones.w);
        gradient+=strength*.005*cos(ripple)*(6.2831853*k+4.0*strata.xyz+1.25*stones.xyz);
        variation+=strength*.057*sin(ripple);
    }
    gradient*=1.0-water;
    if(water>.5){
        vec3 a=vec3(.7,.1,.5)*2.0,b=vec3(-.3,.2,.8)*5.0;
        gradient=.025*(a*cos(dot(p,a)+phase)+.4*b*cos(dot(p,b)-phase));
    }
    gradient-=normal*dot(normal,gradient);
    normal=normalize(normal-gradient*fade);
    vec3 tint=vec3(variation)+turf*vec3(.12,-.045,.085)*(strata.w+stones.w);
    material*=mix(vec3(1),tint,fade*(1.0-water));
}
)";
    return source.c_str();
}
