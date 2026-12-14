#pragma once
#include "SuitPhysics.h"
#include "CabinMotion.h"
#include "SeatedSuit.h"
#include "PassengerSeats.h"
#include "PilotSeat.h"
#include "CargoDeck.h"
#include "LuxuryAmenities.h"
#include "WayfarerLayout.h"
#include "GrandDeck.h"
#include <algorithm>
#include <cmath>

// Door, deck and ramp use the same metre coordinates as the hull. The
// player's feet stay in this frame, even while the parent ship is moving.
struct ExplorerCabin {
    static constexpr float sill=CargoDeck::threshold, deck=CargoDeck::flightFloor, edge=-10.8f, halfDoor=.94f;
    static constexpr float belly=2.25f, helmsman=PilotSeat::pelvis.z, rampHalfWidth=1.05f;
    // Suit shoulders and gloves span 86 cm. Allow room behind the torso
    // for the life-support pack at either face of a closed hatch.
    static constexpr float hatchClearance=halfDoor-.44f, outerStop=sill-.50f, innerStop=sill+.54f;
    static constexpr float rampClearance=rampHalfWidth+.21f;
    // The lining sits inside the two engine casings. Leave room for the
    // stowed handles and the suit shoulders, then narrow at the helm banks.
    static constexpr float liningX=1.55f, ceiling=1.60f, aisleHalfWidth=1.20f;
    static float WalkLimit(float z){
        return glm::mix(aisleHalfWidth,.71f,glm::smoothstep(.55f,.88f,z));
    }
    static float CameraCeiling(float z){
        return z<sill+.38f?.98f:ceiling-.26f;
    }
    // Two leaves retract into each fixed jamb, on separate fore/aft tracks.
    static constexpr int leafCount=4;
    static constexpr float leafWidth=.48f,leafPitch=.47f;
    static float RampExtension(float travel){
        return glm::smoothstep(0.f,.94f,travel);
    }
    static float LeafOffset(int leaf,float opening){
        // The inner edge picks up its follower after unlocking. The two
        // leaves overlap until stacked and trace the same path in reverse.
        const float t=glm::smoothstep(.08f,1.f,opening);
        const float progress=leaf%2?t*t*(1.1f-.1f*t):t;
        const float travel=halfDoor+.02f-(leaf%2)*leafPitch;
        return (leaf<2?-travel:travel)*progress;
    }
    // Centre of the fixed jamb touchscreen, in the ship's local frame.
    static glm::vec3 HatchPad(float side,bool inside){
        return inside?glm::vec3(1.075f*side,.29f,-4.59f):glm::vec3(1.315f*side,-.155f,-5.025f);
    }
    glm::vec2 feet{0,-14};
    glm::vec2 rescuerFeet{}; // Hull-local support while carried, independent of the back/shoulder offset.
    SuitPhysics suit;
    CabinMotion::Gesture gesture;
    void ConsoleSwitch(int hand=0){
        if(SeatedPilot())gesture.Stick(hand);
        else if(GrandSalon()){
            // Padded lip of the bridge desk. The displays sit further aft.
            gesture.Panel({feet.x,GrandDeck::floor+1.07f,GrandDeck::origin+GrandDeck::helmZ-GrandDeck::deskHalfDepth},
                          {0,0,-1});
        }else gesture.Wrist();
    }
    void AirlockSwitch(bool rampSwitch){
        if(!walking || helmSeated){ConsoleSwitch(1);return;}
        const bool inside=Inside();
        auto pad=HatchPad(feet.x<0?-1.f:1.f,inside);
        pad.y+=rampSwitch?-.045f:.045f;
        gesture.Panel(pad,{0,0,inside?1.f:-1.f});
    }
    RingDeck ring;
    bool enclosedBridge=false;
    bool RingLift()const{
        return walking && !downed && passenger<0 && pendingSeat<0 && !upper && liftTime<=0 &&
            (ring.aboard?ring.AtTransfer():std::abs(feet.x)<.91f && std::abs(feet.y-RingDeck::padZ)<1.f);
    }
    float door=0, ramp=0, gait=0, rampFoot=-belly;
    bool walking=false,open=false,rampEnabled=false,thirdPerson=false,gravity=true,downed=false;
    // walking denotes crew authority. The lower helm can be occupied before
    // taking control, while the yacht's upper bridge has standing stations.
    bool helmSeated=false,consolePilot=false;
    bool priorThirdPerson=false;
    unsigned luxury=0;
    LuxuryAmenities amenities;
    bool chairs=false,carrier=false,loading=false;
    int passenger=-1,pendingSeat=-1;
    bool upper=false,grand=false,sky=false;
    float swivel=0;
    bool GrandSalon()const{return grand && upper && sky;}
    // The upstairs suite uses the same mattress and pillow spacing as the
    // smaller Solenne. Express its anchors in the ship's local coordinates.
    glm::vec3 BedOffset()const{
        if(!GrandSalon())return {};
        return {GrandDeck::bedX-LuxuryMesh::berthX,GrandDeck::floor-deck,GrandDeck::bedZ-LuxuryMesh::berthZ};
    }
    bool CanReachAmenity(int item)const{
        if(!luxury && !(GrandSalon() && item==LuxuryAmenities::bed))return false;
        return LuxuryAmenities::Reach(item,Pelvis()-BedOffset(),deck);
    }
    float UpperFloor()const{return GrandSalon()?GrandDeck::floor:upperDeck;}
    float UpperCeiling()const{return GrandSalon()?GrandDeck::ceiling:upperCeiling;}
    int BarServing()const{
        if(!GrandSalon() || !walking || passenger>=0 || downed || feet.y>GrandDeck::origin-5.94f ||
           feet.x> -1.12f || feet.x< -6.89f)return -1;
        if(feet.x< -4.85f)return LuxuryMesh::Orange+int((-feet.x-4.85f)*1.42f)%3;
        return int((-feet.x-1.12f)*2.4f)%8;
    }
    bool AtSkyLift()const{
        return grand && upper && walking && !downed && liftTime<=0 && passenger<0 && pendingSeat<0 &&
            std::abs(feet.x)<.78f && std::abs(feet.y-GrandDeck::origin)<.78f;
    }
    bool SkyLift(){
        if(!AtSkyLift() || amenities.Busy())return false;
        StartLift(Route::Sky,skyTravel+boarding);
        return true;
    }
    static constexpr float upperDeck=8.20f,upperCeiling=11.65f;
    static constexpr float boarding=.65f,crewTravel=4.8f,skyTravel=3.15f,ringBoarding=1.6f;
    float liftTime=0,liftDuration=0;
    enum class Route { Vertical, ToFlight, ToParking, Sky, Ring };
    Route route=Route::Vertical;
    glm::vec2 pickup{};
    float pickupHeight=0;
    bool Tram()const{return liftTime>0 && (route==Route::ToFlight || route==Route::ToParking);}
    bool RingRide()const{return liftTime>0 && route==Route::Ring;}
    bool SkyRide()const{return liftTime>0 && route==Route::Sky;}
    // Attached suits have no hatch or ramp. Use those two wire floats for
    // car type (plus wrapped yaw for the swivel) and tilt. The interpolated
    // crew position remains the single source of platform translation.
    static constexpr float crewCar=1,skyCar=2,tramCar=3,ringCar=5;
    glm::vec2 LiftSignal()const{
        if(liftTime<=0)return {};
        if(RingRide()){
            if(!ring.riding)return {};
            return {ringCar+std::remainder(ring.yaw*ring.roll,RingDrive::turn)/RingDrive::turn,ring.roll};
        }
        return {Tram()?tramCar:SkyRide()?skyCar:crewCar,0};
    }
    void StartLift(Route next,float seconds){
        route=next;pickup=feet;pickupHeight=suit.Height();
        liftTime=liftDuration=seconds;seatTime=0;thirdPerson=false;
        gesture.Wrist();
    }
    bool CallRingLift(){
        if(!RingLift() || amenities.Busy())return false;
        StartLift(Route::Ring,RingDeck::duration+(ring.aboard?ringBoarding:0.f));
        if(ring.aboard)pickup={ring.lane,ring.arc};
        return true;
    }
    bool AtParkingLift()const{
        return carrier && !upper && walking && !downed && passenger<0 && pendingSeat<0 &&
               std::abs(feet.x)<.78f && std::abs(feet.y-CargoDeck::landing)<.82f;
    }
    bool CallTram(bool toParking){
        if(liftTime>0 || upper || downed || amenities.Busy() ||
           !(toParking?AtLift():AtParkingLift()) || !open)return false;
        StartLift(toParking?Route::ToParking:Route::ToFlight,3.25f);
        return true;
    }
    bool AtLift()const{
        return carrier && !sky && walking && passenger<0 && pendingSeat<0 &&
               std::abs(feet.x)<.82f && std::abs(feet.y+2.5f)<.85f;
    }
    bool CallLift(){
        if(liftTime>0 || !AtLift() || downed || amenities.Busy())return false;
        StartLift(Route::Vertical,crewTravel+boarding);
        return true;
    }
    float LiftFloor()const{
        if(RingRide())return ring.aboard || ring.riding?ring.Point(0).y:deck;
        if(Tram())return CargoDeck::Passage(feet.y);
        if(liftTime<=0)return upper?UpperFloor():carrier?CargoDeck::Passage(feet.y):deck;
        if(SkyRide()){
            const float t=glm::smoothstep(0.f,skyTravel,liftTime);
            return glm::mix(upperDeck,GrandDeck::floor,sky?t:1.f-t);
        }
        const float t=glm::smoothstep(0.f,crewTravel,liftTime);
        return glm::mix(deck,upperDeck,upper?t:1.f-t);
    }
    void StandOn(float floor){
        const auto style=suit.style;
        suit={};suit.style=style;
        suit.Advance(0,{},glm::vec2(0,1),false,9.81f,0,[&](glm::vec2){return floor;});
    }
    void RideRing(float dt){
        liftTime=std::max(0.f,liftTime-dt);
        const float time=ring.aboard?liftTime:RingDeck::duration-liftTime;
        if(time>RingDeck::duration){
            const float t=glm::smoothstep(0.f,ringBoarding,time-RingDeck::duration);
            ring.lane=pickup.x*t;ring.arc=pickup.y*t;
            StandOn((pickupHeight-RingDeck::hip)*t);
            return;
        }
        ring.arc=ring.lane=0;
        if(time<RingDeck::approach){
            // Approach the axial car along the aisle between the passenger seats.
            const float t=glm::smoothstep(0.f,RingDeck::approach,time);
            const auto pad=ring.aboard?glm::vec2(0,RingDeck::padZ):pickup;
            feet={pad.x*(1.f-glm::smoothstep(0.f,boarding,time)),pad.y*(1.f-t)};
            ring.riding=true;ring.carFrame=glm::mat3(1);ring.roll=0;
            ring.car={feet.x,ring.aboard?deck+RingDeck::hip:glm::mix(pickupHeight,deck+RingDeck::hip,t),feet.y};
        }else{
            ring.Ride(time,deck);
        }
        StandOn(0);
        if(liftTime==0){
            ring.aboard=!ring.aboard;
            ring.riding=false;
            feet={0,RingDeck::padZ};
            if(!ring.aboard)StandOn(deck);
        }
    }
    void RideLift(float dt){
        if(liftTime<=0)return;
        if(RingRide()){RideRing(dt);return;}
        if(Tram()){
            // Interlock with the pressure door, including a remote close.
            // Stop on the current side until the hatch is fully clear.
            if(door<.999f || !open){
                if(!open)liftTime=0;
                return;
            }
            liftTime=std::max(0.f,liftTime-dt);
            const float z=route==Route::ToFlight?-2.5f:CargoDeck::landing;
            const float start=route==Route::ToFlight?CargoDeck::landing:-2.5f;
            const auto pad=glm::mix(pickup,glm::vec2(0,start),glm::smoothstep(0.f,.42f,3.25f-liftTime));
            feet=glm::mix(pad,glm::vec2(0,z),1.f-glm::smoothstep(0.f,2.83f,liftTime));
            StandOn(LiftFloor());
        }else{
            const bool lounge=SkyRide();
            const float travel=lounge?skyTravel:crewTravel;
            liftTime=std::max(0.f,liftTime-dt);
            const float t=glm::smoothstep(travel,travel+boarding,liftTime);
            feet=glm::mix(glm::vec2(0,lounge?GrandDeck::origin:-2.5f),pickup,t);
            if(liftTime==0){
                if(lounge)sky=!sky;
                else upper=!upper;
            }
            const float floor=LiftFloor();
            StandOn(floor+(pickupHeight-RingDeck::hip-floor)*t);
        }
    }
    double seatTimeout=0;
    bool CargoFloor(glm::vec2 p)const{
        if(!carrier)return false;
        glm::dvec3 q(p.x,0,p.y);
        return CargoDeck::Inside(q,.0) || (loading && CargoDeck::OnRamp(q)) ||
               (std::abs(p.x)<1.88f && p.y<=sill && p.y>=CargoDeck::front);
    }
    bool ChairBlock(glm::vec2 p)const{
        if(!chairs || std::abs(p.x)<.51f)return false;
        for(int i=0;i<PassengerSeats::count;i+=2)
            if(std::abs(p.y-PassengerSeats::Origin(i).z)<.74f)return true;
        return false;
    }
    void SetGravity(bool enabled){gravity=enabled;}
    glm::vec3 Velocity()const{
        if(amenities.Sleeping())return {};
        const auto stride=suit.Velocity();
        return {stride.x,suit.VerticalSpeed(),stride.y};
    }
    SuitPhysics::Pose WalkingPose(glm::vec3 look)const{
        if(amenities.Sleeping())return amenities.RestPose(AstronautMesh::Scale(suit.style));
        auto pose=suit.Bones(0,gait,glm::min(1.f,glm::length(suit.Velocity())),0);
        if(!thirdPerson)SuitPhysics::AimHead(pose,look);
        if(amenities.Busy())amenities.RaiseHand(pose);
        if(liftTime>0){
            const float elapsed=liftDuration-liftTime;
            const float weight=glm::smoothstep(.32f,.82f,elapsed)*glm::smoothstep(0.f,.48f,liftTime);
            CabinMotion::Brace(pose,weight,elapsed*2.4f);
        }
        return pose;
    }
    void SetDowned(bool value){
        if(value==downed)return;
        if(value){amenities={};gesture={};seatTime=0;}
        if(value)priorThirdPerson=thirdPerson;
        thirdPerson=value || priorThirdPerson;
        downed=value;
    }
    // All transfer endpoints stay in hull metres. The camera and replicated
    // crew follow the same path, even when the ship turns under the wearer.
    static constexpr float helmDuration=1.85f,chairDuration=1.12f,bedDuration=1.85f;
    float seatTime=0;
    bool pilotTransfer=false,bedTransfer=false,leavingSeat=false;
    bool manualSeatLook=false;
    glm::vec3 seatStart{},seatLook{},startPelvis{},startAnchor{};
    SuitPhysics::Pose startBones{};
    glm::vec3 ChairAnchor()const{
        // Scale smaller suits about the front of the cushion so their
        // lower legs hang over the lip, clear of the seat frame.
        if(!upper)return .29f*PassengerSeats::Facing(passenger)+glm::vec3(0,-.17f,0);
        return {0,-.12f,0};
    }
    SuitPhysics::Pose ChairPose()const{
        auto bones=SeatedSuit::Pose(PassengerSeats::Side(passenger),upper);
        auto root=glm::translate(glm::mat4(1),glm::vec3(0,-.60f,0));
        if(GrandSalon())root=glm::rotate(root,swivel,glm::vec3(0,1,0));
        for(auto& bone:bones)bone=root*bone;
        return bones;
    }
    float TransferDuration()const{return pilotTransfer?helmDuration:bedTransfer?bedDuration:chairDuration;}
    float Progress()const{return glm::clamp(1.f-seatTime/TransferDuration(),0.f,1.f);}
    void Transfer(glm::vec3 eye,glm::vec3 look,bool helm=false,bool bed=false){
        pilotTransfer=helm;bedTransfer=bed;
        manualSeatLook=false;
        leavingSeat=helm?(!walking || helmSeated):bed?amenities.Sleeping():passenger>=0;
        seatStart=eye;seatLook=look;
        startPelvis=helm && leavingSeat?PilotSeat::pelvis:Pelvis();
        startAnchor=!leavingSeat?glm::vec3(0,-.91f,0):helm?glm::vec3(0,.79f,.42f):
                    bed?glm::vec3(0):ChairAnchor();
        startBones=passenger>=0?ChairPose():WalkingPose(look);
        seatTime=TransferDuration();
        gesture={};
    }
    float SeatWeight()const{
        if(seatTime<=0)return helmSeated || !walking?1.f:0.f;
        return glm::smoothstep(0.f,1.f,leavingSeat?1.f-Progress():Progress());
    }
    float PoseProgress()const{
        const float t=leavingSeat?1.f-Progress():Progress();
        const float sit=glm::smoothstep(pilotTransfer?.55f:bedTransfer?.22f:.19f,1.f,t);
        return leavingSeat?1.f-sit:sit;
    }
    glm::vec3 SeatPelvis()const{
        using V=glm::vec3;
        if(seatTime<=0)return SeatedPilot()?PilotSeat::pelvis:Pelvis();
        const V destination=pilotTransfer && !leavingSeat?PilotSeat::pelvis:Pelvis();
        const V stand=leavingSeat?destination:startPelvis,seat=leavingSeat?startPelvis:destination;
        const float t=leavingSeat?1.f-Progress():Progress();
        auto ease=[&](float a,float b){return glm::smoothstep(a,b,t);};
        if(pilotTransfer){
            // Walk around the seat back, step onto the plinth, then turn
            // in front of the cushion. Retrace the aisle on the way out.
            const float side=stand.x<0?-1.f:1.f;
            V p=glm::mix(stand,V(side*.935f,stand.y,.47f),ease(0,.28f));
            p=glm::mix(p,V(side*.935f,stand.y,1.87f),ease(.28f,.59f));
            p=glm::mix(p,V(0,PilotSeat::origin.y+.92f,1.82f),ease(.59f,.83f));
            p.y+=.126f*ease(.60f,.68f)*(1-ease(.71f,.81f));
            return glm::mix(p,seat,ease(.83f,1.f));
        }
        if(bedTransfer){
            // Line up with the free mattress lane before crossing its edge.
            auto p=glm::mix(stand,V(seat.x+1.48f,stand.y,seat.z),ease(0,.27f));
            p.x=glm::mix(p.x,seat.x,ease(.27f,1.f));
            p.y=glm::mix(p.y,seat.y,ease(.27f,.64f))+.265f*ease(.30f,.60f)*(1-ease(.76f,1.f));
            return p;
        }
        auto p=glm::mix(stand,seat,ease(.08f,1.f));
        p.y=glm::mix(stand.y,seat.y,ease(.48f,1.f));
        return p;
    }
    void AnimateCrew(SuitPhysics::Pose& pose,glm::vec3& pelvis,glm::vec3& anchor,glm::vec4 sticks)const{
        if(seatTime>0){
            const float t=leavingSeat?1.f-Progress():Progress();
            const float step=std::sin(t*(pilotTransfer?30.f:16.f))*(1.f-glm::smoothstep(.32f,.72f,t))*
                             (pilotTransfer?glm::smoothstep(.08f,.19f,t):1.f);
            const float w=PoseProgress();
            pelvis=SeatPelvis();
            anchor=glm::mix(startAnchor,anchor,w);
            CabinMotion::Blend(pose,startBones,w,step);
        }else if(!amenities.Busy() && !downed){
            gesture.Apply(pose,pelvis,AstronautMesh::Scale(suit.style),anchor,sticks);
        }
    }
    void BlendSeat(glm::vec3& eye,glm::vec3& look)const{
        if(seatTime<=0)return;
        const auto goal=pilotTransfer && !leavingSeat?PilotSeat::pelvis:Pelvis();
        eye=SeatPelvis()+glm::mix(seatStart-startPelvis,eye-goal,PoseProgress());
        if(manualSeatLook)return;
        // Interpolate yaw across the shortest arc, including a 180 degree turn.
        const float t=glm::smoothstep(0.f,1.f,Progress());
        const float yaw=std::atan2(seatLook.x,seatLook.z);
        const float a=yaw+t*std::remainder(std::atan2(look.x,look.z)-yaw,6.2831853f);
        const float y=glm::clamp(glm::mix(seatLook.y,look.y,t),-.995f,.995f);
        const float r=std::sqrt(1-y*y);
        look={r*std::sin(a),y,r*std::cos(a)};
    }

    bool Inside(glm::vec2 p)const{return upper || (p.y>sill && p.y<3 && std::abs(p.x)<(luxury?3.75f:1.65f));}
    bool Inside()const{return Inside(feet);}
    bool AtControls()const{
        if(liftTime>0 || ring.aboard)return false;
        if(GrandSalon())return passenger<0 && GrandDeck::Controls(feet);
        return !upper && Inside() && PilotSeat::InReach(Pelvis());
    }
    bool HelmReady()const{
        return walking && !downed && passenger<0 && pendingSeat<0 && !amenities.Busy() &&
               seatTime<=0 && AtControls();
    }
    bool CanSitAtHelm()const{return HelmReady() && !GrandSalon() && !helmSeated;}
    bool SitAtHelm(glm::vec3 look){
        if(!CanSitAtHelm())return false;
        Transfer(Eye(),look,true);
        helmSeated=true;
        thirdPerson=false;
        return true;
    }
    bool CanTakeControl()const{return HelmReady() && (helmSeated || GrandSalon());}
    bool TakeControl(){
        if(!CanTakeControl())return false;
        consolePilot=!helmSeated;
        helmSeated=false;
        pilotTransfer=false;
        walking=false;
        return true;
    }
    void ReleaseControl(){
        consolePilot=false;
        helmSeated=false;
        walking=true;
    }
    bool SeatedPilot()const{
        return !consolePilot && (!walking || helmSeated || (pilotTransfer && seatTime>0 && passenger<0 && !downed));
    }
    glm::vec3 PilotEye()const{return consolePilot?Eye():PilotSeat::eye;}
    bool AtDoor()const{return !upper && std::abs(feet.x)<2.8f && feet.y>=-15 && feet.y<-2;}
    float RampTip()const{return glm::mix(sill,edge,RampExtension(ramp));}
    bool OnThreshold(glm::vec2 p)const{
        return !upper && std::abs(p.x)<rampClearance && p.y>=outerStop && p.y<=innerStop;
    }
    bool OnThreshold()const{return OnThreshold(feet);}
    bool OnRamp(glm::vec2 p)const{
        return !upper && ramp>0 && std::abs(p.x)<rampClearance && p.y>RampTip()-.38f && p.y<=innerStop+.06f;
    }
    bool OnRamp()const{return OnRamp(feet);}
    bool SupportedAtLaunch(bool carried)const{
        const auto p=carried?rescuerFeet:feet;
        return Inside(p) || OnRamp(p) || CargoFloor(p);
    }
    bool SteppedOffRamp(bool grounded)const{
        if(grounded || !walking || upper || ring.aboard || CargoFloor(feet))return false;
        // Support ends at the moving tip, or right at the sill when stowed.
        // Closing the doors behind a suit on the ramp doesn't remove its floor.
        return feet.y<sill && (feet.y<RampTip() || std::abs(feet.x)>=rampHalfWidth);
    }
    bool CanReachPad(bool grounded)const{
        return walking && AtDoor() && (grounded || Inside() || OnRamp() || CargoFloor(feet));
    }
    bool CanToggleDoor(bool grounded)const{
        return CanReachPad(grounded) && (!open || !OnThreshold());
    }
    bool ToggleDoor(bool grounded){
        if(!CanToggleDoor(grounded))return false;
        open=!open;
        return true;
    }
    bool CanToggleRamp(bool grounded)const{
        return CanReachPad(grounded) && (!rampEnabled || !OnRamp());
    }
    bool ToggleRamp(bool grounded){
        if(!CanToggleRamp(grounded))return false;
        rampEnabled=!rampEnabled;
        return true;
    }
    void AnimateCrewTime(float seconds){
        seatTime=std::max(0.f,seatTime-seconds);
        gesture.Advance(seconds);
    }
    void Animate(float seconds){
        AnimateCrewTime(seconds);
        door=glm::clamp(door+(open?seconds:-seconds)*.85f,0.f,1.f);
        ramp=glm::clamp(ramp+(rampEnabled?seconds:-seconds)*.85f,0.f,1.f);
    }
    bool CanStand(glm::vec2 p)const{
        if(upper)return GrandSalon()?GrandDeck::CanStand(p):Wayfarer::CanStand(p);
        float x=std::abs(p.x),z=p.y;
        if(Inside() && z>PilotSeat::rearClearance && z<3.f && x<.78f)return false;
        if(luxury && Inside() && z>innerStop)return LuxuryMesh::CanStand(p,luxury==2);
        if(ChairBlock(p) && z<3.f && x<1.65f)return false;
        if(carrier && z<outerStop && (CargoFloor(feet) || OnRamp())){
            // Keep shoulders inside the gate while crossing the hinge, and
            // let a grounded suit walk beyond the deployed toe to disembark.
            if(z<CargoDeck::rear+.44f)
                return loading && x<CargoDeck::rampWidth*.5f-.44f;
            if(z>CargoDeck::front-.44f)return x<1.43f;
            return x<CargoDeck::halfWidth-.44f;
        }
        if(Inside()){
            if(z>2.18f || x>WalkLimit(z))return false;
            if(z>innerStop)return true;
        }else if(z>outerStop){
            // Permit walking around the nose and wings, never through them.
            if(z>6.9f || x>6.94f)return true;
            if(z>5.25f-1.12f*x && x>1.86f && (x>3.48f || z>3.3f))return true;
            if(z>innerStop)return false;
        }else if(z<-5.8f)return true;
        if(x>1.03f && x<3.42f && z>-5.8f)return false;
        if(z<outerStop)return true;
        return door>=.999f && x<hatchClearance;
    }
    void SetDownPassenger(){
        // The carried pelvis can overlap furniture or trail outside the hatch.
        // Search from the rescuer's stance so CanStand uses the correct room.
        const auto preferred=feet;
        feet=rescuerFeet;
        const bool inside=Inside(),cargo=!inside && CargoFloor(feet);
        const bool onRamp=!inside && !cargo && OnRamp();
        const auto clear=[&](glm::vec2 p){
            if(Inside(p)!=inside || (cargo && !CargoFloor(p)))return false;
            if(onRamp && (p.y<RampTip() || std::abs(p.x)>=rampHalfWidth))return false;
            return CanStand(p) && CanStand((feet+p)*.5f);
        };
        if(clear(preferred) && glm::distance(feet,preferred)>=.64f){feet=preferred;return;}
        for(float radius:{.78f,.46f}){
            auto best=feet;
            // The gap between the helm and the front seats is narrow and angled.
            for(int degrees=0;degrees<360;degrees+=15){
                const auto angle=glm::radians(float(degrees));
                const auto p=feet+glm::vec2(std::cos(angle),std::sin(angle))*radius;
                if(clear(p) && (best==feet || glm::distance(p,preferred)<glm::distance(best,preferred)))best=p;
            }
            if(best!=feet){feet=best;return;}
        }
    }
    // Slide along a short bevel into the aperture before sweeping against
    // other actors. The lateral adjustment costs travel and never teleports.
    glm::vec2 GuideHatch(glm::vec2 move,float seconds)const{
        if(upper || door<.999f || std::abs(feet.x)>=rampClearance ||
           std::abs(move.y)<1e-6f || std::abs(move.x)>std::abs(move.y))return move;
        const bool entering=move.y>0;
        const float next=feet.y+move.y;
        const float gap=entering?outerStop-next:next-innerStop;
        if(gap>1.f || (entering?feet.y>innerStop:feet.y<outerStop))return move;
        // A boarding handoff can put a shoulder inside the jamb. Clear the
        // overlap first, even when the blocked suit has lost all momentum.
        const bool approaching=entering?feet.y<=sill:feet.y>sill;
        if(approaching && std::abs(feet.x)>=hatchClearance && !CanStand(feet)){
            const float overlap=std::abs(feet.x)-hatchClearance+.02f;
            const float correction=std::min(overlap,.72f*glm::clamp(seconds,0.f,.1f));
            return {-std::copysign(correction,feet.x),0};
        }
        float limit=hatchClearance-.02f+.49f*std::max(0.f,gap);
        // Leave enough room to pass the first seat pair on Explorer.
        if(chairs && entering)limit=std::min(limit,.48f+.55f*std::max(0.f,innerStop-next));
        if(std::abs(feet.x+move.x)<=limit)return move;
        const float x=glm::clamp(feet.x+move.x,-limit,limit);
        const float slide=glm::clamp(x-feet.x,-.65f*std::abs(move.y),.65f*std::abs(move.y));
        const glm::vec2 guided(slide,move.y);
        return guided*std::min(1.f,glm::length(move)/glm::length(guided));
    }
    // A late hatch update or boarding beside the keypad can start a step
    // inside the jamb. Permit retreat on the same side even before the entire
    // capsule is clear. Never let recovery cross a closed door.
    bool HatchStep(glm::vec2 p)const{
        if(enclosedBridge && p.y<sill && std::abs(p.x)>.61f)return false;
        if(upper || feet.y< -5.8f || feet.y>innerStop || CanStand(feet))return CanStand(p);
        const bool inside=feet.y>sill;
        if((p.y>sill)!=inside)return false;
        if(CanStand(p))return true;
        if(door>=.999f && p.y==feet.y && std::abs(feet.x)<rampClearance)
            return std::abs(p.x)<std::abs(feet.x);
        return inside?p.y>feet.y:p.y<feet.y;
    }
    float Floor(glm::vec2 p,float ground)const{
        if(upper)return UpperFloor()+(GrandSalon()?GrandDeck::SpaHeight(p):0.f);
        if(std::abs(p.x)<(luxury?3.75f:1.4f) && p.y>=sill && p.y<=3.1f)return deck;
        if(carrier && CargoFloor(p))return float(CargoDeck::Level({p.x,0,p.y}));
        if(std::abs(p.x)<rampHalfWidth && p.y>=RampTip() && p.y<sill)
            return glm::mix(rampFoot,deck,(p.y-edge)/(sill-edge));
        return ground;
    }
    using Sweep=std::function<glm::vec3(glm::vec3)>;
    float HeightLimit(glm::vec2 p)const{
        if(enclosedBridge && p.y<sill)return Floor(p,rampFoot)+1.13f;
        if(upper)return UpperCeiling()-1.15f;
        if(CargoFloor(p) && p.y<sill-.38f)return p.y>CargoDeck::front?1.92f:5.44f;
        return CameraCeiling(p.y)-.88f-.12f*glm::smoothstep(.96f,aisleHalfWidth,std::abs(p.x));
    }
    // Suit thrusters apply acceleration in the hull frame. Releasing
    // the controls preserves momentum until the suit meets a surface.
    SuitImpact::Contact Float(float seconds,glm::vec3 input,glm::vec3 look,bool run,const Sweep& constrain={}){
        const float dt=glm::clamp(seconds,0.f,.1f);
        const glm::vec3 up(0,1,0);
        look=glm::length(look)>.001f?glm::normalize(look):glm::vec3(0,0,1);
        auto flat=glm::vec2(look.x,look.z);
        flat=glm::length(flat)>.001f?glm::normalize(flat):glm::vec2(0,1);
        const glm::vec3 right(-flat.y,0,flat.x);
        const auto floor=[&](glm::vec2 delta){return Floor(feet+delta,rampFoot);};
        if(!suit.Airborne())suit.Advance(0,{},flat,false,0,0,floor);
        if(dt<=0)return {};
        SuitImpact::Contact impact;
        auto drive=right*input.x+up*input.y+look*input.z;
        drive/=std::max(1.f,glm::length(drive));
        const auto initial=Velocity();
        auto speed=initial+drive*(run?5.f:2.5f)*dt;
        const auto limit=std::max(glm::length(initial),run?3.6f:1.6f);
        speed*=std::min(1.f,limit/std::max(.001f,glm::length(speed)));
        const auto travel=.5f*(initial+speed)*dt;
        const auto guided=GuideHatch({travel.x,travel.z},dt);
        const glm::vec3 requested(guided.x,travel.y,guided.y);
        auto motion=constrain?constrain(requested):requested;
        const auto blocked=requested-motion;
        if(glm::length(blocked)>1e-6f){
            const auto normal=glm::normalize(blocked);
            speed-=normal*std::max(0.f,glm::dot(normal,speed));
        }
        // Slide along the cabin, narrowing the corridor by the helm and
        // rejecting a high approach to the low lintel of the open hatch.
        const float height=suit.Height();
        auto clear=[&](glm::vec2 p){
            return HatchStep(p) && (std::abs(p.y-sill)>=.38f || height<=HeightLimit(p)+.001f);
        };
        if(!clear({feet.x+motion.x,feet.y})){
            impact.Record(std::abs(speed.x),speed);
            motion.x=speed.x=0;
        }
        if(!clear({feet.x+motion.x,feet.y+motion.z})){
            impact.Record(std::abs(speed.z),speed);
            motion.z=speed.z=0;
        }
        const auto next=feet+glm::vec2(motion.x,motion.z);
        const float bottom=Floor(next,rampFoot)+.88f;
        float y=height+motion.y;
        if(y<bottom){
            impact.Record(-speed.y,speed);
            y=bottom;speed.y=std::max(0.f,speed.y);
        }
        if((upper || enclosedBridge || CargoFloor(next) || next.y>=sill-.38f) && y>HeightLimit(next)){
            impact.Record(speed.y,speed);
            y=HeightLimit(next);
            speed.y=std::min(0.f,speed.y);
        }
        // Retain the usual joint and gaze animation. The free-flight
        // solver owns translation, including momentum at gravity restore.
        suit.SetAirborneMotion(height,initial);
        suit.Advance(dt,{},flat,false,0,0,floor,!thirdPerson,std::asin(glm::clamp(look.y,-1.f,1.f)));
        suit.SetAirborneMotion(y,speed);
        feet=next;
        return impact;
    }
    template<class Terrain>
    SuitImpact::Contact Walk(float seconds,glm::vec2 input,glm::vec2 forward,bool run,float localGravity,Terrain terrain,
              const Sweep& constrain={},float elevation=0){
        auto floor=[&](glm::vec2 delta){
            auto p=feet+delta;
            if(upper)return Floor(p,0);
            if(std::abs(p.x)<(luxury?3.75f:1.4f) && p.y>=sill && p.y<=3.1f)return deck;
            return Floor(p,terrain(p));
        };
        const auto start=Pelvis();
        auto delta=suit.Advance(seconds,input,forward,run,localGravity,0,floor,!thirdPerson,elevation);
        auto impact=suit.Impact();
        const auto incoming=Velocity();
        auto accepted=GuideHatch(delta,seconds);
        if(seconds>0 && constrain){
            const auto move=constrain({accepted.x,suit.Height()-start.y,accepted.y});
            accepted={move.x,move.z};
            const float height=start.y+move.y;
            if(std::abs(height-suit.Height())>1e-6f)suit.ConstrainHeight(height);
        }
        // Retest the local hull after sliding along outside obstacles.
        if(!HatchStep({feet.x+accepted.x,feet.y})){
            impact.Record(std::abs(incoming.x),incoming);
            accepted.x=0;
        }
        if(!HatchStep({feet.x+accepted.x,feet.y+accepted.y})){
            impact.Record(std::abs(incoming.z),incoming);
            accepted.y=0;
        }
        suit.ConstrainMotion(delta,accepted);
        feet+=accepted;
        if(Inside() || CargoFloor(feet) || (OnRamp() && (enclosedBridge || feet.y>sill-.38f))){
            // Keep the crown of the helmet below the hatch and canted coves.
            const float limit=HeightLimit(feet);
            if(suit.Height()>limit){
                impact.Record(incoming.y,incoming);
                suit.ConstrainHeight(limit);
            }
        }
        gait=std::fmod(gait+glm::length(accepted)*4.f,6.2831853f);
        return impact;
    }
    glm::vec3 Pelvis()const{
        if(helmSeated)return PilotSeat::pelvis;
        if(ring.riding || ring.aboard)return ring.Point(suit.Height());
        if(amenities.Sleeping())return BedOffset()+LuxuryAmenities::Berth(deck,AstronautMesh::Scale(suit.style),amenities.sleepSlot);
        if(GrandSalon() && passenger>=0)return GrandDeck::Seat(passenger);
        return passenger>=0?PassengerSeats::Pelvis(passenger,upper):glm::vec3(feet.x,suit.Height(),feet.y);
    }
    glm::dvec3 OccupantPosition()const{
        return walking || consolePilot?glm::dvec3(Pelvis()):glm::dvec3(0,0,helmsman);
    }
    glm::vec3 Eye()const{
        if(helmSeated)return PilotSeat::eye;
        if(ring.aboard || ring.riding)return Pelvis()+ring.Frame()[1]*.78f;
        if(amenities.Sleeping())return Pelvis()+glm::vec3(-.78f,.15f,0)*AstronautMesh::Scale(suit.style);
        if(GrandSalon() && passenger>=0)return Pelvis()+glm::vec3(.22f*std::sin(swivel),.81f,.22f*std::cos(swivel));
        if(passenger>=0){
            const auto eye=.22f*PassengerSeats::Facing(passenger,upper)+glm::vec3(0,.81f,0);
            return Pelvis()+glm::mix(ChairAnchor(),eye,AstronautMesh::Scale(suit.style));
        }
        return Pelvis()+glm::vec3(0,.78f,0);
    }
    // Initial framing in deck metres. The seat fixes the pivot, not the gaze.
    struct CrewView {
        glm::vec3 pivot,boom;
        bool spa=false;
    };
    bool BedView()const{return amenities.Sleeping() || (bedTransfer && seatTime>0);}
    CrewView CrewFraming()const{
        if(BedView()){
            const auto centre=BedOffset()+glm::vec3(LuxuryMesh::berthX,deck+1.06f,LuxuryMesh::berthZ);
            return {centre,{1.99f,1.34f,.18f}};
        }
        const auto focus=Pelvis()+glm::vec3(0,.32f,0);
        if(GrandSalon()){
            if(passenger>=GrandDeck::officeSeats)return {Eye(),{0,.98f,-1.28f},true};
            return {focus,{-1.78f*std::sin(swivel),.87f,-1.78f*std::cos(swivel)}};
        }
        const auto side=PassengerSeats::Side(passenger);
        if(upper)return {focus,{-1.52f*side,.72f,1.24f}};
        const auto aisle=glm::vec3(-.22f*side,.84f,feet.y+(feet.y<-2?1.28f:-1.28f));
        return {focus,aisle-focus};
    }
    glm::vec3 InitialCrewLook()const{
        if(thirdPerson){
            const auto view=CrewFraming();
            return glm::normalize(view.spa?GrandDeck::television-view.pivot-view.boom:-view.boom);
        }
        if(amenities.Sleeping())return glm::normalize(glm::vec3(1,.48f,0));
        if(!GrandSalon())return PassengerSeats::Facing(passenger,upper);
        if(passenger>=GrandDeck::officeSeats)return glm::normalize(GrandDeck::television-Eye());
        return {std::sin(swivel),0,std::cos(swivel)};
    }
    // Clip the short chase boom against the cabin lining and the aperture.
    // A fully obstructed boom falls back to the crew member's eye.
    glm::vec3 ChaseOffset(glm::vec3 forward)const{
        const auto start=Eye();
        const auto step=-forward*.075f;
        glm::vec3 p=start;
        for(int i=0;i<46;++i){
            auto next=p+step;
            if(carrier && !upper && next.z<sill && CargoFloor(feet) &&
               (!CanStand({next.x,next.z}) || next.y>HeightLimit({next.x,next.z})+.84f))break;
            if(enclosedBridge && next.z<sill && (std::abs(next.x)>.8f ||
               next.y>Floor({next.x,next.z},rampFoot)+1.9f))break;
            if(upper){
                if(next.y>UpperCeiling()-.2f || next.y<UpperFloor()+.2f || !CanStand({next.x,next.z}))break;
            }else if(next.z>=sill-.2f && next.z<=3.1f){
                if(ChairBlock({next.x,next.z}))break;
                if(next.z>PilotSeat::origin.z-.63f && std::abs(next.x)<.60f && next.y<.89f)break;
                if(std::abs(next.z-sill)<.2f && (door<.999f || std::abs(next.x)>.79f))break;
                if(next.y>CameraCeiling(next.z) || next.y<deck+.14f || next.z>2.25f ||
                   (luxury?!LuxuryMesh::CanStand({next.x,next.z},luxury==2):std::abs(next.x)>WalkLimit(next.z)))break;
            }else if(next.y<Floor({next.x,next.z},rampFoot)+.25f)break;
            p=next;
        }
        return glm::length(p-start)<.68f?glm::vec3(0):p-start;
    }
};
