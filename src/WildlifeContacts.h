#pragma once

#include "SurfaceCollision.h"
#include "GrassPressure.h"

// Keep planet-fixed placements before frustum/LOD culling. Turning the camera
// must not let the suit swim backwards through an animal or a seabed rock.
class WildlifeContacts {
    struct Capsule {glm::dvec3 a,b;double radius;unsigned sample;};
    std::vector<Capsule> parts;
public:
    static bool Nearby(glm::vec3 relative){
        // 9 m maximum follow camera, plus model extent and a frame of travel.
        return glm::dot(relative,relative)<20.f*20.f;
    }
    void Clear(){parts.clear();}
    void Add(glm::dvec3 a,glm::dvec3 b,double radius,unsigned sample=0){parts.push_back({a,b,radius,sample});}
    void Add(glm::dvec3 position,double radius){Add(position,position,radius);}
    // Only run on a scan request. Like mammal picking, sample overlapping
    // spheres along each link. A zero tag stops the scan at a dead animal.
    unsigned Sample(glm::dvec3 origin,glm::dvec3 direction,double& reach)const{
        const double length=glm::length(direction);
        if(!(length>.01 && std::isfinite(length) && reach>0 && std::isfinite(reach) &&
             std::isfinite(glm::dot(origin,origin))))return 0;
        direction/=length;
        unsigned sample=0;
        for(const auto& part:parts){
            const auto a=part.a-origin,axis=part.b-part.a;
            // Give a small moving target about half a degree of aim tolerance.
            const double radius=part.radius+.04+.008*glm::length(a);
            const int steps=std::clamp(int(std::ceil(glm::length(axis)/radius)),1,24);
            for(int i=0;i<=steps;++i){
                const auto d=a+axis*(double(i)/steps);
                const double along=glm::dot(d,direction);
                if(along<0 || along-part.radius>=reach)continue;
                const double disc=radius*radius-glm::dot(d,d)+along*along;
                if(!(disc>=0))continue;
                // Aim tolerance must not extend the ray beyond a solid wall.
                const double hit=std::max(0.,along-std::min(part.radius,std::sqrt(disc)));
                if(hit<reach){reach=hit;sample=part.sample;}
            }
        }
        return sample;
    }
    void Collect(SurfaceCollision& contacts)const{
        for(const auto& p:parts)contacts.Capsule(p.a-contacts.centre,p.b-contacts.centre,p.radius);
    }
    void PressPlants(GrassPressure& pressure,int planet)const{
        // Enclose each posed capsule separately so ground between an
        // animal's feet is clear even when its torso spans several metres.
        for(const auto& p:parts){
            const auto axis=p.b-p.a;
            const double length=glm::length(axis);
            glm::dmat3 frame(1.);
            if(length>1.e-8){
                frame[2]=axis/length;
                const auto ref=std::abs(frame[2].y)<.9?glm::dvec3(0,1,0):glm::dvec3(1,0,0);
                frame[0]=glm::normalize(glm::cross(ref,frame[2]));
                frame[1]=glm::cross(frame[2],frame[0]);
            }
            pressure.Add(planet,(p.a+p.b)*.5,frame,{p.radius,p.radius,p.radius+length*.5});
        }
    }
};
