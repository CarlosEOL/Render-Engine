#pragma once
#include "VehicleBuilder.h"
#include "FormulaClass.h"
#include "GrandDeck.h"
#include "CasinoTables.h"
#include "CasinoSlots.h"

namespace Fleet {
constexpr int firstGame=Formula::end,gameCount=3;
constexpr bool Game(int id){return id>=firstGame && id<firstGame+gameCount;}
constexpr int GameIndex(int id){return id-firstGame;}
inline double GameDistance(int id,glm::dvec3 p){
    if(!Game(id) || p.y<.1 || p.y>2.15)return 100.;
    const auto& s=GrandDeck::stations[GameIndex(id)];
    const auto delta=glm::max(glm::abs(glm::dvec2(p.x,p.z))-glm::dvec2(s.hx,s.hz),glm::dvec2(0));
    return glm::length(delta);
}

// The salon and the spawnable stations share one mesh, including previews.
inline void GameFurniture(Builder& b,int i,V base,bool night=false,bool standalone=false){
    const auto first=b.vertices.size();
    if(i<2)Casino::Tables::Table(b,i,night);
    else Casino::Slots(b,i,night);

    // The salon faces +Z. Turn spawnable cabinets and tables as a unit so
    // engraving, card suits and normals keep their handedness on both paths.
    const V facing=standalone?V(-1,1,-1):V(1);
    for(auto k=first;k<b.vertices.size();++k){
        auto& vertex=b.vertices[k];
        vertex.position=base+facing*vertex.position;
        vertex.normal*=facing;
    }
}
template<int index> inline void GameModel(Builder& b){
    GameFurniture(b,index,{},false,true);
}
}
