#pragma once
#include "SuitPhysics.h"
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace Appearance {
// Nearest-bin sampling gives adjacent vertices different rotations even
// when they are a fraction of a millimetre apart. Interpolate between two
// neighbouring poses, keeping the precomputed joint pivots at each end.
template<size_t N>
inline glm::mat4 SampleBand(const std::array<glm::mat4,N>& band,float weight){
    const float t=glm::clamp(weight,0.f,1.f)*float(N-1);
    const int k=std::min(int(t),int(N)-2);
    return band[k]*(1.f-(t-k))+band[k+1]*(t-k);
}

// The sleeve and trouser meshes are continuous across the elbow and knee.
// Blend the crease rings near those joints. Below the cuff, bend the
// fingers at their knuckles while the palm remains rigid.
struct LimbFit {
    using Vertex=AstronautMesh::Vertex;
    static bool fingers(const Vertex& v){
        return v.position.y<.813f && (int(v.joint)==AstronautMesh::ForearmX ||
                                      int(v.joint)==AstronautMesh::ForearmNegX);
    }
    static float offset(const Vertex& v){
        const float y=v.position.y;
        return int(v.joint)<AstronautMesh::ThighX?(y-1.17f)/.068f:(y-.49f)/.078f;
    }
    static bool Bends(const Vertex& v){
        using namespace AstronautMesh;
        const int j=int(v.joint);
        if(j<ArmX || j>ShinNegX)return false;
        if(fingers(v))return true;
        if(std::abs(offset(v))>=1.f)return false;
        if(j<ThighX)return true;
        const float y=v.position.y-.49f;
        const float x=(std::abs(v.position.x)-.113f+.09f*y)/.089f,z=(v.position.z-.016f-.12f*y)/.123f;
        return x*x+z*z<1.f;
    }

    static constexpr int steps=32;
    std::array<std::array<glm::mat4,steps+1>,4> bands;
    std::array<std::array<glm::mat4,steps+1>,2> curls;
    const SuitPhysics::Pose& bones;
    explicit LimbFit(const SuitPhysics::Pose& pose):bones(pose){
        for(int i=0;i<4;++i){
            const int j=AstronautMesh::ArmX+2*i;
            const auto& upper=pose[j];
            const auto& lower=pose[j+1];
            auto& band=bands[i];
            band[0]=upper;
            band[steps]=lower;
            // Hands relax on the backswing and loosely curl as the elbow
            // folds. Derive the pose from existing bones for remote players.
            if(i<2){
                const float s=i?-1.f:1.f;
                const float flex=1.f-glm::clamp(glm::dot(glm::vec3(upper[1]),glm::vec3(lower[1])),0.f,1.f);
                const float grip=glm::smoothstep(.012f,.67f,flex);
                const glm::vec3 axis(-s*.383f,0,.924f),knuckles(s*.238f,.809f,.09f);
                const glm::vec3 middle(s*.228f,.771f,.086f);
                auto& hand=curls[i];
                // Two bends let the fingertips roll back towards the
                // palm without lengthening the proximal phalanx.
                const auto bend=[&](const glm::mat4& m,glm::vec3 centre,float angle){
                    return glm::translate(glm::rotate(glm::translate(m,centre),-s*angle,axis),-centre);
                };
                const auto base=bend(lower,knuckles,.12f+.53f*grip);
                for(int k=0;k<=steps;++k){
                    const float depth=.088f*k/steps;
                    if(depth<.024f)
                        hand[k]=bend(lower,knuckles,(.12f+.53f*grip)*glm::smoothstep(0.f,.024f,depth));
                    else
                        hand[k]=bend(base,middle,(.16f+.71f*grip)*glm::smoothstep(.028f,.058f,depth));
                }
            }
            // A dual quaternion blend turns around the actual shared pivot
            // of the two posed bones without flattening the joint on flexion.
            const auto a=glm::normalize(glm::quat_cast(upper));
            auto b=glm::normalize(glm::quat_cast(lower));
            if(glm::dot(a,b)<0)b=-b;
            const auto ta=glm::quat(0,glm::vec3(upper[3]))*a;
            const auto tb=glm::quat(0,glm::vec3(lower[3]))*b;
            for(int k=1;k<steps;++k){
                const float t=float(k)/steps;
                const auto q=a*(1.f-t)+b*t;
                const auto d=ta*(1.f-t)+tb*t;
                const auto p=(d*glm::conjugate(q))/glm::dot(q,q);
                band[k]=glm::mat4_cast(glm::normalize(q));
                band[k][3]=glm::vec4(p.x,p.y,p.z,1);
            }
        }
    }
    glm::mat4 operator()(const Vertex& v)const{
        if(!Bends(v))return bones[int(v.joint)];
        if(fingers(v)){
            const int side=int(v.joint)==AstronautMesh::ForearmNegX;
            return SampleBand(curls[side],(.813f-v.position.y)/.088f);
        }
        return SampleBand(bands[(int(v.joint)-AstronautMesh::ArmX)/2],.5f*(1.f-offset(v)));
    }
};
}
