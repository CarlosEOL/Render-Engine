#pragma once
#include "Appearance.h"
#include "AstronautMesh.h"
#include "SuitPhysics.h"
#include "CrewLimbFit.h"
#include "CrewDrape.h"
#include <glm/gtc/quaternion.hpp>

namespace Appearance {
// A loose end rests on the shoulder even when the head turns. Undo
// progressively more of the head rotation below the ear, using a
// normalised quaternion so the locks keep their volume through a turn.
struct HairAnchor {
    static constexpr glm::vec3 pivot{0,1.59f,0};
    static constexpr float anchored=1.435f,root=1.696f;
    glm::quat turn;
    glm::vec3 offset;
    explicit HairAnchor(const SuitPhysics::Pose& pose){
        const auto& head=pose[AstronautMesh::Head];
        const auto& torso=pose[AstronautMesh::Body];
        const auto inverse=glm::transpose(glm::mat3(head));
        turn=glm::normalize(glm::quat_cast(inverse*glm::mat3(torso)));
        if(turn.w<0)turn=-turn;
        offset=inverse*glm::vec3((torso-head)*glm::vec4(pivot,1));
    }
    void Apply(AstronautMesh::Vertex& v)const{
        if(v.material!=8.f || v.position.y>=root)return;
        const float t=1.f-glm::smoothstep(anchored,root,v.position.y);
        const auto q=glm::normalize((1.f-t)*glm::quat(1,0,0,0)+t*turn);
        const auto d=q*(v.position-pivot)+offset*(t-1.f);
        // Ease the ends around a tapered collar in torso space. Pushing
        // along the horizontal radius leaves the simulated length free.
        auto p=glm::conjugate(turn)*d;
        const float shoulder=1.f-glm::smoothstep(-.085f,-.025f,p.y);
        const float reach=1.f-glm::smoothstep(1.635f,1.676f,v.position.y);
        const glm::vec2 radius(.068f+.106f*shoulder,.069f+.059f*shoulder);
        const float r=glm::length(glm::vec2(p.x,p.z)/radius);
        const float clearance=reach*std::max(0.f,1.f-r)/std::max(.08f,r);
        p.x+=p.x*clearance;
        p.z+=p.z*clearance;
        v.position=pivot+turn*p+offset;
        v.normal=q*v.normal;
    }
};

// In casual clothing the throat is exposed between the clavicles and
// jaw. Rotate successive rings about the spine instead of interpolating
// two matrices, which would pinch the neck when turning to the side.
struct NeckRig {
    using Vertex=AstronautMesh::Vertex;
    static bool Bends(const Vertex& v){
        return v.joint==float(AstronautMesh::Head)
            ? v.position.y<(v.position.z<-.025f?1.629f:1.615f) && v.material==27.f
            : Drape::Bends(v) || LimbFit::Bends(v);
    }
    static constexpr int steps=32;
    std::array<glm::mat4,steps+1> band;
    const SuitPhysics::Pose& bones;
    LimbFit limbs;
    Drape drape;
    explicit NeckRig(const SuitPhysics::Pose& pose,glm::vec2 wind={},float seconds=0.f,float wetness=0.f):
        bones(pose),limbs(pose),drape(pose,wind,seconds,wetness){
        const auto &body=pose[AstronautMesh::Body],&head=pose[AstronautMesh::Head];
        const glm::vec4 pivot(0,1.59f,0,1);
        const auto a=glm::normalize(glm::quat_cast(body)),b=glm::normalize(glm::quat_cast(head));
        band[0]=body;band[steps]=head;
        for(int i=1;i<steps;++i){
            const float t=float(i)/steps;
            auto& bone=band[i];
            bone=glm::mat4_cast(glm::slerp(a,b,t));
            bone[3]=glm::mix(body*pivot,head*pivot,t)-bone*glm::vec4(glm::vec3(pivot),0);
        }
    }
    glm::mat4 operator()(const Vertex& v)const{
        if(Drape::Bends(v))return drape(v);
        if(v.joint==float(AstronautMesh::Body))return drape.pelvis.Apply(bones[AstronautMesh::Body],v.position.y);
        if(v.joint!=float(AstronautMesh::Head))return limbs(v);
        if(!Bends(v))return bones[int(v.joint)];
        // Keep the mandible rigid and let the nape turn a little higher up.
        const float end=1.615f+.014f*glm::smoothstep(.025f,.060f,-v.position.z)
                        -.010f*glm::smoothstep(0.f,.054f,v.position.z);
        const float h=glm::clamp((v.position.y-1.546f)/(end-1.546f),0.f,1.f);
        return SampleBand(band,glm::mix(h,h*h*(3.f-2.f*h),.15f));
    }
};

// The civilian hips are narrower than the suit's. Rebuilding the leg
// forwards from that offset moves the foot even during a planted step.
// Keep the terrain/seat animation's exact boot transform and solve back
// to the pelvis, preserving twist from the original leg.
inline void FitLeg(SuitPhysics::Pose& pose,int side,const glm::mat4& pelvis){
    using namespace AstronautMesh;
    using glm::vec3;
    using glm::vec4;
    auto& thigh=pose[ThighX+2*side];
    auto& shin=pose[ShinX+2*side];
    const float s=side?-1.f:1.f;
    const vec3 hip(.091f*s,.91f,-.012f),knee(.113f*s,.49f,.016f),ankle(.145f*s,.13f,0);
    const vec3 start(pelvis*vec4(hip,1)),end(pose[BootX+side]*vec4(ankle,1));
    const vec3 upper=glm::mat3(thigh)*(knee-hip),lower=glm::mat3(shin)*(ankle-knee);
    const float a=glm::length(knee-hip),b=glm::length(ankle-knee);
    const float distance=glm::length(end-start);
    const vec3 dir=distance>.0001f?(end-start)/distance:-vec3(thigh[1]);
    const float d=glm::clamp(distance,a-b+.0001f,a+b);
    const float along=(a*a-b*b+d*d)/(2.f*d);
    // Project the source bend into the new leg plane. Use the shin as
    // well as the thigh so stance width doesn't twist the knee inwards.
    auto pole=upper*b-lower*a;
    pole-=dir*glm::dot(pole,dir);
    if(glm::dot(pole,pole)<1.e-8f) pole=glm::cross(dir,vec3(thigh[0]));
    const auto bend=pole*std::sqrt(std::max(0.f,a*a-along*along)/std::max(1.e-10f,glm::dot(pole,pole)));
    const auto joint=end-dir*(d-along)+bend;
    // At full reach any residual extension is absorbed by the hip blend.
    auto align=[&](glm::mat4& bone,vec3 from,vec3 to){
        bone=glm::mat4_cast(glm::quat(from,to))*bone;
        bone[3]=vec4(joint-glm::mat3(bone)*knee,1);
    };
    align(thigh,upper,dir*along+bend);
    align(shin,lower,end-joint);
}

// Pivot sleeves at the shoulders and elbows of the civilian bind pose.
inline SuitPhysics::Pose CasualPose(const SuitPhysics::Pose& source,bool woman){
    using namespace AstronautMesh;
    auto result=source;
    const auto pelvis=Pelvis(source,false).Apply(source[AstronautMesh::Body]);
    auto pivot=[&](int joint,int parent,glm::vec3 oldPoint,glm::vec3 newPoint){
        const auto d=glm::vec4(newPoint-oldPoint,0);
        result[joint][3]+=result[parent][3]-source[parent][3]+(source[parent]-source[joint])*d;
    };
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        const int arm=ArmX+2*i;
        pivot(arm,AstronautMesh::Body,{s*.29f,1.48f,0},{s*(woman?.157f:.176f),1.454f,-.019f});
        pivot(arm+1,arm,{s*.34f,1.16f,0},{s*(woman?.209f:.222f),1.17f,-.034f});
        FitLeg(result,i,pelvis);
    }
    // The lower cervical spine leans forward during deep flexion. Keep the
    // jaw clear of the collar without changing the player's gaze direction.
    const auto up=glm::normalize(glm::vec3(source[AstronautMesh::Body][1]));
    const auto gaze=glm::normalize(glm::vec3(source[Head][2]));
    const float pitch=glm::dot(up,gaze);
    const float bow=glm::smoothstep(.21f,.85f,-pitch);
    const auto forward=gaze-up*pitch;
    const float lift=.016f*bow+.008f*glm::smoothstep(.28f,.80f,pitch);
    result[Head][3]+=glm::vec4(lift*up+(.024f*bow/std::max(.25f,glm::length(forward)))*forward,0.f);
    return result;
}

// Shared bind pose for the editor, local rig and replicated characters.
inline AstronautMesh::Mesh Dressed(bool detailed,AstronautMesh::Style style,unsigned cut,const Look& look){
    using namespace AstronautMesh;
    Mesh mesh;
    if(look[Mode]){
        int base=0;
        mesh=BuildUnderlayer(style,&base,look,detailed,cut);
        if(cut || FullHat(look))mesh.indices.resize(base);
    }else mesh=BuildCrew(detailed,style,look);
    auto clothes=Wardrobe(detailed,style,look);
    FitBody(clothes,style,look);
    const auto start=unsigned(mesh.vertices.size());
    mesh.vertices.insert(mesh.vertices.end(),clothes.vertices.begin(),clothes.vertices.end());
    mesh.indices.reserve(mesh.indices.size()+clothes.indices.size());
    for(auto i:clothes.indices)mesh.indices.push_back(start+i);
    return mesh;
}
}
