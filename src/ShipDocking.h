#pragma once
#include "Multiplayer.h"
#include "ExplorerCabin.h"
#include "ShipDeployment.h"
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <cmath>

// A ship follows its partner in body-local metres. Network ownership of
// the target never changes. Port frames point inward along local +Z.
struct ShipDocking {
    using Ship=Multiplayer::ShipState;
    static constexpr double range=180.,speed=12.;
    unsigned follower=Multiplayer::MaxShips,partner=Multiplayer::MaxShips,generation=0;
    glm::dvec3 offset{},lateral{},end{};
    glm::dvec3 drift{},spin{},rotation{};
    glm::dquat attitude{1,0,0,0},aligned{0,0,1,0};
    double elapsed=0,duration=0,clearance=0,angle=0,retreat=0,turn=0;
    float bridge=ExplorerCabin::deck;
    bool automaticPort=false;
    unsigned request=0,releaseToken=0;
    double replyBy=0;
    bool waiting=false;
    bool floorLink=false,direct=false;
    glm::dvec3 inward{0,0,1};
    bool Active()const{return partner<Multiplayer::MaxShips;}
    bool Locked()const{return Active() && elapsed>=duration;}

    static bool Ring(const Ship& s){return s.variant==Multiplayer::EnduranceHull;}
    static float Edge(bool carrier){
        return carrier?CargoDeck::rear-CargoDeck::rampLength:ExplorerCabin::edge;
    }
    static double Radius(const Ship& s){
        return s.carrier?80.:Ring(s)?38.:14.;
    }
    // The underside coupling has its own pressure seal. Deploying it must
    // never open the aft EVA hatch or extend a ramp into space.
    static void SetPort(Ship& s,bool deployed){
        if(Bottom(s))s.floorDock=deployed;
        else s.open=s.rampEnabled=deployed;
    }
    static bool Deployed(const Ship& s){
        return Bottom(s)?s.floorDock:s.open && s.rampEnabled;
    }
    static bool Ready(const Ship& s){
        return Deployed(s) && (Bottom(s) || (s.hatch>=.999f && s.ramp>=.999f && (!s.carrier || s.cargoOpen)));
    }
    // A guest can be flying one of our ships. Only operate the receiving
    // port automatically when our own simulator controls an empty helm.
    static bool Automatic(const Ship& s,unsigned localId){
        return s.owner==localId && s.pilot==Multiplayer::MaxPlayers;
    }
    bool Receiving(const Ship& s,unsigned localId)const{
        return partner==s.owner && (automaticPort?Automatic(s,localId):Ready(s));
    }
    static bool Rolled(const Ship& a,const Ship& b){
        return (Ring(a) && (Ring(b) || b.carrier)) || (Ring(b) && a.carrier);
    }
    // Use the middle of the aperture so an inverted ring's floor meets
    // the other ship's ceiling instead of meeting it floor-to-floor.
    static constexpr double portCenter=1.08;
    static constexpr float floorZ=-1.54f, floorLip=-2.10f, floorTip=-5.6f;
    static bool Bottom(const Ship& s){
        return Bottom(s.carrier,s.variant);
    }
    static bool Bottom(bool carrier,unsigned variant){
        return !carrier && (!variant || variant==Multiplayer::RangerHull);
    }
    static glm::dmat3 Socket(const Ship& s){
        return Bottom(s)?glm::dmat3({1,0,0},{0,0,-1},{0,1,0}):glm::dmat3(1);
    }
    static glm::dvec3 Tip(const Ship& s,double foot){
        return Bottom(s)?glm::dvec3(0,floorTip,floorZ):
            glm::dvec3(0,(s.carrier?CargoDeck::ground:foot)+portCenter,Edge(s.carrier));
    }
    static glm::dvec3 Port(const Ship& s){
        return s.position+glm::dmat3(s.axes)*Tip(s,s.rampFoot);
    }
    static glm::dvec3 VelocityAt(const Ship& s,glm::dvec3 arm){
        return s.velocity+glm::cross(s.angularVelocity,arm);
    }
    static glm::dvec3 PortVelocity(const Ship& s){
        return VelocityAt(s,glm::dmat3(s.axes)*Tip(s,s.rampFoot));
    }
    static glm::dvec3 Separation(const Ship& ship){
        return glm::dmat3(ship.axes)*Socket(ship)[2]*1.2;
    }
    // Compare the speeds at the actual seam. On a rotating pair the centres
    // can be moving at quite different velocities even with a rigid latch.
    static bool Stable(const Ship& a,const Ship& b){
        const double width=a.carrier && b.carrier?CargoDeck::rampWidth*.5:ExplorerCabin::rampHalfWidth;
        return glm::distance(PortVelocity(a),PortVelocity(b))+
            width*glm::distance(a.angularVelocity,b.angularVelocity)<.5;
    }
    static glm::dmat3 MatingFrame(const Ship& a,const Ship& b){
        const auto flip=Rolled(a,b)?glm::dquat(0,1,0,0):glm::dquat(0,0,1,0);
        return Socket(b)*glm::mat3_cast(flip)*glm::transpose(Socket(a));
    }
    // Once the host has confirmed contact, interpolate one moving frame.
    // Interpolating two independent packet streams opens a gap in the bridge.
    static void Follow(Ship& a,const Ship& b){
        if(!Compatible(a,b) || !Ready(a) || !Ready(b))return;
        const auto axes=glm::dmat3(b.axes)*MatingFrame(a,b);
        a.axes=glm::mat3(axes);
        a.position=Port(b)-axes*Tip(a,a.rampFoot);
        a.angularVelocity=b.angularVelocity;
        a.velocity=VelocityAt(b,a.position-b.position);
    }
    static bool Aligned(const Ship& a,const Ship& b){
        const auto left=glm::dmat3(a.axes)*Socket(a),right=glm::dmat3(b.axes)*Socket(b);
        return glm::dot(left[2],right[2])<-.999 && glm::dot(left[1],right[1])*(Rolled(a,b)?-1.:1.)>.999;
    }
    static bool Close(const Ship& a,const Ship& b){
        if(!Aligned(a,b))return false;
        const auto delta=Port(a)-Port(b);
        const auto axis=glm::dmat3(b.axes)*Socket(b)[2];
        const auto gap=-glm::dot(delta,axis);
        return gap>=-.15 && gap<14. && glm::length(delta+axis*gap)<2.5;
    }
    static bool OnBridge(const Ship& s,glm::vec3 crew){
        if(crew.y>=6)return false;
        if(Bottom(s) && crew.y<ExplorerCabin::deck && std::abs(crew.z-floorZ)<1.4f && std::abs(crew.x)<1.4f)return true;
        if(s.carrier && crew.z<CargoDeck::rear+.5f && crew.z>=Edge(true)-.5f &&
           std::abs(crew.x)<CargoDeck::rampWidth*.5f)return true;
        return crew.z<=ExplorerCabin::innerStop+.06f && crew.z>=ExplorerCabin::edge-.5f &&
            std::abs(crew.x)<ExplorerCabin::rampClearance;
    }
    // Each ship owns its half of the lift ride. Both curves finish at the
    // same physical point and attitude at the seal, including inverted decks.
    struct Lift {
        static constexpr float signal=7.f;
        unsigned partner=Multiplayer::MaxShips,generation=0;
        bool arriving=false,returning=false;
        float t=0;
        glm::vec3 start{},look{};
        bool Active()const{return partner<Multiplayer::MaxShips;}
        static float Door(float t){return glm::smoothstep(.08f,.24f,t);}
        static glm::mat3 Basis(float t,bool arriving){
            const float pitch=-glm::half_pi<float>()*glm::smoothstep(.56f,.81f,t);
            const float yaw=arriving?0.f:glm::pi<float>()*glm::smoothstep(.27f,.54f,t);
            return glm::mat3_cast(glm::angleAxis(pitch,glm::vec3(1,0,0))*glm::angleAxis(yaw,glm::vec3(0,1,0)));
        }
        static glm::vec3 Pad(const Ship& s){
            if(Bottom(s))return {0,ExplorerCabin::deck+.88f,floorZ};
            return {0,float(s.carrier?CargoDeck::ground:s.rampFoot)+.88f,Edge(s.carrier)+.89f};
        }
        glm::vec3 Position(const Ship& s)const{
            const auto pad=Pad(s);
            const auto centred=glm::mix(start,pad,glm::smoothstep(0.f,.12f,t));
            if(!Bottom(s))return glm::mix(centred,glm::vec3(0,pad.y,Edge(s.carrier)),glm::smoothstep(.12f,1.f,t));
            const float drop=glm::smoothstep(.24f,.61f,t);
            const auto turn=glm::vec3(0,-3.84f,floorZ);
            return glm::mix(glm::mix(centred,turn,drop),glm::vec3(0,floorTip,floorZ+.20f),glm::smoothstep(.78f,1.f,t));
        }
    };
    static bool Compatible(const Ship& a,const Ship& b){
        return a.owner<Multiplayer::MaxShips && a.owner!=b.owner && b.owner<Multiplayer::MaxShips && a.system==b.system &&
            a.body==b.body && a.body>=0 && a.body!=127 && !a.grounded && !b.grounded &&
            a.health>.25f && b.health>.25f;
    }
    static bool InRange(const Ship& a,const Ship& b){
        const double d=glm::distance(a.position,b.position);
        return Compatible(a,b) && (d>=19. || Close(a,b)) && d<=range && glm::distance(a.velocity,b.velocity)<=speed &&
               glm::length(b.angularVelocity)<.1;
    }
    void Begin(const Ship& a,const Ship& b,unsigned revision,bool automatic=true){
        follower=a.owner;partner=b.owner;generation=revision;
        automaticPort=automatic;
        const auto inverse=glm::transpose(glm::dmat3(b.axes));
        offset=inverse*(a.position-b.position);
        drift=inverse*(a.velocity-VelocityAt(b,a.position-b.position));
        spin=inverse*(a.angularVelocity-b.angularVelocity);
        attitude=glm::normalize(glm::quat_cast(inverse*glm::dmat3(a.axes)));
        // A Ranger can approach under the raised ring. Two rings or a
        // Wayfarer and a ring need their upper structures on opposite sides.
        floorLink=Bottom(a) || Bottom(b);
        inward=Socket(b)[2];
        aligned=glm::normalize(glm::quat_cast(MatingFrame(a,b)));
        if(glm::dot(attitude,aligned)<0)aligned=-aligned;
        const auto delta=aligned*glm::conjugate(attitude);
        rotation=glm::axis(delta)*glm::angle(delta);
        bridge=a.carrier || b.carrier?float(CargoDeck::ground):automatic?ExplorerCabin::deck:b.rampFoot;
        const double other=automatic || b.carrier?bridge:b.rampFoot;
        end=Tip(b,other)-aligned*Tip(a,bridge);
        direct=Close(a,b);

        // Choose a deterministic side even for a head-on approach. Move
        // clear before rotating, then close along the aligned stern axis.
        lateral=offset-inward*glm::dot(offset,inward);
        const auto side=glm::length(lateral);
        angle=std::atan2(side,-glm::dot(offset,inward));
        lateral=side>1e-8?lateral/side:glm::dvec3(1,0,0);
        clearance=Radius(a)+Radius(b);
        elapsed=0;
        const double radius=glm::length(offset);
        retreat=radius<clearance?std::max(.65,(clearance-radius)/34.):0.;
        const double arc=angle*std::max(radius,clearance)+std::max(0.,radius-clearance);
        turn=retreat+std::max({2.,glm::length(rotation),arc/48.});
        duration=direct?std::max(1.,glm::distance(end,offset)/2.5):
            turn+std::max(1.,glm::distance(-inward*clearance,end)/16.);
    }
    struct Rates {glm::dvec3 velocity,angularVelocity;};
    // Differentiate the same receiver-local curve that drives the hull.
    // Cancellation can occur anywhere along it, including during the turn.
    Rates Pose(const Ship& target,double time,glm::dvec3& position,glm::dmat3& axes)const{
        const glm::dmat3 frame(target.axes);
        if(time>=duration){
            const auto arm=frame*end;
            position=target.position+arm;
            axes=frame*glm::mat3_cast(aligned);
            return {VelocityAt(target,arm),target.angularVelocity};
        }
        struct Blend {double value,rate;};
        const auto ease=[&](double start,double stop){
            const double t=glm::clamp((time-start)/(stop-start),0.,1.);
            return Blend{t*t*(3.-2.*t),6.*t*(1.-t)/(stop-start)};
        };
        const auto steer=direct?ease(0.,duration):ease(retreat,turn);
        const auto close=direct?steer:ease(turn,duration);
        auto from=offset;
        glm::dvec3 travel{};
        if(!direct){
            const auto move=retreat>0?ease(0.,retreat):steer;
            const double start=glm::length(offset);
            const double radius=glm::mix(start,clearance,move.value);
            const double theta=angle*(1.-steer.value);
            const double sine=std::sin(theta),cosine=std::cos(theta);
            const auto radial=lateral*sine-inward*cosine;
            const auto tangent=lateral*cosine+inward*sine;
            from=radial*radius;
            travel=radial*((clearance-start)*move.rate)-tangent*(radius*angle*steer.rate);
        }
        auto centre=glm::mix(from,end,close.value);
        auto velocity=travel*(1.-close.value)+(end-from)*close.rate;
        auto orientation=glm::slerp(attitude,aligned,steer.value);
        auto omega=rotation*steer.rate;
        // Preserve the incoming relative velocity and spin. A short Hermite
        // correction vanishes with zero slope before the final approach.
        const double settle=direct?glm::clamp(glm::distance(offset,end)/std::max(.01,glm::length(drift)),.02,.4):.4;
        if(time<settle){
            const double t=1.-time/settle;
            const double weight=time*t*t,rate=t*(3.*t-2.);
            centre+=drift*weight;
            velocity+=drift*rate;
            const double spinRate=glm::length(spin);
            if(spinRate>1.e-9){
                const auto correction=glm::angleAxis(spinRate*weight,spin/spinRate);
                orientation=correction*orientation;
                omega=correction*omega+spin*rate;
            }
        }
        const auto arm=frame*centre;
        position=target.position+arm;
        axes=frame*glm::mat3_cast(orientation);
        return {VelocityAt(target,arm)+frame*velocity,target.angularVelocity+frame*omega};
    }
    // Unattended ships advance before the piloted hull. At orbital speed
    // one frame of shared travel can exceed the entire docking envelope.
    bool Nearby(const Ship& a,const Ship& b,double dt)const{
        glm::dvec3 expected;
        glm::dmat3 axes;
        Pose(b,elapsed+dt,expected,axes);
        return glm::distance(a.position+a.velocity*dt,expected)<16. ||
               glm::distance(a.position,expected)<16.;
    }
    static bool Clear(const Ship& a,const Ship& b,const std::vector<Ship>& ships){
        for(const auto& s:ships){
            if(s.owner==a.owner || s.owner==b.owner || s.health<=0 || s.InPassage())continue;
            if(b.carrier && s.grounded){
                CargoFlight::Mount parked;
                if(CargoFlight::Latch(s,b,parked,0))continue;
            }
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
    // controller. Require the physical openings to meet before switching frames.
    static bool Joined(const Ship& a,const Ship& b){
        if(!Compatible(a,b) || !Ready(a) || !Ready(b) || !Aligned(a,b))return false;
        return glm::distance(Port(a),Port(b))<.35;
    }
    static bool Enclosed(const Ship& a,const Ship& b){
        // Leave the wide vehicle crossing intact between two loading bays.
        return !(a.carrier && b.carrier) && Joined(a,b);
    }
    static const Ship* Partner(const Ship& ship,const std::vector<Ship>& ships){
        if(!Ready(ship))return nullptr;
        for(const auto& other:ships)if(Joined(ship,other))return &other;
        return nullptr;
    }
    static glm::vec2 Across(glm::vec2 feet,bool fromCarrier=false,bool toCarrier=false,bool roll=false){
        return {roll?feet.x:-feet.x,Edge(fromCarrier)+Edge(toCarrier)-feet.y};
    }
};
