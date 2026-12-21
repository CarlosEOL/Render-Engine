#pragma once

#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <unordered_map>
#include <vector>

// Planet-fixed metres throughout. Subtract the union of the same volumes
// for walking, tool hits, vegetation, camera collision and terrain shading.
namespace EarthExcavation {
using V=glm::dvec3;
// Match the navigation system IDs, including -2 for Solar and 0 for Gargantua.
struct Body {
    int system=0,body=-1;
    bool operator==(const Body&) const = default;
};
inline constexpr Body earthBody{-2,2};
struct Cut { V centre; double radius; };
struct Cell {
    int x,y,z;
    bool operator==(Cell b) const {return x==b.x && y==b.y && z==b.z;}
};
struct Hash {
    std::size_t operator()(Cell k) const {
        return unsigned(k.x)*73856093u ^ unsigned(k.y)*19349663u ^ unsigned(k.z)*83492791u;
    }
};
inline Cell Bucket(V p){
    glm::ivec3 k(glm::floor(p/8.));
    return {k.x,k.y,k.z};
}
template<class Fn> void EachCell(V lo,V hi,Fn fn){
    const auto a=Bucket(lo),b=Bucket(hi);
    for(int x=a.x;x<=b.x;++x)
        for(int y=a.y;y<=b.y;++y)
            for(int z=a.z;z<=b.z;++z)fn(Cell{x,y,z});
}

class Field {
    std::unordered_map<Cell,std::vector<unsigned>,Hash> cells;
    unsigned revision=0;
    std::vector<Cut> cuts;
public:
    unsigned Version() const {return revision;}
    const std::vector<Cut>& Volumes() const {return cuts;}
    void Clear(){
        if(cuts.empty())return;
        cuts.clear();
        cells.clear();
        ++revision;
    }
    bool Contains(V p,double margin=0.)const{
        const auto it=cells.find(Bucket(p));
        if(it==cells.end())return false;
        for(unsigned id:it->second){
            const Cut& c=cuts[id];
            const auto d=c.centre-p;
            const double r=c.radius-margin;
            if(r>0 && glm::dot(d,d)<r*r)return true;
        }
        return false;
    }
    bool Add(V p,double r){
        // Keep the 8 m cell coordinates in range even for planets larger than Earth.
        if(!(r>.1 && r<=9.) || !(glm::length(p)<INT_MAX) ||
           Contains(p,r-.01))return false;
        const auto id=unsigned(cuts.size());
        cuts.push_back({p,r});
        EachCell(p-V(r),p+V(r),[&](Cell k){cells[k].push_back(id);});
        ++revision;
        return true;
    }
    // Find the bottom of the connected void at this height. If a roof
    // separates the probe from a deeper gallery, stay on top of the roof.
    double Floor(V up,double surface,double probe) const {
        double h=std::min(surface,probe);
        bool inside=false;
        for(;;){
            const auto it=cells.find(Bucket(up*h));
            if(it==cells.end())break;
            double below=h;
            for(unsigned id:it->second){
                const Cut& c=cuts[id];
                const auto d=c.centre-up*h;
                const double s=glm::dot(d,up);
                const double chord=c.radius*c.radius-glm::dot(d,d)+s*s;
                if(chord<=0)continue;
                const double half=std::sqrt(chord);
                if(s+half>1.e-6 && s-half<-.00001)below=std::min(below,h+s-half);
            }
            if(below==h)break;
            inside=true;
            h=below;
        }
        return inside?h:surface;
    }
    template<class Ground>
    double Trace(V origin,V step,Ground surface,double margin=0.)const{
        const double length=glm::length(step);
        if(!(length>0.))return 1.;
        if(!std::isfinite(length) || length>10000.)return 0.;
        const auto solid=[&](double f){
            const auto p=origin+f*step;
            const double r=glm::length(p);
            return r<=.01 || (!Contains(p,margin) && r<surface(p/r)+margin);
        };
        const int n=std::max(1,int(std::ceil(length/.12)));
        double low=0.;
        for(int i=1;i<=n;++i){
            double high=double(i)/n;
            if(!solid(high)){low=high;continue;}
            for(int j=0;j<9;++j){
                double mid=(low+high)*.5;
                if(solid(mid))high=mid;else low=mid;
            }
            return low;
        }
        return 1.;
    }
};
// Keep one neighbourhood resident. At most 32 natural and 64 player
// volumes can intersect it. The shader and the collider see the same list.
inline constexpr unsigned maxCuts=96;
class Terrain {
    Field active;
    Body current;
    struct Edit { Body owner; Cut cut; };
    std::vector<Edit> mined;
    V anchor{0};
    bool multiplayer=false;

    // Project a sparse 3D lattice onto the globe, without a polar seam.
    // The thin radial shell leaves at least 300 m between sites.
    template<class Height>
    void Generate(V up,double radius,Height height){
        constexpr double pitch=480.;
        const glm::ivec3 home(glm::round(up*(radius/pitch)));
        for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j)for(int k=-1;k<=1;++k){
            const auto key=home+glm::ivec3(i,j,k);
            const auto site=V(key)*pitch;
            if(std::abs(glm::length(site)-radius)>168.)continue;
            const V n=glm::normalize(site);
            if(glm::distance(up,n)*radius>148. || std::abs(n.y)>.95)continue;
            const double level=height(n);
            if(level<80. || level>4900.)continue;
            const auto seed=Hash{}({key.x,key.y,key.z});
            const int type=int(seed%3u);
            const double angle=double((seed>>4)&1023u)*.00613592315154;
            const V north=glm::normalize(glm::cross(n,V(0,1,0)));
            const V run=north*std::cos(angle)+glm::cross(n,north)*std::sin(angle);
            const V side=glm::cross(run,n);
            const V mouth=n*(radius+level);
            if(std::abs(height(glm::normalize(mouth+run*32.))-level)>14.)continue;
            // Keep the floor continuous as the bore widens. Cut a walkable
            // ramp from daylight down into a tube, fork or vaulted chamber.
            for(int t=0;t<21;++t){
                const double width=2.45+.24*std::sin(.54*t+angle);
                const double bend=(type==0?4.4:1.65)*std::sin(.26*t);
                const V floor=mouth+run*(1.55*t)+side*bend-n*(.25+.43*t);
                active.Add(floor+n*width,width);
                if(type==1 && t==11){
                    for(int b=1;b<=10;++b)
                        active.Add(floor+side*(1.54*b)+run*(.21*b)+n*(2.3-.18*b),2.3);
                }
                if(type==2 && t==19){
                    active.Add(floor+n*4.8,5.);
                    active.Add(floor+side*4.+n*3.5,3.6);
                    active.Add(floor-side*5.+n*3.1,3.15);
                }
            }
            return;
        }
    }
public:
    const Field& Local(Body id)const{
        static const Field empty;
        return id==current?active:empty;
    }
    void Deactivate(){
        active.Clear();
        current={};
        anchor={};
    }
    void SetMultiplayer(bool online){
        if(online==multiplayer)return;
        Deactivate();
        multiplayer=online;
    }
    template<class Height>
    void Prepare(Body id,V up,double datum,double elevation,bool online,Height height){
        const V p=up*(datum+elevation);
        SetMultiplayer(online);
        if(id.body<0){Deactivate();return;}
        if(id==current && glm::distance(p,anchor)<16.)return;
        current=id;
        anchor=p;
        active.Clear();
        if(id==earthBody)Generate(up,datum,height);
        if(!online)for(const auto& [owner,c]:mined)
            if(owner==id && glm::distance(c.centre,anchor)<=60.)active.Add(c.centre,c.radius);
    }
    bool Mine(Body id,V centre){
        if(multiplayer || id.body<0 || id!=current || mined.size()>=4096 || glm::distance(centre,anchor)>60.)return false;
        unsigned neighbours=0;
        for(const auto& [owner,c]:mined)
            if(owner==id && glm::distance(c.centre,centre)<=120. && ++neighbours>=64)return false;
        constexpr double radius=1.55;
        if(!active.Add(centre,radius))return false;
        mined.push_back({id,{centre,radius}});
        return true;
    }
};
inline Terrain& World(){static Terrain world;return world;}
inline const Field& Local(Body id){return World().Local(id);}
}
