// Standalone asset audit and mesh hand-off to Blender. No graphics context.
#include "SurfaceFleet.h"
#include "ExplorerMesh.h"
#include "FighterMesh.h"
#include "LuxuryMesh.h"
#include "MiningMesh.h"
#include "CargoMesh.h"
#include "MissionMesh.h"
#include "DockingPort.h"
#include "HatchDisplay.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(int argc,char** argv){
    if(!FleetArt::Load("assets/fleet/finish.bin"))return 1;
    const bool ports=argc==2 && std::string_view(argv[1])=="--airlocks";
    const std::string dir=ports?"build/dock/airlocks/":"build/dock/";
    std::filesystem::create_directories(dir);
    using namespace PickupMesh;
    if(!ports)for(int id=first;id<end;++id){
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
    if(!ports)for(unsigned skin=0;skin<5;++skin){
        FleetArt::Mesh item;
        Fleet::Builder b{item,true};
        MeleeArt::Append(b,Kind::Butterfly,skin);
        if(item.empty() || item.size()>=60000)return 7;
        std::ofstream out("build/dock/aurora"+std::to_string(skin)+".raw",std::ios::binary);
        out.write(reinterpret_cast<const char*>(item.data()),item.size()*44);
        if(!out)return 8;
    }
    if(ports){
        const auto write=[&](std::string name,auto generate){
            FleetArt::Mesh mesh;
            generate(mesh,true);
            std::ofstream file(dir+name+".raw",std::ios::binary);
            file.write(reinterpret_cast<const char*>(mesh.data()),mesh.size()*sizeof(mesh.front()));
            if(!file)throw std::runtime_error("Cannot export "+name);
        };
        write("frame",DockingPort::Frame);write("panel",DockingPort::Panel);
        write("sleeve",DockingPort::Sleeve);write("cradle",DockingPort::Cradle);
        write("hall",RingInterior::Hall);
        write("sky-platform",[](FleetArt::Mesh& mesh,bool detail){
            Fleet::Builder b{mesh,detail};
            Wayfarer::Platform(b);
        });
        write("ring-platform",[](FleetArt::Mesh& mesh,bool detail){
            Fleet::Builder b{mesh,detail};
            MissionMesh::LiftCar(b);
        });
        std::ofstream tram(dir+"tram-track.raw",std::ios::binary);
        for(int i=0;i<=160;++i){
            const auto car=Wayfarer::TramTransform(glm::mix(CargoDeck::landing,-2.5f,i/160.f));
            tram.write(reinterpret_cast<const char*>(&car),16*sizeof(float));
        }
        write("dock-request",[](FleetArt::Mesh& mesh,bool detail){
            Fleet::Builder panel{mesh,detail};
            HatchDisplay::Append(panel,HatchDisplay::State::Dock);
            for(auto& v:mesh){
                v.position.x*=.76f;
                v.position+=ExplorerCabin::HatchPad(1,true);
                v.normal=glm::normalize(v.normal/glm::vec3(.76f,1,1));
            }
        });
    }
    for(int k=0;k<11;++k){
        FleetArt::Mesh ship;
        ShipLandingGear::Parts legs;
        int doors,ramp,cargo=0,rotor=0;
        if(!k)ExplorerMesh::Append(ship,doors,ramp);
        else if(k==1)FighterMesh::Append(ship,doors,ramp);
        else if(k<4)LuxuryMesh::Append(ship,doors,ramp,true,k==3);
        else if(k<6)MiningMesh::Append(ship,doors,ramp,true,k==5);
        else if(k==6 || k>=9)CargoMesh::Append(ship,doors,ramp,cargo,true,k==6?0:k-2);
        else MissionMesh::Append(ship,doors,ramp,true,k==8,&rotor,ports?&legs:nullptr);
        if(ports && rotor){
            std::ofstream track(dir+"ring-track.raw",std::ios::binary);
            track.write(reinterpret_cast<const char*>(&rotor),sizeof(rotor));
            for(bool stopped:{false,true})for(bool returning:{false,true}){
                RingDeck ring;
                ring.drive.phase=stopped?8192:62000;
                if(stopped){ring.drive.rate=0;ring.drive.off=1;}
                constexpr int steps=480;
                for(int i=0;i<=steps;++i){
                    const float time=(returning?steps-i:i)*RingDeck::duration/steps;
                    ring.Ride(time,ExplorerCabin::deck);
                    const auto car=RingDeck::CarTransform(time,ExplorerCabin::deck,ring.yaw*ring.roll);
                    const auto local=glm::mat4(glm::transpose(ring.drive.Rotation()))*car;
                    for(const auto& matrix:{car,local})track.write(reinterpret_cast<const char*>(&matrix),16*sizeof(float));
                    ring.drive.Advance(RingDeck::duration/steps);
                }
            }
        }
        if(ports && (k==0 || k==1 || k==7))DockingPort::Cut(ship,0,doors,ramp);
        if(ports && (k==7 || k==8)){
            // The paired inspection uses the in-flight pose of both hulls.
            FleetArt::Mesh folded;
            for(int i=0;i<ShipLandingGear::Count;++i){
                const auto pose=ShipLandingGear::Transform(i,1,true,k==7?Multiplayer::RangerHull:Multiplayer::EnduranceHull);
                for(auto vertex:legs[i]){
                    vertex.position=glm::vec3(pose*glm::vec4(vertex.position,1));
                    vertex.normal=glm::mat3(pose)*vertex.normal;
                    folded.push_back(vertex);
                }
            }
            ship.insert(ship.begin()+doors,folded.begin(),folded.end());
            doors+=int(folded.size());ramp+=int(folded.size());
        }
        if(k==6 || k>=9){
            // Export the cargo gate in its closed pose, apart from the crew ramp.
            std::ofstream gate(dir+"gate"+std::to_string(k)+".raw",std::ios::binary);
            for(auto i=size_t(cargo);i<ship.size();++i){
                auto p=ship[i].position;
                if(i>=ship.size()-CargoDeck::toeVertices)p+=CargoDeck::ToeOffset(0);
                const glm::vec3 q(p.x,CargoDeck::floor-p.z,CargoDeck::rear+p.y);
                gate.write(reinterpret_cast<const char*>(&q),12);
            }
        }
        std::cout<<"Ship "<<k<<": "<<ship.size()/3<<" triangles\n";
        if((ramp-doors)%12 || doors<=0 || ramp<=doors)return 5;
        std::ofstream out(dir+"ship"+std::to_string(k)+".raw",std::ios::binary);
        out.write(reinterpret_cast<char*>(&doors),4);
        out.write(reinterpret_cast<char*>(&ramp),4);
        out.write(reinterpret_cast<char*>(ship.data()),ship.size()*44);
        if(!out)return 6;
    }
}
