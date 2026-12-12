#pragma once
#include "AstronautMesh.h"
#include "ExplorerCabin.h"
#include <cmath>

namespace ExplorerMesh {
// Static sections run from the engine deck (-Z) to the bow (+Z), in metres.
// Append to the suit buffer once so every pilot shares a single mesh.
inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp){
    using namespace AstronautMesh;
    using V=glm::vec3;
    const V ivory(.84,.87,.9),titanium(.31,.37,.45),carbon(.038,.057,.085);
    const V orange(.95,.21,.038),glass(.025,.18,.26),ice(.3,.8,1);
    auto face=[&](V a,V b,V c,V d,V tint,int material=Metal){
        auto n=glm::normalize(glm::cross(b-a,c-a));
        for(auto p:{a,b,c,c,d,a})batch.push_back({p,n,tint,0,float(material)});
    };
    auto pod=[&](V a,V b,float rx,float ry,float bx,float by,V tint,int sides=12,int material=Metal){
        auto point=[&](V center,float w,float h,int j){
            float angle=(j+.5f)*6.2831853f/sides;
            return center+V(w*std::cos(angle),h*std::sin(angle),0);
        };
        for(int j=0;j<sides;++j)
            face(point(a,rx,ry,j),point(a,rx,ry,j+1),point(b,bx,by,j+1),point(b,bx,by,j),tint,material);
    };
    auto body=[&](float z,float w,float h,float end,float w2,float h2,V color){
        pod({0,0,z},{0,0,end},w,h,w2,h2,color,8);
    };
    // Walkable pressure shell. The cockpit windscreen and the stern
    // hatch are actual openings in the geometry.
    auto box=[&](V center,V half,V tint,int mat=Metal){
        V x(half.x,0,0),y(0,half.y,0),z(0,0,half.z);
        auto sides=[&](V a,V b,V h){
            for(float k:{-1.f,1.f}){
                auto p=center+k*h;
                face(p-a-b,p+a-b,p+a+b,p-a+b,tint,mat);
            }
        };
        sides(x,y,z);sides(z,y,x);sides(x,z,y);
    };
    const V lining(.39,.46,.51),dark(.065,.088,.12);
    constexpr int cabin=6;
    const float deck=ExplorerCabin::deck;
    box({0,deck-.13f,-.9f},{1.53f,.13f,3.9f},dark,cabin);
    box({0,1.39f,-.93f},{1.38f,.12f,3.87f},titanium,cabin);
    for(int j=0;j<10;++j){
        float z=-4.405f+j*.77f;
        box({0,deck+.013f,z},{.75f,.013f,.372f},lining,cabin);
        for(int i=-3;i<=3;++i)
            box({0,deck+.028f,z+i*.087f},{.48f,.003f,.007f},titanium,cabin);
    }
    for(float s:{-1.f,1.f}){
        // Chamfered shoulders, split maintenance panels and deck lighting.
        for(int j=0;j<6;++j){
            float a=-4.78f+1.30f*j,b=a+1.28f;
            face({1.64f*s,.88f,a},{1.36f*s,1.52f,a},{1.36f*s,1.52f,b},{1.64f*s,.88f,b},j==0?orange:ivory);
            box({s*.69f,1.53f,(a+b)/2},{.669f,.022f,.634f},j==0?orange:ivory);
            box({s*1.46f,-.05f,(a+b)/2},{.17f,1.14f,.65f},titanium,cabin);
            box({s*1.277f,.06f,(a+b)/2},{.022f,.97f,.62f},lining,cabin);
            box({s*1.236f,.41f,(a+b)/2},{.025f,.35f,.5f},dark,cabin);
            for(int k=-2;k<=2;++k)
                box({s*1.203f,.41f+k*.105f,(a+b)/2},{.011f,.018f,.42f},titanium,cabin);
            box({s*1.2f,.06f,a},{.082f,1.16f,.046f},carbon,cabin);
            box({s*.88f,1.23f,(a+b)/2},{.046f,.05f,.53f},V(.63f,.86f,1),Lamp);
            box({s*.83f,deck+.024f,(a+b)/2},{.024f,.013f,.55f},V(.02f,.44f,.58f),Lamp);
            box({s*1.195f,-.46f,(a+b)/2},{.022f,.041f,.49f},orange,cabin);
        }
        box({1.277f*s,.09f,-4.8f},{.337f,1.29f,.091f},ivory);
        box({1.058f*s,.02f,-4.91f},{.045f,1.09f,.021f},carbon);
        box({1.058f*s,.06f,-4.94f},{.021f,.95f,.022f},ice,Lamp);
        box({1.255f*s,-.19f,-4.94f},{.09f,.13f,.04f},orange);
        // Angled consoles with bezel, display, keys and shoulder restraints.
        box({s*.99f,-.49f,1.86f},{.22f,.55f,.95f},dark,cabin);
        box({s*.99f,.08f,1.88f},{.19f,.022f,.69f},carbon,cabin);
        for(int j=0;j<8;++j)
            box({s*.99f,.108f,1.32f+j*.14f},{.11f,.008f,.035f},j==2?orange:V(.055,.24,.32),Lamp);
        box({s*1.2f,.66f,2.83f},{.11f,.83f,.12f},titanium);
        box({s*.544f,.57f,2.89f},{.025f,.79f,.045f},carbon);
        for(float z:{-3.4f,1.64f}){
            box({s*1.25f,-1.63f,z},{.11f,.56f,.13f},titanium);
            box({s*1.25f,-1.81f,z},{.151f,.19f,.19f},carbon);
            box({s*1.25f,-2.19f,z},{.32f,.06f,.49f},titanium);
        }
    }
    box({0,1.315f,-4.8f},{1.4f,.195f,.099f},titanium);
    for(int j=0;j<6;++j){
        float z=-4.1f+j*1.27f;
        box({0,1.254f,z},{.61f,.03f,.61f},dark,cabin);
        box({0,1.216f,z},{.56f,.022f,.57f},titanium,cabin);
        for(int k=-2;k<=2;++k)box({k*.125f,1.188f,z},{.041f,.008f,.43f},carbon,cabin);
        for(float s:{-1.f,1.f}){
            box({s*1.186f,.88f,z},{.026f,.062f,.27f},dark,cabin);
            box({s*1.15f,.88f,z-.11f},{.017f,.021f,.094f},j%2?ice:orange,Lamp);
        }
    }
    box({0,1.3f,-4.91f},{.78f,.034f,.018f},ice,Lamp);
    box({0,-.59f,2.73f},{1.4f,.58f,.19f},dark,cabin);
    box({0,.019f,2.62f},{1.15f,.054f,.24f},titanium,cabin);
    for(float x:{-.68f,0.f,.68f}){
        box({x,.135f,2.57f},{.29f,.156f,.074f},carbon,cabin);
        box({x,.14f,2.491f},{.26f,.121f,.014f},V(.005,.055,.098),Lamp);
        for(int k=0;k<6;++k)
            box({x-.201f+k*.018f,.22f-.032f*k,2.474f},{.034f+.013f*k,.005f,.005f},k==0?orange:ice,Lamp);
    }
    face({-1.4f,1.54f,2.88f},{1.4f,1.54f,2.88f},{.89f,1.15f,3.88f},{-.89f,1.15f,3.88f},ivory);
    for(float s:{-1.f,1.f}){
        face({1.54f*s,-1.15f,2.9f},{1.4f*s,1.54f,2.88f},{.89f*s,1.15f,3.88f},{.65f*s,-.36f,5.76f},glass,Visor);
        face({.89f*s,1.15f,3.88f},{.83f*s,1.15f,3.88f},{.61f*s,-.36f,5.76f},{.65f*s,-.36f,5.76f},carbon);
    }
    body(2.9f,1.48f,.28f,5.8f,.61f,.36f,ivory);
    body(5.8f,.61f,.36f,6.5f,.12f,.11f,carbon);
    body(6.5f,.12f,.11f,6.51f,0,0,titanium);
    for(float sign:{-1.f,1.f}){
        auto pt=[&](float x,float y,float z){return V(sign*x,y,z);};
        auto wing=[&](float start,float end,V color){
            auto bow=[&](float x){return pt(x,.16f-.065f*x,4.8f-1.17f*x);};
            auto aft=[&](float x){return pt(x,.16f-.065f*x,-3.45f-.16f*x);};
            auto a=bow(start),b=bow(end),c=aft(end),d=aft(start);
            auto h=V(0,.25f,0);
            face(a,b,c,d,color);face(a-h,b-h,c-h,d-h,titanium);
            face(a,b,b-h,a-h,titanium);face(c,d,d-h,c-h,carbon);
            face(b,c,c-h,b-h,carbon);
        };
        wing(1.55f,4.42f,ivory);wing(4.42f,4.58f,carbon);wing(4.58f,5,orange);
        wing(5,6.36f,ivory);wing(6.36f,6.61f,carbon);
        // Wingtip running lights and canted rudders.
        pod(pt(6.52f,-.33f,-4.58f),pt(6.52f,-.33f,-3),.1f,.08f,.04f,.045f,
            sign>0?V(1,.05,.02):V(.01,.9,.43),8,Lamp);
        auto fin=[&](float s,float t,V color){
            auto fore=[&](float y){return pt(3.28f+.42f*y,y,-.33f-1.49f*y);};
            auto aft=[&](float y){return pt(3.28f+.42f*y,y,-4.07f-.4f*y);};
            auto a=fore(s),b=fore(t),c=aft(t),d=aft(s),h=pt(.13f,0,0);
            face(a,b,c,d,color);face(a+h,b+h,c+h,d+h,color);
            face(c,d,d+h,c+h,titanium);face(a,b,b+h,a+h,carbon);face(b,c,c+h,b+h,color);
        };
        fin(-.26f,1.94f,ivory);fin(1.94f,2.18f,orange);fin(2.18f,2.39f,carbon);
        auto engine=[&](float z,float r,float end,float q,V color,int material=Metal){
            pod(pt(2.52f,.03f,z),pt(2.52f,.03f,end),r,r,q,q,color,36,material);
        };
        engine(3,.06f,.85f,.93f,titanium);engine(.85f,.93f,.57f,.98f,orange);
        engine(.57f,.98f,-2.85f,1.12f,ivory);engine(-2.85f,1.12f,-3.17f,1.12f,carbon);
        engine(-3.17f,1.12f,-4.12f,1.04f,ivory);engine(-4.12f,1.04f,-4.29f,.94f,orange);
        engine(-4.29f,.94f,-5.13f,.81f,carbon);
        for(int j=0;j<4;++j)engine(-4.31f-j*.21f,.97f-j*.03f,-4.41f-j*.21f,.96f-j*.03f,titanium);
        engine(-5.13f,.81f,-5.43f,.92f,titanium);engine(-5.43f,.92f,-5.44f,.87f,ivory);
        engine(-5.44f,.87f,-5.46f,.74f,carbon);
        for(int i=0;i<18;++i){
            float a=6.2831853f*i/18;
            box(pt(2.52f+.804f*std::cos(a),.03f+.804f*std::sin(a),-5.46f),{.026f,.026f,.03f},titanium);
        }
        engine(-5.44f,.74f,-5.08f,.55f,ice,5);engine(-5.08f,.55f,-5.06f,.38f,carbon);
        engine(-5.06f,.38f,-5.04f,0,ice,5);
        for(int j=0;j<7;++j){
            float z=-3.64f+j*.31f;
            box(pt(.37f,1.565f,z),{.2f,.016f,.083f},carbon);
        }
    }
    doors=int(batch.size());
    for(float s:{-1.f,1.f}){
        box({s*.474f,.039f,-4.75f},{.475f,1.086f,.047f},titanium,cabin);
        box({s*.461f,.08f,-4.75f},{.371f,.903f,.058f},lining,cabin);
        box({s*.461f,-.63f,-4.75f},{.371f,.082f,.072f},orange,cabin);
        box({s*.461f,.43f,-4.75f},{.283f,.22f,.077f},carbon,cabin);
        box({s*.461f,.43f,-4.75f},{.238f,.174f,.079f},glass,Visor);
        box({s*.058f,.03f,-4.75f},{.025f,.82f,.081f},dark,cabin);
    }
    ramp=int(batch.size());
    // Telescoping ramp is transformed about the sill at draw time.
    box({0,-.057f,-3},{1.04f,.057f,3},titanium,cabin);
    for(int j=0;j<24;++j)
        box({0,.006f,-.13f-.25f*j},{.85f,.007f,.071f},dark,cabin);
    for(float s:{-1.f,1.f}){
        box({s*.989f,.037f,-3},{.054f,.054f,3},orange,cabin);
        for(int j=0;j<8;++j)box({s*.904f,.02f,-.34f-j*.75f},{.02f,.017f,.22f},ice,Lamp);
    }
}
}
