#pragma once
#include "Multiplayer.h"
#include "ExplorerCabin.h"
#include "ExplorerFlight.h"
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
    int stationBerth=-1; // Guided station approach. A moored ship uses ShipState::stationParent instead.
    glm::dvec3 offset{},lateral{},end{};
    glm::dvec3 drift{},spin{},rotation{};
    glm::dquat attitude{1,0,0,0},aligned{0,0,1,0};
    double elapsed=0,duration=0,clearance=0,angle=0,retreat=0,turn=0;
    float bridge=ExplorerCabin::deck;
    bool automaticPort=false; // We own the unattended receiver's hatch.
    bool pairFlight=false; // Offline only. Online the host assigns the helm.
    bool manual=false; // Independent of who operates the receiving port.
    Ship reference{};
    glm::dvec3 manualTip{};
    unsigned request=0,releaseToken=0;
    double replyBy=0;
    bool waiting=false;
    bool floorLink=false,direct=false;
    glm::dvec3 inward{0,0,1};
    bool Active()const{return partner<Multiplayer::MaxShips;}
    bool Locked()const{return Active() && elapsed>=duration;}
    bool ManualApproach()const{return manual && Active() && !waiting && !Locked();}

    // Mission ships, heavy miners, carriers and both yacht lines.
    // FTL, repair state and the receiving hull do not determine eligibility.
    static constexpr bool AutoEquipped(bool carrier,unsigned variant){
        return carrier || variant==4 || variant==Multiplayer::MantaHull || variant==Multiplayer::SundiverHull ||
            variant==Multiplayer::RangerHull || variant==Multiplayer::NacreHull ||
            variant==Multiplayer::KingfisherHull ||
            variant==Multiplayer::EnduranceHull || Multiplayer::LuxuryTier(variant) ||
            Multiplayer::CarrierVariant(variant);
    }

    static bool Ring(const Ship& s){return s.variant==Multiplayer::EnduranceHull;}
    // Game hull ratings for coupled flight. Dry kilograms and rated engine
    // force are independent of the visual mesh and collision radius.
    struct Rating { double dryKg, newtons; };
    static constexpr double jetFraction=.16; // Opposing jets, combined force as a fraction of main thrust.
    static Rating Drive(const Ship& s){
        if(s.variant==Multiplayer::WrenHull)return {8100,1720000};
        if(s.variant==Multiplayer::KiteHull)return {10500,2060000};
        if(s.variant==Multiplayer::CirrusHull)return {25500,3550000};
        if(s.variant==Multiplayer::IbexHull)return {18400,2840000};
        if(s.variant==Multiplayer::SiroccoHull)return {27800,3920000};
        if(s.variant==Multiplayer::PetrelHull)return {32000,3900000};
        if(s.variant==Multiplayer::PeregrineHull)return {37000,4250000};
        if(s.variant==Multiplayer::AlbatrossHull)return {79000,5700000};
        if(s.variant==Multiplayer::HalcyonHull)return {2510000,120000000};
        if(s.variant==Multiplayer::KestrelHull)return {23100,3600000};
        if(s.variant==Multiplayer::MantaHull)return {165000,9000000};
        if(s.variant==Multiplayer::SundiverHull)return {92500,6200000};
        if(s.variant==Multiplayer::VigilHull)return {67100,7200000};
        if(s.variant==Multiplayer::NacreHull)return {72000,5300000};
        if(s.variant==Multiplayer::KingfisherHull)return {64000,5100000};
        if(s.variant==Multiplayer::ShrikeHull)return {16600,4600000};
        if(s.variant==Multiplayer::LyraHull)return {25000,3300000};
        if(s.variant==Multiplayer::BreakwaterHull)return {720000,34000000};
        if(s.variant==Multiplayer::LongwaveHull)return {816000,41000000};
        if(Multiplayer::ZenithVariant(s.variant))return {2250000,108000000};
        if(s.variant==Multiplayer::SolsticeHull)return {2700000,126000000};
        if(Multiplayer::GrandYacht(s.variant))return {1800000,90000000};
        if(s.carrier)return {480000,24000000};
        if(s.fighter)return {12000,2100000};
        if(Ring(s))return {720000,30000000};
        if(s.variant==Multiplayer::RangerHull)return {18000,2600000};
        if(Multiplayer::LuxuryTier(s.variant))return {58000,4300000};
        if(s.variant==3)return {36000,3200000};
        if(s.variant==4)return {108000,6700000};
        return {ExplorerFlight::dryKg,ExplorerFlight::thrustN};
    }
    static double DryAndCargo(const Ship& s){
        return Drive(s).dryKg+s.minerals[0]+s.minerals[1]+s.minerals[2];
    }
    static glm::dmat3 Inertia(const Ship& s,double mass){
        // Thin ring or uniform box about the local origin, in kg m^2.
        const auto footprint=CargoFlight::Dimensions(s.fighter,s.variant);
        const auto size=Multiplayer::CarrierVariant(s.variant)?glm::dvec3(footprint.width,9.5,footprint.length):
            s.carrier?glm::dvec3(33,9.5,40):glm::dvec3(footprint.width,3.,footprint.length);
        const auto moments=Ring(s)?glm::dvec3(.5,1.,.5)*(mass*RingDrive::moduleRadius*RingDrive::moduleRadius):
            (glm::dvec3(glm::dot(size,size))-size*size)*(mass/3.);
        return {{moments.x,0,0},{0,moments.y,0},{0,0,moments.z}};
    }
    static ExplorerFlight::Load::Jets Jets(const Ship& s){
        return {s.carrier?ShipDeployment::CarrierMax(s).x:CargoFlight::Dimensions(s.fighter,s.variant).width,
            s.powered && s.health>.25f?Drive(s).newtons*jetFraction:0.};
    }
    static ExplorerFlight::Load TowLoad(const Ship& helm,const Ship& tow){
        const auto own=DryAndCargo(helm),other=DryAndCargo(tow)+tow.fuel;
        // Bound the normal turn rate by the share of mass under power.
        const double authority=std::sqrt((own+helm.fuel)/(own+helm.fuel+other));
        const auto frame=MatingFrame(tow,helm);
        const auto arm=Tip(helm,helm.rampFoot)-frame*Tip(tow,tow.rampFoot);
        const auto mass=own+helm.fuel,share=other/(mass+other);
        ExplorerFlight::Load result{own+other,Drive(helm).newtons,authority,arm*share};
        result.inertia=Inertia(helm,mass)+frame*Inertia(tow,other)*glm::transpose(frame)+
            (glm::dmat3(glm::dot(arm,arm))-glm::outerProduct(arm,arm))*(mass*share);
        result.helm=Jets(helm);
        if(!tow.inertial)result.mate=Jets(tow);
        result.mateFuel=tow.fuel;
        return result;
    }
    // The integrator and engine forces act on the combined centre of mass.
    // Return to the controlling ship's origin for collision, cabin and network
    // consumers. Velocity at the mate then follows from the same angular rate.
    template<class Surface>
    static glm::dmat3 AdvancePair(ExplorerFlight& flight,const glm::dmat3& previous,
                            const glm::dmat3& command,double dt,glm::dvec3 thrust,Surface surface){
        if(dt<=0)return previous;
        auto& load=flight.load;
        const auto before=previous*load.centre;
        flight.position+=before;
        flight.velocity+=glm::cross(flight.angularVelocity,before);
        glm::dvec3 impulse{};
        flight.Advance(dt,thrust,surface,&impulse);
        auto delta=glm::normalize(glm::quat_cast(command*glm::transpose(previous)));
        if(delta.w<0)delta=-delta;
        const auto spin=glm::dvec3(delta.x,delta.y,delta.z);
        const auto sine=glm::length(spin);
        // The camera round-trips through float axes even in unassisted drift.
        const bool steering=sine>2.e-7;
        const auto desired=steering?spin*(2.*std::atan2(sine,delta.w)/(dt*sine)):glm::dvec3(0);
        const auto world=previous*load.inertia*glm::transpose(previous);
        auto momentum=world*flight.angularVelocity+glm::cross(-before,impulse);
        // An opposed jet pair applies a pure couple. The second pilot can
        // enable rate correction even when the active helm is in drift.
        auto correct=[&](ExplorerFlight::Load::Jets jets,double& fuel){
            const auto error=world*desired-momentum;
            const auto amount=glm::length(error);
            if(amount<1.e-6 || jets.force<=0 || fuel<=0)return;
            const double cost=std::min({amount/jets.arm,jets.force*dt,fuel*ExplorerFlight::exhaustMps});
            momentum+=error*(cost*jets.arm/amount);
            fuel=std::max(0.,fuel-cost/ExplorerFlight::exhaustMps);
        };
        if(!flight.grounded){
            if(!flight.inertial || steering)correct(load.helm,flight.fuel);
            correct(load.mate,load.mateFuel);
        }else momentum={};
        // Integrate in world angular momentum so a drifting asymmetric
        // assembly can precess without gaining momentum from changes of basis.
        const auto inverse=glm::inverse(load.inertia);
        const auto omega=[&](const glm::dmat3& basis){
            const auto rate=basis*(inverse*(glm::transpose(basis)*momentum));
            // Stay inside the network's 100 rad/s validity bound.
            return rate*(99./std::max(99.,glm::length(rate)));
        };
        const auto initial=glm::normalize(glm::quat_cast(previous));
        const auto turn=[&](glm::dvec3 w,double t){
            const auto rate=glm::length(w);
            return glm::mat3_cast(rate<1.e-12?initial:glm::normalize(glm::angleAxis(rate*t,w/rate)*initial));
        };
        const auto mid=turn(omega(previous),dt*.5);
        const auto next=turn(omega(mid),dt);
        flight.angularVelocity=omega(next);
        const auto after=next*flight.load.centre;
        flight.position-=after;
        flight.velocity-=glm::cross(flight.angularVelocity,after);
        return next;
    }
    static float Edge(bool carrier){
        return carrier?CargoDeck::rear-CargoDeck::rampLength:ExplorerCabin::edge;
    }
    static double Radius(const Ship& s){
        if(Multiplayer::CarrierVariant(s.variant) || Multiplayer::LightFleet(s.variant))
            return FleetShapes::Hull(s.variant).radius;
        return s.carrier?80.:Ring(s)?RingDrive::envelope:14.;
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
        return !s.InTransit() && Deployed(s) && (Bottom(s) || (s.hatch>=.999f && s.ramp>=.999f && (!s.carrier || s.GateReady())));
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
    static bool FloorPad(glm::vec2 feet){
        return std::abs(feet.x)<.64f && std::abs(feet.y-floorZ)<.64f;
    }
    static bool Bottom(const Ship& s){
        return Bottom(s.carrier,s.variant);
    }
    static bool Bottom(bool carrier,unsigned variant){
        return !carrier && (!variant || variant==Multiplayer::RangerHull);
    }
    static glm::dmat3 Socket(const Ship& s,bool station=false){
        return Bottom(s) || (station && Ring(s))?glm::dmat3({1,0,0},{0,0,-1},{0,1,0}):glm::dmat3(1);
    }
    static glm::dvec3 Tip(const Ship& s,double foot,bool station=false){
        return Bottom(s) || (station && Ring(s))?glm::dvec3(0,floorTip,floorZ):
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
    static bool StableAgainst(const Ship& a,const Ship& b,const glm::dvec3& portVelocity){
        const double width=a.carrier && b.carrier?CargoDeck::rampWidth*.5:ExplorerCabin::rampHalfWidth;
        return glm::distance(PortVelocity(a),portVelocity)+
            width*glm::distance(a.angularVelocity,b.angularVelocity)<.5;
    }
    static bool Stable(const Ship& a,const Ship& b){
        return StableAgainst(a,b,PortVelocity(b));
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
    // Guide against the future seal, even while the approach hatch is stowed.
    // The only automatic motion in manual mode is the final mechanical latch.
    bool InCaptureLane(Ship a)const{
        a.rampFoot=bridge;
        return ManualApproach() && Close(a,reference) && glm::distance(a.velocity,reference.velocity)<speed;
    }
    bool CanLatch(Ship a)const{
        a.rampFoot=bridge;
        return InCaptureLane(a) && Stable(a,reference) && glm::distance(Port(a),Port(reference))<.35;
    }
    glm::dvec3 ManualThrust(ExplorerFlight& flight,glm::dvec3 nose,glm::dvec3 up,
                            glm::dvec3 input,bool brake,bool fast,double dt)const{
        flight.assist=ExplorerFlight::Assist::Manual;
        flight.stabilizing=flight.boost=flight.landingMode=flight.launching=false;
        flight.braking=brake;
        const double limit=flight.AvailableAcceleration(dt);
        if(!limit)return {};
        if(brake || flight.manualPower<=0)input={};
        const glm::dmat3 basis(glm::normalize(glm::cross(up,nose)),up,nose);
        const auto predicted=flight.position+flight.velocity*dt;
        const auto arm=predicted-reference.position;
        const auto distance=glm::length(Port(reference)-predicted-basis*manualTip);
        const auto pace=fast?10.:glm::clamp(.24*distance,.3,5.);
        // Command velocity relative to the target, never thrust *towards* it.
        // The normal integrator still applies gravity, fuel and thrust limits.
        const auto drift=VelocityAt(reference,arm);
        input.x=-input.x;
        const auto wanted=drift+basis*input*(pace/std::max(1.,glm::length(input)));
        const double r=glm::length(flight.position);
        const auto gravity=flight.position*(flight.mu/std::max(1.,r*r*r));
        const auto burn=flight.AssistedDrive(gravity,(wanted-flight.velocity)/dt,limit,input!=glm::dvec3(0));
        return burn/std::max(limit,glm::length(burn));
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
            // Face down the passage from the first step. The mating frame
            // already reverses the two decks at the seal.
            const glm::mat3 outward({-1,0,0},{0,1,0},{0,0,-1});
            const auto tilt=glm::mat3_cast(glm::angleAxis(pitch,glm::vec3(1,0,0)));
            return arriving?tilt:tilt*outward;
        }
        static float PadZ(bool bottom,bool carrier){return bottom?floorZ:Edge(carrier)+.89f;}
        static glm::vec3 Pad(const Ship& s){
            const float z=PadZ(Bottom(s),s.carrier);
            const float floor=Bottom(s)?ExplorerCabin::deck:s.carrier?float(CargoDeck::Level({0,0,z})):
                glm::mix(s.rampFoot,ExplorerCabin::deck,(z-ExplorerCabin::edge)/(ExplorerCabin::sill-ExplorerCabin::edge));
            return {0,floor+.88f,z};
        }
        glm::vec3 Position(const Ship& s)const{
            const auto pad=Pad(s);
            const auto centred=glm::mix(start,pad,glm::smoothstep(0.f,.12f,t));
            if(!Bottom(s)){
                const float floor=s.carrier?float(CargoDeck::ground):s.rampFoot;
                return glm::mix(centred,glm::vec3(0,floor+.88f,Edge(s.carrier)),glm::smoothstep(.12f,1.f,t));
            }
            const float drop=glm::smoothstep(.24f,.61f,t);
            const auto turn=glm::vec3(0,-3.84f,floorZ);
            return glm::mix(glm::mix(centred,turn,drop),glm::vec3(0,floorTip,floorZ+.20f),glm::smoothstep(.78f,1.f,t));
        }
    };
    static bool Compatible(const Ship& a,const Ship& b){
        return !a.Moored() && !b.Moored() && !Multiplayer::Station(a.variant) && !Multiplayer::Station(b.variant) &&
            a.owner<Multiplayer::MaxShips && a.owner!=b.owner && b.owner<Multiplayer::MaxShips && a.system==b.system &&
            a.body==b.body && a.body>=0 && a.body!=127 && !a.Warping() && !b.Warping() && !a.grounded && !b.grounded &&
            a.health>.25f && b.health>.25f;
    }
    static bool InRange(const Ship& a,const Ship& b){
        const double d=glm::distance(a.position,b.position);
        return Compatible(a,b) && (d>=19. || Close(a,b)) && d<=range && glm::distance(a.velocity,b.velocity)<=speed &&
               glm::length(b.angularVelocity)<.1;
    }
    void SetFrame(const Ship& a,const Ship& b,unsigned revision){
        pairFlight=false;
        follower=a.owner;partner=b.owner;generation=revision;
        const auto inverse=glm::transpose(glm::dmat3(b.axes));
        offset=inverse*(a.position-b.position);
        drift=inverse*(a.velocity-VelocityAt(b,a.position-b.position));
        spin=inverse*(a.angularVelocity-b.angularVelocity);
        attitude=glm::normalize(glm::quat_cast(inverse*glm::dmat3(a.axes)));
    }
    void Begin(const Ship& a,const Ship& b,unsigned revision,bool automatic=true){
        SetFrame(a,b,revision);
        stationBerth=-1;
        automaticPort=automatic;
        // A Ranger can approach under the raised ring. Two rings or a
        // Wayfarer and a ring need their upper structures on opposite sides.
        floorLink=Bottom(a) || Bottom(b);
        inward=Socket(b)[2];
        aligned=glm::normalize(glm::quat_cast(MatingFrame(a,b)));
        bridge=a.carrier || b.carrier?float(CargoDeck::ground):automatic?ExplorerCabin::deck:b.rampFoot;
        const double other=automatic || b.carrier?bridge:b.rampFoot;
        manualTip=Tip(a,bridge);
        end=Tip(b,other)-aligned*manualTip;
        if(manual)AimAt(b);
        direct=Close(a,b);
        clearance=Radius(a)+Radius(b);
        Plan();
    }
    void Plan(){
        if(glm::dot(attitude,aligned)<0)aligned=-aligned;
        const auto delta=aligned*glm::conjugate(attitude);
        rotation=glm::axis(delta)*glm::angle(delta);
        // Choose a deterministic side even for a head-on approach. Move
        // clear before rotating, then close along the aligned stern axis.
        lateral=offset-inward*glm::dot(offset,inward);
        const auto side=glm::length(lateral);
        angle=std::atan2(side,-glm::dot(offset,inward));
        lateral=side>1e-8?lateral/side:glm::dvec3(1,0,0);
        elapsed=0;
        const double radius=glm::length(offset);
        retreat=radius<clearance?std::max(.65,(clearance-radius)/34.):0.;
        const double arc=angle*std::max(radius,clearance)+std::max(0.,radius-clearance);
        // Station tugs brake before the final straight run into the collar.
        const bool station=stationBerth>=0;
        turn=retreat+std::max({2.,glm::length(rotation),arc/(station?13.:48.)});
        duration=direct?std::max(1.,glm::distance(end,offset)/2.5):
            turn+std::max(1.,glm::distance(-inward*clearance,end)/(station?4.:16.));
    }
    void AimAt(const Ship& b){
        reference=b;
        if(automaticPort)reference.rampFoot=bridge;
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
            if(s.owner==a.owner || s.owner==b.owner || s.health<=0 || s.InTransit())continue;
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
