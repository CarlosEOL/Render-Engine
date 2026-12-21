#pragma once
#include "RingDeck.h"
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <array>
#include <cmath>
#include <vector>

// Original procedural interpretation of the twelve-module Endurance silhouette.
// The Sketchfab reference is viewed, not imported. Coordinates are physical metres.
namespace EnduranceModel {
struct Vertex { glm::vec3 position,color,roughnessVisibilityMetallic; };
inline constexpr float moduleRadiusMetres=RingDrive::moduleRadius;
// Enlarge each pressure module in the plane of the ring. Keep the
// axial dimension, docking sleeve and crew hatch in physical metres.
inline constexpr float planScale=moduleRadiusMetres/25.f, railHalf=4.6f*planScale;
inline constexpr int accessModule=11;
inline constexpr glm::vec3 accessHatch(-4.58f*planScale,1.65f*planScale,4.255f);
inline glm::vec3 ModuleAxis(int module){
    const float angle=glm::two_pi<float>()*(module+.5f)/12;
    return {std::cos(angle),std::sin(angle),0};
}

// The Ranger berths need a clear approach along +Z. Tie both module ends
// into the outside of the capture sleeve, leaving its bore unobstructed.
// Arguments are radial, tangential and axial metres relative to the link.
template<typename Emit>
inline void DockBraces(Emit emit){
    for(float side:{-1.f,1.f}){
        const glm::vec3 lug(0,side*1.59f,-1.93f);
        emit(lug,glm::vec3(0,side*railHalf,-1.93f),.32f);
        for(float edge:{-1.f,1.f})
            emit(lug,glm::vec3(edge*1.8f,side*railHalf,-2.55f),.17f);
    }
}

inline std::vector<Vertex> Build(bool detailed=true){
    std::vector<Vertex> vertices;vertices.reserve(detailed?64000:5000);
    struct Finish {
        glm::vec3 tint;
        float roughness,metallic=0,emission=0;
        Finish operator*(float scale) const {return {tint*scale,roughness,metallic};}
    };
    // The hull and radiators are painted. Exposed alloy and foil use their
    // linear tint as the colour of specular reflection.
    const Finish hull{{.77f,.79f,.78f},.62f},frame{{.36f,.40f,.42f},.48f,1.f},panel{{.045f,.061f,.069f},.82f};
    const Finish foil{{.90f,.64f,.23f},.31f,1.f},trim{{.65f,.68f,.68f},.36f,1.f},black{{.017f,.022f,.025f},.91f};
    const Finish glass{{.035f,.095f,.14f},.13f};
    const Finish ceramic{{.155f,.184f,.193f},.54f},copper{{.72f,.33f,.13f},.38f,.94f};
    const Finish cabin{{1.f,.59f,.26f},.28f,0,1.25f},guide{{.12f,.74f,1.f},.24f,0,2.1f},
        legend{{.73f,.89f,1.f},.28f,0,1.4f},indexLight{{1.f,.32f,.036f},.26f,0,2.35f};
    glm::vec3 origin(0),x(1,0,0),y(0,1,0),z(0,0,1);
    const auto transform=[&](const glm::vec3& p){return origin+x*p.x+y*p.y+z*p.z;};
    // Bake a local visibility approximation once in metres. Recesses lose sky
    // exposure at the hull, between modules, and inside the docking collars.
    const auto visibility=[&](glm::vec3 p){
        if(!detailed)return .93f;
        const float axial=std::abs(p.z);
        if(origin!=glm::vec3(0)){
            const float rim=glm::max(std::abs(p.x+.15f)-3.45f,std::abs(p.y)-2.72f);
            const float recess=(1.f-glm::smoothstep(0.f,.55f,std::abs(rim)))
                *glm::smoothstep(3.6f,3.92f,axial)*(1.f-glm::smoothstep(4.f,4.27f,axial));
            const float gap=glm::smoothstep(3.1f,3.8f,std::abs(p.y))*(1.f-glm::smoothstep(2.f,4.f,axial));
            return 1.f-.46f*recess-.32f*gap;
        }
        const float radius=glm::length(glm::vec2(p));
        const float depth=p.z>0?4.f-p.z:5.1f+p.z;
        const float collar=(1.f-glm::smoothstep(1.25f,1.75f,radius))*glm::smoothstep(0.f,1.f,depth);
        const float gap=glm::smoothstep(19.f,23.f,radius/planScale)*(1.f-glm::smoothstep(1.f,3.7f,axial));
        return 1.f-.61f*collar-.4f*gap;
    };
    const auto triangle=[&](glm::vec3 a,glm::vec3 b,glm::vec3 c,const Finish& color){
        for(const auto& p:{a,b,c}){
            // Only luminous triangles repurpose the visibility channel.
            const float exposure=color.emission>0?-color.emission:visibility(p);
            vertices.push_back({transform(p),color.tint,{color.roughness,exposure,color.metallic}});
        }
    };
    const auto quad=[&](glm::vec3 a,glm::vec3 b,glm::vec3 c,glm::vec3 d,const Finish& color){
        triangle(a,b,c,color);triangle(a,c,d,color);
    };
    const auto box=[&](glm::vec3 centre,glm::vec3 size,const Finish& color){
        const auto a=centre-size*.5f,b=centre+size*.5f;
        quad({a.x,a.y,a.z},{b.x,a.y,a.z},{b.x,b.y,a.z},{a.x,b.y,a.z},color);
        quad({a.x,a.y,b.z},{a.x,b.y,b.z},{b.x,b.y,b.z},{b.x,a.y,b.z},color);
        quad({a.x,a.y,a.z},{a.x,a.y,b.z},{b.x,a.y,b.z},{b.x,a.y,a.z},color);
        quad({a.x,b.y,a.z},{b.x,b.y,a.z},{b.x,b.y,b.z},{a.x,b.y,b.z},color);
        quad({a.x,a.y,a.z},{a.x,b.y,a.z},{a.x,b.y,b.z},{a.x,a.y,b.z},color);
        quad({b.x,a.y,a.z},{b.x,a.y,b.z},{b.x,b.y,b.z},{b.x,b.y,a.z},color);
    };
    // Rounded corners with independent straight lands between the radii.
    // The same profile carries across the glazing seals and pressure skins.
    const auto corner=[](int i,int steps,float hx,float hy,float radius){
        const int quadrant=i/(steps+1)%4;
        const float a=glm::half_pi<float>()*(quadrant+float(i%(steps+1))/steps);
        return glm::vec2((quadrant==0 || quadrant==3?1.f:-1.f)*(hx-radius)+radius*std::cos(a),
                         (quadrant<2?1.f:-1.f)*(hy-radius)+radius*std::sin(a));
    };
    const auto beveledBox=[&](glm::vec3 centre,glm::vec3 size,float bevel,const Finish& color){
        const float hx=size.x*.5f,hy=size.y*.5f,hz=size.z*.5f;
        const int steps=detailed?5:2;
        for(int i=0;i<4*(steps+1);++i){
            const auto a=corner(i,steps,hx,hy,bevel),b=corner(i+1,steps,hx,hy,bevel);
            const auto p=centre+glm::vec3(a,-hz),q=centre+glm::vec3(b,-hz);
            const auto r=centre+glm::vec3(b,hz),s=centre+glm::vec3(a,hz);
            quad(p,q,r,s,color);triangle(centre+glm::vec3(0,0,hz),s,r,color);
            triangle(centre-glm::vec3(0,0,hz),q,p,color);
        }
    };
    const auto tube=[&](glm::vec3 a,glm::vec3 b,float ra,float rb,const Finish& color,int segments=10){
        const auto axis=glm::normalize(b-a);
        const auto u=glm::normalize(glm::cross(axis,std::abs(axis.y)<.9f?glm::vec3(0,1,0):glm::vec3(1,0,0)));
        const auto v=glm::cross(axis,u);
        for(int i=0;i<segments;++i){
            const float angle=glm::two_pi<float>()*i/segments,next=glm::two_pi<float>()*(i+1)/segments;
            const auto p=u*std::cos(angle)+v*std::sin(angle),q=u*std::cos(next)+v*std::sin(next);
            quad(a+p*ra,a+q*ra,b+q*rb,b+p*rb,color);
        }
    };
    // Axial end plates and annuli share the adjacent tube's facet count.
    const auto plate=[&](glm::vec3 centre,float inner,float outer,const Finish& color,int segments=10){
        for(int i=0;i<segments;++i){
            const float a=glm::two_pi<float>()*i/segments,b=glm::two_pi<float>()*(i+1)/segments;
            const glm::vec3 p(std::cos(a),std::sin(a),0),q(std::cos(b),std::sin(b),0);
            if(inner==0)triangle(centre,centre+p*outer,centre+q*outer,color);
            else quad(centre+p*inner,centre+p*outer,centre+q*outer,centre+q*inner,color);
        }
    };
    // Interrupted approach arcs leave space for the mechanical catches.
    // A single amber segment identifies the roll reference at the top.
    const auto approach=[&](glm::vec3 centre,float radius){
        const int steps=detailed?4:1;
        for(int k=0;k<8;++k){
            const auto point=[&](int step,float r){
                const float theta=(k+.19f+.62f*step/steps)*glm::quarter_pi<float>();
                return centre+glm::vec3(std::cos(theta),std::sin(theta),0)*r;
            };
            for(int i=0;i<steps;++i)
                quad(point(i,radius-.04f),point(i,radius+.04f),point(i+1,radius+.04f),
                     point(i+1,radius-.04f),k==1?indexLight:guide);
        }
    };
    // Readable module numbers 01–12 on both sides, with the outer rim
    // underfoot. Rotate the baseline for the reverse face.
    const auto identifier=[&](int number,float side){
        constexpr int digits[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
        const glm::vec3 right(0,side,0),up(-1,0,0);
        const glm::vec3 centre(4.65f,-1.65f,side*4.14f);
        const auto line=[&](glm::vec3 c,float width,float height){
            const auto u=right*width,v=up*height;
            quad(c-u-v,c+u-v,c+u+v,c-u+v,legend);
        };
        for(int i=0;i<2;++i){
            const auto c=centre+right*(i==0?-.185f:.185f);
            const int mask=digits[i==0?number/10:number%10];
            if(mask&1) line(c+up*.182f,.093f,.016f);
            if(mask&2) line(c+right*.11f+up*.091f,.016f,.071f);
            if(mask&4) line(c+right*.11f-up*.091f,.016f,.071f);
            if(mask&8) line(c-up*.182f,.093f,.016f);
            if(mask&16)line(c-right*.11f-up*.091f,.016f,.071f);
            if(mask&32)line(c-right*.11f+up*.091f,.016f,.071f);
            if(mask&64)line(c,.093f,.016f);
        }
    };
    // The module shoulders roll into the axial end plates. Preserve the
    // flat EVA deck and the clear tangential passages between modules.
    const auto shell=[&](const Finish& tint,float taper){
        constexpr int steps=7;
        const auto rim=[&](int i,float inset,float axial){
            return glm::vec3(corner(i,steps,5.4f-inset,3.75f-inset,1.24f-inset),axial);
        };
        const float shoulder=3.9f-taper;
        for(int i=0;i<4*(steps+1);++i){
            const int j=i+1;
            quad(rim(i,0,-shoulder),rim(j,0,-shoulder),rim(j,0,shoulder),rim(i,0,shoulder),tint);
            for(float side:{-1.f,1.f}){
                auto a=rim(i,0,side*shoulder),b=rim(j,0,side*shoulder);
                for(int band=1;band<=4;++band){
                    const float angle=band*glm::half_pi<float>()*.25f;
                    const float inset=.29f*(1.f-std::cos(angle)),axial=side*(shoulder+taper*std::sin(angle));
                    const auto c=rim(j,inset,axial),d=rim(i,inset,axial);
                    quad(a,b,c,d,band==4?trim:tint);
                    a=d;b=c;
                }
                triangle(a,b,z*(side*3.9f),tint);
            }
        }
    };
    for(int module=0;module<12;++module){
        x=ModuleAxis(module);y={-x.y,x.x,0};z={0,0,1};origin=x*moduleRadiusMetres;
        x*=planScale;y*=planScale;
        const auto tint=hull*(module%3==0?.96f:module%3==1?1.f:1.035f);
        if(!detailed){
            beveledBox({0,0,0},{10.8f,7.5f,7.8f},1.24f,tint);
            // At distance the slats and mullions collapse to a single inset.
            const bool window=module%3==0;
            const float h=window?1.18f:2.72f;
            for(float face:{-4.f,4.f}){
                quad({-3.5f,-h,face},{3.2f,-h,face},{3.2f,h,face},{-3.5f,h,face},window?glass:panel*1.9f);
                if(window){
                    const float f=face*1.01f;
                    quad({-3.f,.74f,f},{2.7f,.74f,f},{2.7f,.84f,f},{-3.f,.84f,f},cabin);
                }
            }
            if(module==7){
                tube({-4.62f,-.62f,3.8f},{-4.62f,-.62f,8.2f},.18f,.12f,trim,4);
                tube({-4.62f,-.62f,8.2f},{-4.62f,-.62f,8.75f},.20f,1.55f,hull,6);
            }
            continue;
        }
        shell(tint,module%3==0?.58f:.34f);
        // Axial equipment faces: recessed dark radiators, bright perimeter rails,
        // seam strips, hatches and small service boxes on both faces.
        for(float side:{-1.f,1.f}){
            box({-.15f,0,side*3.94f},{7.5f,5.9f,.12f},frame);
            if(module%3==0){
                // Four observation bays break up the repeating radiator pattern.
                beveledBox({-.15f,0,side*4.08f},{7.1f,4.95f,.28f},.56f,tint);
                beveledBox({-.15f,0,side*4.25f},{6.65f,2.42f,.16f},.41f,black);
                // Four separately raked panes. The outer panes fold back
                // towards the shell and share a polished weather strip.
                const auto pane=[&](int k,float v){
                    const bool end=k==0 || k==4;
                    return glm::vec3(-.15f+(k-2)*1.55f,v*(end?.86f:1.1f),
                                     side*(end?4.34f:4.42f));
                };
                for(int k=0;k<4;++k){
                    const auto a=pane(k,-1),b=pane(k+1,-1),c=pane(k+1,1),d=pane(k,1);
                    quad(a,b,c,d,glass);
                    // A warm inset strip follows each raked pane without
                    // turning the entire reflective glass surface luminous.
                    const auto lamp=[&](float u,float v){
                        return glm::mix(pane(k,v),pane(k+1,v),u)+z*(side*.009f);
                    };
                    quad(lamp(.11f,.69f),lamp(.89f,.69f),lamp(.89f,.78f),lamp(.11f,.78f),cabin);
                    quad(a,b,b-z*side*.10f,a-z*side*.10f,ceramic);
                    quad(d,c,c-z*side*.10f,d-z*side*.10f,trim);
                }
                for(int k=1;k<4;++k)
                    box({pane(k,0).x,0,side*4.39f},{.12f,2.32f,.15f},trim);
                box({-.15f,-1.32f,side*4.27f},{6.5f,.22f,.24f},foil);
                box({-.15f,1.38f,side*4.31f},{6.42f,.21f,.27f},ceramic);
                for(float edge:{-1.f,1.f})
                    box({-.15f+edge*2.32f,1.8f,side*4.24f},{1.45f,.39f,.08f},frame);
            }else{
                box({-.15f,0,side*4.025f},{6.7f,5.2f,.06f},panel);
                // Sloping louvres span the panel between its two raised jambs.
                for(int slat=0;slat<6;++slat){
                    const float h=-2.38f+slat*.84f;
                    quad({-3.5f,h,side*4.05f},{3.2f,h,side*4.05f},
                         {3.2f,h+.53f,side*4.21f},{-3.5f,h+.53f,side*4.21f},panel*1.65f);
                    quad({-3.5f,h+.53f,side*4.21f},{3.2f,h+.53f,side*4.21f},
                         {3.2f,h+.53f,side*4.05f},{-3.5f,h+.53f,side*4.05f},trim);
                }
                for(float edge:{-1.f,1.f})
                    box({-.15f+edge*3.38f,0,side*4.1f},{.13f,5.24f,.27f},trim);
                // Single and twin coolant headers distinguish the two banks.
                // Their caps stay flush with the ridges of the EVA deck.
                const int headers=module%3;
                for(int i=0;i<headers;++i){
                    const float u=-.15f+(i-.5f*(headers-1))*2.24f;
                    box({u,0,side*4.12f},{.21f,5.26f,.18f},ceramic);
                    box({u,0,side*4.20f},{.068f,5.16f,.03f},copper);
                    for(float end:{-1.f,1.f})
                        box({u,end*2.51f,side*4.15f},{.37f,.20f,.13f},trim);
                }
            }
            for(float edge:{-1.f,1.f}){
                box({-.15f,edge*2.87f,side*4.07f},{7.65f,.23f,.17f},tint*1.08f);
                box({edge*3.80f,0,side*4.07f},{.23f,5.55f,.17f},tint*1.08f);
            }
            box({4.65f,-1.65f,side*3.98f},{.73f,1.75f,.16f},frame);
            box({4.65f,-1.65f,side*4.09f},{.46f,1.4f,.08f},black);
            identifier(module+1,side);
            if(module==accessModule && side>0){
                // Crew hatch, contrasting sill and recessed pull bar.
                x/=planScale;y/=planScale;
                beveledBox(accessHatch-z*.22f,{1.26f,1.96f,.30f},.20f,foil);
                beveledBox(accessHatch-z*.10f,{1.06f,1.76f,.14f},.15f,frame);
                box(accessHatch-z*.05f,{.75f,.14f,.10f},hull);
                for(float end:{-1.f,1.f}){
                    box(accessHatch+glm::vec3(0,end*.56f,-.05f),{.45f,.10f,.08f},foil);
                    box(accessHatch+glm::vec3(end*.47f,0,-.026f),{.047f,1.32f,.018f},guide);
                    box(accessHatch+glm::vec3(0,end*.795f,-.026f),{.59f,.051f,.018f},guide);
                }
                x*=planScale;y*=planScale;
            }else{
                box({-4.62f,1.65f,side*4.04f},{.72f,1.80f,.30f},tint*.85f);
                box({-4.63f,1.65f,side*4.22f},{.40f,1.22f,.07f},black);
            }
            // Discrete ochre corner marks keep the mostly white modules readable.
            box({4.70f,2.85f,side*4.00f},{.70f,.33f,.22f},foil);
        }
        // Peripheral panel seams, recessed side services and external tanks.
        for(float side:{-1.f,1.f}){
            for(float seam:{-3.6f,0.f,3.6f})box({seam,side*3.765f,0},{.065f,.04f,7.6f},frame);
            box({0,side*3.79f,-.4f},{6.4f,.09f,3.8f},panel);
            for(int rib=0;rib<5;++rib)box({-2.8f+rib*1.4f,side*3.86f,-.4f},{.08f,.08f,3.85f},trim);
            tube({-3.3f,side*3.97f,2.65f},{3.2f,side*3.97f,2.65f},.23f,.23f,trim);
            for(float end:{-3.3f,3.2f})box({end,side*3.96f,2.65f},{.32f,.58f,.68f},frame);
        }
        // Inner radial airlock and surrounding insulation patches.
        box({-5.43f,0,0},{.11f,3.4f,4.3f},frame);
        box({-5.51f,0,0},{.10f,2.55f,3.25f},trim);
        box({5.43f,0,-2.3f},{.13f,6.1f,1.1f},foil*.75f);
        box({5.45f,0,.85f},{.16f,5.75f,3.9f},frame);
        for(float door:{-1.f,1.f})
            box({5.55f,door*1.35f,.85f},{.12f,2.55f,3.55f},tint*.87f);
        // Recessed tracks and split access panels on the exposed outer rim.
        for(float end:{-1.f,1.f}){
            box({5.56f,end*2.72f,.85f},{.10f,.12f,3.82f},trim);
            box({5.52f,end*1.72f,-2.28f},{.045f,1.7f,.73f},ceramic);
            for(float h:{-.12f,.12f})
                box({5.55f,end*1.72f,-2.28f+h},{.037f,1.46f,.065f},black);
            box({-5.51f,end*1.48f,0},{.12f,.18f,3.97f},foil);
        }

        // Seat the antenna on the inboard sill, clear of the engines.
        if(module==7){
            const glm::vec3 mast(-4.62f,-.62f,4.3f);
            beveledBox({mast.x,mast.y,4.1f},{1.28f,1.7f,.54f},.22f,frame);
            tube(mast,mast+z*3.9f,.18f,.12f,trim);
            // Parabolic reflector with a rolled rim and a supported feed.
            const auto dish=[&](float r){return mast+z*(3.89f+.23f*r*r);};
            tube(dish(.20f),dish(.74f),.20f,.74f,hull,20);
            tube(dish(.74f),dish(1.18f),.74f,1.18f,hull,20);
            tube(dish(1.18f),dish(1.55f),1.18f,1.55f,hull,20);
            tube(dish(1.55f),dish(1.55f)+z*.036f,1.55f,1.55f,trim,20);
            for(int i=0;i<4;++i){
                const float a=glm::half_pi<float>()*i;
                const glm::vec3 edge(std::cos(a),std::sin(a),0);
                tube(dish(1.55f)+edge*1.54f,mast+z*5.20f,.033f,.022f,frame,5);
            }
            plate(mast+z*3.9f,0,.20f,frame,20);
            tube(mast+z*3.9f,mast+z*5.29f,.07f,.07f,frame,8);
            tube(mast+z*5.12f,mast+z*5.35f,.21f,.13f,foil,8);
            plate(mast+z*5.12f,.07f,.21f,foil,8);
            plate(mast+z*5.35f,0,.13f,trim,8);
        }
    }
    origin={0,0,0};x={1,0,0};y={0,1,0};z={0,0,1};
    // Narrow paired ring rails and open X braces connect the separate boxes.
    // They leave a visible gap between modules instead of forming a solid torus.
    for(int link=0;link<12;++link){
        const float a=glm::two_pi<float>()*link/12;
        const auto radial=glm::vec3(std::cos(a),std::sin(a),0),tangent=glm::vec3(-radial.y,radial.x,0);
        if(link%6==0){
            const auto centre=radial*moduleRadiusMetres;
            const auto dockPoint=[&](glm::vec3 p){return centre+radial*p.x+tangent*p.y+z*p.z;};
            DockBraces([&](glm::vec3 p,glm::vec3 q,float r){
                if(detailed || r>.2f)tube(dockPoint(p),dockPoint(q),r,r,trim,detailed?8:4);
            });
            const int facets=detailed?16:8;
            const auto back=centre-z*2.8f,front=centre-z*1.3f;
            tube(back,front,1.75f,1.75f,frame,facets);
            tube(back,front,1.34f,1.34f,black,facets);
            plate(back,1.34f,1.75f,foil,facets);
            plate(front,1.34f,1.75f,hull,facets);
            approach(front+z*.009f,1.55f);
            if(detailed){
                for(int k=0;k<8;++k){
                    const float theta=k*glm::quarter_pi<float>();
                    const auto lug=front+glm::vec3(std::cos(theta),std::sin(theta),0)*1.54f;
                    box(lug-z*.01f,{.18f,.18f,.06f},k%2?trim:foil);
                }
            }
            continue;
        }
        if(!detailed){
            const auto c=radial*moduleRadiusMetres;
            tube(c-tangent*railHalf,c+tangent*railHalf,.54f,.54f,trim,4);
            const auto engine=radial*(moduleRadiusMetres+.8f);
            tube(engine-z*2.8f,engine+z*2.5f,1.f,1.36f,trim,6);
            plate(engine+z*2.5f,0,1.36f,black,6);
            continue;
        }
        for(float axial:{-1.8f,1.8f}){
            const auto c=radial*moduleRadiusMetres+glm::vec3(0,0,axial);
            tube(c-tangent*railHalf,c+tangent*railHalf,.37f,.37f,trim);
        }
        const auto mid=radial*(moduleRadiusMetres-.5f);
        for(float side:{-1.f,1.f})
            tube(mid-tangent*railHalf+z*(side*1.8f),mid+tangent*railHalf-z*(side*1.8f),.15f,.15f,frame);
        {
            // Engine throat, flared nozzle and dark open mouth in each gap.
            const auto centre=radial*(moduleRadiusMetres+.8f);
            tube(centre+glm::vec3(0,0,-2.8f),centre+glm::vec3(0,0,-.5f),1.0f,1.0f,hull);
            tube(centre-z*.5f,centre+z*.16f,.72f,.79f,copper);
            tube(centre+z*.16f,centre+z*2.32f,.79f,1.34f,ceramic);
            tube(centre+z*2.32f,centre+z*2.5f,1.34f,1.36f,trim);
            plate(centre+z*2.5f,1.22f,1.36f,trim);
            tube(centre+z*2.5f,centre+z*1.65f,1.22f,.70f,black);
            plate(centre-z*2.8f,0,1.f,frame);
            plate(centre-z*.5f,.72f,1.f,foil);
            plate(centre+z*1.65f,0,.70f,black);
        }
    }
    if(!detailed){
        box({0,0,-2.2f},{1.35f,2.f*moduleRadiusMetres,.6f},trim);
        box({0,0,-2.2f},{7.2f,5.2f,2.f},foil);
        tube(-z*5.1f,z*4.f,1.75f,1.75f,hull,8);
        for(float face:{-5.1f,4.f}){
            plate(z*face,0,1.75f,frame,8);
            approach(z*(face+std::copysign(.012f,face)),1.68f);
        }
        return vertices;
    }
    // Carry the spine all the way to the two transverse rails.
    for(float side:{-1.f,1.f}){
        box({0,side*moduleRadiusMetres,-2.f},{2.55f,1.18f,1.15f},frame);
        tube({side*.75f,-moduleRadiusMetres,-2.2f},{side*.75f,moduleRadiusMetres,-2.2f},.28f,.28f,hull);
        constexpr int sections=10;
        constexpr float span=(moduleRadiusMetres-2.5f)/sections;
        for(int section=0;section<sections;++section){
            const float a=side*(2.5f+section*span),b=a+side*span;
            tube({-.75f,a,-2.2f},{.75f,b,-2.2f},.13f,.13f,frame,6);
            tube({.75f,a,-2.2f},{-.75f,b,-2.2f},.13f,.13f,frame,6);
            if(section+1<sections){
                box({0,b,-2.2f},{1.50f,.21f,.28f},trim);
                for(float edge:{-1.f,1.f})
                    box({edge*.75f,b,-2.2f},{.59f,.32f,.59f},section%2?frame:foil);
            }
        }
    }
    // Recess the central hatches into flared capture collars on both ends.
    tube({0,0,-4.1f},{0,0,3.f},1.39f,1.39f,hull,16);
    for(float at:{-3.58f,-1.1f,.15f,1.4f,2.65f}){
        const auto band=z*at;
        tube(band-z*.08f,band+z*.08f,1.45f,1.45f,frame,16);
        for(float edge:{-1.f,1.f})plate(band+z*(edge*.08f),1.39f,1.45f,trim,16);
    }
    for(float side:{-1.f,1.f}){
        const auto root=z*(side>0?3.f:-4.1f),axis=z*side;
        const auto shoulder=root+axis*.58f,lip=root+axis;
        plate(root,1.39f,1.45f,frame,16);
        tube(root,shoulder,1.45f,2.05f,trim,16);
        tube(shoulder,lip,2.05f,2.05f,frame,16);
        plate(lip,1.32f,2.05f,hull,16);
        approach(lip+axis*.009f,1.68f);
        tube(lip,root,1.32f,1.18f,frame,16);
        plate(root,0,1.18f,black,16);
        // Stepped seal, hatch glazing and four diagonal capture guides.
        const auto hatch=root+axis*.11f;
        tube(root,hatch,.99f,.93f,trim,16);
        plate(hatch,.39f,.93f,ceramic,16);
        tube(hatch,hatch+axis*.05f,.39f,.36f,foil,16);
        plate(hatch+axis*.05f,0,.36f,glass,16);
        for(int i=0;i<4;++i){
            const float theta=(i+.5f)*glm::half_pi<float>();
            const glm::vec3 out(std::cos(theta),std::sin(theta),0);
            const glm::vec3 along(-out.y,out.x,0);
            const auto p=lip+out*1.65f;
            const auto q=p-out*.24f+axis*.08f;
            quad(p-along*.25f,p+along*.25f,q+along*.14f,q-along*.14f,frame);
            quad(q-along*.14f,q+along*.14f,q+along*.14f-axis*.09f,q-along*.14f-axis*.09f,copper);
        }
        for(float edge:{-1.f,1.f}){
            box(lip+x*edge*1.7f,{.46f,.69f,.31f},foil);
            box(lip+y*edge*1.7f,{.69f,.46f,.31f},trim);
            tube({side*3.25f,edge*2.2f,-2.2f},{side*.75f,edge*7.f,-2.2f},.2f,.15f,trim,8);
        }
        beveledBox({side*2.5f,0,-2.2f},{2.2f,5.2f,2.0f},.3f,foil);
        box({side*2.5f,0,-2.2f},{2.28f,.6f,2.12f},frame);
    }
    return vertices;
}
} // namespace EnduranceModel
