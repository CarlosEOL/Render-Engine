#pragma once
#include "Multiplayer.h"
#include "ExplorerCabin.h"
#include "ShipDeployment.h"
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <cmath>

// A ship follows its partner in body-local metres. Network ownership of
// the target never changes. The ports are the deployed ramp tips.
struct ShipDocking {
    using Ship=Multiplayer::ShipState;
    static constexpr double range=180.,speed=12.;
    unsigned follower=Multiplayer::MaxShips,partner=Multiplayer::MaxShips,generation=0;
    glm::dvec3 offset{},lateral{},end{};
    glm::dquat attitude{1,0,0,0},aligned{0,0,1,0};
    double elapsed=0,duration=0,clearance=0,angle=0,retreat=0,turn=0;
    float bridge=ExplorerCabin::deck;
    bool Active()const{return partner<Multiplayer::MaxShips;}
    bool Locked()const{return Active() && elapsed>=duration;}

    static bool Ring(const Ship& s){return s.variant==Multiplayer::EnduranceHull;}
    static float Edge(bool carrier){
        return carrier?CargoDeck::rear-CargoDeck::rampLength:ExplorerCabin::edge;
    }
    static double Radius(const Ship& s){
        return s.carrier?80.:Ring(s)?38.:14.;
    }
    static bool Ready(const Ship& s){
        return s.open && s.hatch>=.999f && s.rampEnabled && s.ramp>=.999f && (!s.carrier || s.cargoOpen);
    }
    static bool OnBridge(const Ship& s,glm::vec3 crew){
        return crew.z<ExplorerCabin::innerStop && (!s.carrier || crew.z<CargoDeck::rear+.5f ||
            (crew.z>ExplorerCabin::edge-.5f && std::abs(crew.x)<ExplorerCabin::rampClearance));
    }
    static bool Compatible(const Ship& a,const Ship& b){
        return a.owner<Multiplayer::MaxShips && a.owner!=b.owner && b.owner<Multiplayer::MaxShips && a.system==b.system &&
            a.body==b.body && a.body>=0 && a.body!=127 && !a.grounded && !b.grounded &&
            a.health>.25f && b.health>.25f;
    }
    static bool InRange(const Ship& a,const Ship& b){
        const double d=glm::distance(a.position,b.position);
        return Compatible(a,b) && d>=19. && d<=range && glm::distance(a.velocity,b.velocity)<=speed &&
               glm::length(b.angularVelocity)<.1;
    }
    void Begin(const Ship& a,const Ship& b,unsigned revision,bool local=true){
        follower=a.owner;partner=b.owner;generation=revision;
        const auto inverse=glm::transpose(glm::dmat3(b.axes));
        offset=inverse*(a.position-b.position);
        attitude=glm::normalize(glm::quat_cast(inverse*glm::dmat3(a.axes)));
        // A Ranger can approach under the raised ring. Two rings or a
        // Wayfarer and a ring need their upper structures on opposite sides.
        const bool roll=(Ring(a) && (Ring(b) || b.carrier)) || (Ring(b) && a.carrier);
        aligned=roll?glm::dquat(0,1,0,0):glm::dquat(0,0,1,0);
        bridge=a.carrier || b.carrier?float(CargoDeck::ground):local?ExplorerCabin::deck:b.rampFoot;
        const double other=local || b.carrier?bridge:b.rampFoot;
        end={0,other-(roll?-bridge:bridge),Edge(a.carrier)+Edge(b.carrier)};

        // Choose a deterministic side even for a head-on approach. Move
        // clear before rotating, then close along the aligned stern axis.
        lateral={offset.x,offset.y,0};
        const auto side=glm::length(lateral);
        angle=std::atan2(side,-offset.z);
        lateral=side>1e-8?lateral/side:glm::dvec3(1,0,0);
        clearance=Radius(a)+Radius(b);
        elapsed=0;
        retreat=std::max(0.,clearance-glm::length(offset))/34.;
        turn=retreat+std::max(2.,(angle*clearance+std::max(0.,glm::length(offset)-clearance))/48.);
        duration=turn+std::max(.7,(clearance+end.z)/24.);
    }
    void Pose(const Ship& target,double time,glm::dvec3& position,glm::dmat3& axes)const{
        const auto t=glm::smoothstep(retreat,turn,time);
        const glm::dmat3 frame(target.axes);
        const auto radius=glm::mix(glm::length(offset),clearance,retreat>0?glm::smoothstep(0.,retreat,time):t);
        const auto theta=angle*(1.-t);
        const auto arc=lateral*std::sin(theta)-glm::dvec3(0,0,std::cos(theta));
        position=target.position+frame*glm::mix(arc*radius,end,glm::smoothstep(turn,duration,time));
        axes=frame*glm::mat3_cast(glm::slerp(attitude,aligned,t));
    }
    // Unattended ships advance before the piloted hull. At orbital speed
    // one frame of shared travel can exceed the entire docking envelope.
    bool Nearby(const Ship& a,const Ship& b,double dt)const{
        glm::dvec3 expected;
        glm::dmat3 axes;
        Pose(b,elapsed,expected,axes);
        return glm::distance(a.position+a.velocity*dt,expected)<16. ||
               glm::distance(a.position,expected)<16.;
    }
    static bool Clear(const Ship& a,const Ship& b,const std::vector<Ship>& ships){
        for(const auto& s:ships){
            if(s.owner==a.owner || s.owner==b.owner || s.health<=0 || s.InPassage())continue;
            if(a.carrier?ShipDeployment::Overlap(s,a):ShipDeployment::Overlap(a,s))return false;
        }
        return true;
    }
    bool ClearApproach(const Ship& a,const Ship& b,const std::vector<Ship>& ships)const{
        auto probe=a;
        glm::dmat3 axes;
        for(int i=0;i<=32;++i){
            Pose(b,duration*i/32.,probe.position,axes);
            probe.axes=glm::mat3(axes);
            if(!Clear(probe,b,ships))return false;
        }
        return true;
    }
    // Passengers can see a mated bridge without owning either flight
    // controller. Require the physical ends to meet before switching frames.
    static bool Joined(const Ship& a,const Ship& b){
        if(!Compatible(a,b) || !Ready(a) || !Ready(b) || glm::dot(a.axes[2],b.axes[2])>-.999f ||
           std::abs(glm::dot(a.axes[1],b.axes[1]))<.999f)return false;
        const auto tip=[](const Ship& s){
            return s.position+glm::dmat3(s.axes)*glm::dvec3(0,s.carrier?CargoDeck::ground:s.rampFoot,Edge(s.carrier));
        };
        return glm::distance(tip(a),tip(b))<.35;
    }
    static bool RingPair(const Ship& a,const Ship& b){
        return ((Ring(a) && b.variant==Multiplayer::RangerHull) ||
                (Ring(b) && a.variant==Multiplayer::RangerHull)) && Joined(a,b);
    }
    static glm::vec2 Across(glm::vec2 feet,bool fromCarrier=false,bool toCarrier=false,bool roll=false){
        return {roll?feet.x:-feet.x,Edge(fromCarrier)+Edge(toCarrier)-feet.y};
    }
};
