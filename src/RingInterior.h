#pragma once
#include "RingDeck.h"
#include "VehicleBuilder.h"
#include "RingHabitat.h"

namespace RingInterior {
using V=glm::vec3;
using Mesh=std::vector<AstronautMesh::Vertex>;
constexpr float axis=RingDrive::axisHeight;
constexpr float floor=RingDrive::radius, ceiling=floor-RingDrive::deckHeight, side=RingDrive::halfWidth;
// Keep floor chords under 1.8 metres so the tread stays within two
// centimetres of the cylindrical contact surface.
constexpr int baySlices=16,slices=12*baySlices;
inline V radial(int i){
    const float a=(i%slices)*(RingDrive::turn/slices);
    return V(std::cos(a),0,std::sin(a));
}

// Trim existing module end walls to the continuous annular passage. Split
// triangles at the two side planes and the two concentric polygonal prisms.
// Keep the exterior pieces, including their original finish and winding.
constexpr int paneFinish=24;
constexpr float portRadius=floor-1.72f,halfWidth=2.80f,halfHeight=1.12f;
inline V moduleAxis(int module){return radial(slices-baySlices/2-module*baySlices);}
inline void Carve(Mesh& mesh,size_t first,int port=-1){
    Mesh cut;
    cut.reserve(mesh.size()-first);
    using Poly=std::vector<V>;
    Poly poly,inside,outside;
    const V up(0,1,0);
    const float half=glm::pi<float>()/slices,scale=std::cos(half);
    std::array<V,slices> normals;
    for(int i=0;i<slices;++i)normals[i]=glm::normalize(radial(i)+radial(i+1));
    for(size_t i=first;i<mesh.size();i+=3){
        const auto& src=mesh[i];
        poly={src.position,mesh[i+1].position,mesh[i+2].position};
        auto emit=[&](const Poly& face){
            for(size_t j=2;j<face.size();++j){
                if(glm::length(glm::cross(face[j-1]-face[0],face[j]-face[0]))<1e-8f)continue;
                for(auto p:{face[0],face[j-1],face[j]}){cut.push_back(src);cut.back().position=p;}
            }
        };
        auto trim=[&](V n,float bound,bool save){
            if(poly.empty())return;
            inside.clear();outside.clear();
            auto a=poly.back();
            float da=glm::dot(a,n)-bound;
            for(auto b:poly){
                const float db=glm::dot(b,n)-bound;
                if((da>0)!=(db>0)){
                    const auto v=glm::mix(a,b,da/(da-db));
                    inside.push_back(v);outside.push_back(v);
                }
                (db>0?outside:inside).push_back(b);
                a=b;da=db;
            }
            if(save)emit(outside);
            poly.swap(inside);
        };
        if(port>=0){
            // Cut the same rectangular sightline through both sides of the
            // annulus, including equipment skins, trim and the interior wall.
            const auto r=moduleAxis(port),t=glm::cross(r,up);
            // Preserve untouched triangles byte-for-byte. Clipping unrelated
            // sectors against infinite planes creates T-junctions on the seams.
            const auto beyond=[&](V n,float limit){
                return std::all_of(poly.begin(),poly.end(),[&](V p){return glm::dot(p,n)>limit;});
            };
            if(beyond(t,halfWidth) || beyond(-t,halfWidth) ||
               beyond(r,portRadius+halfHeight) || beyond(-r,-portRadius+halfHeight)){
                cut.insert(cut.end(),mesh.begin()+i,mesh.begin()+i+3);
                continue;
            }
            trim(-r,-portRadius+halfHeight,true);
            trim(r,portRadius+halfHeight,true);
            trim(t,halfWidth,true);
            trim(-t,halfWidth,true);
            continue;
        }
        trim(up,axis+side+.01f,true);
        trim(-up,-axis+side+.01f,true);
        if(poly.empty())continue;
        for(auto n:normals){trim(n,(floor+.01f)*scale,true);if(poly.empty())break;}
        if(poly.empty())continue;
        for(auto n:normals){trim(n,(ceiling-.01f)*scale,false);if(poly.empty())break;}
        emit(poly);
    }
    mesh.resize(first);
    mesh.insert(mesh.end(),cut.begin(),cut.end());
}

inline void Append(Mesh& mesh,bool detail){
    Fleet::Builder b{mesh,detail};
    constexpr V chalk(.66f,.73f,.76f),ink(.036f,.059f,.093f),trim(.19f,.27f,.34f),
        teal(.10f,.68f,.80f),gold(1,.37f,.064f),light(.7f,1.08f,1.3f);
    for(int i=0;i<slices;++i){
        const auto a=radial(i),z=radial(i+1);
        auto p=[&](float radius,float x,float t){return V(0,axis+x,0)+glm::mix(a,z,t)*radius;};
        auto band=[&](float r,float x,float y,float u,float v,V color,int mat=6){
            b.quad(p(r,x,u),p(r,x,v),p(r,y,v),p(r,y,u),color,mat);
        };
        const bool lift=i==0 || i==slices-1;
        const auto signal=lift?gold:(i/baySlices)%2?teal:V(.27f,.51f,.84f);
        band(floor,-side,side,0,1,ink);
        band(ceiling,side,-side,0,1,chalk);
        for(float sign:{-1.f,1.f}){
            auto wall=[&](float x,float r,float s,float u,float v,V tint,int mat=6){
                if(sign<0)std::swap(r,s);
                b.quad(p(r,x*sign,u),p(r,x*sign,v),p(s,x*sign,v),p(s,x*sign,u),tint,mat);
            };
            wall(side,ceiling,floor,0,1,trim);
            if(!detail)continue;
            wall(side-.01f,ceiling+.14f,floor-.17f,.032f,.968f,lift?ink:chalk);
            wall(side-.02f,floor-1.46f,floor-1.30f,.032f,.968f,signal);
            wall(side-.025f,floor-.38f,floor-.18f,.032f,.968f,ink);
            wall(side-.03f,floor-2.92f,floor-2.87f,.14f,.86f,light,Fleet::Light);
            wall(side-.024f,ceiling+.2f,ceiling+.42f,.12f,.88f,ink);
            for(int bar=0;bar<=i/baySlices;++bar){
                const float t=.12f+bar*.064f;
                wall(side-.032f,ceiling+.24f,ceiling+.38f,t,t+.03f,signal,Fleet::Light);
            }
            band(floor-.012f,sign*1.21f,sign*1.27f,0,1,signal,Fleet::Light);
            band(ceiling+.016f,sign*.57f,sign*.77f,.065f,.935f,light,Fleet::Light);
            if(lift){
                wall(side-.05f,floor-2.28f,floor-.02f,.23f,.77f,trim);
                for(float t:{.23f,.49f,.75f})wall(side-.056f,floor-2.28f,floor-.02f,t,t+.02f,gold,Fleet::Light);
            }
        }
        if(detail){
            band(floor-.009f,-1.12f,1.12f,.014f,.986f,trim);
            band(floor-.015f,-.03f,.03f,.17f,.82f,signal);
            if(lift)band(floor-.021f,-1.25f,1.25f,.05f,.13f,gold,Fleet::Light);
        }
    }
}

// Alternating observation modules and paired photovoltaic banks. Each
// aperture has a continuous reveal between the corridor and outer skin.
inline void Equipment(Mesh& mesh,size_t first,bool detail){
    for(int m=0;m<12;m+=3)Carve(mesh,first,m);
    Fleet::Builder b{mesh,detail};
    const V up(0,1,0),alloy(.55f,.63f,.69f),gasket(.028f,.045f,.062f);
    for(int m=0;m<12;++m){
        const V r=moduleAxis(m),t=glm::cross(r,up);
        const glm::mat3 basis(r,up,t);
        for(float s:{-1.f,1.f}){
            auto box=[&](float radius,float y,float x,V half,V color,int mat=Fleet::Metal){
                b.box(r*radius+up*(axis+s*y)+t*x,half,color,mat,0,basis);
            };
            if(m%3==0){
                constexpr float inner=side-.06f,outer=4.54f;
                constexpr float mid=.5f*(outer+inner),depth=.5f*(outer-inner);
                for(float edge:{-1.f,1.f}){
                    box(portRadius+edge*halfHeight,mid,0,{.045f,depth,halfWidth+.05f},alloy);
                    box(portRadius,mid,edge*halfWidth,{halfHeight,depth,.044f},alloy);
                    for(float y:{inner,outer}){
                        box(portRadius+edge*halfHeight,y,0,{.088f,.04f,halfWidth+.09f},gasket);
                        box(portRadius,y,edge*halfWidth,{halfHeight,.04f,.088f},gasket);
                    }
                    if(detail)box(portRadius-.63f,mid,edge*(halfWidth-.054f),
                                  {.024f,depth-.15f,.013f},{.34f,.76f,.93f},Fleet::Light);
                }
                box(portRadius,4.48f,0,{halfHeight,.065f,.035f},alloy);
                continue;
            }
            constexpr float centre=RingDrive::moduleRadius-.30f;
            box(centre,4.265f,0,{6.62f,.05f,5.22f},alloy);
            box(centre,4.33f,0,{6.44f,.022f,5.06f},gasket);
            const int cols=detail?10:2,rows=detail?8:2;
            const float w=12.78f/cols,h=10.f/rows;
            for(int j=0;j<rows;++j)for(int k=0;k<cols;++k){
                const float u=centre+(k+.5f-cols*.5f)*w,v=(j+.5f-rows*.5f)*h;
                const auto cell=V(.039f,.10f,.21f)*(.85f+.055f*((k*7+j*13+m)%6));
                box(u,4.365f,v,{w*.477f,.012f,h*.48f},cell,Fleet::Polished);
                if(detail)box(u,4.379f,v,{w*.467f,.002f,.006f},{.32f,.46f,.53f});
            }
            box(centre,4.39f,0,{6.5f,.025f,.037f},alloy);
            box(centre,4.39f,0,{.037f,.025f,5.06f},alloy);
        }
    }
}

// Keep these last in the rotating range for a separate glass pass.
// Winding points outside on both sides. Collision keeps the same panes.
constexpr int glassVertices=4*2*6;
inline void Glass(Mesh& mesh){
    Fleet::Builder b{mesh,false};
    for(int m=0;m<12;m+=3)for(float sign:{-1.f,1.f}){
        const V r=moduleAxis(m),up(0,1,0),t=glm::cross(r,up);
        const auto centre=r*portRadius+up*(axis+sign*4.48f);
        const V x=t*(halfWidth*sign),y=r*halfHeight;
        b.quad(centre-x-y,centre+x-y,centre+x+y,centre-x+y,{.46f,.55f,.62f},paneFinish);
    }
}

// Two half-length tunnels meet at the docking plane. Only draw them while
// both hatches are aligned, never when the same ramp is used for EVA.
inline void Hall(Mesh& mesh,bool detail){
    Fleet::Builder b{mesh,detail};
    const V ivory(.64f,.71f,.77f),dark(.043f,.074f,.10f),lit(.16f,.86f,1.08f);
    b.box({0,1.215f,-7.8f},{1.18f,.096f,3.01f},ivory,6);
    for(float s:{-1.f,1.f}){
        b.box({1.097f*s,.032f,-7.8f},{.068f,1.098f,3.01f},dark,6);
        for(int i=0;i<6;++i){
            const float z=-5.3f-i;
            b.box({1.025f*s,.06f,z},{.011f,.92f,.46f},ivory,6);
            b.box({1.003f*s,.15f,z},{.013f,.045f,.46f},dark,6);
            b.box({.7f*s,1.11f,z},{.064f,.016f,.39f},lit,Fleet::Light);
            b.box({1.003f*s,-.785f,z},{.016f,.017f,.41f},lit,Fleet::Light);
        }
    }
}
}
