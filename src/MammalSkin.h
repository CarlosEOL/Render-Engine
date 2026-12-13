#pragma once
#include "MammalGrowth.h"

namespace Mammal {
// The second axis of the torso is pinned to the withers, so rolling onto
// either side is well defined even after all four limbs come loose.
struct Skin {
    std::array<glm::mat3,JointCount> basis;
    Pose offset;
    bool horse=false;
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
        horse=s==Horse;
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
    // A single rigid weight would put a sharp fold across the haunch at
    // mid-stride. Blend adjacent segments of the same leg only, preserving
    // the independent transform of a separated limb.
    struct Blend { unsigned a,b; float weight; };
    Blend LegWeights(float height,unsigned bone)const{
        static const auto bind=Rest(Horse);
        const unsigned j=bone-(bone-Leg0)%4;
        const bool hind=j>=Leg(2);
        const float thigh=bind[j].y-height;
        if(thigh<.28f)return {j,j+1,glm::smoothstep(-.06f,.28f,thigh)};
        const float knee=bind[j+1].y-height;
        if(knee<.126f)return {j+1,j+2,glm::smoothstep(hind?-.174f:-.094f,.126f,knee)};
        const float ankle=bind[j+2].y-height;
        return {j+2,j+3,glm::smoothstep(-.078f,.082f,ankle)};
    }
    V Point(V p,unsigned bone) const {
        if(horse && bone>=Leg0 && bone<Withers){
            const auto [a,b,t]=LegWeights(p.y,bone);
            return glm::mix(basis[a]*p+offset[a],basis[b]*p+offset[b],t);
        }
        return basis[bone]*p+offset[bone];
    }
    V Normal(V n,unsigned bone) const {return basis[bone]*n;}
};
}
