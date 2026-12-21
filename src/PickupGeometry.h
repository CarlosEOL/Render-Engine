#pragma once
#include "PickupItems.h"
#include "ShipCatalogue.h"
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
inline Mount mount(Kind kind){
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
    case Kind::Prism: return {{.130f,.049f,.170f},{.045f,.049f,-.070f},true};
    case Kind::Nova: return {{.160f,.064f,.310f},{.070f,.064f,-.150f},true};
    case Kind::Echo: return {{.180f,.084f,.310f},{.090f,.084f,-.150f},true};
    case Kind::Shock: return {{.074f,.041f,.074f},{0,.041f,0},false};
    case Kind::Cling: return {{.070f,.052f,.070f},{0,.052f,0},false};
    case Kind::Flash: return {{.058f,.064f,.058f},{0,.064f,0},false};
    case Kind::PrismCell: return {{.036f,.066f,.036f},{0,.066f,0},false};
    case Kind::NovaCell: return {{.044f,.073f,.044f},{0,.073f,0},false};
    case Kind::EchoCell: return {{.050f,.070f,.050f},{0,.070f,0},false};
    case Kind::Flute: return {{.038f,.111f,.038f},{0,.069f,0},false};
    case Kind::Strawberry: return {{.023f,.023f,.023f},{0,.022f,0},false};
    case Kind::Macaron: case Kind::TrayMacaron: return {{.028f,.018f,.028f},{0,.018f,0},false};
    case Kind::Chocolate: return {{.025f,.012f,.023f},{0,.009f,0},false};
    case Kind::Orange: case Kind::Cola: case Kind::Lime: case Kind::Electrolyte:
        return {{.036f,.069f,.036f},{0,.068f,0},false};
    case Kind::DippedBerry: return {{.023f,.090f,.023f},{0,.060f,0},false};
    case Kind::Tea: return {{.063f,.042f,.051f},{-.012f,.041f,0},false};
    case Kind::Praline: return {{.031f,.025f,.031f},{0,.024f,0},false};
    case Kind::Water: return {{.056f,.125f,.056f},{0,.126f,0},false};
    case Kind::Ration: return {{.045f,.087f,.020f},{0,.069f,0},false};
    case Kind::HotMeal: return {{.093f,.043f,.093f},{0,.043f,0},false};
    case Kind::Beer: return {{.036f,.078f,.036f},{0,.078f,0},false};
    case Kind::Wine: return {{.042f,.108f,.042f},{0,.085f,0},false};
    case Kind::Whiskey: return {{.045f,.054f,.045f},{0,.054f,0},false};
    case Kind::Morphine: case Kind::Stimulant: return {{.023f,.071f,.023f},{0,.071f,0},false};
    case Kind::Coagulant: case Kind::Antidote: return {{.032f,.051f,.032f},{0,.051f,0},false};
    case Kind::TraumaGel: return {{.040f,.038f,.040f},{0,.038f,0},false};
    case Kind::Catalogue:{
        const float h=.5f*ShipCatalogue::Thickness();
        return {{.11f,h,.145f},{0,h,0},false};
    }
    default:             return {{.054f,.003f,.034f},{0,.0026f,0},false};
    }
}
}
