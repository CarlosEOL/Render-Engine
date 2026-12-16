#pragma once
#include "EnduranceModel.h"
#include "MagneticBoots.h"
#include "SuitImpact.h"

// Metres in TargetRotation(9)'s rotating frame. Magnetic boots constrain
// walking to the access deck. A detached suit can coast around the station.
struct EnduranceEva {
    bool active=false;
    static glm::vec3 Up(){return {0,0,1};}
    static glm::vec3 Forward(){return -EnduranceModel::ModuleAxis(EnduranceModel::accessModule);}
    static glm::vec3 Hatch(){return ToStation(EnduranceModel::accessHatch);}

    void Begin(){
        active=true;
        drifting=false;
        velocity={};
        deck=glm::vec2(EnduranceModel::accessHatch)+glm::vec2(6.8f,0);
    }
    void BeginAtHatch(){
        Begin();
        deck=glm::vec2(EnduranceModel::accessHatch)+glm::vec2(.95f,0);
    }
    bool Drifting()const{return active && drifting;}
    float Height()const{return Drifting()?pelvis:Floor({})+bootHeight;}
    glm::vec3 Velocity()const{return Drifting()?velocity:glm::vec3(0);}
    glm::vec3 Feet()const{return ToStation({deck,Drifting()?pelvis-bootHeight:Floor({})});}
    bool AtHatch()const{
        return active && glm::distance(deck,glm::vec2(EnduranceModel::accessHatch))<=1.35f &&
               (!drifting || std::abs(pelvis-Floor({})-bootHeight)<.45f);
    }
    static bool CanBoard(glm::vec3 eye){
        const auto offset=eye-Hatch();
        return offset.z>=0 && glm::dot(offset,offset)<=16.f;
    }
    glm::vec3 Move(glm::vec3 delta){
        if(!active || drifting)return {};
        // Leave room for a planted boot even at the chamfered corners.
        const auto target=deck+Planar(delta);
        deck=glm::clamp(target,-deckLimit,deckLimit);
        // Apply only the rejected travel. Differencing two positions on the
        // rotating ring introduces enough roundoff to cancel a short stride.
        const auto correction=deck-target;
        return delta-Forward()*correction.x+Tangent()*correction.y;
    }
    void Fly(glm::vec3 drive,bool run,float seconds,float height,glm::vec3 initialVelocity,
             SuitImpact::Contact* impact=nullptr,glm::vec3 suitUp=Up(),bool boots=true){
        const float dt=glm::clamp(seconds,0.f,.1f);
        const bool thrust=glm::dot(drive,drive)>1.e-8f;
        if(!active || dt<=0 || (!drifting && !thrust && boots))return;
        if(!drifting){
            pelvis=glm::max(height,Floor({})+bootHeight);
            velocity=initialVelocity;
            drifting=true;
        }
        const auto before=velocity;
        if(thrust){
            velocity+=drive*((run?5.f:2.5f)*dt);
            const float limit=glm::max(run?3.6f:1.6f,glm::length(before));
            velocity*=limit/glm::max(limit,glm::length(velocity));
        }
        auto travel=(before+velocity)*(.5f*dt);
        const auto start=ToStation({deck,pelvis});
        const auto aboveDeck=[&](glm::vec3 delta){
            return pelvis>3.9f && glm::all(glm::lessThanEqual(glm::abs(deck+Planar(delta)),deckLimit));
        };
        // Sweep the helmet, torso and boots. Over the walkable deck use
        // the same detailed sole height as walking, not the coarse hull box.
        for(float z:{.62f,.03f,-.55f}){
            if(z<0 && aboveDeck(travel))break;
            const auto from=start+suitUp*z;
            const auto hit=Clip(from,from+travel,.33f);
            if(glm::distance(hit,from+travel)<1.e-5f)continue;
            travel=hit-from;
            glm::vec3 normal;
            for(int i=0;i<3;++i){
                glm::vec3 step(0);
                step[i]=.005f;
                normal[i]=Clearance(hit+step)-Clearance(hit-step);
            }
            if(glm::length(normal)<1.e-6f){
                if(impact)impact->Record(SuitImpact::NormalSpeed(velocity,hit-from-(before+velocity)*(.5f*dt)),velocity);
                velocity={};break;
            }
            normal=glm::normalize(normal);
            if(impact)impact->Record(SuitImpact::NormalSpeed(velocity,normal),velocity);
            velocity-=normal*glm::min(0.f,glm::dot(velocity,normal));
            travel+=normal*.003f; // Leave enough room to slide next frame.
        }
        const bool landing=aboveDeck(travel);
        deck+=Planar(travel);
        pelvis+=travel.z;
        if(!landing)return;
        const float resting=Floor({})+glm::max(bootHeight,.4f-.62f*suitUp.z);
        if(boots && pelvis<=resting+MagneticBoots::reach && velocity.z<=0 && (!thrust || drive.z<-.99f)){
            if(impact)impact->Record(-velocity.z,velocity);
            drifting=false;
            velocity={};
        }else if(pelvis<resting){
            if(impact)impact->Record(-velocity.z,velocity);
            pelvis=resting;
            velocity.z=glm::max(0.f,velocity.z);
        }
    }
    float Floor(glm::vec3 offset)const{
        const glm::vec2 p=deck+Planar(offset);
        // The sole bridges adjacent radiator blades. Use their crest height,
        // with a short transition across the raised perimeter and crew hatch.
        const auto pad=[](glm::vec2 p,glm::vec2 halfSize){
            const auto d=glm::abs(p)-halfSize;
            return 1.f-glm::smoothstep(0.f,.24f,glm::max(d.x,d.y));
        };
        const auto local=p/EnduranceModel::planScale;
        float height=3.9f+.255f*pad(local,{3.92f,2.99f});
        height=glm::max(height,3.9f+.31f*pad(local+glm::vec2(.15f,0),{3.45f,2.62f}));
        height=glm::max(height,3.9f+.23f*pad(local-glm::vec2(4.65f,-1.65f),{.37f,.88f}));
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
    static constexpr float bootHeight=.88f;
    static constexpr glm::vec2 deckLimit{4.8f*EnduranceModel::planScale,3.12f*EnduranceModel::planScale};
    bool drifting=false;
    float pelvis=0;
    glm::vec3 velocity{};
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
        if(distance>RingDrive::outerRadius+4.f)return distance-RingDrive::outerRadius;
        const float r=glm::length(glm::vec2(p));
        // Central pressure cylinder, docking lips and trussed spine.
        const float z=p.z+.55f;
        float d=glm::max(r-1.45f,std::abs(z)-3.55f);
        d=glm::min(d,glm::max(glm::max(r-2.05f,1.18f-r),std::abs(std::abs(z)-4.05f)-.5f));
        const glm::vec3 span(std::abs(p.x),std::abs(p.y),p.z+2.2f);
        d=glm::min(d,Box(span-glm::vec3(2.5f,0,0),{1.14f,2.6f,1.06f}));
        d=glm::min(d,Strut(span,{3.25f,2.2f,0},{.75f,7.f,0},.2f));
        d=glm::min(d,Box(span,{1.03f,EnduranceModel::moduleRadiusMetres,.28f}));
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
        constexpr float scale=EnduranceModel::planScale;
        const float bevel=(std::abs(m.x)+std::abs(m.y)-8.5f*scale)*.70710678f;
        d=glm::min(d,glm::max(bevel,Box(m,{5.4f*scale,3.75f*scale,3.9f})));
        d=glm::min(d,Box(m,{3.92f*scale,2.99f*scale,module%3==0?4.465f:4.235f}));
        d=glm::min(d,Box(m,{5.61f*scale,2.88f*scale,2.8f}));
        if(module==EnduranceModel::accessModule)
            d=glm::min(d,Box(m-EnduranceModel::accessHatch+Up()*.18f,{.63f,.98f,.18f}));
        if(module==7){
            const auto mast=m-glm::vec3(-4.62f*scale,-.62f*scale,4.3f);
            d=glm::min(d,Strut(mast,{0,0,0},{0,0,5.35f},.18f*scale));
            d=glm::min(d,glm::max(glm::length(glm::vec2(mast))-1.55f*scale,std::abs(mast.z-4.2f)-.28f));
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
            constexpr float rail=EnduranceModel::railHalf;
            d=glm::min(d,Strut(q,{0,-rail,side*1.8f},{0,rail,side*1.8f},.37f));
            d=glm::min(d,Strut(q,{-.5f,-rail,side*1.8f},{-.5f,rail,-side*1.8f},.15f));
        }
        return glm::min(d,glm::max(glm::length(glm::vec2(q)-glm::vec2(.8f,0))-1.36f,std::abs(q.z+.15f)-2.65f));
    }
};
