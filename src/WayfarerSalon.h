#pragma once
#include "VehicleBuilder.h"
#include "ExplorerMesh.h"
#include "WayfarerRooms.h"
#include "WayfarerPromenade.h"
#include "WayfarerLoft.h"

namespace Wayfarer {
// The lounge sits above the forward hangar. Single-sided optical glazing
// is coated on the outside and clear from the passenger side.
inline void Salon(Fleet::Builder& b,bool night=false,bool grand=false,bool wayfarer=false){
    using V=glm::vec3;
    using namespace ExplorerMesh;
    constexpr int alloy=AstronautMesh::Metal,lit=AstronautMesh::Lamp;
    constexpr V ivory(.79,.83,.84),smoke(.043,.08,.113),silver(.37,.46,.49),
        teak(.335,.175,.092),copper(.63,.318,.109),blue(.06,.65,.84),
        strip(1.0,.68,.36),orange(.9,.147,.045),glass(.021,.137,.205);
    constexpr float y=8.20f,roof=11.65f;
    const int flooring=wayfarer?Rooms::Decor::wood:int(Cabin);
    // Deck slabs leave the lift shaft clear. A separate rigid platform
    // rides up through the opening to become flush with the landing.
    auto slab=[&](float l,float r,float a,float c){
        b.box({(l+r)*.5f,y-.19f,(a+c)*.5f},{(r-l)*.5f,.19f,(c-a)*.5f},teak,flooring);
    };
    const float width=Wayfarer::Beam(grand),start=grand?curveStart:loungeStart;
    const float depth=grand?curveDepth:loungeDepth;
    slab(-width,width,-18,-3.48f);slab(-width,width,-1.52f,start);
    slab(-width,-.98f,-3.48f,-1.52f);slab(.98f,width,-3.48f,-1.52f);
    constexpr int segments=Promenade::panes;
    constexpr int gate=segments/2-Promenade::opening;
    constexpr int count=segments+3;
    V outline[count]{};
    {
        outline[0]={width,0,-18};
        outline[count-1]={-width,0,-18};
        for(int i=0;i<=segments;++i){
            const float angle=i*glm::pi<float>()/segments;
            const float rise=i==0 || i==segments?0.f:depth*std::sin(angle);
            outline[i+1]={width*std::cos(angle),0,start+rise};
            if(grand && i>=gate && i<=segments-gate){
                outline[i+1].z=Promenade::gateZ;
                if(i==gate || i==segments-gate)outline[i+1].x=i==gate?Promenade::halfGate:-Promenade::halfGate;
            }
        }
    }
    const V Y(0,1,0);
    auto bow=[&](float h,V color,int mat){
        for(int i=1;i<=segments;++i){
            const V a=outline[i]+h*Y,c=outline[i+1]+h*Y;
            if(h==y)b.tri({0,h,start},c,a,color,mat);
            else b.tri({0,h,start},a,c,color,mat);
        }
    };
    bow(y,teak,flooring);bow(y-.38f,smoke,Thermal);
    b.box({0,roof+.18f,(start-18)*.5f},{width,.18f,(start+18)*.5f},ivory,Cabin);
    bow(roof,ivory,Cabin);
    // Every reveal, illuminated cove and inlaid border shares the same
    // cross sections as the curved glass. No overlapping mitres at bends.
    auto inward=[&](V p){
        return -glm::normalize(V(p.x/(width*width),0,glm::max(0.f,p.z-start)/(depth*depth)));
    };
    for(int i=0;i<count;i++){
        const V a=outline[i],c=outline[(i+1)%count],t=glm::normalize(c-a),out=glm::cross(Y,t);
        if(i<count-1){
            if(grand && i>gate && i<=segments-gate)continue;
            const V u=inward(a),v=inward(c);
            auto band=[&](float h,float d,float top,float inset,V tint,int mat){
                b.quad(a+h*Y+d*u,a+top*Y+inset*u,c+top*Y+inset*v,c+h*Y+d*v,tint,mat);
            };
            const V liner=night?V(.15f,.104f,.108f):V(.828f,.78f,.68f);
            const V gold=night?V(.91f,.31f,.126f):V(.82f,.54f,.197f);
            // Raised leather sill above a recessed toe light and a continuous
            // black glass reveal. The central arc has no sightline posts.
            band(y-.38f,0,y-.28f,-.31f,smoke,Thermal);
            band(y-.28f,-.31f,y-.21f,-.31f,gold,19);
            band(y-.21f,-.31f,y+.24f,-.31f,ivory,Enamel);
            band(y+.24f,-.31f,y+.41f,-.14f,ivory,Enamel);
            band(y+.41f,-.14f,y+.41f,.37f,gold,19);
            band(y+.41f,.37f,y+.381f,.404f,liner,17);
            band(y+.381f,.404f,y+.314f,.404f,liner,17);
            band(y+.314f,.404f,y+.25f,.246f,smoke,23);
            band(y+.25f,.246f,y+.11f,.246f,liner,16);
            band(y+.11f,.246f,y+.08f,.238f,strip,lit);
            band(y+.08f,.238f,y,.238f,smoke,23);
            band(y+.404f,0,roof-.31f,0,glass,Windscreen);
            band(roof-.32f,-.28f,roof+.30f,-.28f,ivory,Enamel);
            band(roof+.30f,-.28f,roof+.30f,.08f,ivory,Enamel);
            band(roof-.32f,.15f,roof-.32f,-.28f,smoke,23);
            band(roof-.28f,.24f,roof-.32f,.15f,gold,19);
            band(roof-.104f,.49f,roof-.28f,.24f,liner,16);
            band(roof-.104f,.57f,roof-.104f,.49f,strip,lit);
            band(roof,.73f,roof-.104f,.57f,liner,16);
            if(b.detail){
                band(y+.006f,1.04f,y+.006f,.992f,gold,19);
                band(y+.006f,1.16f,y+.006f,1.078f,smoke,23);
                band(roof-.014f,1.16f,roof-.014f,1.06f,smoke,23);
                band(roof-.018f,1.131f,roof-.018f,1.089f,strip,lit);
            }
            const bool flank=i==0 || i==count-2;
            if(flank || ((i-1)%12==0 && i!=1+segments/2)){
                const int ribs=flank?5:1;
                for(int k=0;k<ribs;++k){
                    const V p=glm::mix(a,c,float(k)/ribs);
                    b.beam(p+Y*(y+.395f),p+Y*(roof-.31f),.048f,.07f,smoke,23,.014f);
                    b.beam(p+u*.073f+Y*(y+.41f),p+u*.073f+Y*(roof-.319f),.017f,.018f,gold,19);
                }
            }
            continue;
        }
        auto rail=[&](float height,float w,float h,V color,int mat,float offset=0){
            V d=out*offset+height*Y;
            b.beam(a+d-t*w*.53f,c+d+t*w*.53f,w,h,color,mat);
        };
        rail(y-.13f,.42f,.35f,ivory,Enamel);
        rail(y+.31f,.17f,.11f,smoke,Cabin);
        rail(roof-.12f,.27f,.17f,smoke,Cabin);
        rail(roof+.16f,.53f,.20f,ivory,Enamel);
        rail(y-.255f,.04f,.061f,orange,Enamel,.425f);
        if(b.detail){
            rail(y+.41f,.085f,.033f,copper,alloy,-.129f);
            rail(y+.26f,.028f,.016f,strip,lit,-.182f);
            rail(roof-.24f,.023f,.023f,strip,lit,-.28f);
            rail(roof+.085f,.022f,.019f,blue,lit,.54f);
        }
        rail(y+1.72f,.12f,1.72f,smoke,Cabin);
    }
    b.box(outline[count-1]+Y*(y+1.7f),{.13f,1.67f,.13f},smoke,Cabin);
    // Weather shields, recessed photovoltaic fields and a central raised spine.
    auto cap=[&](float h,float scale,V color,int mat){
        for(int i=0;i<count;i++){
            auto p=outline[i]*scale+Y*h,q=outline[(i+1)%count]*scale+Y*h;
            b.tri({0,h,-4},q,p,color,mat);
            b.quad(outline[i]+Y*(roof+.29f),p,q,outline[(i+1)%count]+Y*(roof+.29f),ivory,Enamel);
        }
    };
    if(wayfarer){
        // Carry the observation window ellipse over the pressure roof.
        // Inlay the two solar fields in the skin to avoid floating panels.
        constexpr auto& u=CarrierSkin::crownRadii;
        const int arc=b.detail?8:4,rows=b.detail?14:7;
        for(float side:{-1.f,1.f}){
            auto section=[&](int i){
                std::array<V,std::size(u)> points{};
                for(size_t k=0;k<points.size();++k){
                    const float r=u[k];
                    const float nose=start+(depth+.25f)*std::sqrt(1-r*r);
                    const int n=i-arc;
                    const float z=n<0?glm::mix(nose,.5f,float(i)/arc):
                        .5f-18.5f*(float(n/2)+.94f*(n%2))/rows;
                    const float v=glm::max(0.f,z-start)/(depth+.25f);
                    const float h=CarrierSkin::Crown(std::sqrt(r*r+v*v));
                    points[k]={side*CarrierSkin::halfRoof*r,h,z};
                }
                return points;
            };
            auto finish=[&](int i,int k)->std::pair<V,int>{
                if(i>=arc && k>=2 && k<=9){
                    if(k==9)return {orange,Enamel};
                    if(k==2 || k==8 || (i-arc)%2)return {smoke,Thermal};
                    if(k==5)return {silver,alloy};
                    return {V(.038f,.123f,.185f),alloy};
                }
                return {ivory,Enamel};
            };
            CarrierSkin::Plating<std::size(u)>(b,side,arc+2*rows,section,finish);
        }
    }else{
        cap(12.36f,.898f,ivory,Enamel);
        // The crown sits below the yacht promenade and above the pressure roof.
        b.box({0,12.455f,-7.1f},{1.33f,.157f,8.3f},smoke,Thermal,.14f);
    }
    for(float s:{-1.f,1.f}){
        if(!wayfarer){
            b.box({s*4.41f,12.39f,-7.2f},{2.59f,.05f,7.54f},smoke,Thermal);
            b.box({s*6.98f,12.43f,-7.2f},{.104f,.052f,7.32f},orange,Enamel);
        }
        b.box({s*1.29f,y+.008f,-8.76f},{.031f,.005f,8.56f},copper,alloy);
        if(!b.detail)continue;
        if(!wayfarer)for(int i=0;i<13;++i){
            float z=-14.f+i*1.13f;
            b.box({s*4.41f,12.456f,z},{2.29f,.024f,.488f},V(.026,.088,.15),alloy);
            b.box({s*4.41f,12.489f,z},{.028f,.013f,.488f},silver,alloy);
        }
        for(int i=0;i<9;++i){
            float z=-16.7f+2.16f*i;
            b.box({s*1.29f,roof-.056f,z},{.095f,.058f,1.08f},smoke,Cabin);
            b.box({s*1.29f,roof-.12f,z},{.051f,.014f,.98f},strip,lit);
        }
        for(int i=0;1.4f+.287f*i<width-.22f;++i){
            float x=s*(1.4f+.287f*i);
            const float front=grand?glm::min(Promenade::gateZ,WindowZ(x)):WindowZ(x,false);
            b.box({x,y+.003f,(front-18.f)*.5f},{.006f,.002f,(front+18.f)*.5f},teak*.36f,Cabin);
        }
    }
    if(b.detail){
        if(grand){
            // A compass inlaid flush with the promenade and a matching
            // suspended oculus leave the whole observation floor walkable.
            const V hub(0,y+.012f,7.04f);
            const V brass=night?V(.94f,.32f,.147f):V(.94f,.663f,.238f);
            const V field=night?V(.135f,.03f,.047f):V(.028f,.126f,.151f);
            constexpr int ticks=96;
            auto spoke=[](int i){
                const auto a=(i%ticks)*glm::two_pi<float>()/ticks;
                return V(std::sin(a),0,std::cos(a));
            };
            for(int k=0;k<ticks;++k){
                const auto a=spoke(k),c=spoke(k+1);
                auto stripe=[&](float low,float high,V tint,int mat){
                    b.quad(hub+a*low,hub+a*high,hub+c*high,hub+c*low,tint,mat);
                };
                stripe(2.05f,2.087f,brass,19);
                stripe(1.71f,2.05f,field,16);
                stripe(1.677f,1.71f,brass,19);
                stripe(1.60f,1.62f,brass,19);
                if(k%2==0){
                    const float r=k%12==0?1.73f:k%6==0?1.837f:1.944f;
                    b.beam(hub+a*r+Y*.002f,hub+a*2.021f+Y*.002f,.016f,.002f,brass,19);
                }
                if(k%12==0){
                    const auto tip=hub+a*(k%24==0?1.51f:1.035f);
                    b.tri(hub,hub+spoke(k-6)*.404f,tip,brass,19);
                    b.tri(hub,tip,hub+spoke(k+6)*.404f,field,16);
                }
            }
            const V crown(0,roof-.147f,hub.z);
            for(int i=0;i<8;++i){
                const auto p=crown+spoke(i*12)*1.938f;
                b.tube(p,p+Y*.147f,.022f,brass,19,8);
            }
            b.ring(crown,Y,1.938f,.071f,brass,19);
            b.ring(crown-Y*.061f,Y,1.938f,.042f,strip,lit);
            b.ring(crown+Y*.119f,Y,2.283f,.028f,strip,lit);
        }
        if(wayfarer){
            // A non-slip path surrounds the moving lift but stops short
            // of its sill and of the recessed landing lights.
            for(const auto ends:{glm::vec2(-17.72f,-3.63f),glm::vec2(-1.37f,1.46f)}){
                const float z=.5f*(ends.x+ends.y),d=.5f*(ends.y-ends.x);
                b.box({0,y+.005f,z},{1.244f,.004f,d},Rooms::Decor::marine,Rooms::Decor::cloth);
                for(float s:{-1.f,1.f})
                    b.box({s*1.172f,y+.011f,z},{.018f,.002f,d},Rooms::Decor::nickel,Rooms::Decor::metal);
            }
        }
        for(int i=0;i<(wayfarer?3:6);++i){
            float z=-16.3f+i*3.42f;
            b.box({0,roof-.035f,z},{width-.73f,.038f,.095f},silver,Cabin);
            b.box({0,roof-.077f,z},{width-.82f,.01f,.021f},strip,lit);
        }
    }
    Furnish(b,night,grand,wayfarer);
    if(grand)Promenade::Build(b,night);
}
}
