#pragma once

#include "SurfaceCollision.h"

// Keep planet-fixed placements before frustum/LOD culling. Turning the camera
// must not let the suit swim backwards through an animal or a seabed rock.
class WildlifeContacts {
    struct Capsule {glm::dvec3 a,b;double radius;};
    std::vector<Capsule> parts;
public:
    static bool Nearby(glm::vec3 relative){
        // 9 m maximum follow camera, plus model extent and a frame of travel.
        return glm::dot(relative,relative)<20.f*20.f;
    }
    void Clear(){parts.clear();}
    void Add(glm::dvec3 a,glm::dvec3 b,double radius){parts.push_back({a,b,radius});}
    void Add(glm::dvec3 position,double radius){Add(position,position,radius);}
    void Collect(SurfaceCollision& contacts)const{
        for(const auto& p:parts)contacts.Capsule(p.a-contacts.centre,p.b-contacts.centre,p.radius);
    }
};
