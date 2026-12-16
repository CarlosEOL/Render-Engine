#pragma once
#include "ShipCollision.h"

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
// At a station the Endurance uses its ventral lift so the rotating rim
// clears the gantry. Ship-to-ship docking keeps its normal aft airlock.
inline V Arm(const Ship& child){
    return Frame(child.axes)*ShipDocking::Tip(child,child.rampFoot,true);
}
inline Frame Alignment(const Ship& child,V out){
    const V up(0,1,0);
    return Frame(glm::cross(up,out),up,out)*glm::transpose(ShipDocking::Socket(child,true));
}
inline bool CanReach(const Ship& child,const Ship& s,unsigned port){
    if(!ValidPort(s,port) || child.owner==s.owner || child.system!=s.system || child.body!=s.body ||
       child.grounded || child.health<=.25f)return false;
    const auto point=Port(s,port);
    if(Multiplayer::Station(child.variant))return glm::distance(child.position,point)<=1200.;
    const auto arm=Arm(child);
    return glm::distance(child.position+arm,point)<=ShipDocking::range &&
        glm::distance(ShipDocking::VelocityAt(child,arm),ShipDocking::VelocityAt(s,point-s.position))<=ShipDocking::speed;
}
// Range grants guidance, not a hard lock. The host only closes clamps
// after seeing a matching free-flight pose. Rewind the station by at most
// one short snapshot gap instead of enlarging the capture volume in orbit.
inline bool CanLatch(const Ship& child,const Ship& s,unsigned port){
    const bool module=Multiplayer::Station(child.variant);
    if(!ValidPort(s,port))return false;
    if(module && CanReach(child,s,port))return true;
    const auto socket=Port(s,port);
    const auto velocity=ShipDocking::VelocityAt(s,socket-s.position);
    const auto point=module?child.position:child.position+Arm(child);
    const auto lag=glm::clamp(glm::dot(socket-point,velocity)/std::max(1.,glm::dot(velocity,velocity)),-.2,.4);
    auto prior=s;
    prior.position-=s.velocity*lag;
    const double spin=glm::length(s.angularVelocity);
    if(spin>1.e-9)prior.axes=glm::mat3(glm::mat3_cast(glm::angleAxis(-lag*spin,s.angularVelocity/spin))*Frame(s.axes));
    if(!CanReach(child,prior,port))return false;
    if(module)return true;
    const auto aligned=Frame(prior.axes)*Alignment(child,Direction(prior,port));
    return glm::distance(point,Port(prior,port))<=3. &&
        glm::dot(V(child.axes[1]),aligned[1])>.995 && glm::dot(V(child.axes[2]),aligned[2])>.995;
}
inline void Follow(Ship& child,const Ship& s){
    const auto out=Direction(s,child.stationPort);
    const auto frame=Frame(s.axes)*Alignment(child,out);
    const auto socket=Port(s,child.stationPort);
    if(Multiplayer::Station(child.variant)){
        child.axes=glm::mat3(child.variant==Multiplayer::StationHub?Frame(-frame[0],frame[1],-frame[2]):frame);
        child.position=socket+frame[2]*Reach(child);
    }else{
        child.axes=glm::mat3(frame);
        child.position=socket-Arm(child);
    }
    child.angularVelocity=s.angularVelocity;
    child.velocity=ShipDocking::VelocityAt(s,child.position-s.position);
    child.thrust={};child.throttle=0;child.assist=child.stabilizing=0;
}
inline void Release(Ship& child){
    const V axis=Multiplayer::Station(child.variant)?-Direction(child,0):ShipDocking::Socket(child,true)[2];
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

// Plan around the particular collar rather than the centre of a 720 m
// station. Its velocity includes the parent's rotation about that centre.
inline Ship Collar(const Ship& s,unsigned port){
    auto anchor=s;
    anchor.position=Port(s,port);
    anchor.velocity=ShipDocking::VelocityAt(s,anchor.position-s.position);
    return anchor;
}
inline bool Begin(ShipDocking& motion,const Ship& child,const Ship& s,unsigned port,
                  unsigned generation,const std::vector<Ship>& ships){
    if(child.Moored() || Multiplayer::Station(child.variant) || !CanReach(child,s,port) ||
       !Free(s,port,ships))return false;
    const auto collar=Collar(s,port);
    const V out=Direction(s,port);
    ShipDocking path;
    path.SetFrame(child,collar,generation);
    path.stationBerth=int(port);
    path.inward=-out;
    path.aligned=glm::normalize(glm::quat_cast(Alignment(child,out)));
    path.end=-(path.aligned*ShipDocking::Tip(child,child.rampFoot,true));
    path.clearance=ShipDocking::Radius(child)+10.;
    path.direct=glm::distance(path.offset,path.end)<14. && std::abs(glm::dot(path.attitude,path.aligned))>.999;
    path.Plan();
    // Reject a path through the hub or a neighbouring vessel before
    // taking over the controls. Test the actual arms, not a solid disc.
    auto probe=child;
    for(int i=1;i<=48;++i){
        const auto previous=probe.position;
        Frame axes;
        path.Pose(collar,path.duration*i/48.,probe.position,axes);
        probe.axes=glm::mat3(axes);
        if(ShipCollision::Intersects(probe,previous,s,s.position) || !ShipDocking::Clear(probe,s,ships))return false;
    }
    motion=path;
    return true;
}
inline bool Advance(ShipDocking& path,Ship& child,const Ship& s,double dt,
                    const std::vector<Ship>& ships){
    if(path.stationBerth<0 || path.partner!=s.owner || path.follower!=child.owner ||
       child.system!=s.system || child.body!=s.body || child.grounded || child.health<=.25f ||
       child.Moored() || !Free(s,path.stationBerth,ships))return false;
    const auto collar=Collar(s,path.stationBerth);
    auto next=child;
    Frame axes;
    const auto time=std::min(path.duration,path.elapsed+dt);
    const auto rates=path.Pose(collar,time,next.position,axes);
    // Remote station samples can advance by part of a packet or pause
    // between packets. Only tolerate that skew along the shared orbit.
    const auto step=next.position-child.position;
    const auto orbit=collar.velocity;
    const double sampled=glm::clamp(glm::dot(orbit,step)/std::max(1.,glm::dot(orbit,orbit)),-.1,dt+.15);
    if(glm::length(step-orbit*sampled)>16.)return false;
    next.axes=glm::mat3(axes);
    next.velocity=rates.velocity;next.angularVelocity=rates.angularVelocity;
    if(!ShipDocking::Clear(next,s,ships))return false;
    path.elapsed=time;
    if(path.Locked()){
        next.stationParent=std::uint8_t(s.owner);
        next.stationPort=std::uint8_t(path.stationBerth);
        Follow(next,s);
    }
    child=next;
    return true;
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
