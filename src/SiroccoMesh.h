#pragma once
#include "LightFleetParts.h"
#include "Sirocco.h"
#include "SiroccoCabin.h"
#include "SurveyGlazing.h"

namespace SiroccoMesh {
using Fleet::Builder;
using V=glm::vec3;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
inline constexpr V silver(.79f,.84f,.865f),obsidian(.016f,.024f,.037f),carbon(.058f,.079f,.098f),
                   copper(.91f,.184f,.048f),bronze(.37f,.112f,.039f),mint(.22f,1.31f,.91f);

struct Sample {V p,n;};
// Differentiate the unpainted surface at each station. This keeps the
// specular lobe continuous over the colour boundaries and both LODs.
inline Sample Surface(float s,float t,float a){
    using Sirocco::Skin;
    const V span=t==0?V(s,0,0):Skin(s,t+.0005f,a)-Skin(s,t-.0005f,a);
    const V chord=Skin(s,t,a+.002f)-Skin(s,t,a-.002f);
    return {Skin(s,t,a),s*glm::normalize(glm::cross(span,chord))};
}
inline void Panel(Builder& b,float s,Sample a,Sample c,Sample d,Sample e,V colour,int finish){
    auto put=[&](Sample v){b.vertex(v.p,v.n,colour,finish);};
    put(a);put(s>0?c:e);put(d);
    put(a);put(d);put(s>0?e:c);
}

inline void Shield(Builder& b,float s){
    const int rows=b.detail?80:40,cols=b.detail?48:24;
    std::array<Sample,48> strips[2];
    for(int i=0;i<=rows;++i){
        auto& a=strips[i%2];
        auto& c=strips[(i+1)%2];
        const float t=float(i)/rows;
        // Run two continuous seams around the bow, even at low detail.
        // The copper heat spreader broadens toward the stagnation point.
        const float band=.158f+.087f*(1-glm::smoothstep(.055f,.31f,t));
        for(int j=0;j<cols;++j){
            const float v=2.f*j/cols;
            const float arc=v<=1.f/12 ? 1.5f*v :
                            v<=1.f/6 ? glm::mix(.125f,band,v*12-1) :
                            v<.5f ? glm::mix(band,.5f,v*3-.5f) : v;
            a[j]=Surface(s,t,glm::pi<float>()*arc);
        }
        if(!i)continue;
        const float u=(i-.5f)/rows;
        for(int j=0;j<cols;++j){
            const int k=(j+1)%cols;
            const float v=2.f*(j+.5f)/cols;
            const bool radiator=u>Sirocco::coolerRoot && u<Sirocco::coolerEnd && v>7.f/12 && v<.75f;
            const bool cuff=u>.86f && u<.925f;
            V colour=silver;
            int material=Enamel;
            if(v>1 || v<1.f/12){
                // One uninterrupted hot face across the leading radius.
                colour=v>1.75f || v<1.f/12?carbon:V(.155f,.184f,.218f);
                material=Thermal;
            }else if(radiator){
                colour=obsidian;
                material=Thermal;
            }else if(cuff || v<1.f/6)colour=copper;
            else if(u>.925f || v>.916f || (v>.75f && v<.834f)){
                colour=carbon;
                material=Metal;
            }else if(v>.834f)colour=bronze;
            Panel(b,s,c[j],a[j],a[k],c[k],colour,material);
            if(i==rows){
                const auto tip=Sirocco::At(1);
                const V centre(s*tip.x,tip.y,.5f*(tip.fore+tip.aft));
                b.tri(centre,a[s>0?k:j].p,a[s>0?j:k].p,carbon,Metal);
            }
        }
    }
    b.oval(Sirocco::Marker(s),{.067f,.137f,.076f},LightFleetMesh::detail::Nav(s),Lamp);
}

// Two flush calorimeters on the stagnation line. Conform each ring to
// the nose radius, including the sensor face and its insulating collar.
inline void Calorimeter(Builder& b,float s){
    struct Layer {float radius,height;V colour;int finish;};
    constexpr Layer layers[]={{1,-.014f,carbon,Metal},{1,.007f,silver,Metal},
        {.83f,.011f,copper,Enamel},{.55f,.012f,obsidian,Thermal},{.35f,.009f,mint,Lamp}};
    const int steps=b.detail?24:12;
    auto rim=[&](int i,const Layer& layer){
        const auto q=Builder::circle(i,steps);
        auto v=Surface(s,Sirocco::sensorSpan+.009f*q.x*layer.radius,.18f*q.y*layer.radius);
        v.p+=layer.height*v.n;
        return v;
    };
    auto centre=Surface(s,Sirocco::sensorSpan,0);
    centre.p+=.009f*centre.n;
    for(int i=0;i<steps;++i){
        auto a=rim(i,layers[0]),c=rim(i+1,layers[0]);
        for(int j=1;j<int(std::size(layers));++j){
            const auto d=rim(i+1,layers[j]),e=rim(i,layers[j]);
            Panel(b,s,a,c,d,e,layers[j-1].colour,layers[j-1].finish);
            a=e;c=d;
        }
        for(auto v:{centre,s>0?a:c,s>0?c:a})b.vertex(v.p,v.n,mint,Lamp);
    }
}

inline void Exchanger(Builder& b,float s){
    // The fins follow the same chord and sweep as the recessed bed. The
    // narrow edge faces forward and the hot air exits over the trailing lip.
    constexpr int blades=8,spans=8;
    for(int j=0;j<blades;++j){
        const float angle=glm::pi<float>()*(7.f/12+(j+.5f)/(6*blades));
        auto foot=[&](int i){
            const float t=glm::mix(Sirocco::coolerRoot,Sirocco::coolerEnd,float(i)/spans);
            return Sirocco::Skin(s,t,angle)+V(0,.022f,0);
        };
        for(int i=0;i<spans;++i)
            b.beam(foot(i),foot(i+1),.021f,.029f,j==0?copper:j==blades-1?bronze:carbon,Metal);
    }
    for(int i=0;i<2;++i){
        const float t=i?Sirocco::coolerEnd:Sirocco::coolerRoot;
        for(int j=14;j<18;++j){
            auto lip=[&](int k){return Sirocco::Skin(s,t,glm::pi<float>()*k/24)+V(0,.025f,0);};
            b.beam(lip(j),lip(j+1),.031f,.035f,i && j==17?mint:silver,i && j==17?Lamp:Metal);
        }
    }
}

// A shallow dorsal fairing carries the coolant return from the pressure
// cell. Taper the crown to meet the canopy, leaving the aft seal clear.
inline void Spine(Builder& b,float s){
    const int rows=b.detail?32:16,cols=b.detail?12:6;
    auto point=[&](float t,float a){
        const float bow=4*t*(1-t);
        return V(s*(1.06f+.24f*bow-.37f*t)*std::sin(a),
            1.745f+(.025f+.46f*bow*(1.2f-.48f*t))*std::cos(a),-4.63f+7.46f*t);
    };
    std::array<Sample,13> strips[2];
    for(int i=0;i<=rows;++i){
        auto& a=strips[i%2];
        auto& c=strips[(i+1)%2];
        const float t=float(i)/rows;
        for(int j=0;j<=cols;++j){
            const float u=glm::half_pi<float>()*j/cols;
            const auto along=point(t+.001f,u)-point(t-.001f,u);
            const auto across=point(t,u+.003f)-point(t,u-.003f);
            a[j]={point(t,u),s*glm::normalize(glm::cross(along,across))};
        }
        if(!i)continue;
        for(int j=0;j<cols;++j){
            const float u=(j+.5f)/cols;
            const V paint=u<.32f?carbon:u<.42f?copper:u>.84f?obsidian:silver;
            Panel(b,s,c[j],a[j],a[j+1],c[j+1],paint,Enamel);
        }
    }
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   ShipLandingGear::Parts* movingGear){
    Builder b{batch,detailed};
    for(float s:{-1.f,1.f}){
        Shield(b,s);
        Calorimeter(b,s);
        Spine(b,s);
        if(detailed)Exchanger(b,s);
    }
    SurveyGlazing::Append(b,carbon,copper,silver);
    if(detailed)SiroccoCabin::Append(b);
    const int first=int(batch.size());
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,false,false,FleetArt::Service::Pilot,
                         ExplorerMesh::Airframe::Survey,movingGear);
    SurveyGlazing::Open(batch,first,doors,ramp);
    for(int i=first;i<ramp;++i){
        auto& v=batch[i];
        auto& c=v.color;
        if(v.material==float(Enamel)){
            if(c.r>.8f && c.g<.4f)c=copper;
            else if(c.r>.79f)c=silver;
            else if(c.r>.55f)c=carbon;
        }else if(v.material==float(ExplorerMesh::Cabin)){
            if(c==V(.16f,.23f,.28f))c=carbon;
            else if(c==V(.95f,.21f,.038f) || c==V(.64f,.156f,.041f))c=copper;
        }
    }
}
}
