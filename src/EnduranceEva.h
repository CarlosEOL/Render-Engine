#pragma once
#include "EnduranceModel.h"

// All coordinates are metres in TargetRotation(9)'s rotating frame. The suit
// handles stride and lift. Magnetic boots keep lateral travel on the access deck.
struct EnduranceEva {
    bool active=false;
    static glm::vec3 Up(){return {0,0,1};}
    static glm::vec3 Forward(){return -EnduranceModel::ModuleAxis(EnduranceModel::accessModule);}
    static glm::vec3 Hatch(){return ToStation(EnduranceModel::accessHatch);}

    void Begin(){
        active=true;
        deck=glm::vec2(EnduranceModel::accessHatch)+glm::vec2(6.8f,0);
    }
    void BeginAtHatch(){
        active=true;
        deck=glm::vec2(EnduranceModel::accessHatch)+glm::vec2(.95f,0);
    }
    glm::vec3 Feet()const{return ToStation({deck,Floor({0,0,0})});}
    bool AtHatch()const{
        return active && glm::distance(deck,glm::vec2(EnduranceModel::accessHatch))<=1.35f;
    }
    static bool CanBoard(glm::vec3 eye){
        const auto offset=eye-Hatch();
        return offset.z>=0 && glm::dot(offset,offset)<=16.f;
    }
    glm::vec3 Move(glm::vec3 delta){
        if(!active)return {};
        // Leave room for a planted boot even at the chamfered corners.
        const glm::vec2 limit(4.8f,3.12f);
        const auto target=deck+Planar(delta);
        deck=glm::clamp(target,-limit,limit);
        // Apply only the rejected travel. Differencing two positions on the
        // rotating ring introduces enough roundoff to cancel a short stride.
        const auto correction=deck-target;
        return delta-Forward()*correction.x+Tangent()*correction.y;
    }
    float Floor(glm::vec3 offset)const{
        const glm::vec2 p=deck+Planar(offset);
        // The sole bridges adjacent radiator blades. Use their crest height,
        // with a short transition across the raised perimeter and crew hatch.
        const auto pad=[](glm::vec2 p,glm::vec2 halfSize){
            const auto d=glm::abs(p)-halfSize;
            return 1.f-glm::smoothstep(0.f,.24f,glm::max(d.x,d.y));
        };
        float height=3.9f+.255f*pad(p,{3.92f,2.99f});
        height=glm::max(height,3.9f+.31f*pad(p+glm::vec2(.15f,0),{3.45f,2.62f}));
        height=glm::max(height,3.9f+.23f*pad(p-glm::vec2(4.65f,-1.65f),{.37f,.88f}));
        const auto hatch=EnduranceModel::accessHatch;
        return glm::max(height,3.9f+(hatch.z-3.9f)*pad(p-glm::vec2(hatch),{.63f,.98f}));
    }

    static bool Contact(glm::vec3 p,float radius=.3f){return Clearance(p)<=radius;}
    static glm::vec3 Clip(glm::vec3 from,glm::vec3 to,float radius=.3f){
        // Sweep a sphere by conservative advancement to catch even a full
        // crossing of the hull between two frames.
        const auto delta=to-from;
        const float distance=glm::length(delta);
        if(distance<1e-6f)return from;
        const auto direction=delta/distance;
        float travel=0;
        for(int step=0;step<96;++step){
            const auto p=from+direction*travel;
            const float gap=Clearance(p)-radius;
            if(gap<.002f){
                // A camera resting on the skin must still be able to back off.
                if(Clearance(p+direction*.01f)<=gap+radius)return p;
            }
            travel+=glm::max(.01f,gap);
            if(travel>=distance)return to;
        }
        return from+direction*travel;
    }

private:
    glm::vec2 deck{};
    static glm::vec3 Tangent(){return glm::cross(Forward(),Up());}
    static glm::vec2 Planar(glm::vec3 p){return {-glm::dot(p,Forward()),glm::dot(p,Tangent())};}
    static glm::vec3 ToStation(glm::vec3 p){
        return -Forward()*(EnduranceModel::moduleRadiusMetres+p.x)+Tangent()*p.y+Up()*p.z;
    }
    static float Box(glm::vec3 p,glm::vec3 halfSize){
        const auto d=glm::abs(p)-halfSize;
        return glm::length(glm::max(d,glm::vec3(0)))+glm::min(0.f,glm::max(d.x,glm::max(d.y,d.z)));
    }
    static float Strut(glm::vec3 p,glm::vec3 a,glm::vec3 b,float radius){
        const auto axis=b-a;
        const float t=glm::clamp(glm::dot(p-a,axis)/glm::dot(axis,axis),0.f,1.f);
        return glm::length(p-a-axis*t)-radius;
    }
    static float Clearance(glm::vec3 p){
        const float distance=glm::length(p);
        if(distance>36.f)return distance-32.f;
        const float r=glm::length(glm::vec2(p));
        // Central pressure cylinder, docking lips and trussed spine.
        const float z=p.z+.55f;
        float d=glm::max(r-1.45f,std::abs(z)-3.55f);
        d=glm::min(d,glm::max(glm::max(r-2.05f,1.18f-r),std::abs(std::abs(z)-4.05f)-.5f));
        const glm::vec3 span(std::abs(p.x),std::abs(p.y),p.z+2.2f);
        d=glm::min(d,Box(span-glm::vec3(2.5f,0,0),{1.14f,2.6f,1.06f}));
        d=glm::min(d,Strut(span,{3.25f,2.2f,0},{.75f,7.f,0},.2f));
        d=glm::min(d,Box(span,{1.03f,25.f,.28f}));
        // Only the closest radial sector and adjacent link can meet the suit.
        // Fold each into its own frame so gaps in the wheel remain traversable.
        const float step=glm::two_pi<float>()/12.f;
        const float angle=std::atan2(p.y,p.x);
        const int sector=int(std::floor(angle/step));
        const auto local=[&](glm::vec3 axis){
            return glm::vec3(glm::dot(p,axis)-EnduranceModel::moduleRadiusMetres,
                             glm::dot(p,glm::cross(Up(),axis)),p.z);
        };
        const int module=(sector+12)%12;
        const auto m=local(EnduranceModel::ModuleAxis(module));
        const float bevel=(std::abs(m.x)+std::abs(m.y)-8.5f)*.70710678f;
        d=glm::min(d,glm::max(bevel,Box(m,{5.4f,3.75f,3.9f})));
        d=glm::min(d,Box(m,{3.92f,2.99f,module%3==0?4.465f:4.235f}));
        d=glm::min(d,Box(m,{5.61f,2.88f,2.8f}));
        if(module==EnduranceModel::accessModule)
            d=glm::min(d,Box(m-EnduranceModel::accessHatch+Up()*.18f,{.63f,.98f,.18f}));
        if(module==7){
            const auto mast=m-glm::vec3(-4.62f,-.62f,4.3f);
            d=glm::min(d,Strut(mast,{0,0,0},{0,0,5.35f},.18f));
            d=glm::min(d,glm::max(glm::length(glm::vec2(mast))-1.55f,std::abs(mast.z-4.2f)-.28f));
        }
        const int link=int(std::round(angle/step));
        const auto q=local({std::cos(step*link),std::sin(step*link),0});
        if(link%6==0){
            EnduranceModel::DockBraces([&](glm::vec3 a,glm::vec3 b,float radius){
                d=glm::min(d,Strut(q,a,b,radius));
            });
            return glm::min(d,glm::max(std::abs(glm::length(glm::vec2(q))-1.545f)-.205f,std::abs(q.z+2.05f)-.75f));
        }
        for(float side:{-1.f,1.f}){
            d=glm::min(d,Strut(q,{0,-4.6f,side*1.8f},{0,4.6f,side*1.8f},.37f));
            d=glm::min(d,Strut(q,{-.5f,-4.6f,side*1.8f},{-.5f,4.6f,-side*1.8f},.15f));
        }
        return glm::min(d,glm::max(glm::length(glm::vec2(q)-glm::vec2(.8f,0))-1.36f,std::abs(q.z+.15f)-2.65f));
    }
};
