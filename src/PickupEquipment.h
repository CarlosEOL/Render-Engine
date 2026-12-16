#pragma once

#include "PickupGeometry.h"
#include "EnergyPickups.h"
#include <cstddef>

namespace PickupMesh {
// A cosmetic pass on both baked and procedural props. Work in the rest
// frame so highlights stay put when a prop is carried or displayed.
inline void FinishArtwork(std::vector<AstronautMesh::Vertex>& out,size_t firstVertex,int model){
    const bool luminous=Blaster(model) || model==Id(Kind::Pulse) || model==Id(Kind::Arc);
    if(!luminous && !(model>=Id(Kind::Heritage) && model<=Id(Kind::Vector)))return;
    for(auto i=firstVertex;i<out.size();++i){
        auto& v=out[i];
        if(luminous && v.material==float(Fleet::Light)){
            // The model shader reserves this fraction for animated enamel.
            v.material=3.25f;
        }else if(v.material==float(Fleet::Metal) || v.material==float(Fleet::Paint)){
            // Slightly brighten the rolled edges, preserving the artist's dye.
            const auto n=glm::abs(v.normal);
            const float edge=glm::smoothstep(.015f,.26f,1.f-std::max({n.x,n.y,n.z}));
            const float satin=.5f+.5f*std::sin(glm::dot(v.position,V(22.f,9.f,13.f)));
            const float gloss=v.material==float(Fleet::Metal)?.085f:.036f;
            v.color=glm::mix(v.color*(.93f+.10f*satin),V(.73f,.81f,.89f),edge*gloss);
        }
    }
}

// Centre of each illuminated glyph in the original palm-space artwork.
inline constexpr V ViewMark(Kind kind){
    if(kind==Kind::Pulse)return {0,.197f,.034f};
    if(kind==Kind::Arc)return {0,.252f,.056f};
    if(Blaster(Id(kind)))return Energy::Glyph(kind)*.001f;
    return V(0);
}

namespace equipment {
using P=glm::vec2;
using AstronautMesh::Lamp;
using AstronautMesh::Matte;
using AstronautMesh::Metal;
inline const V ink(.019f,.027f,.042f),slate(.082f,.121f,.17f),silver(.45f,.55f,.62f),
    porcelain(.83f,.86f,.81f),amber(1.f,.43f,.035f),cyan(.085f,1.02f,1.56f),
    iris(.265f,.078f,.52f),lilac(.59f,.43f,.84f),orchid(1.54f,.18f,.98f),
    mint(.095f,1.29f,.76f);

// Sketches use millimetres about the palm. Each convex outline runs
// clockwise in the (forward, up) plane and is mirrored across the centre.
inline V mm(float x,float y,float z){return V(x,y,z)*.001f;}

struct Model {
    Geometry& g;
    bool detailed;

    template<std::size_t N>
    void panel(float halfWidth,float bevel,V tint,const P (&edge)[N],int mat=Metal){
        const float cut=detailed?bevel:0.f;
        P inset[N];
        for(std::size_t i=0;i<N;++i){
            inset[i]=edge[i];
            if(cut==0.f)continue;
            const auto a=glm::normalize(edge[i]-edge[(i+N-1)%N]);
            const auto b=glm::normalize(edge[(i+1)%N]-edge[i]);
            // Intersect the two offset edges for a constant-width chamfer.
            inset[i]+=P(a.y+b.y,-a.x-b.x)*(cut/(1.f+glm::dot(a,b)));
        }
        auto rim=[&](int side,std::size_t i){return mm(side*(halfWidth-cut),edge[i].y,edge[i].x);};
        auto cap=[&](int side,std::size_t i){return mm(side*halfWidth,inset[i].y,inset[i].x);};
        for(std::size_t i=0;i<N;++i){
            const auto j=(i+1)%N;
            g.face(rim(-1,i),rim(-1,j),rim(1,j),rim(1,i),tint,mat);
            if(cut>0.f){
                g.face(rim(1,i),rim(1,j),cap(1,j),cap(1,i),tint,mat);
                g.face(cap(-1,i),cap(-1,j),rim(-1,j),rim(-1,i),tint,mat);
            }
            if(i>0 && j>0){
                g.tri(cap(1,0),cap(1,i),cap(1,j),tint,mat);
                g.tri(cap(-1,0),cap(-1,j),cap(-1,i),tint,mat);
            }
        }
    }

    void handle(V trim){
        panel(25,6,ink,{{-14,90},{50,90},{12,-92},{-48,-92}},Matte);
        panel(31,5,trim,{{-49,-76},{18,-76},{20,-96},{9,-108},{-51,-108},{-56,-98}});
        if(!detailed)return;
        panel(27,3,slate,{{-12,50},{33,50},{9,-66},{-36,-66}},AstronautMesh::Fabric);
        for(int i=0;i<5;++i){
            const float z=-25.f+4.f*i,y=-51.f+20.f*i;
            panel(28,0,ink,{{z,y+6},{z+27,y+11},{z+26,y+5},{z-1,y}},Matte);
        }
    }

    void pulse(){
        handle(porcelain);
        panel(46,8,ink,{{-88,119},{-58,153},{98,153},{185,126},{150,56},{-33,56},{-80,80}},Matte);
        panel(36,6,slate,{{71,105},{265,100},{287,77},{265,53},{122,29},{69,49}});
        panel(39,4,ink,{{100,119},{303,119},{323,109},{323,88},{295,82},{100,82}});
        panel(43,0,cyan,{{97,105},{307,105},{317,96},{111,96}},Lamp);
        g.box(mm(0,99,324),mm(28,5,2),cyan,Lamp);
        panel(48,7,porcelain,{{136,91},{295,91},{276,59},{160,42},{118,54}},Matte);
        panel(50,9,porcelain,{{-65,132},{-42,169},{120,169},{249,148},{308,126},{301,111},{-25,111}},Matte);
        auto disc=[&](float x,float r,V tint,int mat=Metal){
            g.tube(mm(-x,110,-6),mm(x,110,-6),r*.001f,r*.001f,tint,detailed?16:8,mat);
        };
        disc(54,33,slate);
        disc(detailed?56.f:58.f,22,cyan,Lamp);
        // Open cyan chevrons repeat the angled bands on the porcelain shell.
        const V mark=ViewMark(Kind::Pulse);
        for(float s:{-1.f,1.f}){
            const V base=mark+mm(16*s,-30,0),elbow=mark+mm(21*s,-11,0);
            const V corner=mark+mm(13*s,0,0),tip=mark+mm(21*s,5,0);
            g.beam(base,elbow,.006f,.003f,slate,Metal);
            g.beam(elbow,corner,.003f,.0018f,cyan,Lamp);
            g.beam(corner,tip,.003f,.0018f,cyan,Lamp);
            if(detailed)g.tube(elbow-mm(0,0,4),elbow+mm(0,0,4),.003f,.003f,silver,8,Metal);
        }
        if(!detailed)return;
        disc(57,16,ink,Matte);
        disc(58,8,silver);
        panel(51,0,amber,{{57,159},{80,159},{61,121},{38,121}},Matte);
        panel(51,0,slate,{{89,159},{97,159},{78,121},{70,121}});
        panel(51,0,slate,{{122,145},{224,134},{234,125},{112,125}});
        panel(52,0,cyan,{{129,138},{196,132},{199,130},{123,130}},Lamp);
        panel(49,0,slate,{{175,82},{264,82},{255,74},{169,65}});
        g.box(mm(0,169,42),mm(20,3,56),slate,Metal);
        g.box(mm(0,172,34),mm(6,1,39),cyan,Lamp);
        g.box(mm(0,-95,-54),mm(19,4,4),cyan,Lamp);
    }

    // Paired swept crests frame a suspended, two-tone cut crystal.
    template<std::size_t N>
    void crest(float x,float bevel,V tint,const P (&edge)[N],int mat=Metal){
        panel(x,bevel,tint,edge,mat);
        P reflected[N];
        for(std::size_t i=0;i<N;++i)reflected[N-1-i]=P(edge[i].x,240-edge[i].y);
        panel(x,bevel,tint,reflected,mat);
    }

    void arc(){
        handle(iris);
        panel(48,8,slate,{{-88,106},{-61,148},{60,179},{141,161},{222,111},{202,63},{-30,59}});
        panel(52,7,iris,{{-65,113},{-33,164},{56,188},{145,150},{102,73},{-18,74}});
        panel(43,7,ink,{{89,142},{180,171},{296,144},{317,120},{296,96},{180,69},{89,98}},Matte);
        crest(46,7,iris,{{107,144},{196,198},{344,232},{352,173},{291,145},{168,123}});
        crest(38,6,lilac,{{293,191},{353,232},{463,216},{571,154},{360,172}});
        crest(39,0,orchid,{{350,191},{447,190},{522,169},{367,182}},Lamp);
        const V a=mm(0,120,337),b=mm(0,120,489);
        const V girdle[]={mm(33,120,405),mm(0,156,405),mm(-33,120,405),mm(0,84,405)};
        for(int i=0;i<4;++i){
            const V u=girdle[i],v=girdle[(i+1)%4];
            g.tri(a,v,u,orchid*.56f,Lamp);
            g.tri(b,u,v,i%2?orchid:V(1.7f,.77f,1.46f),Lamp);
        }
        panel(55,3,lilac,{{-40,122},{16,166},{98,132},{21,89}});
        panel(detailed?57.f:59.f,1,orchid,{{-22,123},{19,150},{68,130},{20,104}},Lamp);
        // A floating violet halo with two small orbiting crystal accents.
        const V mark=ViewMark(Kind::Arc);
        Fleet::Builder display{g.vertices,detailed};
        display.ring(mark,{0,0,1},.024f,.002f,{.75f,.25f,1.64f},Lamp);
        if(detailed)for(float s:{-1.f,1.f}){
            const V gem=mark+mm(31*s,0,0);
            g.tube(gem-mm(0,6,0),gem,0,.0035f,lilac,4,Metal);
            g.tube(gem,gem+mm(0,6,0),.0035f,0,orchid,4,Lamp);
        }
        if(!detailed)return;
        panel(59,2,slate,{{-4,124},{20,140},{47,128},{20,114}});
        crest(47,0,ink,{{161,164},{216,192},{302,211},{235,167},{180,144}});
        crest(48,0,orchid,{{188,165},{220,181},{254,188},{222,169}},Lamp);
        crest(40,0,iris,{{345,211},{360,224},{454,210},{426,200}});
        crest(45,0,orchid,{{256,130},{295,135},{300,126},{265,124}},Lamp);
        g.box(mm(0,188,56),mm(16,3,10),lilac,Metal);
        g.box(mm(0,191,56),mm(7,1,8),orchid,Lamp);
    }

    void miner(){
        handle(amber);
        panel(72,12,amber,{{-90,139},{-57,187},{157,187},{194,161},{194,62},{151,36},{-16,54},{-90,88}},Matte);
        panel(63,7,slate,{{-70,109},{136,69},{191,54},{179,24},{113,14},{-24,52}});
        panel(32,6,slate,{{-43,176},{-11,250},{14,247},{-3,170}});
        panel(32,6,slate,{{102,170},{118,247},{145,250},{143,176}});
        panel(36,6,amber,{{-20,242},{-7,261},{141,261},{156,242},{143,227},{-9,227}},Matte);
        auto band=[&](float z,float tip,float r,float outer,V tint,int mat=Metal){
            g.tube(mm(0,120,z),mm(0,120,tip),r*.001f,outer*.001f,tint,detailed?20:8,mat);
        };
        band(156,379,73,97,ink,Matte);
        band(193,217,103,103,slate);
        band(227,310,95,104,amber,Matte);
        band(326,348,99,99,mint,Lamp);
        band(348,390,detailed?109.f:116.f,101,slate);
        band(389,406,92,85,amber,Matte);
        band(405,412,73,71,ink);
        band(411,420,53,45,mint,Lamp);
        panel(76,4,ink,{{-50,128},{-24,163},{123,163},{138,137},{116,94},{-20,94}},Matte);
        for(float z:{-12.f,29.f,70.f})
            panel(78,0,amber,{{z+24,153},{z+47,153},{z+22,104},{z-1,104}},Matte);
        if(!detailed)return;
        band(313,323,102,102,silver);
        band(357,370,110,108,ink);
        band(419,425,34,28,slate);
        band(424,432,22,15,V(.7f,1.65f,1.3f),Lamp);
        for(float s:{-1.f,1.f}){
            g.box(mm(s*98,120,268),mm(14,26,56),porcelain,Matte);
            g.box(mm(s*112,120,268),mm(3,13,39),slate,Metal);
            g.box(mm(s*115,120,268),mm(1,5,29),mint,Lamp);
            g.box(mm(s*36,244,64),mm(2,8,48),slate,Metal);
        }
        g.box(mm(0,119,-90),mm(45,14,4),slate,Metal);
        g.box(mm(0,119,-94),mm(34,5,1),mint,Lamp);
    }

    // A single closed costume prop centred on the leg mount.
    void sheath(){
        const V vermilion(.93f,.10f,.025f);
        panel(22,4,ink,{{-15,24},{15,24},{15,-92},{9,-110},{-9,-110},{-15,-92}},Matte);
        panel(24,4,porcelain,{{-14,10},{14,10},{14,-66},{8,-95},{-9,-95},{-14,-77}},Matte);
        panel(18,4,slate,{{-12,101},{12,101},{12,18},{-12,18}},AstronautMesh::Fabric);
        panel(20,3,vermilion,{{-13,101},{-7,110},{7,110},{13,101},{13,92},{-13,92}},Matte);
        panel(27,3,vermilion,{{-18,21},{-13,27},{13,27},{18,21},{18,4},{-18,4}},Matte);
        if(!detailed)return;
        panel(25,1,slate,{{-7,-9},{7,-9},{7,-59},{0,-78},{-7,-67}});
        panel(26,0,cyan,{{-2,-15},{2,-15},{2,-37},{-2,-42}},Lamp);
        for(float y:{35.f,47.f,59.f,71.f,83.f})
            panel(19,0,ink,{{-8,y+3},{8,y+6},{8,y+2},{-8,y-1}},Matte);
        for(float s:{-1.f,1.f}){
            g.box(mm(0,-47,15*s),mm(7,36,1),slate,Metal);
            g.box(mm(0,-26,16*s),mm(2,10,1),cyan,Lamp);
        }
    }
};
}

inline void AppendEquipment(std::vector<AstronautMesh::Vertex>& out,Kind kind,bool detailed){
    if(kind>=Kind::Prism){
        Fleet::Builder b{out,detailed};
        return Energy::Append(b,kind);
    }
    Geometry g{out};
    equipment::Model model{g,detailed};
    switch(kind){
        case Kind::Pulse:model.pulse();break;
        case Kind::Arc:model.arc();break;
        case Kind::Miner:model.miner();break;
        case Kind::Sheath:model.sheath();break;
        default:break;
    }
}
}
