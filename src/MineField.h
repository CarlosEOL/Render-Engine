#pragma once
#include "FleetVariants.h"
#include "AstronautMesh.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace MineField {
inline constexpr const char* names[]={"Iron","Nickel","Water ice"};
inline constexpr double range=160.;
inline constexpr unsigned Capacity(unsigned variant){
    return Multiplayer::MineralCapacity(variant);
}

struct Rock {
    glm::dvec3 position{};
    float radius=1;
    int material=0;
    unsigned remaining=0;
    glm::mat3 axes{1};
    double partial=0;
};

namespace Detail {
using V=glm::vec3;
inline constexpr V shape[]={{1.f,.86f,.916f},{.873f,1.f,.894f},{.924f,.815f,1.f}};
inline std::uint32_t Hash(std::uint32_t x){
    x^=x>>16;x*=0x7feb352du;
    x^=x>>15;x*=0x846ca68bu;
    return x^(x>>16);
}
inline float Noise(V p){
    const auto base=glm::floor(p);
    const auto cell=glm::ivec3(base);
    const auto key=cell.x*0x9e3779b1u+cell.y*0x85ebca77u+cell.z*0x27d4eb2du;
    const V f=p-base,t=f*f*(3.f-2.f*f);
    auto row=[&](unsigned y,unsigned z){
        const auto h=key+y*0x85ebca77u+z*0x27d4eb2du;
        return glm::mix(float(Hash(h)>>8),float(Hash(h+0x9e3779b1u)>>8),t.x);
    };
    return glm::mix(glm::mix(row(0,0),row(1,0),t.y),glm::mix(row(0,1),row(1,1),t.y),t.z)/8388608.f-1.f;
}

struct Sample {V direction,position;float seam,shade;};
inline Sample Surface(V n,int kind){
    const V p=n+V(.73f,2.51f,-.86f)*float(kind+1);
    const float mass=Noise(p*2.06f), fractures=Noise(p*5.7f), gravel=Noise(p*18.f);
    // An eroded impact basin with a raised rim on each ore type. Sample
    // noise in 3D so neither relief nor ore veins have a longitude seam.
    const V basins[]={{.57f,.25f,.78f},{-.4f,.8f,.43f},{.72f,-.65f,-.23f}};
    const float d=glm::distance(n,basins[kind])+.042f*gravel;
    const float bowl=.155f*(1.f-glm::smoothstep(.07f,.37f,d));
    const float rim=.063f*(1.f-glm::smoothstep(.0f,.082f,std::abs(d-.38f)));
    const float r=.875f+.138f*mass-.106f*std::abs(fractures)+.034f*gravel+rim-bowl;
    const float seam=Noise(p*2.74f+V(1.84f,.2f,.6f))+.145f*fractures+.052f*gravel;
    const float shade=.97f+.26f*mass+.19f*gravel-.15f*std::abs(fractures)-1.9f*bowl;
    return {n,n*shape[kind]*std::min(1.f,r),seam,shade};
}

struct Mesh {
    std::vector<AstronautMesh::Vertex>& out;
    int kind;
    void Face(const Sample& a,const Sample& b,const Sample& c){
        constexpr V matrix[]={{.218f,.112f,.078f},{.134f,.178f,.164f},{.282f,.429f,.598f}};
        constexpr V ore[]={{.657f,.255f,.087f},{.704f,.784f,.653f},{.672f,.925f,.99f}};
        constexpr V glow[]={{.94f,.195f,.032f},{.264f,.887f,.46f},{.105f,.702f,1.f}};
        const V normal=glm::normalize(glm::cross(b.position-a.position,c.position-a.position));
        auto point=[&](const Sample& p,bool vein,int finish){
            const float mineral=1.f-glm::smoothstep(.025f,.135f,std::abs(p.seam));
            const V color=vein?glow[kind]:glm::mix(matrix[kind],ore[kind],mineral);
            out.push_back({p.position,normal,color*p.shade,0,float(finish)});
        };
        auto emit=[&](const Sample* poly,int count,bool vein){
            if(count<3)return;
            float minSeam=1.f;
            for(int i=0;i<count;++i)minSeam=std::min(minSeam,std::abs(poly[i].seam));
            const int finish=vein?AstronautMesh::Lamp:
                (kind!=2 && minSeam<.103f)?AstronautMesh::Metal:AstronautMesh::Matte;
            for(int i=2;i<count;++i){
                const auto area=glm::cross(poly[i-1].position-poly[0].position,poly[i].position-poly[0].position);
                if(glm::dot(area,normal)<1.e-10f)continue;
                point(poly[0],vein,finish);point(poly[i-1],vein,finish);point(poly[i],vein,finish);
            }
        };
        // Split the face at both boundaries of the mineral seam. The bands
        // have real edges, without a second coplanar shell or depth fighting.
        Sample poly[6]={a,b,c};
        int count=3;
        for(float limit:{-.022f,.022f}){
            Sample left[6],right[6];
            int nl=0,nr=0;
            for(int i=0;i<count;++i){
                const auto& u=poly[i];
                const auto& v=poly[(i+1)%count];
                if(u.seam<=limit)left[nl++]=u;
                else right[nr++]=u;
                if((u.seam<=limit)==(v.seam<=limit))continue;
                const float t=(limit-u.seam)/(v.seam-u.seam);
                const Sample cut={{},glm::mix(u.position,v.position,t),limit,glm::mix(u.shade,v.shade,t)};
                left[nl++]=right[nr++]=cut;
            }
            emit(left,nl,limit>0);
            if(nr<3)return;
            count=nr;
            std::copy_n(right,count,poly);
        }
        emit(poly,count,false);
    }
    void Split(Sample a,Sample b,Sample c,int depth){
        if(depth==0){Face(a,b,c);return;}
        auto mid=[&](const Sample& p,const Sample& q){return Surface(glm::normalize(p.direction+q.direction),kind);};
        const auto ab=mid(a,b),bc=mid(b,c),ca=mid(c,a);
        Split(a,ab,ca,depth-1);Split(ab,b,bc,depth-1);
        Split(ca,bc,c,depth-1);Split(ab,bc,ca,depth-1);
    }
};
} // namespace Detail

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int material,bool detailed){
    if(material<0 || material>=3)return;
    Detail::Mesh mesh{batch,material};
    for(float x:{-1.f,1.f})for(float y:{-1.f,1.f})for(float z:{-1.f,1.f}){
        auto a=Detail::Surface({x,0,0},material),b=Detail::Surface({0,y,0},material);
        if(x*y*z<0)std::swap(a,b);
        mesh.Split(a,b,Detail::Surface({0,0,z},material),detailed?5:3);
    }
}

// A client can describe where it surveyed, never the yield or material.
struct SurveyPose {
    glm::dvec3 position{};
    glm::mat3 axes{1};
    bool operator==(const SurveyPose&)const=default;
};

// Only the surveying pilot needs the remaining stock. Repeat the full
// cluster briefly so a lost final packet cannot leave an exhausted target.
struct Stock {
    SurveyPose source{};
    int system=-1,body=-1;
    std::array<unsigned,9> remaining{};
};

struct Field {
    std::vector<Rock> rocks;
    int system=-1,body=-1;
    const SurveyPose& Source()const{return source;}
    Stock Snapshot()const{
        Stock stock{source,system,body};
        if(rocks.size()==stock.remaining.size())
            for(size_t i=0;i<rocks.size();++i)stock.remaining[i]=rocks[i].remaining;
        return stock;
    }
    void Apply(const Stock& stock){
        if(system!=stock.system || body!=stock.body || source!=stock.source ||
           rocks.size()!=stock.remaining.size())return;
        for(size_t i=0;i<rocks.size();++i)rocks[i].remaining=stock.remaining[i];
    }
    // Survey coordinates are rotating body-frame metres. Repeated surveys
    // of the current cluster retain exhausted rocks and fractional progress.
    void Survey(int nextSystem,int nextBody,glm::dvec3 shipPosition,glm::dmat3 heading){
        if(nextBody<0 || !std::isfinite(glm::length(shipPosition)))return;
        if(nextSystem==system && nextBody==body && !rocks.empty()){
            if(glm::distance(shipPosition,source.position)<220.)return;
            for(const auto& r:rocks)if(glm::distance(shipPosition,r.position)<=range+r.radius)return;
        }
        source={shipPosition,glm::mat3(heading)};system=nextSystem;body=nextBody;
        std::uint32_t seed=Detail::Hash(std::uint32_t(system))^Detail::Hash(std::uint32_t(body)+741u);
        for(int i=0;i<3;++i)
            seed=Detail::Hash(seed^std::uint32_t(std::int64_t(std::floor(shipPosition[i]/256.))));
        auto random=[&](){seed=Detail::Hash(seed+0x9e3779b9u);return float(seed>>8)/16777216.f;};
        constexpr glm::dvec3 sites[]={{0,0,80},{-18,5,75},{19,-6,71},{-32,-8,98},{32,9,96},
                                    {-9,-16,101},{12,17,106},{-43,11,117},{46,-12,121}};
        static_assert(std::size(sites)==std::tuple_size_v<decltype(Stock::remaining)>);
        rocks.clear();
        const int first=int(random()*3);
        for(auto site:sites){
            Rock rock;
            const float a=random(),b=random(),c=random();
            if(!rocks.empty())site+=glm::dvec3(a-.5,b-.5,c-.5)*5.;
            rock.position=shipPosition+heading*site;
            rock.material=(first+int(rocks.size()))%3;
            rock.radius=rocks.empty()?7.f:3.5f+random()*4.f;
            rock.remaining=unsigned(7.f*rock.radius*rock.radius*rock.radius);
            auto axes=glm::rotate(glm::mat4(1),a*6.2831853f,{0,1,0});
            axes=glm::rotate(axes,b*6.2831853f,{1,0,0});
            rock.axes=glm::mat3(glm::rotate(axes,c*6.2831853f,{0,0,1}));
            rocks.push_back(rock);
        }
    }
    int Aim(glm::dvec3 position,glm::dvec3 forward,double* hitDepth=nullptr)const{
        if(hitDepth)*hitDepth=range;
        const double length=glm::length(forward);
        if(!(length>1.e-9))return -1;
        forward/=length;
        double nearest=range;
        int result=-1;
        for(int i=0;i<int(rocks.size());++i){
            const auto& rock=rocks[i];
            if(!rock.remaining || rock.material<0 || rock.material>=3 || !(rock.radius>0))continue;
            const auto offset=rock.position-position;
            const double along=glm::dot(offset,forward);
            if(along<0 || along-rock.radius>nearest)continue;
            const auto lateral=offset-along*forward;
            const double chord=double(rock.radius)*rock.radius-glm::dot(lateral,lateral);
            if(chord<0)continue;
            // The radius bounds the rock. Also test the actual displaced
            // surface so a ray through empty space beside a pit won't mine it.
            const double halfChord=std::sqrt(chord);
            const double entry=std::max(0.,along-halfChord),exit=std::min(nearest,along+halfChord);
            if(entry>exit)continue;
            const auto inverse=glm::transpose(glm::dmat3(rock.axes))/double(rock.radius);
            const auto localStart=inverse*(entry*forward-offset);
            const auto step=inverse*forward*((exit-entry)/24.);
            auto inside=[&](double sample){
                const glm::vec3 p(localStart+step*sample);
                const auto n=p/Detail::shape[rock.material];
                if(glm::dot(n,n)<=.20f)return true;
                const auto q=Detail::Surface(glm::normalize(n),rock.material).position;
                return glm::dot(p,p)<=glm::dot(q,q);
            };
            for(int j=0;j<=24;++j){
                if(!inside(j))continue;
                // Refine just the first crossing. A coarse step can place
                // the illuminated contact up to half a metre inside the mesh.
                double high=j,low=std::max(0,j-1);
                for(int k=0;j>0 && k<6;++k){
                    const double mid=(low+high)*.5;
                    if(inside(mid))high=mid;
                    else low=mid;
                }
                nearest=entry+(exit-entry)*(high/24.);
                result=i;
                break;
            }
        }
        if(hitDepth)*hitDepth=nearest;
        return result;
    }
    bool Extract(int index,unsigned variant,float dt,std::array<unsigned,3>& minerals){
        if(index<0 || index>=int(rocks.size()) || !(dt>0) || !std::isfinite(dt))return false;
        auto& rock=rocks[index];
        const auto used=std::uint64_t(minerals[0])+minerals[1]+minerals[2];
        if(!rock.remaining || used>=Capacity(variant) || rock.material<0 || rock.material>=3)return false;
        const auto limit=std::min(rock.remaining,unsigned(Capacity(variant)-used));
        const double rate=variant==Multiplayer::MantaHull?150.:variant==Multiplayer::SundiverHull?85.:variant==4?100.:50.;
        const double amount=std::min(double(limit),rock.partial+double(dt)*rate);
        const unsigned kg=unsigned(amount+1.e-7);
        rock.partial=std::max(0.,amount-kg);
        rock.remaining-=kg;
        minerals[rock.material]+=kg;
        return true;
    }
private:
    SurveyPose source{};
};
} // namespace MineField
