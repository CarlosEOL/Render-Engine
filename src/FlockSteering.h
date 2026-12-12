#pragma once

#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace FlockSteering {

inline glm::vec3 Direction(const glm::vec3& vector) {
    return vector / std::max(glm::length(vector), .001f);
}

inline glm::vec3 Limit(const glm::vec3& vector, float maximum) {
    return vector * (maximum / std::max(glm::length(vector), maximum));
}

// Resolve the body cores after steering. Sweeping from the last fixed step
// keeps small, fast animals from exchanging sides without touching.
template<class Agent,std::size_t N>
void ResolveContacts(std::array<Agent,N>& group,const std::array<Agent,N>& previous,
                     std::size_t count,float bodyRadius) {
    for (std::size_t i=0;i<count;++i) for (std::size_t j=i+1;j<count;++j) {
        auto& a=group[i];
        auto& b=group[j];
        const float contact=bodyRadius*(a.scale+b.scale);
        const auto offset=b.position-a.position;
        const auto start=previous[j].position-previous[i].position;
        const auto travel=offset-start;
        const float gap=glm::dot(start,start)-contact*contact;
        glm::vec3 normal;
        if (gap>0.f) {
            const float approach=-glm::dot(start,travel);
            const float travel2=glm::dot(travel,travel);
            if (approach<=0.f || approach*approach<gap*travel2) continue;
            if (approach>travel2 && glm::dot(offset,offset)>=contact*contact) continue;
            const float hit=gap/(approach+std::sqrt(approach*approach-gap*travel2));
            normal=Direction(start+travel*hit);
        } else if (glm::dot(start,start)>.000001f) {
            normal=Direction(start);
        } else {
            normal=glm::dot(offset,offset)>.000001f ? Direction(offset) : glm::vec3(1,0,0);
        }
        const float penetration=contact-glm::dot(offset,normal);
        if (penetration<=0.f) continue;
        // Equal density within a group. Split both correction and impulse
        // by inverse mass, leaving tangential motion unchanged.
        const float ma=a.scale*a.scale*a.scale, mb=b.scale*b.scale*b.scale;
        const float shareA=mb/(ma+mb),shareB=1.f-shareA;
        a.position-=normal*(penetration*shareA);
        b.position+=normal*(penetration*shareB);
        const float closing=glm::dot(a.velocity-b.velocity,normal);
        if (closing<=0.f) continue;
        const auto impulse=normal*(1.12f*closing);
        a.velocity-=impulse*shareA;
        b.velocity+=impulse*shareB;
    }
}

// Read a snapshot so every member steers from the same positions and headings.
template<class Agent,std::size_t N>
auto Headings(const std::array<Agent,N>& group,std::size_t count){
    std::array<glm::vec3,N> result{};
    for(std::size_t i=0;i<count;++i)result[i]=Direction(group[i].velocity);
    return result;
}

template<class Agent>
glm::vec3 Neighbors(const Agent* group, const glm::vec3* directions,
                    std::size_t count, std::size_t index,
                    float sight, float spacing, float cruise) {
    const auto& self = group[index];
    glm::vec3 separation(0), headings(0), offsets(0);
    float neighbors = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto offset = group[i].position - self.position;
        const float distanceSquared = glm::dot(offset, offset);
        if (i == index || distanceSquared >= sight * sight) continue;
        const float distance = std::sqrt(distanceSquared);
        const float weight = 1 - distance / sight;
        if(distance<spacing)
            separation -= (offset / std::max(distance,.001f)) * (1 - distance / spacing);
        headings += directions[i] * weight;
        offsets += offset * weight;
        neighbors += weight;
    }
    return separation * (cruise * 2.5f)
        + Direction(headings) * (cruise * .5f)
        + offsets * (.78f / std::max(neighbors, 1.f));
}

}
