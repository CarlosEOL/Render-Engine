#pragma once
#include "Dx12SceneBridge.h"
#include "../ExplorerNozzles.h"
#include "../EnduranceModel.h"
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
        emit({0,10.28f,0},down,gold*4.f,12.f,4.8f,21.f);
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
                const V tip=fighter?V(8.27f*s,.12f,-5.59f):V(6.71f*s,.38f,-4.83f);
                emit(tip,V(0),s>0?V(4,.20f,.08f):V(.04f,3.6f,1.72f),.06f,.19f,2.5f);
                if(!fighter)emit({1.31f*s,-.185f,4.35f},{0,0,1},ice*6.f,.13f,.25f,7.f);
            }
            if(carrier){
                emit({s*1.95f,1.88f,-8.02f},V(0),ice*3.f,.35f,.58f,5.f);
                for(float z:{-16.7f,-8.06f,-1.58f})
                    emit({s*1.29f,11.44f,z},down,warm*4.2f,.64f,.87f,6.2f);
                emit({s*4.55f,10.44f,-7.18f},down,warm*4.5f,.53f,.55f,5.3f);
                for(float edge:{-1.f,1.f})
                    emit({s*3.97f,11.02f,-1.48f+edge},down,warm*4.f,.44f,.56f,6.7f);
                for(int bay=0;bay<6;++bay)
                    for(float x:{3.12f,10.14f,14.526f})
                        emit({s*x,7.02f,-11.11f-(bay+.5f)*7.736f},down,warm*6.f,2.28f,1.65f,15.f);
                continue;
            }
            const float x=s*(yacht?4.72f:2.52f);
            if(mainPower>.001f)emit({x,.03f,-5.68f},{0,0,-1},guide*(mainPower*9.f),1.63f,.76f,8.5f);
            if(liftPower>.001f)for(float z:{-2.11f,.33f})
                emit({x,-1.40f,z},down,ice*(liftPower*7.f),.36f,.34f,4.6f);
        }
        if(carrier)for(const auto& jet:ExplorerNozzles::carrierJets){
            const bool main=jet.direction==ExplorerNozzles::direction;
            if(!main && jet.direction!=down)continue;
            const float power=main?mainPower:liftPower;
            if(power<=.001f)continue;
            emit(jet.outlet+.12f*jet.direction,jet.direction,(main?guide*9.f:ice*7.f)*power,
                 3.141593f*jet.radius*jet.radius,jet.radius,main?8.5f:4.6f);
        }
        emit({0,.09f,2.39f},{0,0,-1},guide*1.5f,.28f,.4f,2.4f);
    }
};
}
