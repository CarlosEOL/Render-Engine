#pragma once
#include "MammalGrowth.h"

namespace Mammal {
// The second axis of the torso is pinned to the withers, so rolling onto
// either side is well defined even after all four limbs come loose.
struct Skin {
    std::array<glm::mat3,JointCount> basis;
    Pose offset;
    static V Unit(V v,V fallback){
        const float d=glm::dot(v,v);
        return d>1.e-10f?v/std::sqrt(d):fallback;
    }
    static glm::mat3 Frame(V x,V lateral){
        x=Unit(x,V(1,0,0));
        if(std::abs(glm::dot(x,lateral))>.999f)
            lateral=std::abs(x.z)<.9f?V(0,0,1):V(0,1,0);
        V y=Unit(glm::cross(lateral,x),V(0,1,0));
        return glm::mat3(x,y,glm::cross(x,y));
    }
    Skin(Species s,const Pose& pose,const Growth& growth={}){
        const auto rest=Rest(s);
        const V right=Unit(glm::cross(pose[Chest]-pose[Hip],pose[Withers]-pose[Chest]),V(0,0,1));
        const auto torso=Frame(pose[Chest]-pose[Hip],right)*glm::transpose(Frame(rest[Chest]-rest[Hip],V(0,0,1)));
        for(unsigned j=0;j<JointCount;++j){
            const unsigned a=Parent(j);
            basis[j]=torso;
            if(j!=Hip && j!=Chest && j!=Withers && !(j>=Leg0 && (j-Leg0)%4==0))
                basis[j]=Frame(pose[j]-pose[a],right)*glm::transpose(Frame(rest[j]-rest[a],V(0,0,1)));
            basis[j]*=growth.Scale(j);
            offset[j]=pose[j]-basis[j]*rest[j];
        }
    }
    V Point(V p,unsigned bone,float weight=0) const {
        const V point=basis[bone]*p+offset[bone];
        return weight>0?glm::mix(point,basis[bone+1]*p+offset[bone+1],weight):point;
    }
    V Normal(V n,unsigned bone,float weight=0) const {
        const V normal=basis[bone]*n;
        return weight>0?glm::mix(normal,basis[bone+1]*n,weight):normal;
    }
};
}
