#pragma once
#include "PassengerSeats.h"
#include "PilotSeat.h"
#include "VehicleBuilder.h"

// An inward-facing passenger module. All stations use the same local frame as
// the seated avatar. Depth is positive toward the aisle, height above deck.
namespace ExplorerSeats {
enum class Helm { Complete, Omit, Plinth, Swivel };
inline void Append(std::vector<AstronautMesh::Vertex>& batch,bool detailed,bool passengerSeats,int only=-2,
                   Helm section=Helm::Complete,bool escort=false){
    using V=glm::vec3;
    enum : int { cabin=6, lamp=AstronautMesh::Lamp };
    const V porcelain(.69,.74,.76),aluminium(.32,.41,.49),onyx(.031,.046,.064);
    const V graphite(.072,.096,.126),slate(.12,.185,.238),marine(.043,.174,.242);
    const V webbing(.64,.156,.041),copper(.91,.285,.056),ice(.12,.66,.89);
    Fleet::Builder b{batch,detailed};
    // Vigil's extra gunner and four jump seats share the wider pressure deck.
    const int seats=PassengerSeats::count+(escort?1:0);
    for(int i=-1;i<(passengerSeats?seats:0);++i){
        if(only>=-1 && i!=only)continue;
        const bool helm=i<0;
        if(helm && section==Helm::Omit)continue;
        const V origin=helm?PilotSeat::origin:PassengerSeats::Origin(i,false,escort);
        const V forward=helm?V(0,0,1):PassengerSeats::Facing(i),up(0,1,0);
        const glm::mat3 frame(glm::cross(up,forward),up,forward);
        auto point=[&](float x,float y,float z){return origin+frame*V(x,y,z);};
        auto box=[&](V center,V half,V tint,float bevel=0,int material=cabin){
            b.box(origin+frame*center,half,tint,material,bevel,frame);
        };
        // The pressure pack goes into the open central well. Keep the front
        // edge of its liner more than 43 cm behind the pelvis.
        if(helm && section!=Helm::Swivel){
            // Raised plinth and two ribbed footplates. Leave the middle of
            // the back open for the pressure pack and the seat transfer.
            box({0,-.248f,0},{.337f,.027f,.316f},graphite,.016f);
            box({0,-.12f,0},{.23f,.115f,.193f},aluminium,.026f);
            box({0,-.012f,0},{.344f,.026f,.31f},slate,.017f);
            box({0,-.117f,-.202f},{.185f,.038f,.012f},onyx,.009f);
            box({0,-.117f,-.216f},{.144f,.007f,.004f},ice,0,lamp);
            for(float s:{-1.f,1.f}){
                box({s*.163f,-.15f,.537f},{.062f,.124f,.14f},slate,.015f);
                box({s*.163f,-.023f,.537f},{.123f,.017f,.218f},graphite,.01f);
                if(detailed)for(int k=-4;k<=4;++k)
                    box({s*.163f,-.005f,.537f+.046f*k},{.105f,.004f,.007f},aluminium);
            }
            b.tube(point(0,.014f,0),point(0,.037f,0),.222f,onyx,cabin,24);
            if(section==Helm::Plinth)continue;
        }
        if(helm){
            box({0,.601f,-.469f},{.37f,.33f,.019f},graphite,.018f);
            b.tube(point(0,.037f,0),point(0,.062f,0),.204f,aluminium,cabin,24);
        }else box({0,.94f,-.469f},{.37f,.67f,.019f},graphite,.018f);
        box({0,.41f,-.354f},{.313f,.078f,.106f},marine,.028f);
        box({0,.333f,-.043f},{.341f,.044f,.281f},porcelain,.028f);
        if(!helm){
            box({0,1.534f,-.412f},{.248f,.188f,.048f},porcelain,.034f);
            box({0,1.546f,-.347f},{.222f,.146f,.021f},slate,.019f);
        }
        if(!detailed){
            box({0,.393f,-.024f},{.316f,.021f,.262f},marine);
            box({0,.159f,-.048f},{.232f,.155f,.176f},aluminium);
            for(float side:{-1.f,1.f}){
                box({side*.322f,.953f,-.397f},{.055f,.575f,.077f},porcelain);
                box({side*.396f,.682f,-.064f},{.049f,.062f,.263f},graphite);
            }
            continue;
        }
        // Twin floor tracks, load spreaders and paired dampers. Their
        // attachment points sit on either side of the recessed deck lights.
        box({0,.266f,-.035f},{.265f,.031f,.212f},onyx,.014f);
        box({0,.197f,-.176f},{.166f,.038f,.057f},aluminium,.012f);
        for(float side:{-1.f,1.f}){
            float x=.243f*side;
            box({x,.043f,-.037f},{.066f,.031f,.246f},graphite,.017f);
            box({x,.078f,-.041f},{.033f,.014f,.221f},aluminium,.009f);
            for(float z:{-.214f,.139f}){
                b.tube(point(x,.088f,z),point(x,.101f,z),.022f,onyx,cabin,8);
                b.tube(point(x,.10f,z),point(x,.105f,z),.015f,aluminium,cabin,6);
            }
            V a=point(x,.08f,.124f),c=point(x,.266f,-.128f);
            b.tube(a,c,.022f,aluminium,cabin,10);
            b.tube(a,glm::mix(a,c,.64f),.036f,onyx,cabin,10);
            b.tube(glm::mix(a,c,.57f),glm::mix(a,c,.63f),.038f,copper,cabin,10);
            b.beam(point(x*.74f,.047f,-.197f),point(x*.74f,.27f,.081f),.026f,.019f,aluminium,cabin,.007f);
            box({side*.284f,.335f,.238f},{.026f,.012f,.005f},ice,0,lamp);
        }
        box({0,.334f,.239f},{.218f,.024f,.006f},graphite,.005f);
        box({0,.335f,.246f},{.109f,.006f,.003f},ice,0,lamp);

        // The pan is cross-lofted with raised side bolsters and a rolled
        // front edge. The forward slope follows the seated thigh pose.
        struct Section {float z,y,raise;};
        constexpr Section pan[]={
            {-.299f,.406f,.033f},{-.253f,.424f,.054f},{-.127f,.427f,.074f},
            {-.035f,.428f,.071f},{.064f,.42f,.054f},{.188f,.401f,.044f},
            {.227f,.393f,.029f},{.243f,.383f,.017f},{.24f,.372f,0}
        };
        for(float side:{-1.f,1.f}){
            auto pad=[&](int k,float x,float lift){
                const auto& row=pan[k];
                return point(x*side,row.y+row.raise*lift,row.z);
            };
            for(int k=0;k<8;++k){
                auto trim=[&](float u,float v,float h,float g,V color){
                    b.quad(pad(k,u,h),pad(k,v,g),pad(k+1,v,g),pad(k+1,u,h),color,cabin);
                };
                trim(0,.18f,0,0,k==7?graphite:marine);
                trim(.18f,.206f,0,.06f,graphite);
                trim(.206f,.268f,.06f,.945f,slate);
                trim(.268f,.278f,.945f,1,copper);
                trim(.278f,.31f,1,.83f,slate);
                trim(.31f,.332f,.83f,.24f,graphite);
                b.quad(pad(k,.332f,.24f),pad(k+1,.332f,.24f),
                       point(side*.332f,.371f,pan[k+1].z),point(side*.332f,.371f,pan[k].z),onyx,cabin);
            }
            for(int k=2;k<=5;++k){
                V stitch=pad(k,.178f,0)+up*.0015f;
                b.quad(stitch,stitch+forward*.003f,pad(k,0,0)+up*.0015f+forward*.003f,
                       pad(k,0,0)+up*.0015f,graphite,cabin);
            }
        }
        // The side shells cradle the pressure pack. The shoulder straps
        // are stowed against the bolster with the buckles in their clips.
        for(float side:{-1.f,1.f}){
            const float x=side*.325f;
            box({x,.941f,-.393f},{.059f,.558f,.077f},porcelain,.043f);
            box({x,.925f,-.289f},{.049f,.461f,.045f},graphite,.032f);
            box({side*.342f,1.266f,-.232f},{.026f,.155f,.039f},slate,.019f);
            box({x,1.335f,-.218f},{.053f,.043f,.012f},onyx,.009f);
            auto belt=[&](float u,float y,float depth){
                return point(side*(.310f+u+.021f*(y-.51f)),y,depth-.073f);
            };
            auto ribbon=[&](float a,float c,V color){
                b.quad(belt(a,.563f,-.157f),belt(c,.563f,-.157f),
                       belt(c,1.339f,-.174f),belt(a,1.339f,-.174f),color,cabin);
            };
            ribbon(-.028f,-.02f,copper);ribbon(-.02f,.02f,webbing);ribbon(.02f,.028f,copper);
            box({side*.316f,.68f,-.226f},{.039f,.043f,.014f},aluminium,.008f);
            box({side*.316f,.68f,-.209f},{.023f,.029f,.006f},onyx,.005f);
            box({side*.316f,.691f,-.201f},{.018f,.006f,.004f},copper);
            box({side*.314f,.546f,-.264f},{.046f,.022f,.058f},graphite,.014f);
            // Recessed pivot, ribbed bearing cap and folding forearm pad.
            auto pivot=[&](float end){return point(side*end,.695f,-.258f);};
            b.tube(pivot(.348f),pivot(.445f),.084f,aluminium,cabin,16);
            b.tube(pivot(.444f),pivot(.452f),.065f,graphite,cabin,16);
            b.tube(pivot(.451f),pivot(.456f),.034f,porcelain,cabin,12);
            b.tube(pivot(.455f),pivot(.458f),.019f,onyx,cabin,6);
            const float pad=helm?.739f:.710f;
            box({side*.399f,pad-.045f,-.056f},{.047f,.032f,.23f},aluminium,.021f);
            box({side*.399f,pad,-.041f},{.054f,.037f,.224f},graphite,.029f);
            box({side*.399f,pad+.038f,.09f},{.034f,.004f,.055f},onyx,.003f);
            box({side*.399f,pad+.043f,.113f},{.021f,.002f,.006f},ice,0,lamp);
            box({side*.399f,pad+.043f,.08f},{.021f,.002f,.015f},copper,.001f);
        }
        if(helm){
            box({0,.624f,-.493f},{.318f,.235f,.013f},slate,.01f);
            box({0,.78f,-.509f},{.26f,.043f,.009f},onyx,.007f);
            for(int k=-4;k<=4;++k)
                box({k*.049f,.78f,-.52f},{.018f,.009f,.003f},k==0?copper:ice,0,lamp);
            for(int k=0;k<5;++k)
                box({0,.46f+.046f*k,-.509f},{.257f,.01f,.006f},graphite,.004f);
            for(float s:{-1.f,1.f}){
                box({s*.308f,1.19f,-.47f},{.048f,.236f,.008f},onyx,.005f);
                box({s*.308f,1.19f,-.479f},{.009f,.185f,.003f},ice,0,lamp);
                for(float h:{1.065f,1.315f})
                    b.tube(point(s*.308f,h,-.47f),point(s*.308f,h,-.54f),.019f,aluminium,cabin,10);
                b.tube(point(s*.308f,1.055f,-.54f),point(s*.308f,1.325f,-.54f),.022f,graphite,cabin,12);
            }
            continue;
        }
        box({0,1.554f,-.316f},{.154f,.079f,.012f},graphite,.011f);
        for(int k=-2;k<=2;++k)
            box({k*.049f,1.556f,-.303f},{.002f,.059f,.003f},slate);
        // Unique bay number, lit even with the main circuit off.
        box({0,1.737f,-.379f},{.126f,.064f,.055f},graphite,.021f);
        constexpr int digits[]={0x06,0x5b,0x4f,0x66,0x6d};
        for(int segment=0;segment<7;++segment){
            if(!(digits[i]&(1<<segment)))continue;
            const bool bar=segment==0 || segment==3 || segment==6;
            float x=bar?0:segment<3?.019f:-.019f;
            float y=segment==0?.038f:segment==3?-.038f:segment==6?0:
                    segment==1 || segment==5?.019f:-.019f;
            box({x,1.74f+y,-.322f},bar?V(.016f,.003f,.003f):V(.003f,.015f,.003f),
                i==PassengerSeats::gunner?V(1.25f,.48f,.086f):ice,0,lamp);
        }
        for(float s:{-1.f,1.f})box({s*.076f,1.74f,-.322f},{.018f,.005f,.003f},ice,0,lamp);
    }
}
}
