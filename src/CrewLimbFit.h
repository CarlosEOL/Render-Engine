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
    static bool Bends(const Vertex& v){
        using namespace AstronautMesh;
        const int j=int(v.joint);
        if(j<ArmX || j>ShinNegX)return false;
        if(j>=ThighX)return v.material==TrouserKnee;
        return fingers(v) || std::abs(v.position.y-1.17f)<.068f;
    }

    static constexpr int steps=32;
    std::array<std::array<glm::mat4,steps+1>,4> bands;
    std::array<std::array<glm::mat4,steps+1>,2> curls;
    float creaseSpan[2];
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
            }else{
                const float cosine=glm::dot(glm::vec3(upper[1]),glm::vec3(lower[1]));
                creaseSpan[i-2]=glm::min(.224f,.070f+.114f*(1.f-cosine));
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
        const int i=(int(v.joint)-AstronautMesh::ArmX)/2;
        if(i<2)return SampleBand(bands[i],.5f*(1.f-(v.position.y-1.17f)/.068f));
        // Roll the outside over the kneecap. At the back, follow a rounded
        // path tangent to the calf and thigh instead of folding two tubes
        // onto one another. In a straight leg the two paths coincide.
        const float y=v.position.y-.49f;
        const float back=glm::smoothstep(-.016f,.056f,.016f-v.position.z);
        const float h=creaseSpan[i-2];
        const float radius=glm::mix(.105f,h,back);
        const float t=glm::smoothstep(-radius,radius,y);
        auto m=SampleBand(bands[i],1.f-t);
        const auto& thigh=bands[i][0];
        const auto& calf=bands[i][steps];
        const glm::vec4 p(v.position,1);
        if(back<1.f && std::abs(y)<radius){
            // A rotating ring can overshoot the front of the thigh or
            // shin on the way off the patella. Stay tangent to that leg.
            const auto& leg=y>0.f?thigh:calf;
            const float excess=glm::dot(leg[2],m*p-leg*p);
            m[3]-=(1.f-back)*.45f*glm::max(0.f,excess)*leg[2];
        }
        if(back>0 && std::abs(y)<h){
            const auto& mid=bands[i][steps/2];
            const glm::vec4 section(v.position.x,.49f,v.position.z,1);
            // Quadratic Bezier from -h to +h through the shared pivot.
            const float u=.5f*(1.f+y/h);
            auto target=glm::mix(calf*section,thigh*section,glm::smoothstep(0.f,1.f,u))
                       +h*(u*u*thigh[1]-(1.f-u)*(1.f-u)*calf[1]);
            const glm::vec4 centre(i==2?.113f:-.113f,.49f,.016f,1);
            const float along=glm::dot(mid[1],target-mid*centre);
            // Even heavy trousers need room for both halves of the seam.
            target+=mid[1]*(y<0?glm::min(0.f,.25f*y-along):glm::max(0.f,.25f*y-along));
            m[3]+=back*(target-m*p);
        }
        return m;
    }
};
}
