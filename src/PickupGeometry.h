#pragma once
#include "PickupItems.h"
#include "VehicleBuilder.h"

namespace PickupMesh {
using V=glm::vec3;
struct Geometry : Fleet::Builder {
    explicit Geometry(std::vector<AstronautMesh::Vertex>& out):Builder{out,true}{}
    void tri(V a,V b,V c,V color,int mat=AstronautMesh::Metal){
        Builder::tri(a,b,c,color,mat);
    }
    void box(V center,V half,V color,int mat=AstronautMesh::Metal){
        Builder::box(center,half,color,mat);
    }
    void face(V a,V b,V c,V d,V color,int mat=AstronautMesh::Metal){
        quad(a,b,c,d,color,mat);
    }
    void tube(V from,V to,float ra,float rb,V color,int sides=12,int mat=AstronautMesh::Metal){
        cone(from,to,ra,rb,color,mat,sides);
    }
};

// Author around the palm, then bake the rest pose into each fleet mesh.
// A long tool rests on its side. Both LODs share the same floor and grip.
struct Mount {
    V half,origin;
    bool onSide;
    glm::mat3 rest()const{
        return onSide?glm::mat3(V(0,1,0),V(-1,0,0),V(0,0,1)):glm::mat3(1);
    }
};
inline constexpr Mount mount(Kind kind){
    switch(kind){
    case Kind::Quartz:   return {{.061f,.075f,.044f},{ .003f,.073f,.002f},false};
    case Kind::Copper:   return {{.070f,.052f,.050f},{-.004f,.050f,.003f},false};
    case Kind::Amethyst: return {{.073f,.053f,.055f},{ .001f,.053f,.001f},false};
    case Kind::Pulse:    return {{.141f,.058f,.207f},{.0325f,.058f,-.119f},true};
    case Kind::Arc:      return {{.170f,.059f,.330f},{.062f,.059f,-.2415f},true};
    case Kind::Miner:    return {{.185f,.116f,.264f},{.0765f,.116f,-.1685f},true};
    case Kind::Sheath:   return {{.027f,.110f,.018f},{0,.110f,0},false};
    default:             return {{.054f,.003f,.034f},{0,.0026f,0},false};
    }
}
}
