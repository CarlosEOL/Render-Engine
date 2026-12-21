#pragma once
#include "Multiplayer.h"
#include "VehicleBuilder.h"
#include "ExplorerMesh.h"
#include "StationInterior.h"
#include "HubRoomMesh.h"
#include "HubCommand.h"
#include "HubLift.h"
#include <initializer_list>

// Metres in the station frame. Each piece has a static exterior, shared by
// the renderer, placement hologram, catalogue thumbnail and EVA contacts.
namespace StationMesh {
using V=glm::vec3;
using Mesh=std::vector<AstronautMesh::Vertex>;
using Fleet::Builder;
using Fleet::Metal;
using Fleet::Light;
using ExplorerMesh::Enamel;
inline constexpr V pearl(.73f,.78f,.8f),bone(.91f,.89f,.8f),slate(.19f,.25f,.31f),
    iron(.33f,.42f,.49f),seal(.026f,.047f,.074f),copper(.78f,.35f,.092f),
    orange(.94f,.23f,.042f),blue(.035f,.116f,.34f),ice(.095f,.74f,1.08f),
    warm(1.f,.62f,.23f),beacon(1.8f,.052f,.018f),white(.86f,1.02f,1.17f);
inline constexpr V up(0,1,0),forward(0,0,1);

// Profile points carry the finish of the following strip. Sharing each
// radial edge avoids hidden cylinder caps between adjoining decks.
struct Edge {
    float radius,height;
    V color=pearl;
    int finish=Enamel;
};
inline void Turn(Builder& b,V origin,V axis,int sides,std::initializer_list<Edge> profile){
    const auto frame=Builder::axes(axis);
    V a=frame[0];
    for(int i=1;i<=sides;++i){
        const V c=frame*Builder::circle(i,sides);
        for(auto p=profile.begin();p+1!=profile.end();++p){
            const auto& q=p[1];
            const V lo=origin+frame[2]*p->height,hi=origin+frame[2]*q.height;
            b.quad(lo+a*p->radius,lo+c*p->radius,hi+c*q.radius,hi+a*q.radius,p->color,p->finish);
        }
        a=c;
    }
}

// Fit luminous panes to the chords of a recessed gallery. Leave a few
// cabins dark and mix cool and warm rooms without frame-dependent noise.
inline void Windows(Builder& b,V origin,V axis,int sides,float radius,float height,float half,int panes){
    const auto f=Builder::axes(axis);
    const V center=origin+f[2]*height,v=f[2]*half;
    for(int i=0;i<sides;++i){
        const V a=center+f*Builder::circle(i,sides)*radius;
        const V span=(f*Builder::circle(i+1,sides)-f*Builder::circle(i,sides))*(radius/panes);
        for(int j=0;j<panes;++j){
            const int key=(i*17+j*7)%23;
            if(key==6 || key==13)continue;
            const V p=a+span*(j+.11f),q=a+span*(j+.89f);
            b.quad(p-v,q-v,q+v,p+v,(key<5?warm:key<15?white:ice)*(key%3?.54f:.27f),Light);
        }
    }
}

// Assemble local +Z subassemblies before rotating them into their sockets.
inline void Place(Mesh& mesh,size_t first,const glm::mat3& axes,V origin={}){
    for(size_t i=first;i<mesh.size();++i){
        auto& v=mesh[i];
        v.position=origin+axes*v.position;
        v.normal=axes*v.normal;
    }
}

// The circular pressure plate and all four capture jaws stay on or behind
// the mating plane. The same geometry joins two hubs, extensions or a ship.
inline void Collar(Builder& b,float z){
    const V p(0,0,z);
    if(!b.detail){
        Turn(b,p,forward,8,{{5.5f,-10,pearl},{3.2f,-5,slate},{2.2f,0,ice,Light},{0,0}});
        return;
    }
    Turn(b,p,forward,20,{
        {5.5f,-10,slate,Metal},{5.5f,-8.3f,pearl},{3.2f,-5,seal},{3.2f,-4.1f,copper,Metal},
        {3.3f,-3.6f,slate},{2.46f,-2.7f,iron,Metal},{2.46f,-.32f,pearl},
        {2.2f,0,seal},{1.93f,0,ice,Light},{1.79f,0,iron,Metal},
        {1.65f,-.17f,seal},{0,-.17f}});
    for(int i=0;i<4;++i){
        const V a=Builder::circle(i,4),t=glm::cross(forward,a);
        const glm::mat3 frame(a,t,forward);
        b.box(p+a*2.95f-forward*2.2f,{.65f,.37f,1.91f},slate,Metal,.14f,frame);
        b.box(p+a*3.15f-forward*1.09f,{.37f,.4f,.73f},orange,Enamel,.09f,frame);
        const V tip=p+a*3.14f-forward*.275f;
        b.tri(tip-a*.27f,tip+a*.19f-t*.27f,tip+a*.19f+t*.27f,i==1?warm:ice,Light);
        const V bar=p+a*1.09f-forward*.16f;
        b.quad(bar-a*.36f-t*.046f,bar+a*.36f-t*.046f,bar+a*.36f+t*.046f,bar-a*.36f+t*.046f,iron,Metal);
    }
    b.box(p-forward*.161f,{.56f,.56f,.03f},slate,Metal);
    b.box(p-forward*.127f,{.29f,.039f,.012f},warm,Light);
}

// Leave a channel for the hinge axle. Bolt the two banks to its sides,
// keeping even the underside cell layers clear of the crossbeam.
inline void Array(Builder& b,V pivot,float width,float span,float tilt,float channel){
    const float c=std::cos(tilt),s=std::sin(tilt);
    const V x(1,0,0),y(0,c,s),z(0,-s,c);
    const glm::mat3 tiltAxes(x,y,z);
    const float length=(span-channel)*.5f;
    for(float end:{-1.f,1.f}){
        b.box(pivot+x*(end*.68f*width),{.29f,.18f,channel+.22f},iron,Metal,0,tiltAxes);
        const V center=pivot+z*(end*(channel+length));
        b.box(center,{width,.22f,length},copper,Metal,0,tiltAxes);
        for(float side:{-1.f,1.f}){
            const V face=center+y*(.24f*side);
            auto tile=[&](V p,float u,float v,V tint,int mat){
                const V a=x*u,d=z*(v*side);
                b.quad(p-a-d,p-a+d,p+a+d,p+a-d,tint,mat);
            };
            tile(face,width-.22f,length-.21f,blue,Enamel);
            if(!b.detail)continue;
            const V level=face+y*(.035f*side);
            for(int i=-1;i<=1;++i)
                tile(level+z*(length*i*.5f),width,.044f,iron,Metal);
            for(int i=-2;i<=2;++i)
                tile(level+y*(side*.019f)+x*(width*i/3),i?.045f:.145f,length,i?iron:copper,Metal);
        }
    }
}

inline void Dish(Builder& b,V center,V axis,float r){
    const int sides=b.detail?24:12;
    const auto f=Builder::axes(axis);
    Turn(b,center,axis,sides,{
        {0,-.17f*r,slate,Metal},{r,.23f*r,copper,Metal},{r,.29f*r,pearl},
        {.46f*r,.056f*r,bone},{0,0}});
    const V focus=center+f[2]*(r*.69f);
    for(int i=0;i<3;++i)
        b.beam(center+f*Builder::circle(i,3)*r*.94f+f[2]*(.25f*r),focus,.016f*r,.016f*r,slate);
    b.tube(focus-f[2]*(.07f*r),focus+f[2]*(.085f*r),.088f*r,copper,Metal,8);
}

// Raised seven-segment numerals are legible from the inbound lane.
inline void BayNumber(Builder& b,unsigned number,V center){
    constexpr unsigned masks[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    b.box(center,{5.5f,4.1f,.27f},seal,Enamel,.22f);
    for(int i=0;i<2;++i){
        const auto mask=masks[i?number%10:number/10];
        const V p=center+V(i?2.16f:-2.16f,0,.30f);
        auto bar=[&](unsigned bit,float dx,float dy,bool vertical){
            if(!(mask&(1u<<bit)))return;
            const V a(vertical?.28f:1.27f,0,0),d(0,vertical?1.15f:.28f,0);
            const V q=p+V(dx,dy,0);
            b.quad(q-a-d,q+a-d,q+a+d,q-a+d,white,Light);
        };
        bar(0,0,2.84f,false);bar(1,1.49f,1.42f,true);bar(2,1.49f,-1.42f,true);
        bar(3,0,-2.84f,false);bar(4,-1.49f,-1.42f,true);bar(5,-1.49f,1.42f,true);
        bar(6,0,0,false);
    }
}

inline void Berth(Builder& b,unsigned index){
    constexpr float end=float(Multiplayer::HubRadius);
    const V stripe=index%3?orange:blue;
    // Pressure conduit in a triangulated gantry between the rim and the
    // approach head. In the far mesh the top and bottom chords remain.
    b.tube({0,0,240},{0,0,321},5.4f,iron,Metal,b.detail?12:6);
    b.box({0,0,232},{17,22,24},pearl,Enamel,4);
    b.box({0,0,233},{18,12,24},slate,Metal,2);
    b.box({0,0,234},{5,22.6f,23},stripe,Enamel,1);
    b.box({0,0,328},{14,12,14},bone,Enamel,4);
    b.box({0,14,331},{8,5,10},slate,Metal,1.8f);
    b.cone({0,0,340},{0,0,end-9},9.5f,5.5f,iron,Metal,b.detail?16:8);
    Collar(b,end);
    if(b.detail)BayNumber(b,index+1,{0,14,341.3f});
    for(float s:{-1.f,1.f}){
        const float x=s*8;
        for(float t:{-1.f,1.f})
            b.beam({x,8*t,250},{x,8*t,324},1.35f,1.25f,pearl,Enamel);
        b.box({s*13,0,330},{2.2f,9,14},stripe,Enamel,1.6f);
        b.box({s*13,0,344},{.85f,6,.26f},ice,Light);
        if(!b.detail)continue;
        b.beam({x,0,250},{x,0,320},.84f,.84f,copper);
        for(int i=0;i<6;++i){
            const float z=253.f+11*i;
            const float y=i%2?8.f:-8.f;
            b.beam({x,y,z},{x,-y,z+11},.76f,.76f,iron);
            b.box({x,9.31f,z+4},{.69f,.12f,2.4f},i<4?ice:warm,Light);
        }
        for(float t:{-1.f,1.f}){
            b.beam({s*12,9*t,339},{s*4,3*t,351},.88f,.88f,slate);
            b.box({s*13,8*t,344},{1,.74f,.34f},warm,Light);
        }
        b.box({s*11,0,233},{3,23,18},seal,Metal,.78f);
        for(int i=-2;i<=2;++i)
            b.box({s*11,0,233.f+i*6.7f},{2.7f,23.24f,2.37f},iron,Metal,.54f);
    }
}

inline void Spoke(Builder& b){
    // Retain the outer connection at 222 m, but stop the inner ends
    // under the tower shell. The previous roots ran through the lifts.
    b.box({0,0,133},{8,6,89},slate,Metal,2);
    b.box({0,6,133},{4,.94f,89},pearl,Enamel);
    for(float s:{-1.f,1.f}){
        b.beam({0,46*s,23},{0,6*s,116},4.4f,3.1f,pearl,Enamel);
        b.beam({9*s,-1,45},{9*s,-1,222},1.95f,2.8f,copper);
        b.beam({8*s,0,155},{40*s,0,214},2.2f,2.9f,pearl,Enamel);
        if(!b.detail)continue;
        b.beam({6*s,27,60},{6*s,7,110},.74f,.74f,ice,Light);
        for(int i=0;i<7;++i){
            const float z=56.f+22*i;
            b.box({s*6.6f,0,z},{5.15f,7.06f,2.1f},iron,Metal);
            b.box({s*6.6f,7.2f,z},{2.5f,.24f,.95f},warm,Light);
        }
    }
}

inline void Tower(Builder& b){
    const int n=b.detail?48:24;
    Turn(b,{},up,n,{
        {0,-126,slate},{4,-126,copper,Metal},{9,-96,iron,Metal},{17,-89,pearl},
        {17,-72,seal},{22,-70,slate,Metal},{22,-59,orange},{23,-56,pearl},
        {23,-38,slate},{42,-20,pearl},{46,-11,seal},{46,12,slate,Metal},
        {40,24,pearl},{23,42,iron,Metal},{23,60,copper,Metal},
        {40,69,slate},{43,72,pearl},{43,77,seal},
        {42,78,seal,b.detail?int(ExplorerMesh::Windscreen):int(Enamel)},
        {42,85,pearl},{44,86,bone},{37,92,slate},{24,92,iron,Metal},
        {24,97,ice,Light},{24,98,pearl},{11,107,slate},{8,107,pearl},
        {8,120,iron,Metal},{3,126,pearl},{1.6f,155,beacon,Light},{1.6f,158,beacon,Light},{0,158}});
    if(!b.detail)Windows(b,{},up,n,42.12f,81.5f,1.63f,1);
    if(b.detail){
        // Leave the observation band clear to the stars. The outside
        // glazing faces outwards, like the forward glass of a ship.
        for(int i=0;i<n;i+=2){
            const auto q=Builder::circle(i,n);
            const V rib=42.f*V(-q.x,0,q.y);
            b.beam(rib+78.f*up,rib+85.f*up,.19f,.24f,iron,Metal);
            b.beam(1.006f*rib+78.4f*up,1.006f*rib+84.6f*up,.055f,.051f,ice,Light);
        }
        for(float y:{-8.f,-3.f,3.f,8.f})Windows(b,{},up,n,46.09f,y,1.1f,3);
        for(float y:{-68.f,-65.f,-62.f})Windows(b,{},up,n,22.12f,y,.6f,2);
    }
    for(int i=0;i<6;++i){
        const size_t first=b.vertices.size();
        b.cone({0,-96,13},{0,-46,23},2.4f,5.2f,bone,Enamel,8);
        b.box({0,52,24},{3,10,2.4f},pearl,Enamel,.7f);
        b.tube({0,89,29},{0,111,29},1.1f,iron,Metal,6);
        if(i%2==0){
            Dish(b,{0,111,29},{0,.76f,.65f},10);
        }else{
            b.cone({0,111,29},{0,137,29},1.34f,.56f,pearl,Enamel,6);
            b.box({0,137,29},{.81f,1.42f,.81f},beacon,Light);
        }
        if(b.detail){
            b.beam({0,-72,20},{0,-84,29},1.13f,1.13f,copper);
            b.box({0,-85,29},{2,.71f,2},ice,Light);
            b.box({0,52,26.44f},{.63f,7,.12f},ice,Light);
            b.beam({0,94,20},{0,106,29},.9f,.9f,copper);
        }
        const auto p=Builder::circle(i,6);
        Place(b.vertices,first,Builder::axes({p.y,0,p.x}));
    }
}

#include "StationAtrium.inl"

inline void CommandCenter(Builder& b){
    using StationInterior::Label;
    const V across(1,0,0);
    for(int i=0;i<int(HubCommand::desks.size());++i){
        const auto desk=HubCommand::desks[i];
        const V base(float(desk.x),float(HubLift::command),float(desk.y)),tint=i?warm:ice;
        b.box(base+V(0,.11f,0),{.98f,.11f,.54f},iron,Metal,.085f);
        b.box(base+V(0,.52f,0),{.8f,.38f,.39f},pearl,Enamel,.09f);
        b.box(base+V(0,.87f,0),{1.09f,.085f,.58f},copper,Metal,.05f);
        b.box(base+V(0,.97f,0),{1.16f,.082f,.61f},seal,Metal,.053f);
        b.box(base+V(0,1.44f,0),{1.1f,.41f,.073f},slate,Metal,.043f);
        for(float side:{-1.f,1.f}){
            const V x=across*side,z=forward*side;
            const auto face=base+up*1.44f+z*.075f;
            b.box(face,{1.055f,.36f,.012f},seal,Metal);
            Label(b,face+up*.146f+z*.016f,"COMMAND",.202f,white,x);
            Label(b,face-up*.161f+z*.016f,i?"DEFENSE":"TRAFFIC",.148f,tint,x);
            b.box(base+up*.98f+z*.612f,{1.01f,.017f,.008f},tint,Light);
            for(int key=0;key<11;++key){
                const auto at=base+x*(.18f*(key-5))+up*1.06f;
                b.box(at+z*.24f,{.071f,.012f,.066f},key%4==1?tint:slate,key%4==1?Light:Metal);
                b.box(at+z*.43f,{.071f,.012f,.042f},key>7?tint:pearl,key>7?Light:Enamel);
            }
        }
    }
    Label(b,{0,float(HubLift::command)+.012f,-8.3f},"COMMAND",.49f,ice,across,-forward);
}

// One steerable pulse cannon shared by all twelve cradles.
inline void Cannon(Builder& b){
    b.box({0,0,-.4f},{3.8f,2.45f,2.8f},slate,Metal,.78f);
    b.box({0,0,1.96f},{2.89f,1.78f,.72f},pearl,Enamel,.26f);
    for(float s:{-1.f,1.f}){
        b.tube({s*2.4f,0,1.3f},{s*2.4f,0,5.6f},.92f,copper,Metal,8);
        b.box({s*3.68f,0,0},{.31f,1.27f,1.65f},orange,Enamel,.24f);
    }
    b.tube({0,0,2.4f},{0,0,float(HubCommand::barrel)},1.28f,iron,Metal,10);
    b.tube({0,0,8.8f},{0,0,9.6f},1.44f,ice,Light,10);
}

inline void Hub(Builder& b){
    Tower(b);
    if(b.detail){
        Atrium::Decks(b);
        CommandCenter(b);
        // The promenade slab is the ceiling of the original shopping hall.
        const float hole=float(HubLift::radii[HubLift::central]);
        using ExplorerMesh::Cabin;
        Turn(b,{},up,72,{
            {hole,7.47f,seal,Metal},{5.34f,7.47f,StationInterior::mint,Light},
            {5.46f,7.47f,pearl,Cabin},{6.48f,7.32f,slate,Cabin},
            {9.18f,7.32f,pearl,Cabin},{10.64f,7.49f,seal,Metal},
            {11.31f,7.49f,white*1.82f,Light},{12.40f,7.49f,seal,Metal},
            {12.82f,7.49f,copper,Metal},{12.92f,7.49f,slate,Cabin},{14.36f,7.72f,iron,Metal},
            {18.12f,7.72f,ice*.53f,Light},{18.23f,7.72f,slate,Cabin},{20,7.72f,slate,Cabin},{24,8.34f,iron,Metal},
            {25,8.1f,warm*.76f,Light},{25.35f,8.1f,slate,Cabin},{34,8.1f,iron,Metal},
            {37,7.56f,white*.69f,Light},{37.38f,7.49f,seal,Metal},
            {39.5f,6.6f,iron,Cabin},{39.5f,5.9f,ice*.45f,Light},{39.5f,5.8f,slate,Cabin},
            {39.5f,.38f,iron,Metal},{39.5f,0,seal,Cabin},{30,0,copper,Metal},
            {29.87f,0,slate,Cabin},{18,0,seal,Cabin},{17.4f,0,StationInterior::brass,Metal},
            {17.32f,0,iron,Cabin},{14.1f,0,slate,Cabin},{10.1f,0,iron,Cabin},
            {8,0,StationInterior::brass,Fleet::Polished},{7.85f,0,seal,Cabin},
            {7.38f,0,white*.54f,Light},{7.29f,0,slate,Cabin},{hole,0}});
    }
    // The service ring and the wider port concourse have different
    // elevations. Their interior rims also have windows toward the tower.
    const int n=int(Multiplayer::HubPorts)*(b.detail?8:4);
    Turn(b,{},up,n,{
        {207,-9,slate},{215,-16,pearl},{239,-16,orange},{246,-12,slate,Metal},
        {248,-8,seal},{248,7,pearl},{251,9,bone},{243,17,pearl},
        {232,17,iron,Metal},{230,14,slate},{223,14,copper,Metal},{222,16,pearl},
        {212,16,bone},{207,10,seal},{207,-9}});
    Turn(b,{},up,n,{
        {112,-4,slate},{118,-9,copper,Metal},{130,-9,pearl},{135,-3,slate},
        {135,7,ice,Light},{135,8.7f,pearl},{130,15,pearl},{116,15,iron,Metal},
        {112,11,slate},{112,-4}});
    Windows(b,{},up,n,248.24f,.1f,b.detail?1.09f:1.88f,b.detail?5:2);
    if(b.detail){
        for(float h:{-4.5f,4.5f})Windows(b,{},up,n,248.24f,h,1.16f,6);
        for(float h:{-3.f,3.f})Windows(b,{},up,n,206.79f,h,1.1f,4);
        Windows(b,{},up,n,135.19f,1,1.28f,3);
    }
    for(unsigned i=0;i<Multiplayer::HubPorts;++i){
        auto first=b.vertices.size();
        if(i%2==0)Spoke(b);
        Berth(b,i);
        const auto p=Builder::circle(int(i),int(Multiplayer::HubPorts));
        Place(b.vertices,first,Builder::axes({p.y,0,p.x}));
        if(b.detail){
            first=b.vertices.size();
            StationInterior::Sector(b,i);
            Place(b.vertices,first,Builder::axes({-p.y,0,-p.x}));
            first=b.vertices.size();
            HubRoomMesh::Append(b,int(i));
            const auto outward=HubRooms::rooms[i].out;
            const V axis(float(outward.x),0,float(outward.y));
            Place(b.vertices,first,Builder::axes(axis),axis*float(HubRooms::radius));
        }

        // Between lanes, alternating pairs of canted collectors and
        // communications decks break up the ring in an edge-on approach.
        first=b.vertices.size();
        b.box({0,0,230},{9,18.5f,24},slate,Metal,2);
        b.box({0,0,235},{7,19,10},pearl,Enamel,1);
        if(i%2==0){
            for(float side:{-1.f,1.f}){
                b.cone({0,18*side,230},{0,23*side,230},6.f,4.1f,iron,Metal,10);
                b.tube({0,22.7f*side,230},{0,23.4f*side,230},4.4f,warm,Light,10);
            }
            b.beam({0,0,245},{0,0,313},2,2,iron);
            b.beam({-35,0,283},{35,0,283},1.5f,1.6f,copper);
            for(float s:{-1.f,1.f})Array(b,{20*s,0,283},16,30,.47f,2.32f);
        }else{
            b.cone({0,12,230},{0,35,230},5.5f,3,bone,Enamel,8);
            Dish(b,{0,36,230},{0,.69f,.72f},16);
            b.box({0,-26,230},{4,9,4},slate,Metal);
            b.box({0,-35,230},{3,1,3},warm,Light);
        }
        if(b.detail){
            for(float s:{-1.f,1.f}){
                const auto rib=b.vertices.size();
                b.box({0,0,229},{2.3f,17.7f,22.8f},iron,Metal,1);
                b.box({0,17.85f,227},{1,.16f,14},ice,Light);
                const auto offset=Builder::circle(s<0?-1:1,4*int(Multiplayer::HubPorts));
                Place(b.vertices,rib,Builder::axes({offset.y,0,offset.x}));
            }
        }
        const auto q=Builder::circle(int(2*i+1),2*int(Multiplayer::HubPorts));
        Place(b.vertices,first,Builder::axes({q.y,0,q.x}));
    }
}

inline void Habitat(Builder& b){
    // Two rows of illuminated cabins around an open light well.
    const int n=b.detail?48:24;
    Turn(b,{},forward,n,{
        {13,-9,pearl},{15,-11,bone},{19,-11,orange},{21,-9,pearl},
        {21,-6,seal},{20.6f,-5,seal},{20.6f,-2,pearl},{21,-1.5f,pearl},
        {21,1.5f,pearl},{20.6f,2,seal},{20.6f,5,pearl},{21,6,bone},{21,9,orange},
        {19,11,bone},{15,11,pearl},{13,9,slate,Metal},{13,-9}});
    for(float s:{-1.f,1.f}){
        Windows(b,{},forward,n,20.71f,3.5f*s,.86f,b.detail?2:1);
        b.tube({0,0,12*s},{0,0,17*s},6.11f,bone,Enamel,n/2);
        b.tube({0,0,14*s},{0,0,15*s},6.19f,orange,Enamel,n/2);
    }
    for(int i=0;i<12;++i){
        const auto first=b.vertices.size();
        b.box({0,17,0},{1.21f,4.55f,11.33f},slate,Metal,.36f);
        if(i%2==0){
            b.box({0,8,0},{1.55f,5.4f,2.7f},pearl,Enamel,.53f);
            for(float s:{-1.f,1.f})
                b.beam({0,4.34f,12*s},{0,13.4f,5*s},.78f,.91f,iron);
        }
        if(b.detail){
            b.box({0,21.57f,0},{.58f,.081f,7.6f},ice,Light);
            for(float s:{-1.f,1.f}){
                b.box({0,17,11.33f*s},{.82f,2.76f,.21f},copper,Metal);
                b.box({0,17,11.58f*s},{.17f,1.92f,.08f},warm,Light);
            }
        }
        const V x=Builder::circle(i,12);
        Place(b.vertices,first,glm::mat3(x,glm::cross(forward,x),forward));
    }
}

inline void Solar(Builder& b){
    b.box({0,0,0},{5.5f,5.4f,14},slate,Metal,1.4f);
    for(float s:{-1.f,1.f}){
        b.tube({0,s*4.8f,0},{0,s*6.2f,0},3.4f,copper,Metal);
        b.tube({0,s*6.2f,0},{0,s*6.5f,0},2.7f,bone,Enamel);
        b.beam({7*s,0,-24},{7*s,0,24},1,1,iron);
        for(float t:{-1.f,1.f}){
            b.beam({0,0,23*t},{7*s,0,18*t},.81f,.81f,pearl,Enamel);
            b.beam({0,0,6*t},{7*s,0,12*t},1,1,pearl,Enamel);
            b.tube({5*s,0,15*t},{45*s,0,15*t},.69f,iron,Metal,8);
            b.tube({7*s,0,15*t},{9.8f*s,0,15*t},1.64f,copper,Metal,8);
            for(float x:{18.7f,36.9f})Array(b,{x*s,0,15*t},8.74f,13.8f,.56f,1.12f);
            b.box({45.29f*s,0,15*t},{.48f,.74f,.74f},warm,Light);
            if(!b.detail)continue;
            b.box({5.2f*s,0,10*t},{1.8f,4.85f,2.8f},bone,Enamel,.64f);
            b.box({5.2f*s,0,10*t},{1.87f,4.99f,.61f},orange,Enamel);
            for(int i=0;i<7;++i){
                b.box({s*2.85f,5.65f,t*(3.9f+1.15f*i)},{1.36f,.37f,.32f},pearl,Enamel);
                b.box({s*2.85f,-5.65f,t*(3.9f+1.15f*i)},{1.36f,.37f,.32f},pearl,Enamel);
            }
        }
    }
}

inline void Lab(Builder& b){
    const int n=b.detail?24:12;
    b.box({0,0,0},{6.65f,6.3f,14.3f},bone,Enamel,1.6f);
    b.tube({0,6,0},{0,12.4f,0},2.8f,iron,Metal);
    Dish(b,{0,13.1f,0},{.25f,.94f,.19f},10.7f);
    // A downward-facing optical instrument under the radio platform.
    Turn(b,{},-up,n,{
        {4,6,slate,Metal},{4,11,bone},{5.3f,12,pearl},{5.3f,16,copper,Metal},
        {6,17,seal},{6,20,pearl},{5.34f,20,seal},{5.34f,18,blue,Metal},{0,18}});
    for(float s:{-1.f,1.f}){
        const V p(12*s,0,0);
        Turn(b,p,forward,n,{
            {0,-20,slate},{2.7f,-20,pearl},{4.41f,-17,orange},{4.41f,-15,pearl},
            {4.41f,-9,seal},{4.41f,-6,pearl},{4.41f,6,seal},{4.41f,9,pearl},
            {4.41f,15,orange},{4.41f,17,bone},{2.7f,20,slate},{0,20}});
        for(float t:{-1.f,1.f}){
            Windows(b,p,forward,n,4.49f,7.5f*t,.92f,1);
            b.beam({5*s,0,10*t},{29*s,0,10*t},.89f,.89f,iron);
            b.box({18*s,0,10*t},{1,1.51f,1.51f},copper,Metal,.3f);
            b.beam({6*s,3,4*t},{11*s,3,4*t},.58f,.54f,slate);
            if(!b.detail)continue;
            b.tube(p+V(0,0,19*t),p+V(0,0,21*t),1.64f,iron,Metal);
            b.tube(p+V(0,0,21*t),p+V(0,0,21.24f*t),1.25f,ice,Light);
            b.box({12*s,4.11f,0},{1.7f,.56f,4.33f},slate,Metal,.31f);
            b.tube({12*s,4,3*t},{12*s,10,3*t},.19f,iron,Metal,6);
            b.box({12*s,10,3*t},{.32f,.39f,.32f},beacon,Light);
        }
        // Raised, slatted heat sinks on the outer instrument booms.
        b.box({24*s,0,0},{5.96f,.54f,14},slate,Metal);
        const int fins=b.detail?17:7;
        for(int j=0;j<fins;++j)
            b.box({24*s,0,26.f*j/(fins-1)-13},{5.76f,1.05f,9.8f/fins},pearl,Enamel);
    }
}

inline void Append(Mesh& mesh,bool detailed,unsigned variant){
    Builder b{mesh,detailed};
    if(variant==Multiplayer::StationHub)return Hub(b);
    if(!Multiplayer::Station(variant))return;
    // The rear port (zero) attaches to the parent. Its opposite remains
    // free for another module, hub or visiting ship.
    constexpr float reach=float(Multiplayer::ModuleReach);
    b.tube({0,0,-reach+9},{0,0,reach-9},4.42f,pearl,Enamel,detailed?24:12);
    for(float s:{-1.f,1.f}){
        const auto first=mesh.size();
        b.tube({0,0,27},{0,0,reach-9.4f},5.5f,iron,Metal,detailed?20:10);
        b.tube({0,0,25},{0,0,26.6f},4.65f,orange,Enamel,detailed?20:10);
        if(detailed)for(int i=0;i<8;++i){
            const V rail=Builder::circle(i,8)*4.41f;
            b.beam(rail+forward*16.f,rail+forward*25.f,.23f,.23f,slate);
            b.beam(rail+forward*27.f,rail+forward*30.f,1.13f,1.13f,seal);
        }
        Collar(b,reach);
        if(s<0)Place(mesh,first,glm::mat3({-1,0,0},up,-forward));
    }
    if(variant==Multiplayer::StationHabitat)Habitat(b);
    else if(variant==Multiplayer::StationSolar)Solar(b);
    else Lab(b);
}
} // namespace StationMesh
