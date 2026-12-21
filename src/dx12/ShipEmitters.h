#pragma once
#include "Dx12SceneBridge.h"
#include "../ExplorerNozzles.h"
#include "../FleetVariants.h"
#include "../Cirrus.h"
#include "../Sirocco.h"
#include "../EnduranceModel.h"
#include "../WayfarerLayout.h"
#include <cmath>

namespace NativeDX12 {
// Representative samples for the long diffusers in ShipLighting.h. Positions
// sit just inside the cabin or outside the hull to avoid self-intersection.
// The scene retains the nearest twelve samples across all visible vessels.
struct ShipEmitters {
    using V=glm::vec3;
    V origin;
    glm::mat3 axes;
    static constexpr V ice{.70f,.89f,1.f},guide{.12f,.74f,1.f},gold{1.f,.69f,.38f},down{0,-1,0};
    void emit(V p,V normal,V color,float area,float radius,float reach) const {
        AddRayAreaLight({glm::vec4(origin+axes*p,-radius),glm::vec4(axes*normal,reach),
                         glm::vec4(color,area)});
    }
    void ring(V centre,float radius,float side) const {
        for(V d:{V(1,0,0),V(-1,0,0),V(0,1,0),V(0,-1,0)})
            emit(centre+radius*d+V(0,0,.09f*side),V(0),guide*3.f,.095f,.24f,3.1f);
    }
    void ranger() const {
        ring({0,0,-.73f},.83f,-1);
        for(float s:{-1.f,1.f}){
            emit({3.67f*s,-.30f,1.05f},V(0),s>0?V(4,.09f,.04f):V(.05f,4,.76f),.064f,.17f,2.8f);
            emit({1.36f*s,1.30f,2.91f},{s,0,0},gold*3.f,.18f,.32f,3.f);
            emit({1.57f*s,-.12f,7.69f},{0,0,1},ice*8.f,.115f,.25f,7.f);
        }
    }
    void endurance() const {
        for(float s:{-1.f,1.f}){
            ring({EnduranceModel::moduleRadiusMetres*s,0,-1.3f},1.55f,1);
            ring({0,0,s>0?4.f:-5.1f},1.68f,s);
        }
        for(int module=0;module<12;++module){
            V x=EnduranceModel::ModuleAxis(module),y(-x.y,x.x,0);
            for(float s:{-1.f,1.f}){
                if(module%3==0)
                    emit(EnduranceModel::planScale*(24.85f*x+.8f*y)+V(0,0,s*4.52f),{0,0,s},gold*3.f,.48f,.68f,4.f);
                if(module==EnduranceModel::accessModule){
                    constexpr auto hatch=EnduranceModel::accessHatch;
                    emit((EnduranceModel::moduleRadiusMetres+hatch.x+s*.47f)*x+hatch.y*y+V(0,0,4.32f),V(0),guide*3.f,.18f,.27f,3.f);
                }
            }
        }
    }
    void concourse() const {
        const float eye=glm::dot(-origin,axes[1]);
        if(eye>7.9f){
            if(eye>=23.5f && eye<81.f){
                emit({11,eye+1.65f,0},down,ice*2.f,3.f,1.6f,5.f);
                return;
            }
            const float deck=eye>=81.f?81.f:eye>=16.f?16.f:8.f;
            for(int i=0;i<8;++i){
                const V side(std::sin(.78539816f*i),0,std::cos(.78539816f*i));
                emit(11.f*side+V(0,deck+6,0),down,deck>16?gold*4.f:ice*4.f,5.f,2.6f,15.f);
                if(i%2)emit(5.2f*side+V(0,deck+6,0),down,gold*3.f,4.f,2.9f,12.f);
            }
            return;
        }
        emit({0,7.25f,0},down,gold*4.f,12.f,4.8f,21.f);
        for(int port=0;port<12;++port){
            const float angle=.523598776f*port;
            const V axis(std::sin(angle),0,std::cos(angle));
            emit(12.f*axis+V(0,7.19f,0),down,(port%2?ice:guide)*4.f,4.f,1.9f,15.f);
            emit(38.f*axis+V(0,5.02f,0),-axis,ice*3.f,2.15f,1.2f,11.f);
        }
    }
    void fleet(bool carrier,bool fighter,unsigned variant,float mainPower,float liftPower) const {
        const bool yacht=variant==1 || variant==2;
        const V warm=variant==2?V(1,.51f,.23f):V(1,.74f,.47f);
        for(float s:{-1.f,1.f}){
            for(float z:{-3.95f,-1.53f,1.07f}){
                const V p(s*(yacht?1.318f:.91f),1.435f,z);
                emit(p,down,(yacht?warm:ice)*4.6f,.42f,.72f,5.4f);
            }
            emit({s*1.058f,.06f,-5.026f},{0,0,-1},ice*3.f,.081f,.32f,2.8f);
            if(yacht){
                emit({s*2.1f,1.19f,-.71f},down,warm*4.f,.23f,.31f,3.6f);
                emit(s<0?V(-3.16f,.77f,-3.24f):V(3.09f,.58f,-3.16f),down,warm*3.f,.23f,.34f,3.1f);
            }else if(!carrier){
                const V tip=variant==Multiplayer::WrenHull?V(3.7f*s,.70f,-6.4f):
                    variant==Multiplayer::KiteHull?Kite::Marker(s):
                    variant==Multiplayer::CirrusHull?Cirrus::Marker(s):
                    variant==Multiplayer::IbexHull?Ibex::Marker(s):
                    variant==Multiplayer::SiroccoHull?Sirocco::Marker(s):
                    variant==Multiplayer::PetrelHull?V(8.944f*s,.56f,2.64f):
                    variant==Multiplayer::AlbatrossHull?V(25.91f*s,3.06f,-5.9f):
                    variant==Multiplayer::PeregrineHull?V(10.08f*s,.12f,-5.9f):
                    variant==Multiplayer::SundiverHull?V(11.95f*s,.27f,6.7f):
                    variant==Multiplayer::VigilHull?V(14.34f*s,.47f,-8.71f):
                    variant==Multiplayer::KingfisherHull?V(16.5f*s,1.13f,-4.82f):
                    variant==Multiplayer::NacreHull?V(18.f*s,.77f,2.f):
                    variant==Multiplayer::ShrikeHull?V(7.14f*s,.18f,-4.0f):
                    variant==Multiplayer::KestrelHull?V(8.45f*s,.40f,-7.56f):
                    variant==Multiplayer::MantaHull?V(14.f*s,.82f,12.8f):
                    fighter?V(8.27f*s,.12f,-5.59f):V(6.71f*s,.38f,-4.83f);
                emit(tip,V(0),s>0?V(4,.20f,.08f):V(.04f,3.6f,1.72f),.06f,.19f,2.5f);
                if(!fighter)emit({1.31f*s,-.185f,4.35f},{0,0,1},ice*6.f,.13f,.25f,7.f);
            }
            if(carrier){
                emit({s*1.95f,1.88f,-8.02f},V(0),ice*3.f,.35f,.58f,5.f);
                for(float z:{-16.7f,-8.06f,-1.58f})
                    emit({s*1.29f,11.44f,z},down,warm*4.2f,.64f,.87f,6.2f);
                emit({s*4.55f,10.44f,-7.18f},down,warm*4.5f,.53f,.55f,5.3f);
                if(Multiplayer::GrandYacht(variant)){
                    emit({s*1.938f,11.40f,7.04f},down,warm*4.f,.82f,.87f,6.1f);
                    // Only emit nearby samples of the two promenade rails.
                    // The observer and fixture positions are both hull-local.
                    const float eye=glm::dot(-origin,axes[2]);
                    const float height=glm::dot(-origin,axes[1]);
                    if(height>20.f && height<24.f){
                        for(float x:{2.58f,8.12f})emit({s*x,23.58f,glm::clamp(eye,3.f,13.4f)},down,ice*4.f,1.12f,1.3f,6.6f);
                    }else if(height>12.f && height<20.f){
                        const bool gun=height>16.4f;
                        emit({s*(gun?6.365f:7.236f),gun?19.74f:15.84f,glm::clamp(eye,-11.8f,gun?14.8f:22.8f)},
                             down,(gun?ice:warm)*4.25f,1.45f,1.34f,8.f);
                    }else if(height>2.f && height<8.f && eye>-13.f && eye<5.f){
                        for(float z:{-7.6f,-1.37f})emit({s*2.06f,height>5.18f?7.79f:4.87f,z},down,
                                                       (height>5.18f?ice:warm)*3.1f,.82f,.87f,6.1f);
                    }
                    if(eye>2.f && eye<Wayfarer::Promenade::bow+10.f){
                        if(variant==Multiplayer::SolsticeHull){
                            for(int i=0;i<Wayfarer::Promenade::bays;++i){
                                const float z=Wayfarer::Promenade::Centre(i);
                                if(std::abs(z-eye)<10.f)
                                    emit({s*Wayfarer::Promenade::seatX,10.86f,z},down,
                                         V(1,.63f,.28f)*3.1f,1.3f,.84f,4.6f);
                            }
                        }
                        for(int k=0;k<15;++k){
                            const float z=13.f+6.f*k;
                            if(std::abs(z-eye)>10.f)continue;
                            emit({s*1.02f,11.48f,z},down,warm*4.3f,1.8f,1.25f,7.f);
                            if(z>=22.f && z<=94.f)
                                emit({s*8.02f,11.48f,z},down,warm*4.7f,1.8f,1.6f,7.3f);
                        }
                        if(eye>90.f){
                            emit({s*7.07f,11.48f,102.10f},down,warm*4.f,1.5f,1.2f,7.f);
                            emit({s*1.43f,11.48f,105.29f},down,warm*4.f,1.5f,1.2f,7.f);
                        }
                    }
                }
                for(float edge:{-1.f,1.f})
                    emit({s*3.97f,11.02f,-1.48f+edge},down,warm*4.f,.44f,.56f,6.7f);
                for(int bay=0;bay<6;++bay)
                    for(float x:{3.12f,10.14f,14.526f})
                        emit({s*x,7.02f,-11.11f-(bay+.5f)*7.736f},down,warm*6.f,2.28f,1.65f,15.f);
                if(variant==Multiplayer::SolsticeHull && mainPower>.001f)
                    emit({s*33.f,9.5f,-57.17f},{0,0,-1},guide*(mainPower*10.f),16.f,2.4f,8.f);
                if(variant==Multiplayer::HalcyonHull && mainPower>.001f)
                    emit({s*38.f,10.f,-56.17f},{0,0,-1},guide*(mainPower*10.f),16.f,2.4f,8.f);
                continue;
            }
            const float x=s*(ExplorerNozzles::podX+ExplorerNozzles::PodOffset(variant));
            if(mainPower>.001f)emit({x,.03f,-5.68f},{0,0,-1},guide*(mainPower*9.f),1.63f,.76f,8.5f);
            if(liftPower>.001f)for(float z:{-2.11f,.33f})
                emit({x,-1.40f,z},down,ice*(liftPower*7.f),.36f,.34f,4.6f);
            if(liftPower>.001f && variant==Multiplayer::KiteHull)
                emit(Kite::Outlet(s)+down*.12f,down,ice*(liftPower*8.f),1.18f,.62f,6.f);
        }
        if(variant==Multiplayer::IbexHull && liftPower>.001f)
            for(const auto& jet:ExplorerNozzles::ibexLift)
                emit(jet.outlet+down*.12f,down,ice*(liftPower*8.f),
                     3.141593f*jet.radius*jet.radius,jet.radius,5.5f);
        if(variant==Multiplayer::VigilHull && mainPower>.001f)
            for(const auto& jet:ExplorerNozzles::vigilDrives)
                emit(jet.outlet+.12f*jet.direction,jet.direction,guide*(mainPower*9.f),
                     3.141593f*jet.radius*jet.radius,jet.radius,10.f);
        if(carrier)for(const auto& jet:ExplorerNozzles::carrierJets){
            const bool main=jet.direction==ExplorerNozzles::direction;
            if(!main && jet.direction!=down)continue;
            const float power=main?mainPower:liftPower;
            if(power<=.001f)continue;
            if(main && variant==Multiplayer::MeridianHull){
                for(float row:{-1.f,1.f}){
                    const auto exit=jet.outlet+jet.radius*V(0,row*ExplorerNozzles::slotOffset,-.15f);
                    emit(exit,jet.direction,guide*(power*9.f),1.24f*jet.radius*jet.radius,.45f*jet.radius,8.5f);
                }
                continue;
            }
            emit(jet.outlet+.12f*jet.direction,jet.direction,(main?guide*9.f:ice*7.f)*power,
                 3.141593f*jet.radius*jet.radius,jet.radius,main?8.5f:4.6f);
        }
        emit({0,.09f,2.39f},{0,0,-1},guide*1.5f,.28f,.4f,2.4f);
    }
};
}
