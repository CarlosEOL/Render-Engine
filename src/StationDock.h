#pragma once
#include "ShipDocking.h"

// A mooring has one parent and a socket index. Socket zero on a child
// station faces its parent. Rigid transforms are derived, never integrated.
namespace StationDock {
using Ship=Multiplayer::ShipState;
using V=glm::dvec3;
using Frame=glm::dmat3;
inline unsigned PortCount(const Ship& s){
    return s.variant==Multiplayer::StationHub?Multiplayer::HubPorts:Multiplayer::Station(s.variant)?2:0;
}
inline bool ValidPort(const Ship& s,unsigned port){
    return port<PortCount(s) && (port || !s.Moored()) && !s.grounded && s.health>.25f && s.body>=0 && s.body!=127;
}
inline V Direction(const Ship& s,unsigned port){
    if(s.variant!=Multiplayer::StationHub)return V(0,0,port?1:-1);
    const auto a=glm::two_pi<double>()*port/Multiplayer::HubPorts;
    return {std::sin(a),0,std::cos(a)};
}
inline double Reach(const Ship& s){
    return s.variant==Multiplayer::StationHub?Multiplayer::HubRadius:Multiplayer::ModuleReach;
}
inline V Port(const Ship& s,unsigned port){
    return s.position+Frame(s.axes)*Direction(s,port)*Reach(s);
}
inline bool CanReach(const Ship& child,const Ship& s,unsigned port){
    if(!ValidPort(s,port) || child.owner==s.owner || child.system!=s.system || child.body!=s.body ||
       child.grounded || child.health<=.25f)return false;
    const auto point=Port(s,port);
    if(Multiplayer::Station(child.variant))return glm::distance(child.position,point)<=1200.;
    return glm::distance(ShipDocking::Port(child),point)<=ShipDocking::range &&
        glm::distance(ShipDocking::PortVelocity(child),ShipDocking::VelocityAt(s,point-s.position))<=ShipDocking::speed;
}
inline void Follow(Ship& child,const Ship& s){
    const auto out=Direction(s,child.stationPort);
    const V up(0,1,0);
    const auto frame=Frame(s.axes)*Frame(glm::cross(up,out),up,out);
    const auto socket=Port(s,child.stationPort);
    if(Multiplayer::Station(child.variant)){
        child.axes=glm::mat3(child.variant==Multiplayer::StationHub?Frame(-frame[0],frame[1],-frame[2]):frame);
        child.position=socket+frame[2]*Reach(child);
    }else{
        const auto axes=frame*glm::transpose(ShipDocking::Socket(child));
        child.axes=glm::mat3(axes);
        child.position=socket-axes*ShipDocking::Tip(child,child.rampFoot);
    }
    child.angularVelocity=s.angularVelocity;
    child.velocity=ShipDocking::VelocityAt(s,child.position-s.position);
    child.thrust={};child.throttle=0;child.assist=child.stabilizing=0;
}
inline void Release(Ship& child){
    const V axis=Multiplayer::Station(child.variant)?-Direction(child,0):ShipDocking::Socket(child)[2];
    child.velocity+=Frame(child.axes)*axis*1.2;
    child.stationParent=Multiplayer::MaxShips;child.stationPort=0;
}
inline bool Resolve(Ship& child,const std::vector<Ship>& network,
                    const std::array<Ship,Multiplayer::VehiclesPerPlayer>& local,unsigned base){
    const unsigned id=child.stationParent;
    const Ship* parent=nullptr;
    if(id<Multiplayer::MaxShips && Multiplayer::ShipPlayer(id)==base)parent=&local[Multiplayer::ShipSlot(id)];
    else for(const auto& peer:network)if(peer.owner==id){parent=&peer;break;}
    if(!parent || parent->system!=child.system || parent->body!=child.body ||
       !ValidPort(*parent,child.stationPort))return false;
    Follow(child,*parent);
    return true;
}
// A child station dedicates its local socket zero to the attachment.
inline bool Free(const Ship& s,unsigned port,const std::vector<Ship>& ships){
    return ValidPort(s,port) && std::none_of(ships.begin(),ships.end(),[&](const Ship& other){
        return other.stationParent==s.owner && other.stationPort==port;
    });
}
inline bool Cycle(unsigned child,const Ship& s,const std::vector<Ship>& ships){
    auto p=&s;
    for(size_t n=0;n<=ships.size();++n){
        if(p->owner==child)return true;
        if(!p->Moored())return false;
        const auto next=std::find_if(ships.begin(),ships.end(),[&](const Ship& peer){
            return peer.owner==p->stationParent;
        });
        if(next==ships.end())return true;
        p=&*next;
    }
    return true;
}
}
