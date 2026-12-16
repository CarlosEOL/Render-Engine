#pragma once
#include "HybridDetail.h"

// Small, +Z facing suit companions. IDs follow the wildlife catalog, with
// bird habitats immediately after the seven ocean species.
namespace HybridWild {
inline void Build(Fleet::Builder& mesh,unsigned species,bool adult){
    using namespace Fleet;
    constexpr unsigned gull=Wildlife::KindCount,swallow=gull+1,goose=gull+2;
    if(species>goose)return;
    const bool bird=species>=gull,shark=species==Wildlife::Shark,dolphin=species==Wildlife::Dolphin;
    const bool turtle=species==Wildlife::Turtle,tang=species==Wildlife::BlueTang;
    const bool clown=species==Wildlife::Clownfish,pennant=species==Wildlife::Pennant;
    constexpr V ink(.015f,.027f,.045f),pearl(.89f,.93f,.94f),slate(.13f,.19f,.25f);
    constexpr V gold(1.f,.62f,.055f),orange(.98f,.234f,.029f),light(.09f,.82f,1.f);
    constexpr V blue(.035f,.205f,.87f),olive(.23f,.41f,.17f),mint(.65f,.84f,.44f);
    constexpr V coat[]={V(.08f,.57f,.61f),V(.15f,.285f,.39f),V(.235f,.50f,.68f),
        olive,blue,orange,pearl,pearl,V(.045f,.115f,.23f),V(.047f,.05f,.061f)};
    const V skin=coat[species],accent=tang||pennant||species==gull?gold:
        turtle?mint:species==swallow?V(.72f,.176f,.067f):clown?pearl:light;
    const auto start=mesh.vertices.size();
    // Ellipsoids along a segment give feather shafts, toes and flukes
    // soft ends without the sharp caps of a cylinder.
    auto leaf=[&](V a,V b,float w,float h,V color,int finish=Matte){
        mesh.oval((a+b)*.5f,{w,h,glm::distance(a,b)*.5f},color,finish,Builder::axes(b-a));
    };
    // The curved spines of the fins share an inner ridge and a tapered rim.
    auto fin=[&](V root,V back,V tip,V bend,V normal,V color,V trim){
        const int spans=mesh.detail?12:5;
        const auto rim=[&](float t,float u){
            const V leading=glm::mix(glm::mix(root,bend,t),glm::mix(bend,tip,t),t);
            const V trailing=glm::mix(back,tip,t);
            return glm::mix(leading,trailing,u);
        };
        const V across=back-root;
        if(glm::dot(glm::cross(normal,tip-root),across)<0)normal=-normal;
        mesh.sweep<12>(mesh.detail?16:8,spans,true,[&](auto& row,V d){
            for(int j=0;j<=spans;++j){
                const float t=float(j)/spans;
                const float width=glm::smoothstep(0.f,.20f,t);
                const float u=.5f+.5f*d.x*width;
                const V pos=rim(t,u)+normal*(d.y*width*(1-t));
                const V slope=rim(t+.001f,u)-rim(t-.001f,u);
                const V tangent=.5f*(rim(t,0)-rim(t,1))*d.y+normal*((1-t)*d.x);
                const V n=j==spans?glm::normalize(slope):glm::normalize(glm::cross(tangent,slope));
                const float band=glm::smoothstep(.68f,.91f,t+.13f*d.x);
                row[j]={pos,n,glm::mix(color,trim,band)*(.92f+.08f*d.y),0,Matte};
            }
        });
    };
    const float hip=adult?.093f:.051f,neck=adult?.222f:.169f;
    const float chest=.5f*(hip+neck);
    const float y=neck+(adult?.069f:.086f)+(species==goose?.016f:0.f);
    const float width=(adult?.067f:.091f)*(tang||pennant?.88f:shark?1.10f:1.f);
    const float height=(adult?.065f:.085f)*(pennant?1.12f:shark? .81f:1.f);
    const float length=adult?.067f:.084f;
    const V head(0,y,.012f),radii(width,height,length);
    const V shell=adult?V(.64f,.725f,.79f):pearl;
    // Hardsuit and pressure collar. Infants sit low on stubby booties,
    // adults stand on separate greaves and carry a larger life-support unit.
    mesh.section(HybridMesh::Body);
    mesh.oval({0,chest,0},{adult?.068f:.062f,.5f*(neck-hip)+.027f,.053f},shell,Fabric);
    mesh.ring({0,neck-.008f,0},{0,1,0},.055f,.009f,ink,Rubber);
    mesh.ring({0,neck+.002f,0},{0,1,0},.056f,.004f,accent,Paint);
    mesh.oval({0,neck+.012f,0},{.044f,.041f,.042f},skin,Matte);
    mesh.box({0,chest,.051f},{.031f,.024f,.009f},ink,Rubber,.005f);
    mesh.box({0,chest+.007f,.061f},{.021f,.005f,.002f},light,Light,.001f);
    if(mesh.detail){
        for(int k=-1;k<=1;++k)
            mesh.box({k*.014f,chest-.008f,.061f},{.004f,.003f,.002f},k?slate:orange,Paint);
        mesh.ring({0,hip+.011f,0},{0,1,0},.051f,.005f,slate,Rubber);
    }
    if(turtle){
        mesh.oval({0,chest,-.043f},{.094f,.107f,.060f},mint,Matte);
        mesh.oval({0,chest,-.049f},{.09f,.105f,.060f},V(.15f,.23f,.076f),Matte);
        if(mesh.detail){
            mesh.oval({0,chest,-.104f},{.036f,.041f,.012f},olive,Matte);
            for(int i=0;i<6;++i){
                auto v=Builder::circle(i,6);
                const V p(v.x*.055f,v.y*.065f,-.079f);
                mesh.oval(V(0,chest,0)+p,{.025f,.030f,.016f},olive,Matte,
                          Builder::axes(V(v.x,v.y,-1.5f)));
            }
        }
    }else{
        mesh.box({0,chest,-.055f},{.044f,adult?.067f:.046f,.026f},slate,Metal,.009f);
        mesh.box({0,chest,-.081f},{.033f,.027f,.005f},shell,Paint,.004f);
        if(mesh.detail)for(int k=-1;k<=1;k++)
            mesh.box({0,chest+k*.012f,-.087f},{.022f,.0025f,.002f},ink,Rubber);
    }
    for(float s:{-1.f,1.f}){
        mesh.section(s<0?HybridMesh::Leg:HybridMesh::OtherLeg);
        const V foot(.037f*s,.018f,adult?.012f:.027f);
        mesh.oval(foot,{.030f,.018f,.042f},ink,Rubber);
        mesh.oval(foot+V(0,.012f,0),{.031f,.022f,.042f},shell,Fabric);
        HybridMesh::Sleeve(mesh,foot+V(0,.011f,-.008f),V(.032f*s,hip,.002f),.024f,.03f,slate);
        if(adult){
            mesh.oval({.036f*s,.063f,.021f},{.026f,.025f,.019f},shell,Paint);
            mesh.tube({.036f*s,.044f,0},{.036f*s,.049f,0},.028f,accent,Paint);
        }
        if(mesh.detail)for(int k=-1;k<=1;++k){
            const V toe=foot+V(k*.013f,.005f,.032f);
            mesh.cone(toe,toe+V(.003f*k,-.012f,.018f),.0065f,.001f,bird?gold:accent,Matte,6);
        }
        mesh.section(s<0?HybridMesh::Arm:HybridMesh::OtherArm);
        const V shoulder(s*.059f,neck-.035f,0);
        mesh.oval(shoulder,{.027f,.031f,.033f},shell,Paint);
        const V wrist(s*(adult?.092f:.076f),hip+.024f,.04f);
        HybridMesh::Sleeve(mesh,shoulder,wrist,.024f,.017f,slate);
        mesh.oval(wrist,{.023f,.022f,.023f},skin,Matte);
        if(mesh.detail){
            mesh.ring(glm::mix(shoulder,wrist,.74f),wrist-shoulder,.019f,.0035f,accent,Paint);
            for(int k=-1;k<=1;k++)
                mesh.oval(wrist+V(.011f*k,-.008f,.014f),{.007f,.012f,.009f},turtle?mint:skin,Matte);
        }
        mesh.section(s<0?HybridMesh::Wing:HybridMesh::OtherWing);
        if(bird){
            const V base(.047f*s,chest+.022f,-.042f);
            const V cover=species==gull?V(.42f,.51f,.59f):species==goose?V(.36f,.255f,.14f):skin;
            const int feathers=adult?6:4;
            for(int i=0;i<feathers;++i){
                const float f=float(i)/(feathers-1);
                const V end(s*((adult?.147f:.115f)-.034f*f),
                    chest+(adult?.085f:.038f)-.12f*f,-.091f-.033f*f);
                leaf(base,end,.014f,.014f,i<2?ink:cover);
                if(mesh.detail)leaf(base,glm::mix(base,end,.73f)+V(0,0,.012f),.012f,.011f,cover);
            }
            if(species==swallow)
                leaf({0,hip+.05f,-.044f},{s*.052f,hip-.018f,-.139f},.013f,.009f,skin);
        }else{
            const V base(.065f*s,neck-.031f,-.017f);
            const V end(s*(adult?.151f:.123f),hip+.012f,-.065f);
            fin(base,base+V(0,-.056f,.025f),end,base+V(.048f*s,0,-.021f),
                {0,0,.012f},turtle?olive:skin,accent);
        }
    }
    mesh.section(HybridMesh::Skull);
    const auto skullStart=mesh.vertices.size();
    // Carve broad cheekbones, a narrowing chin and paired orbital recesses
    // into a continuous skull. Differentiate the surface for smooth lighting.
    const auto shape=[&](V p){
        const float eye=std::abs(p.x)-.51f;
        const float orbit=std::exp(-21.f*(eye*eye+(p.y-.08f)*(p.y-.08f)));
        const float cheek=std::exp(-7.f*(p.y+.26f)*(p.y+.26f));
        p.x*=.97f+.105f*cheek-.14f*glm::smoothstep(.38f,1.f,-p.y);
        p.z+=glm::smoothstep(.1f,.8f,p.z)*((bird?.05f:.13f)*cheek-.082f*orbit);
        return head+p*radii;
    };
    const int steps=mesh.detail?(tang||clown?36:25):8;
    mesh.sweep<36>(steps*2,steps,true,[&](auto& row,V d){
        for(int j=0;j<=steps;++j){
            const float a=(float(j)/steps-.5f)*3.14159265f;
            const V p=j==0||j==steps?V(0,j?1.f:-1.f,0):V(d.x*std::cos(a),std::sin(a),-d.y*std::cos(a));
            const V u(-d.y,0,-d.x),v=glm::cross(p,u);
            const V n=glm::normalize(glm::cross(shape(p+.001f*u)-shape(p-.001f*u),
                                                shape(p+.001f*v)-shape(p-.001f*v)));
            row[j]={shape(p),n,skin,0,Matte};
        }
    });
    // Follow the cheek curvature so the mask and bands stay flush at both LODs.
    for(auto i=skullStart;i<mesh.vertices.size();++i){
        auto& v=mesh.vertices[i];
        const V p=(v.position-head)/radii;
        if(clown){
            const float band=std::abs(std::abs(p.x)-.73f+.12f*p.y);
            v.color=glm::mix(pearl,ink,glm::smoothstep(.073f,.184f,band));
            v.color=glm::mix(v.color,skin,glm::smoothstep(.184f,.277f,band));
        }else if(tang){
            const float band=std::abs(p.x);
            const float upper=.8f-.52f*band,lower=.43f-.76f*band;
            v.color=glm::mix(skin,ink,glm::smoothstep(-.072f,.072f,std::min(upper-p.y,p.y-lower)));
        }else if(pennant){
            const float mask=std::max(std::abs(p.x)-.50f,-.60f-p.y);
            v.color=glm::mix(pearl,ink,glm::smoothstep(-.095f,.095f,mask));
            v.color=glm::mix(v.color,gold,glm::smoothstep(.49f,.59f,p.y));
        }else if(turtle){
            v.color=glm::mix(mint,skin,glm::smoothstep(-.42f,-.18f,p.y));
            v.color=glm::mix(v.color,V(.155f,.283f,.12f),glm::smoothstep(.22f,.41f,p.y)*glm::smoothstep(.42f,.64f,std::abs(p.x)));
        }else if(p.y<-.20f)v.color=species==swallow?accent:pearl;
        else if(species==goose && std::abs(p.x)>.64f && p.y<.1f)v.color=pearl;
        v.color*=.82f+.18f*p.y+.08f*p.z;
    }
    const float top=y+height;
    if(bird){
        const V bill=species==gull?gold:species==goose?orange:ink;
        const float tip=species==swallow?.112f:.143f;
        const V base(0,y-.014f,.012f+length*.78f);
        const V end(0,y-.024f,tip);
        const float breadth=species==goose?.032f:.021f;
        leaf(base,end,breadth,.014f,bill);
        leaf(base-V(0,.012f,0),end-V(0,.009f,.003f),breadth*.85f,.007f,
             species==gull?orange:slate);
        if(mesh.detail)for(float s:{-1.f,1.f})
            mesh.oval(glm::mix(base,end,.47f)+V(s*breadth*.45f,.011f,0),{.003f,.002f,.005f},ink,Matte);
        for(int i=-1;i<=1;++i){
            const auto root=head+V(i*.012f,height*.78f,0);
            leaf(root,root+V(i*.015f,(i? .030f:.04f),-.056f),.013f,.012f,
                 species==swallow&&i==0?accent:skin);
        }
    }else if(turtle){
        const V snout=shape(V(0,-.245f,.967f))-V(0,0,.009f);
        mesh.oval(snout,{width*.52f,.020f,.027f},mint,Matte);
        mesh.oval(snout+V(0,-.009f,.020f),{width*.31f,.002f,.005f},ink,Matte);
        for(float s:{-1.f,1.f})
            mesh.oval(snout+V(.009f*s,.006f,.025f),{.0023f,.0028f,.002f},ink,Matte);
    }else{
        const float spine=pennant?.399f:shark?.393f:top+.025f;
        fin({0,top-.016f,.038f},{0,y+.017f,-.061f},{0,spine,pennant?-.11f:-.05f},
            {0,top+.012f,.004f},{.011f,0,0},pennant?pearl:skin,accent);
        if(dolphin){
            leaf({0,y-.014f,length*.95f},{0,y-.019f,.149f},.026f,.016f,skin);
            leaf({0,y-.032f,length*.95f},{0,y-.032f,.145f},.024f,.009f,pearl);
        }else if(shark){
            mesh.oval({0,y-.014f,length},{width*.66f,.023f,.031f},skin,Matte);
            mesh.oval({0,y-.027f,length+.015f},{width*.50f,.012f,.017f},ink,Rubber);
            for(int k=-2;k<=2;++k){
                const V a(k*.012f,y-.021f,length+.032f-.0018f*k*k);
                mesh.cone(a,a-V(0,adult?.013f:.009f,0),.005f,0,pearl,Matte,6);
            }
            if(mesh.detail)for(float s:{-1.f,1.f})for(int k=-1;k<=1;++k)
                leaf({s*width*.98f,y+.01f,.009f+k*.01f},
                     {s*width*.925f,y-.022f,.017f+k*.01f},.0035f,.002f,ink);
        }else{
            const V lip=shape(V(0,-.27f,.963f));
            mesh.oval(lip,{.019f,.012f,.009f},accent,Matte);
            mesh.oval(lip+V(0,0,.005f),{.012f,.006f,.006f},ink,Rubber);
        }
        mesh.section(HybridMesh::Brush);
        const V root(0,hip+.036f,-.066f),tip(0,hip+.018f,-.116f);
        mesh.cone(root,tip,.026f,.013f,skin,Matte);
        for(float s:{-1.f,1.f}){
            const V axis=dolphin?V(s,0,0):V(0,s,0);
            const float extent=adult?.056f:.042f;
            leaf(tip+axis*-.004f,tip+axis*extent-V(0,0,.027f),.014f,.009f,tang?gold:skin);
        }
    }
    mesh.section(HybridMesh::Skull);
    for(float s:{-1.f,1.f}){
        const float r=adult?.0125f:.0175f;
        const V gaze(.51f*s,.08f,.856f),socket=shape(gaze);
        HybridMesh::Eye(mesh,socket+gaze*r*.27f,gaze,r,bird||turtle?gold:V(.091f,.46f,.53f),ink);
        // Rimmed acoustic pickups, clear of the eyes even on the hatchlings.
        const V ear=head+V(s*width*.936f,0,-.014f),axis(s,0,0);
        mesh.tube(ear-axis*.01f,ear+axis*.011f,.023f,ink,Rubber);
        mesh.tube(ear+axis*.011f,ear+axis*.016f,.018f,shell,Metal);
        mesh.tube(ear+axis*.016f,ear+axis*.018f,.01f,accent,Light);
    }
    // Keep the carrier envelope exact when a crest or swept tail extends.
    V bounds(0);
    for(auto i=start;i<mesh.vertices.size();++i)
        bounds=glm::max(bounds,glm::abs(mesh.vertices[i].position));
    const float scale=std::min({1.f,.159f/bounds.x,.399f/bounds.y,.149f/bounds.z});
    if(scale<1.f)for(auto i=start;i<mesh.vertices.size();++i)mesh.vertices[i].position*=scale;
}
}
