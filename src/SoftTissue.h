#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

namespace SoftTissue {
// Relative displacement of a mass elastically tethered to a moving bone.
// Forces and velocities are expressed in the same metre-scale rig frame.
struct Spring {
    glm::vec3 offset{},velocity{};
    void Reset(){*this={};}
    void Advance(float dt,glm::vec3 acceleration,float softness,float limitMetres){
        if(dt==0)return;
        const float a2=glm::dot(acceleration,acceleration);
        if(!(dt>0 && dt<=.25f && softness>0 && limitMetres>0) || !std::isfinite(a2)){
            Reset();
            return;
        }
        const float mass=std::min(softness,1.f);
        const float frequency=glm::mix(48.f,25.f,mass);
        const float damping=2.f*frequency*glm::mix(.79f,.42f,mass);
        const auto load=acceleration*(mass*std::min(1.f,55.f/std::sqrt(std::max(a2,.001f))));
        // Semi-implicit substeps keep even the firmest tissue stable at
        // low frame rates. At the travel limit remove only outward speed.
        const int steps=std::max(1,int(std::ceil(dt*180.f)));
        const float h=dt/steps;
        for(int i=0;i<steps;++i){
            velocity-=(offset*(frequency*frequency)+velocity*damping+load)*h;
            offset+=velocity*h;
            const float r2=glm::dot(offset,offset);
            if(r2>limitMetres*limitMetres){
                const auto normal=offset/std::sqrt(r2);
                offset=normal*limitMetres;
                velocity-=normal*std::max(0.f,glm::dot(normal,velocity));
            }
        }
    }
};
}
