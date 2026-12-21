#pragma once
#include "AppearanceEditor.h"
#include "CrewOutfit.h"
#include "CrewHair.h"
#include "SkinScattering.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <optional>

// A small independent fitting view. Its linear colour and lighting stay the
// same at noon, at night, in the hold and through different camera lenses.
namespace CrewPortrait {
using V=glm::vec3;
using namespace Appearance;
constexpr int width=480,height=546;
inline AstronautMesh::Mesh Build(Profile model,bool portrait,unsigned outfit,bool visor){
    using namespace AstronautMesh;
    const auto style=Style(model.body);
    auto& look=model.look;
    if(portrait)look[Mode]=1;
    const bool suit=!look[Mode];
    auto mesh=Dressed(true,style,model.hair,look);
    auto append=[&](Part part){
        auto item=Wearable(true,style,part,look);
        for(auto i:item.indices)mesh.indices.push_back(unsigned(mesh.vertices.size())+i);
        mesh.vertices.insert(mesh.vertices.end(),item.vertices.begin(),item.vertices.end());
    };
    if(suit){
        const unsigned helmet=(outfit>>1)&3,armour=look[Armor]?0:(outfit>>3)&3;
        if(helmet==1)append(Part::Survey);
        if(helmet==2)append(Part::Elite);
        if(outfit&128)append(Part::Insignia);
        if(armour){
            append(armour==1?Part::ScoutX:Part::HeavyX);
            append(armour==1?Part::ScoutNegX:Part::HeavyNegX);
        }
        append(visor?Part::RaisedVisor:Part::Glazing);
        const unsigned paint=look[FabricColor] || look[Suit]?0:(outfit>>5)&3;
        for(auto& v:mesh.vertices)if(v.material<=2 || v.material==4){
            if(paint){
                const auto fabric=paint==1?V(.88f,.957f,1):paint==2?V(.86f,.17f,.046f):V(.046f,.44f,.47f);
                v.color=glm::mix(v.color,fabric,.86f*glm::smoothstep(.46f,.73f,std::min({v.color.r,v.color.g,v.color.b})));
            }
            if(outfit>=128 && v.material==2 && v.color.r>.25f && v.color.r<.7f)v.color={.93f,.56f,.127f};
        }
    }
    const auto locks=CrewHair::RestMesh(model.body==1,suit,model.hair,look);
    for(const auto& v:locks){
        mesh.indices.push_back(unsigned(mesh.vertices.size()));
        mesh.vertices.push_back(v);
    }
    return mesh;
}

inline V Shade(V base,V n,int material,float occlusion,float shadow,float y,float skinMm){
    // Warm softbox above camera left, cool strip behind the right shoulder.
    // A blocker in front of the key leaves the sky and strip light intact.
    const V light=glm::normalize(V(-.55f,.52f,.65f));
    const float keyVisibility=1.f-.56f*shadow;
    const V radiance=V(1.43f,1.20f,.99f)*keyVisibility;
    const float key=glm::dot(n,light);
    const V rimLight=glm::normalize(V(.84f,.37f,-.39f)),fill(.44f,.63f,.91f);
    const float side=std::max(0.f,glm::dot(n,rimLight));
    const float rim=1.f-std::clamp(n.z,0.f,1.f);
    const float h=std::max(0.f,glm::dot(n,glm::normalize(light+V(0,0,1))));
    const bool skin=material==27,eye=material==28,hair=material==8;
    const float k=std::max(0.f,skin?key:.055f+key*.945f);
    const V bounce=glm::mix(V(.135f,.111f,.105f),V(.191f,.259f,.36f),.5f+.5f*n.y);
    V c=base*(bounce+radiance*k+fill*side);
    if(skin){
        if(skinMm>0)c+=radiance*SkinScattering::Response(skinMm,base,n,V(0,0,1),light)
                      +fill*SkinScattering::Response(skinMm,base,n,V(0,0,1),rimLight);
        // Keep the softbox highlights independent of transmission.
        const float sheen=glm::smoothstep(.032f,.165f,base.r);
        c+=base*V(.14f,.15f,.17f)*std::max(0.f,glm::dot(n,V(.54f,-.47f,.69f)))*(1-k);
        c+=V(.105f,.077f,.058f)*std::pow(h,44.f)*sheen*keyVisibility;
        c+=V(.21f,.125f,.091f)*std::max(0.f,glm::dot(n,V(-.90f,.21f,-.38f)))*rim*sheen;
    }
    if(hair)c+=V(.135f,.112f,.095f)*std::pow(h,22.f)*keyVisibility+V(.22f,.33f,.42f)*rim*side;
    if(eye)c+=V(.92f,.86f,.79f)*std::pow(h,730.f)*keyVisibility+V(.024f,.035f,.055f)*rim;
    if(material==AstronautMesh::Metal || material==AstronautMesh::Visor){
        c+=V(.87f,.78f,.67f)*std::pow(h,56.f)*keyVisibility+V(.18f,.26f,.32f)*rim*rim;
        if(material==AstronautMesh::Visor)c+=V(.042f,.11f,.16f)*glm::smoothstep(-.08f,.48f,n.y);
    }
    c+=V(.16f,.26f,.36f)*side*rim*glm::smoothstep(.02f,.3f,y);
    c*=1.f-std::min(.46f,.68f*occlusion);
    if(material==AstronautMesh::Lamp || material==AstronautMesh::Headlamp)c+=base*1.65f;
    return c;
}

// Match the in-game lid morph and corneal movement in the motion tab.
// Use the bind-space eye coordinates before applying head rotation.
inline void AnimateEyes(AstronautMesh::Vertex& v,V motion){
    using namespace AstronautMesh;
    if(Blink::IsLid(v.material)){
        const auto delta=motion.x*Blink::Offset(v.material);
        v.position.y+=delta.x;
        v.position.z+=delta.y;
        v.material=27.f;
    }else if(v.material==28.f && v.normal.z>.001f){
        const glm::vec2 mm=glm::vec2(v.normal)*(15.f/v.normal.z);
        const float u=(mm.x*glm::sign(v.position.x)-1.19f)/16.8f;
        const float dy=std::abs(mm.y-1.85f*u)/std::max(.1f,1.f-u*u);
        const float mask=(1.f-glm::smoothstep(.48f,.84f,std::abs(u)))*(1.f-glm::smoothstep(1.6f,3.4f,dy));
        v.position+=V(motion.y*mask,motion.z*mask,-.00085f*motion.x*mask);
    }
}

inline void Raster(Editor::Preview& p){
    using namespace AstronautMesh;
    // During a drag rasterize at native panel resolution. Supersample the
    // settled frame without rebuilding the mesh when only the angle changed.
    const int ss=p.dragging?1:2,W=ss*width,H=ss*height;
    const auto view=glm::mat3(glm::rotate(glm::mat4(1),p.angle,V(0,1,0)));
    const bool jumping=p.posed && p.activity==Jump;
    // Frame every height against the same floor and camera. The face tab
    // stays a close-up regardless of the subject's stature.
    const float stature=p.face || p.form>=2?1.f:HeightScale(p.profile.look);
    const auto kind=p.profile.look[Species];
    const bool crest=kind==Sylvan || kind==Succubus || p.profile.look[Hat]>=CatBand ||
                     (p.profile.body==1 && p.profile.hair==9);
    const float centre=p.face?(crest?1.74f:1.70f):jumping?1.34f:1.06f;
    const float scale=H/(p.face?(crest?.51f:.413f):jumping?3.32f:2.61f);
    struct Sample {float depth=-1.e5f;V tint{},n{};int finish=0;float skinMm=0;};
    std::vector<Sample> samples(W*H);
    auto vertices=p.mesh.vertices;
    std::vector<float> thickness(p.skinScattering?vertices.size():0);
    std::optional<Appearance::NeckRig> neck;
    std::optional<Appearance::HairAnchor> anchor;
    if(p.posed && p.profile.look[Mode])neck.emplace(p.bones);
    std::optional<Appearance::Pelvis> pelvis;
    if(p.posed && !neck)pelvis.emplace(p.bones,false);
    if(neck && p.form==1 && p.profile.hair)anchor.emplace(p.bones);
    const auto eyes=p.posed?Blink::Motion(p.lastFrame,p.form):V(0);
    for(size_t i=0;i<vertices.size();++i){
        auto& v=vertices[i];
        // Bind-space thickness follows the mesh through posing and rotation.
        if(p.skinScattering && int(v.material)==27)thickness[i]=SkinScattering::Thickness(v.position);
        if(p.posed){
            if(int(v.joint)==Head)AnimateEyes(v,eyes);
            if(anchor && int(v.joint)==Head)anchor->Apply(v);
            const auto& m=neck?(*neck)(v):int(v.joint)==AstronautMesh::Body?
                pelvis->Apply(p.bones[AstronautMesh::Body],v.position.y):p.bones[int(v.joint)];
            v.position=V(m*glm::vec4(v.position,1));
            v.normal=glm::mat3(m)*v.normal;
        }
        V a=view*(v.position*stature);
        v.normal=view*v.normal;
        v.position=V(W*.5f+scale*a.x,H*.5f-scale*(a.y-centre),scale*a.z);
    }
    const auto& idx=p.mesh.indices;
    for(size_t i=0;i<idx.size();i+=3){
        const auto &a=vertices[idx[i]],&b=vertices[idx[i+1]],&c=vertices[idx[i+2]];
        const V o=a.position,u=b.position-o,v=c.position-o;
        const float det=u.x*v.y-v.x*u.y;
        if(std::abs(det)<.0001f)continue;
        const auto lo=glm::max(glm::ivec2(0),glm::ivec2(glm::min(o,glm::min(b.position,c.position))));
        const auto hi=glm::min(glm::ivec2(W-1,H-1),glm::ivec2(glm::max(o,glm::max(b.position,c.position))));
        if(lo.x>hi.x || lo.y>hi.y)continue;
        const V du=V(v.y,-v.x,0.f)/det,dv=V(-u.y,u.x,0.f)/det;
        for(int y=lo.y;y<=hi.y;++y)for(int x=lo.x;x<=hi.x;++x){
            const V d(x+.5f-o.x,y+.5f-o.y,0);
            const float s=glm::dot(d,du),t=glm::dot(d,dv),q=1-s-t;
            if(s<0 || t<0 || q<0)continue;
            auto& hit=samples[y*W+x];
            const float z=o.z+s*u.z+t*v.z;
            if(z<=hit.depth)continue;
            hit={z,q*a.color+s*b.color+t*c.color,q*a.normal+s*b.normal+t*c.normal,int(a.material)};
            if(p.skinScattering && hit.finish==27)
                hit.skinMm=q*thickness[idx[i]]+s*thickness[idx[i+1]]+t*thickness[idx[i+2]];
        }
    }
    p.pixels.resize(width*height);
    // The orthographic projection gives depth and XY the same pixel scale.
    // Sample three rings, with two taps on the ray towards the softbox.
    static constexpr glm::ivec2 taps[]={{-2,-2},{2,-2},{2,2},{-2,2},
        {-6,0},{0,-6},{6,0},{0,6},{-11,-11},{11,-11},{11,11},{-11,11}};
    const float reach=scale*(p.face?.026f:.135f);
    const float invReach2=1.f/(reach*reach);
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){
        V color(0);
        for(int k=0;k<ss*ss;++k){
            const int i=x*ss+k%ss,j=ss*y+k/ss;
            const auto& s=samples[j*W+i];
            if(s.depth< -1.e4f){
                const float dx=(x-width*.48f)/width,dy=(y-height*.35f)/height;
                float glow=std::max(0.f,1.f-2.f*(dx*dx+dy*dy));
                const float shadow=p.face?0:std::max(0.f,1.f-15*dx*dx-940.f*(dy-.55f)*(dy-.55f));
                color+=(V(.004f,.010f,.022f)+V(.041f,.107f,.137f)*glow*glow)*(1-.84f*shadow);
                continue;
            }
            const V n=s.n*glm::inversesqrt(std::max(1.e-8f,glm::dot(s.n,s.n)));
            float ao=0,shadow=0;
            for(const auto tap:taps){
                const int dx=tap.x*ss,dy=tap.y*ss;
                if(i+dx<0 || i+dx>=W || j+dy<0 || j+dy>=H)continue;
                const float dz=samples[(j+dy)*W+i+dx].depth-s.depth;
                const V delta{float(dx),float(-dy),dz};
                const float d2=glm::dot(delta,delta);
                if(d2>=reach*reach)continue;
                // Only nearby points above the tangent plane occlude a
                // receiver. This keeps a sloping cheek as clean as the brow.
                const float rise=std::max(0.f,glm::dot(n,delta)-.22f*ss);
                const float fade=1.f-d2*invReach2;
                ao+=rise*rise/d2*fade*fade;
                if(dx<0 && dy<0 && rise>0){
                    // The key climbs 0.65 / 0.55 depth units per pixel left.
                    const float blocker=glm::smoothstep(.91f,1.65f,dz/float(-dx));
                    shadow+=.5f*blocker*fade;
                }
            }
            color+=Shade(s.tint,n,s.finish,ao/6.f,shadow,1.f-float(j)/H,s.skinMm);
        }
        color=glm::max(color/float(ss*ss),V(0));
        color=color*(V(1)+.20f*color)/(V(1)+.60f*color);
        const auto rgb=glm::uvec3(glm::clamp(glm::sqrt(color)*255.f+.5f,V(0),V(255)));
        p.pixels[y*width+x]=0xff000000u|(rgb.r<<16)|(rgb.g<<8)|rgb.b;
    }
}
inline void Refresh(Editor& e,unsigned outfit,bool raised,double clock=0,bool skinScattering=true){
    auto& p=e.preview;
    const bool inventory=e.page==Inventory;
    auto model=inventory?e.saved:e.draft;
    model.look=model.look.Worn(e.gain,e.fullness,e.bruises);
    const auto form=inventory?e.equippedBody:model.body;
    const int motion=e.page==Movement?int(e.activity):-1;
    const bool start=motion!=p.activity || p.profile!=model;
    if(motion!=p.activity)p.ready=false;
    p.posed=motion>=0;p.activity=motion;
    if(!p.ready || p.profile!=model || p.face!=e.face || p.form!=form || p.outfit!=outfit || p.visor!=unsigned(raised)){
        p.profile=model;p.face=e.face;p.form=form;p.outfit=outfit;p.visor=raised;
        p.mesh=form<2?Build(model,e.face,outfit,raised):AstronautMesh::Build(true,AstronautMesh::Style(form));
        p.ready=false;
    }
    const bool animate=p.posed && (start || (e.playing && clock-p.lastFrame>=1./30.-.0001));
    if(animate){
        auto& gait=p.gait;
        const float dt=start?.6f:float(std::clamp(clock-p.lastFrame,0.,.1));
        if(start){gait={};gait.style=AstronautMesh::Style(form);p.elapsed=0;}
        p.lastFrame=clock;
        gait.SetMovement(model.look,motion==Crouch,motion==Sneak);
        const glm::vec2 move(0,motion==Crouch?0.f:1.f);
        for(float t=0;t<dt;t+=1.f/60){
            if(motion==Jump && p.elapsed>=.42f){gait.Jump();p.elapsed=-1.08f;}
            const float step=std::min(dt-t,1.f/60);
            gait.Advance(step,move,{0,1},motion==Run,9.81f,0,[](glm::vec2){return 0.f;});
            p.elapsed+=step;
        }
        p.bones=gait.Bones(0,0,0,0);
        if(model.look[Mode])p.bones=CasualPose(p.bones,form==1);
        else SuitPhysics::SeatHelmet(p.bones);
        for(auto& bone:p.bones)bone[3].y+=gait.Height();
    }
    const bool fast=e.drag>=0 || (p.posed && e.playing);
    if(!p.ready || p.angle!=e.angle || p.dragging!=fast || p.skinScattering!=skinScattering || animate){
        p.angle=e.angle;p.dragging=fast;p.skinScattering=skinScattering;
        Raster(p);p.ready=true;
    }
}
}
