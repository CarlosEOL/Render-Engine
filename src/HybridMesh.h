#pragma once
#include "HybridDetail.h"
#include "MammalFur.h"
#include "HybridWild.h"

namespace HybridMesh {
using Fleet::V;

// Express the source animal's face in the companion's +Z-forward frame.
// The collar fits the cranium, not the height of an ear or an antler.
inline void Face(Fleet::Builder& mesh,Mammal::Species species,bool adult,float height,
                 std::vector<AstronautMesh::Vertex>* fur){
    const auto rest=Mammal::Rest(species);
    const V skull=rest[Mammal::Head];
    const Mammal::Anatomy::Frame face(rest[Mammal::Nose]-skull);
    const auto local=glm::transpose(glm::mat3(-face.z,face.y,face.x));
    auto animal=Mammal::Build(species,mesh.detail,false);
    const auto first=mesh.vertices.size();
    V low(0),high(0),extent(0);
    for(auto& v:animal)if(v.bone==Mammal::Nose && (adult || !v.horn)){
        v.position=local*(v.position-skull);
        extent=glm::max(extent,glm::abs(v.position));
        if(!v.horn){
            low=glm::min(low,v.position);
            high=glm::max(high,v.position);
        }
    }
    const V scale((adult?.078f:.102f)/high.x,(adult?.054f:.071f)/-low.y,
                  (adult?.202f:.172f)/(high.z-low.z));
    const V offset(0,height,(adult?.137f:.118f)-high.z*scale.z);
    // Compress only the outer part of a rack or long ear. Transform the
    // normals by the inverse scale of each region, including the tips.
    const V start(adult?.076f:.102f,adult?.052f:.069f,.062f);
    const V room(.154f,.396f-height,.141f+offset.z);
    const V fold=(room-start)/glm::max(room-start,extent*scale-start);
    const auto fit=[&](V p,V n){
        p*=scale;
        n=(local*n)/scale;
        for(int k=0;k<3;++k){
            if((k==2 && p.z>0) || (k==1 && p.y<0) || std::abs(p[k])<=start[k])continue;
            const float base=std::copysign(start[k],p[k]);
            p[k]=base+(p[k]-base)*fold[k];
            n[k]/=fold[k];
        }
        return std::pair{offset+p,glm::normalize(n)};
    };
    for(const auto& v:animal)if(v.bone==Mammal::Nose && (adult || !v.horn)){
        const auto [p,n]=fit(v.position,v.normal);
        mesh.vertex(p,n,v.color,Fleet::Matte);
    }
    // Fit forward-facing eyes to the actual forehead at each detail level.
    // The source animals' lateral eyes disappear behind the radio cups.
    const auto end=mesh.vertices.size();
    const auto surface=[&](float x,float y,V* normal=nullptr){
        V socket(x,y,-.1f);
        for(auto i=first;i+2<end;i+=3){
            const V a=mesh.vertices[i].position,b=mesh.vertices[i+1].position-a,c=mesh.vertices[i+2].position-a;
            const V d=socket-a;
            const float det=b.x*c.y-b.y*c.x;
            if(std::abs(det)<1e-10f)continue;
            const float u=(d.x*c.y-d.y*c.x)/det,v=(b.x*d.y-b.y*d.x)/det;
            if(u<0 || v<0 || u+v>1)continue;
            const float z=a.z+b.z*u+c.z*v;
            if(z<=socket.z)continue;
            socket.z=z;
            if(normal)*normal=glm::normalize((1.f-u-v)*mesh.vertices[i].normal+
                u*mesh.vertices[i+1].normal+v*mesh.vertices[i+2].normal);
        }
        return socket;
    };
    const auto coat=Mammal::Anatomy::hide(species);
    const bool feline=species==Mammal::Lynx || species==Mammal::Cougar;
    const bool canine=species==Mammal::Wolf || species==Mammal::Coyote || species==Mammal::Fox;
    const V iris=feline?V(.57f,.58f,.12f):canine?V(.71f,.33f,.04f):V(.38f,.149f,.042f);
    const float r=adult?.012f:.016f;
    V outward(0,0,1);
    const V eye=surface(adult?.033f:.042f,height+(adult?.014f:.017f),&outward);
    for(float side:{-1.f,1.f}){
        const V socket=eye*V(side,1,1);
        const V gaze=glm::normalize(glm::mix(outward*V(side,1,1),V(side*.32f,.14f,1),.23f));
        Eye(mesh,socket-gaze*(.047f*r),gaze,r,iris,coat.back);
        if(!mesh.detail)continue;
        if(feline || canine || species==Mammal::Rabbit || species==Mammal::Hare){
            for(int j=0;j<3;++j){
                const V root=surface(side*(.015f+.002f*j),height-.012f-j*.003f);
                const V tip=root+V(side*(.045f+.008f*j),.01f-.009f*j,-.005f*j);
                mesh.cone(root-V(0,0,.001f),tip,.00073f,.00009f,coat.belly,Fleet::Matte,5);
            }
        }
    }
    // Keep the same clumps as the source mammal, transforming each
    // follicle into the fitted companion head once at mesh creation.
    if(mesh.detail && fur)for(const auto& t:Mammal::Coat(species)){
        if(t.bone!=Mammal::Nose)continue;
        const auto [p,n]=fit(local*(t.root-skull),t.normal);
        if(glm::distance(p*V(p.x<0?-1.f:1.f,1,1),eye)<1.4f*r)continue;
        const V side=(local*t.side)*scale;
        const V growth=(local*t.axis)*t.length*scale;
        fur->push_back({p-side,n,t.color*.97f,0,Fleet::Matte});
        fur->push_back({p+side,n,t.color*.97f,0,Fleet::Matte});
        fur->push_back({p+growth,n,t.color*1.05f,0,Fleet::Matte});
    }
}

inline void Tail(Fleet::Builder& b,Mammal::Species s,bool adult){
    using namespace Fleet;
    const auto fur=Mammal::Anatomy::hide(s);
    const auto& breed=Mammal::Info(s);
    const float y=adult?.114f:.068f;
    if(breed.tail<.34f*breed.length){
        b.oval({0,y,-.067f},{.028f,.029f,.029f},fur.belly,Matte);
        return;
    }
    const bool brush=s==Mammal::Fox || s==Mammal::Wolf || s==Mammal::Raccoon || s==Mammal::Coyote;
    const int count=b.detail?20:6;
    auto point=[&](float t){
        return V(.121f*std::sin(1.89f*t*t),y-.044f*std::sin(t*3.46f)+.041f*t*t,
                 -.039f-.079f*std::sin(2.24f*t));
    };
    auto radius=[&](float t){
        return (.013f+(brush?.017f:.002f)*std::sin(3.14159f*t))*(1-.8f*glm::smoothstep(.75f,1.f,t));
    };
    // Parallel rings with shared tangents avoid overlapping cone caps
    // and the visible steps that used to run down the brush.
    b.sweep<20>(b.detail?16:7,count,true,[&](auto& row,V u){
        for(int j=0;j<=count;++j){
            const float a=float(j)/count;
            V color=s==Mammal::Horse?fur.back:fur.base;
            if(s==Mammal::Raccoon)color=int(a*8)%2?fur.back:fur.belly;
            else if(a>=.71f)color=s==Mammal::Fox?fur.belly:fur.back;
            const V delta=point(a+.01f)-point(a-.01f);
            const auto f=Builder::axes(delta);
            const V normal=glm::normalize(f*u-f[2]*((radius(a+.01f)-radius(a-.01f))/glm::length(delta)));
            row[j]={point(a)+(f*u)*(j==0||j==count?0.f:radius(a)),normal,color*(.85f+.15f*u.y),0,Matte};
        }
    });
}

inline void MammalSuit(Fleet::Builder& b,unsigned species,bool adult,std::vector<AstronautMesh::Vertex>* fur){
    using namespace Fleet;
    const auto s=Mammal::Species(species);
    const auto coat=Mammal::Anatomy::hide(s);
    const bool hoof=s==Mammal::Deer || s==Mammal::Moose || s==Mammal::Elk || s==Mammal::Bison ||
                    s==Mammal::Horse || s==Mammal::Boar || s==Mammal::MountainGoat ||
                    s==Mammal::Sheep || s==Mammal::Ibex;
    const V shell(.81f,.858f,.874f),dark(.019f,.036f,.057f),trim(.91f,.168f,.035f);
    const V alloy(.266f,.35f,.407f),glow(.064f,.81f,1.f),ivory(.842f,.708f,.499f);
    const V up(0,1,0),ahead(0,0,1);
    const float head=adult?.284f:.231f,collar=adult?.226f:.159f,hip=adult?.111f:.066f;
    b.section(Skull);
    Face(b,s,adult,head,fur);
    b.section(Brush);
    Tail(b,s,adult);

    // A pressure yoke over the soft suit, with a small life-support pack,
    // a glowing diamond badge and a twin-ring neck seal.
    b.section(Body);
    b.oval({0,hip,0},{.066f,.048f,.051f},dark,Fabric);
    b.oval({0,hip+.041f,0},{adult?.067f:.077f,adult?.078f:.062f,.061f},shell,Fabric);
    b.cone({0,collar-.045f,0},{0,collar-.006f,0},.064f,.069f,shell,Paint);
    b.ring({0,collar,0},up,.064f,.009f,dark,Rubber);
    b.tube({0,collar,0},{0,collar+.011f,0},.064f,trim,Paint);
    b.oval({0,collar+.013f,0},{.048f,.036f,.049f},coat.base,Matte);
    b.box({0,hip+.045f,-.066f},{.047f,.046f,.019f},alloy,Metal,.011f);
    b.box({0,hip+.047f,-.082f},{.041f,.035f,.009f},shell,Paint,.008f);
    if(b.detail){
        for(int row=-1;row<=1;++row)b.box({0,hip+.043f+.01f*row,-.092f},{.026f,.002f,.002f},dark,Rubber);
        for(float side:{-1.f,1.f})
            b.beam({side*.054f,collar-.009f,.045f},{side*.014f,hip+.034f,.059f},.005f,.003f,trim,Fabric);
    }
    const V badge(0,collar-.039f,.066f);
    b.tube(badge-ahead*.006f,badge+ahead*.007f,.024f,dark,Metal,4);
    b.tube(badge+ahead*.007f,badge+ahead*.009f,.015f,glow,Light,4);
    for(float side:{-1.f,1.f}){
        // Radio cups sit aft of the eye line, leaving cheeks and whiskers exposed.
        b.section(Skull);
        const V out(side,0,0),ear((adult?.068f:.083f)*side,head-.014f,-.015f);
        b.beam({side*.052f,collar-.017f,-.032f},ear,.011f,.008f,alloy,Metal,.004f);
        b.tube(ear-out*.027f,ear+out*.008f,.031f,dark,Rubber);
        b.tube(ear+out*.008f,ear+out*.017f,.025f,shell,Paint);
        if(b.detail){
            b.tube(ear+out*.017f,ear+out*.019f,.019f,alloy,Metal);
            b.tube(ear+out*.019f,ear+out*.021f,.008f,glow,Light,6);
        }

        // Hatchlings sit on their haunches. Adults stand with bent hocks
        // and a longer forearm, putting their weight over both paws.
        b.section(side<0?Leg:OtherLeg);
        const V thigh(.035f*side,hip,0),knee(.046f*side,adult?.074f:.047f,adult?.021f:.043f);
        const V ankle(.047f*side,.029f,adult?-.01f:.051f);
        Sleeve(b,thigh,knee,.032f,.028f,shell);
        b.oval(knee,V(.028f,.026f,.027f),alloy,Paint);
        b.cone(knee,ankle,.025f,.021f,coat.base,Matte);
        const V paw=ankle+V(0,-.009f,.017f);
        b.oval(paw,V(.031f,.02f,.042f),hoof?coat.back:coat.base,Matte);
        if(b.detail){
            b.tube(ankle,ankle+up*.008f,.025f,trim,Paint);
            if(hoof){
                for(float t:{-1.f,1.f})
                    b.box(paw+V(.012f*t,-.005f,.022f),{.0115f,.015f,.019f},dark,Rubber,.006f);
            }else for(int k=-1;k<=1;++k){
                const V toe=paw+V(k*.016f,-.005f,.032f-.005f*std::abs(k));
                b.oval(toe,{.0105f,.011f,.014f},coat.base,Matte);
                b.cone(toe+V(0,0,.009f),toe+V(0,-.007f,.017f),.004f,0,ivory,Matte,7);
            }
        }
        b.section(side<0?Arm:OtherArm);
        const V shoulder(.071f*side,collar-.026f,0);
        const V elbow((adult?.106f:.093f)*side,adult?.149f:.091f,.007f);
        const V wrist=adult?V(.112f*side,.113f,.048f):V(.058f*side,.089f,.062f);
        Sleeve(b,shoulder,elbow,.032f,.024f,dark);
        b.oval(shoulder,{.036f,.031f,.036f},shell,Paint);
        Sleeve(b,elbow,wrist,.028f,.023f,shell);
        b.tube(glm::mix(elbow,wrist,.68f),glm::mix(elbow,wrist,.84f),.026f,trim,Paint);
        const V palm=wrist+V(0,adult?-.011f:0,.016f);
        b.oval(palm,{.024f,.024f,.024f},coat.base,Matte);
        if(b.detail)for(int k=-1;k<=1;++k){
            const V finger=palm+V(k*.013f,-.009f,.011f);
            b.oval(finger,{.009f,.012f,.014f},coat.base,Matte);
            b.cone(finger+V(0,-.006f,.009f),finger+V(.002f*k,-.014f,.014f),.004f,.001f,adult?ivory:coat.belly,Matte,6);
        }
    }
}

inline void Build(Fleet::Builder& b,unsigned species,bool adult,std::vector<AstronautMesh::Vertex>* fur=nullptr){
    if(fur)fur->clear();
    if(species>=Mammal::Count)HybridWild::Build(b,species-Mammal::Count,adult);
    else MammalSuit(b,species,adult,fur);
    // Finalize the last joint without sorting the contiguous bind groups
    // as wheel mounts. Keep the far mesh a single static draw.
    if(b.parts){
        b.section();
        b.parts->pop_back();
        if(!b.detail)b.parts->clear();
    }
}

template<class Guides>
inline void BendFur(std::vector<AstronautMesh::Vertex>& fur,const Guides& guides){
    for(size_t i=0;i+2<fur.size();i+=3){
        auto& tip=fur[i+2];
        const V root=.5f*(fur[i].position+fur[i+1].position);
        const V axis=tip.position-root;
        const float len=glm::length(axis);
        const V bend=axis+guides.Bend(tip.normal)*len;
        if(glm::dot(bend,bend)>1e-12f)tip.position=root+glm::normalize(bend)*len;
    }
}
}
