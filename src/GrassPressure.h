#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// Transient tracks live in the rotating planet frame (metres). Keep the
// contact shapes, not the generated plants, so turning the camera or
// regenerating a vegetation tile does not erase the tracks.
class GrassPressure {
    using V=glm::dvec3;
    using M=glm::dmat3;
    struct Box {
        int body;
        V center,half;
        M axes;
        double time;
    };
    static constexpr double hold=.55,recovery=1.45;
    static constexpr int side=16;
    std::vector<Box> pending,tracks;
    std::array<std::vector<unsigned>,side*side> bins;
    V origin{};
    int system=0,body=-1,u=0,v=2;
    double now=0;
    int cell(double x) const {return std::clamp(int(std::floor(x/16.))+side/2,0,side-1);}
public:
    void Begin(int id,double seconds){
        if(id!=system || seconds<now)tracks.clear();
        system=id;now=seconds;
        pending.clear();
    }
    void Add(int planet,V center,M axes,V half){
        if(planet>=0 && glm::all(glm::greaterThan(half,V(0))))
            pending.push_back({planet,center,half,axes,now});
    }
    void Prepare(int planet,V camera){
        if(planet!=body){tracks.clear();body=planet;}
        for(auto& bin:bins)bin.clear();
        origin=camera;
        const V radial=glm::abs(camera);
        const int up=radial.x>radial.y?(radial.x>radial.z?0:2):(radial.y>radial.z?1:2);
        u=(up+1)%3;v=(up+2)%3;
        // Coalesce overlapping stamps within a 50 ms window. A contact
        // lasting only a single frame still leaves a full recovery trail.
        std::erase_if(tracks,[&](const Box& b){return now-b.time>=hold+recovery;});
        for(const auto& box:pending){
            if(box.body!=planet || glm::length(box.center-camera)>105.+glm::length(box.half))continue;
            auto match=std::find_if(tracks.rbegin(),tracks.rend(),[&](const Box& old){
                if(old.half!=box.half || old.axes!=box.axes)return false;
                if(old.center==box.center)return true;
                return std::floor(old.time*20)==std::floor(now*20) &&
                       glm::length(old.center-box.center)<.06;
            });
            if(match!=tracks.rend()){
                *match=box;
            }else tracks.push_back(box);
        }
        if(tracks.size()>2048)tracks.erase(tracks.begin(),tracks.end()-2048);
        // Bin by the two least radial axes. The padding includes the tallest
        // kelp canopy. The exact oriented box test follows per nearby root.
        for(unsigned i=0;i<tracks.size();++i){
            const auto& b=tracks[i];
            const V extent=glm::abs(b.axes[0])*b.half.x+glm::abs(b.axes[1])*b.half.y+
                           glm::abs(b.axes[2])*b.half.z+V(10);
            const V lo=b.center-origin-extent,hi=b.center-origin+extent;
            for(int y=cell(lo[v]);y<=cell(hi[v]);++y)
                for(int x=cell(lo[u]);x<=cell(hi[u]);++x)bins[y*side+x].push_back(i);
        }
    }
    glm::vec2 Sample(V root,const M& frame,double height,double radius) const {
        if(tracks.empty() || height<=0)return {};
        const V p=root-origin;
        double best=0;
        glm::dvec2 lean(0);
        for(unsigned i:bins[cell(p[v])*side+cell(p[u])]){
            const auto& box=tracks[i];
            const double fade=1.-glm::smoothstep(hold,hold+recovery,now-box.time);
            if(fade<=best)continue;
            const V delta=root-box.center,up=frame[1];
            const M inv=glm::transpose(box.axes);
            const V axis=inv*up,base=inv*delta;
            const double reach=glm::dot(glm::abs(axis),box.half),depth=-glm::dot(delta,up);
            if(depth-reach>=height || depth+reach<-.015)continue;
            // Clip the upright stalk against the box, widening only across
            // the stalk. A passing hull above the blades must leave no track.
            double lo=0,hi=height;
            for(int k=0;k<3;++k){
                const double r=box.half[k]+radius*std::sqrt(std::max(0.,1.-axis[k]*axis[k]));
                if(std::abs(axis[k])<1.e-7){
                    if(std::abs(base[k])>r){hi=-1;break;}
                }else{
                    const double a=(-r-base[k])/axis[k],b=(r-base[k])/axis[k];
                    lo=std::max(lo,std::min(a,b));hi=std::min(hi,std::max(a,b));
                }
            }
            if(hi<lo)continue;
            const V contact=base+axis*lo;
            const V gap=box.axes*(contact-glm::clamp(contact,-box.half,box.half));
            const double edge=glm::length(gap);
            const double weight=fade*(1.-glm::smoothstep(.08,.98,lo/height))*
                (1.-glm::smoothstep(0.,std::max(.001,radius),edge));
            if(weight<=best)continue;
            const auto out=edge>.001?gap:delta;
            glm::dvec2 direction(glm::dot(out,frame[0]),glm::dot(out,frame[2]));
            const double len=glm::length(direction);
            lean=weight*(len>.001?direction/len:glm::dvec2(0,1));
            best=weight;
        }
        return glm::vec2(lean);
    }
};
