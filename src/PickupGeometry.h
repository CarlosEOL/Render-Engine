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
    case Kind::Pulse:    return {{.157f,.058f,.207f},{.048f,.058f,-.119f},true};
    case Kind::Arc:      return {{.193f,.059f,.330f},{.085f,.059f,-.2415f},true};
    case Kind::Miner:    return {{.185f,.116f,.264f},{.0765f,.116f,-.1685f},true};
    case Kind::Sheath:   return {{.027f,.110f,.018f},{0,.110f,0},false};
    case Kind::Heritage: case Kind::Night:
        return {{.113f,.02703f,.117f},{.0354f,.02703f,-.04148f},true};
    case Kind::Ridge: case Kind::Vector:
        return {{.245f,.067f,.49f},{.068f,.067f,-.09f},true};
    case Kind::Rod: return {{0.046f,0.046f,0.370f},{0,0.046f,-0.238f},false};
    case Kind::Rapier: return {{0.101f,0.101f,0.604f},{0,0.101f,-0.418f},false};
    case Kind::Longsword: return {{0.204f,0.030f,0.732f},{0,0.030f,-0.445f},false};
    case Kind::Spear: return {{0.067f,0.067f,1.068f},{0,0.067f,-0.343f},false};
    case Kind::Axe: return {{0.148f,0.038f,0.440f},{0,0.038f,-0.269f},false};
    case Kind::Stick: return {{0.074f,0.055f,0.491f},{0,0.055f,-0.281f},false};
    case Kind::Novelty: return {{0.040f,0.040f,0.089f},{0,0.040f,0.000f},false};
    case Kind::Gloves: return {{0.125f,0.125f,0.152f},{0,0.125f,-0.017f},false};
    case Kind::Wraps: return {{0.090f,0.090f,0.114f},{0,0.090f,0.000f},false};
    case Kind::Butterfly: return {{0.043f,0.0145f,0.173f},{0,0.0145f,-0.025f},false};
    case Kind::Stunner: return {{0.133f,0.053f,0.154f},{-.039f,0.053f,-0.053f},true};
    case Kind::Foam: return {{0.040f,0.040f,0.089f},{0,0.040f,0.000f},false};
    default:             return {{.054f,.003f,.034f},{0,.0026f,0},false};
    }
}
}
