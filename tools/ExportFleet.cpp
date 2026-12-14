// Standalone asset audit and mesh hand-off to Blender. No graphics context.
#include "SurfaceFleet.h"
#include "ExplorerMesh.h"
#include "FighterMesh.h"
#include "LuxuryMesh.h"
#include "MiningMesh.h"
#include "CargoMesh.h"
#include "MissionMesh.h"
#include <iostream>
#include <stdexcept>

int main(){
    if(!FleetArt::Load("assets/fleet/finish.bin"))return 1;
    using namespace PickupMesh;
    for(int id=first;id<end;++id){
        auto& item=Fleet::models[id];
        FleetArt::Mesh mesh;
        Fleet::Builder b{mesh,true};
        item.generate(b);
        std::cout<<item.label<<": "<<mesh.size()/3<<" triangles\n";
        if(mesh.size()>=60000)return 2;
        for(auto& v:mesh){
            if(!std::isfinite(glm::length(v.position)) || std::abs(glm::length(v.normal)-1)>.001 ||
               glm::any(glm::greaterThan(glm::abs(v.position-glm::vec3(0,item.halfSize.y,0)),item.halfSize+.001001f)))
                return 3;
        }
        for(size_t i=0;i<mesh.size();i+=3){
            auto a=mesh[i],b=mesh[i+1],c=mesh[i+2];
            if(glm::dot(glm::cross(b.position-a.position,c.position-a.position),a.normal+b.normal+c.normal)<=0 ||
               a.joint!=b.joint || b.joint!=c.joint)return 4;
        }
    }
    static_assert(sizeof(AstronautMesh::Vertex)==44);
    for(unsigned skin=0;skin<5;++skin){
        FleetArt::Mesh item;
        Fleet::Builder b{item,true};
        MeleeArt::Append(b,Kind::Butterfly,skin);
        if(item.empty() || item.size()>=60000)return 7;
        std::ofstream out("build/dock/aurora"+std::to_string(skin)+".raw",std::ios::binary);
        out.write(reinterpret_cast<const char*>(item.data()),item.size()*44);
        if(!out)return 8;
    }
    for(int k=0;k<11;++k){
        FleetArt::Mesh ship;
        int doors,ramp,cargo=0;
        if(!k)ExplorerMesh::Append(ship,doors,ramp);
        else if(k==1)FighterMesh::Append(ship,doors,ramp);
        else if(k<4)LuxuryMesh::Append(ship,doors,ramp,true,k==3);
        else if(k<6)MiningMesh::Append(ship,doors,ramp,true,k==5);
        else if(k==6 || k>=9)CargoMesh::Append(ship,doors,ramp,cargo,true,k==6?0:k-2);
        else MissionMesh::Append(ship,doors,ramp,true,k==8);
        if(k==6 || k>=9){
            // Export the cargo gate in its closed pose, apart from the crew ramp.
            std::ofstream gate("build/dock/gate"+std::to_string(k)+".raw",std::ios::binary);
            for(auto i=size_t(cargo);i<ship.size();++i){
                const auto p=ship[i].position;
                const glm::vec3 q(p.x,CargoDeck::floor-p.z,CargoDeck::rear+p.y);
                gate.write(reinterpret_cast<const char*>(&q),12);
            }
        }
        std::cout<<"Ship "<<k<<": "<<ship.size()/3<<" triangles\n";
        if((ramp-doors)%12 || doors<=0 || ramp<=doors)return 5;
        std::ofstream out("build/dock/ship"+std::to_string(k)+".raw",std::ios::binary);
        out.write(reinterpret_cast<char*>(&doors),4);
        out.write(reinterpret_cast<char*>(&ramp),4);
        out.write(reinterpret_cast<char*>(ship.data()),ship.size()*44);
        if(!out)return 6;
    }
}
