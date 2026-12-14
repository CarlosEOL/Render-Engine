#pragma once

#include "SurfaceCollision.h"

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
};
