#pragma once
#include "SuitPhysics.h"
#include "SuitPack.h"
#include "CabinMotion.h"
#include "MagneticBoots.h"
#include "SeatedSuit.h"
#include "PassengerSeats.h"
#include "PilotSeat.h"
#include "CombatDeck.h"
#include "CargoDeck.h"
#include "LuxuryAmenities.h"
#include "WayfarerLayout.h"
#include "PromenadePoolLayout.h"
#include "GrandDeck.h"
#include "CruiseDeck.h"
#include <algorithm>
#include <cmath>

// Door, deck and ramp use the same metre coordinates as the hull. The
// player's feet stay in this frame, even while the parent ship is moving.
struct ExplorerCabin {
    static constexpr float sill=CargoDeck::threshold, deck=CargoDeck::flightFloor, edge=-10.8f, halfDoor=.94f;
    static constexpr float belly=2.25f, helmsman=PilotSeat::pelvis.z, rampHalfWidth=1.05f;
    // Suit shoulders and gloves span 86 cm. Allow room behind the torso
    // for the life-support pack at either face of a closed hatch.
    static constexpr float suitRadius=LuxuryMesh::suitRadius;
    static constexpr float hatchClearance=halfDoor-suitRadius, outerStop=sill-.50f, innerStop=sill+.54f;
    static constexpr float rampClearance=rampHalfWidth+.21f;
    // The lining sits inside the two engine casings. Leave room for the
    // stowed handles and the suit shoulders, then narrow at the helm banks.
    static constexpr float liningX=1.55f, ceiling=1.60f, handleDepth=.046f,handleRadius=.015f;
    static constexpr float vault=.126f;
    static constexpr float aisleHalfWidth=liningX-handleDepth-handleRadius-suitRadius;
    // Inward-facing jump seats project 25 cm into the aisle. Guide a
    // walking or floating suit clear of both pans before crossing a row.
    static constexpr float seatAisle=PassengerSeats::Origin(1).x-.25f-suitRadius;
    bool Escort()const{return combat==CombatDeck::Layout::Escort;}
    float CrewWidth()const{return Escort()?CombatDeck::wingBay:0.f;}
    float WalkLimit(float z,float side=0)const{
        // FleetFittings amenities() installs the port shelf and its lip
        // 106 mm inboard of the bottle centre. Leave hand room below it.
        if(side<0 && z< -3.53f+suitRadius)return CrewWidth()-LuxuryMesh::flask.x-.106f-suitRadius;
        return glm::mix(aisleHalfWidth+CrewWidth(),.71f,glm::smoothstep(.55f,.88f,z));
    }
    static float CameraCeiling(float z,float x=0){
        return z<sill+.38f?.98f:ceiling-.26f+vault*(1-glm::smoothstep(.16f,.90f,std::abs(x)));
    }
    // Two leaves retract into each fixed jamb, on separate fore/aft tracks.
    static constexpr int leafCount=4;
    static constexpr float leafWidth=.48f,leafPitch=.47f;
    static float RampExtension(float travel){
        return glm::smoothstep(0.f,.94f,travel);
    }
    // On Lyra the open pressure leaf is itself the first boarding section.
    // Until it reaches the slope, no horizontal deck is available aft.
    static constexpr float foldingLength=2.156f;
    static float FoldingExtension(float hatch,float travel,float foot){
        if(hatch<.999f)return 0.f;
        const float folded=foldingLength/std::hypot(sill-edge,deck-foot);
        return glm::mix(folded,1.f,RampExtension(travel));
    }
    // The hall mesh spans the standard crew ramp. Carriers meet their
    // partner at the toe of the longer loading gate behind the hangar.
    static glm::mat4 HallTransform(bool cargo,float rampFoot){
        const float start=cargo?CargoDeck::rear:sill;
        const float floor=cargo?CargoDeck::floor:deck;
        const float tip=cargo?float(CargoDeck::ground):rampFoot;
        glm::mat4 hall(1);
        hall[2][2]=cargo?CargoDeck::rampLength/(sill-edge):1.f;
        hall[2][1]=(floor-tip)/(sill-edge);
        hall[3][2]=start-sill*hall[2][2];
        hall[3][1]=floor-deck-sill*hall[2][1];
        return hall;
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
    // Surface chase settings remain relative to the walker while the hull
    // owns movement. The long loading gate has its own pair of endpoints.
    float chaseLag=0,chaseSprint=0,chaseFraction=1;
    float SurfaceView()const{
        if(!FreeToFly() || upper || ring.aboard || ring.riding || Inside())return 0;
        if(CargoFloor(feet))
            return 1.f-glm::smoothstep(CargoDeck::rear-CargoDeck::rampLength,CargoDeck::rear,feet.y);
        const float side=glm::smoothstep(hatchClearance,rampClearance,std::abs(feet.x));
        return glm::mix(1.f-glm::smoothstep(edge,sill,feet.y),1.f,side);
    }
    CabinMotion::Gesture gesture;
    void ConsoleSwitch(int hand=0){
        if(SeatedPilot())gesture.Stick(hand);
        else if(GrandSalon()){
            const float side=std::copysign(1.f,feet.x);
            const auto q=GrandDeck::WingPoint({feet.x,feet.y-GrandDeck::origin});
            const glm::vec3 normal(-side*GrandDeck::wingSin,0,-GrandDeck::wingCos);
            const auto reach=q.y+GrandDeck::deskHalfDepth-GrandDeck::DeskCurve(q.x);
            gesture.Panel(glm::vec3(feet.x,GrandDeck::floor+1.07f,feet.y)+reach*normal,normal);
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
    // A short assisted walk to the actual airlock. Reset with this cabin,
    // including on boarding, undocking or changing ships.
    enum class Approach { None, Crew, Cargo, AftLift } approach=Approach::None;
    float approachTime=0;
    unsigned approachTarget=Multiplayer::MaxShips,approachGeneration=0;
    bool RingLift()const{
        return walking && !downed && passenger<0 && pendingSeat<0 && !upper && liftTime<=0 &&
            (ring.aboard?ring.AtTransfer():std::abs(feet.x)<.91f && std::abs(feet.y-RingDeck::padZ)<1.f);
    }
    float door=0, ramp=0, gait=0, rampFoot=-belly;
    bool foldingRamp=false;
    bool walking=false,open=false,rampEnabled=false,thirdPerson=false,gravity=false,downed=false,shower=false;
    std::uint8_t fridges=0;
    // walking denotes crew authority. The lower helm can be occupied before
    // taking control, while the yacht's upper bridge has standing stations.
    bool helmSeated=false,consolePilot=false;
    bool inPortLift=false,floorDock=false;
    glm::vec3 portPelvis{};
    glm::mat3 portAxes{1};
    bool priorThirdPerson=false;
    unsigned luxury=0;
    LuxuryAmenities amenities;
    bool chairs=false,carrier=false,loading=false,endurance=false,kite=false,cirrus=false,ibex=false,sirocco=false;
    CombatDeck::Layout combat=CombatDeck::Layout::Standard;
    void SetFittings(unsigned variant,bool fighter,bool isCarrier){
        chairs=!fighter && !isCarrier && Multiplayer::StandardCabin(variant);
        combat=CombatDeck::For(variant,fighter);
        foldingRamp=variant==Multiplayer::LyraHull;
        kite=variant==Multiplayer::KiteHull;
        cirrus=variant==Multiplayer::CirrusHull;
        ibex=variant==Multiplayer::IbexHull;
        sirocco=variant==Multiplayer::SiroccoHull;
    }
    int passenger=-1,pendingSeat=-1;
    bool upper=false,grand=false,sky=false;
    int intermediate=0,liftDestination=0;
    int CruiseLevel()const{return !upper?7:sky?1:intermediate?intermediate:4;}
    void SetCruiseLevel(int d){
        upper=d!=7;
        sky=d==1;
        intermediate=CruiseDeck::Intermediate(d)?d:0;
    }
    void SetCruiseHeight(float y){SetCruiseLevel(CruiseDeck::At(y));}
    float swivel=0;
    int departingChair=-1;
    bool GrandSalon()const{return grand && upper && sky;}
    bool InTunnel(float z)const{
        return enclosedBridge && !upper && !ring.aboard && z<(carrier?CargoDeck::rear:sill);
    }
    // The upstairs suite uses the same mattress and pillow spacing as the
    // smaller Solenne. Express its anchors in the ship's local coordinates.
    glm::vec3 BedOffset()const{
        if(!GrandSalon())return {};
        return {GrandDeck::bedX-LuxuryMesh::berthX,GrandDeck::floor-deck,GrandDeck::bedZ-LuxuryMesh::berthZ};
    }
    // Each residence deck has two mirrored cabins. The feet stay at the
    // entry point while resting, so the selected room is stable until wake.
    bool ResidenceBed()const{return carrier && upper && !GrandSalon() &&
        (!intermediate || intermediate==3 || intermediate==5);}
    int BedPlaces()const{return intermediate==3 && feet.x<0?1:ResidenceBed()?2:LuxuryMesh::berthSpots;}
    glm::vec3 BedCenter()const{
        if(ResidenceBed()){
            if(intermediate){
                const int count=intermediate==3?CruiseLiving::beds:CruiseLower::beds;
                glm::vec3 bed{};
                float best=1.e8f;
                for(int i=0;i<count;++i){
                    const auto p=intermediate==3?CruiseLiving::Bed(i):CruiseLower::Bed(i);
                    const float distance=glm::distance(feet,glm::vec2(p.x,p.z));
                    if(distance<best){best=distance;bed=p;}
                }
                return bed-glm::vec3(0,Wayfarer::Rooms::quilt,0);
            }
            if(grand){
                const auto suite=Wayfarer::Suites::Bed(feet);
                if(suite.y>0)return {suite.x,upperDeck,suite.y};
            }
            const auto& bed=Wayfarer::Rooms::bed;
            return {std::copysign(bed.x,feet.x),upperDeck,bed.z};
        }
        return BedOffset()+glm::vec3(LuxuryMesh::berthX,deck,LuxuryMesh::berthZ);
    }
    glm::mat3 BedAxes()const{
        // RestPose faces the foot of the mattress along +X. Both residence
        // beds point towards the forward bulkhead (+Z).
        const glm::mat3 along(0,0,1, 0,1,0, -1,0,0);
        if(ring.aboard)return ring.BunkFrame(amenities.sleepSlot)*along;
        return ResidenceBed()?along:glm::mat3(1);
    }
    glm::vec3 BedAnchor(float scale,int slot,CabinMotion::ArmRig rig)const{
        if(ring.aboard)return ring.BunkPoint(slot,scale,LuxuryAmenities::BackClearance(scale,rig));
        if(!ResidenceBed())return BedOffset()+LuxuryAmenities::Berth(deck,scale,slot,rig);
        using namespace Wayfarer::Rooms;
        return BedCenter()+glm::vec3(BedPlaces()==1?0.f:slot?-pillowSide:pillowSide,
            quilt+LuxuryAmenities::BackClearance(scale,rig),pillowZ-bed.z+.82f*scale);
    }
    bool OnBed(glm::vec3 point,float scale,int slot,CabinMotion::ArmRig rig)const{
        if(slot<0 || slot>=BedPlaces())return false;
        if(glm::distance(point,BedAnchor(scale,slot,rig))<=.10f)return true;
        // Older civilian clients sent a pressure-pack height on the yachts.
        return !ResidenceBed() && glm::distance(point,BedAnchor(scale,slot,CabinMotion::ArmRig::Suit))<=.10f;
    }
    glm::vec3 BedTarget(glm::vec3 eye,glm::vec3 look)const{
        const bool room=ResidenceBed();
        const auto& bed=Wayfarer::Rooms::bed;
        const auto center=BedCenter()+glm::vec3(0,room?Wayfarer::Rooms::quilt:.70f,0);
        const glm::vec3 span=room?glm::vec3(bed.width*.5f,0,bed.length*.5f):
            glm::vec3(LuxuryMesh::berthHalfLength,0,LuxuryMesh::berthHalfWidth);
        // Aim at any visible pillow, edge or patch of quilt.
        if(look.y>=-.001f)return center;
        const auto hit=eye+look*((center.y-eye.y)/look.y);
        return glm::clamp(hit,center-span,center+span);
    }
    LuxuryAmenities::Bed BedSurface()const{
        if(ring.aboard)return LuxuryAmenities::Bed::Suite;
        if(ResidenceBed())return LuxuryAmenities::Bed::Residence;
        return GrandSalon()?LuxuryAmenities::Bed::Grand:LuxuryAmenities::Bed::Yacht;
    }
    // The port shelf moves with the cabin wall. Use its local frame for
    // both the hold-F marker and the final reach check.
    glm::vec3 AmenityOffset(int item)const{
        if(item==LuxuryMesh::Water || item==LuxuryMesh::Ration)return {-CrewWidth(),0,0};
        return BedOffset();
    }
    bool CanReachAmenity(int item)const{
        if(ResidenceBed() && item==LuxuryAmenities::bed){
            const auto p=Pelvis();
            return p.z>BedCenter().z-.55f && glm::distance(p,BedTarget(p,{0,-1,0}))<1.35f;
        }
        if(upper && !GrandSalon())return item>=0 && item==BarServing();
        if(GrandSalon())return item==LuxuryAmenities::bed?LuxuryAmenities::Reach(item,Pelvis()-BedOffset(),deck):
            item>=LuxuryMesh::Flute && item<=LuxuryMesh::DippedBerry && BarServing()>=0;
        if(upper || ring.aboard || !Inside())return false;
        if(!luxury && item!=LuxuryMesh::Water && item!=LuxuryMesh::Ration)return false;
        if(luxury && (item==LuxuryMesh::Water || item==LuxuryMesh::Ration ||
           (item==LuxuryMesh::TrayMacaron && luxury!=1) || (item==LuxuryMesh::Praline && luxury!=2)))return false;
        return LuxuryAmenities::Reach(item,Pelvis()-AmenityOffset(item),deck);
    }
    float UpperFloor()const{return intermediate?CruiseDeck::levels[intermediate].floor:GrandSalon()?GrandDeck::floor:upperDeck;}
    float UpperCeiling()const{return intermediate?CruiseDeck::levels[intermediate].ceiling:GrandSalon()?GrandDeck::ceiling:upperCeiling;}
    bool PoolDeck()const{return grand && CruiseLevel()==4 && !ring.aboard && liftTime<=0;}
    float PoolStroke()const{
        return PoolDeck() && !suit.Airborne()?Wayfarer::Pool::Swim(feet):0.f;
    }
    int Fridge()const{
        return GrandSalon() && walking && passenger<0 && pendingSeat<0 && seatTime<=0 &&
            !downed && !amenities.Busy() && !SkyRide()?GrandDeck::Fridge(feet):-1;
    }
    bool AtDjBooth()const{
        return grand && CruiseLevel()==4 && walking && !downed && passenger<0 && pendingSeat<0 &&
            !amenities.Busy() && seatTime<=0 && liftTime<=0 && Disco::AtBooth(Pelvis());
    }
    int BarServing()const{
        if(grand && CruiseLevel()==4 && walking && passenger<0 && pendingSeat<0 && !downed){
            if(feet.x>=-3.45f && feet.x<=-2.66f && feet.y>=98.85f && feet.y<=101.73f)
                return Wayfarer::Club::servings[glm::clamp(int((feet.y-98.85f)/.72f),0,3)];
            const float dx=feet.x-std::copysign(Wayfarer::Promenade::seatX,feet.x);
            if(std::abs(dx)>=1.32f && std::abs(dx)<=1.83f)for(int i:{2,3})
                if(std::abs(feet.y-Wayfarer::Promenade::Centre(i))<=.62f)
                    return dx<0?LuxuryMesh::Macaron:LuxuryMesh::Strawberry;
            return -1;
        }
        if(!GrandSalon() || !walking || passenger>=0 || downed || feet.y>GrandDeck::origin-5.94f ||
           feet.x> -1.12f || feet.x< -4.85f)return -1;
        const int plate=int(std::round((feet.x-GrandDeck::barX)/GrandDeck::barPitch));
        return glm::clamp(plate,0,GrandDeck::barCount-1)%8;
    }
    bool AtSkyLift()const{
        return grand && CruiseLevel()<=4 && walking && !downed && liftTime<=0 && passenger<0 && pendingSeat<0 &&
            std::abs(feet.x)<.78f && std::abs(feet.y-GrandDeck::origin)<.78f;
    }
    bool SkyLift(){
        if(!AtSkyLift() || amenities.Busy())return false;
        return SelectDeck(sky?4:1);
    }
    static constexpr float upperDeck=8.20f,upperCeiling=11.65f,tramRise=.143f;
    static constexpr float boarding=.65f,crewTravel=4.8f,skyTravel=3.15f,ringBoarding=1.6f;
    float liftTime=0,liftDuration=0;
    enum class Route { Vertical, ToFlight, ToParking, Sky, Ring, Climb, Passenger };
    Route route=Route::Vertical;
    glm::vec2 pickup{},stride{};
    float pickupHeight=0;
    bool Tram()const{return liftTime>0 && (route==Route::ToFlight || route==Route::ToParking);}
    bool RingRide()const{return liftTime>0 && route==Route::Ring;}
    bool SkyRide()const{return liftTime>0 && route==Route::Sky;}
    bool Climbing()const{return liftTime>0 && route==Route::Climb;}
    // Attached suits have no hatch or ramp. Publish the car type (plus
    // wrapped swivel) and the track position separately from the rider.
    static constexpr float crewCar=1,skyCar=2,tramCar=3,passengerCar=4,ringCar=5,sillClimb=6;
    static constexpr float helmTurn=9;
    glm::vec2 LiftSignal()const{
        if(pilotTransfer && seatTime>0)return {helmTurn,.5f+.5f*PilotYaw()/PilotSeat::turnout};
        if(liftTime<=0)return {};
        if(Climbing())return {sillClimb,0};
        if(RingRide()){
            const float angle=ring.riding?ring.yaw*ring.roll:ring.drive.Angle();
            return {ringCar+std::remainder(angle,RingDrive::turn)/RingDrive::turn,RingTime()/RingDeck::duration};
        }
        if(Tram())return {tramCar,TramProgress()};
        if(PassengerRide()){
            const float closed=glm::smoothstep(0.f,doorTravel,std::min(liftTime,liftDuration-liftTime));
            const float low=CruiseDeck::levels[6].floor,high=CruiseDeck::levels[3].floor;
            return {passengerCar+.2f*closed,glm::clamp((LiftFloor()-low)/(high-low),0.f,1.f)};
        }
        return SkyRide()?glm::vec2(skyCar,(LiftFloor()-upperDeck)/(GrandDeck::floor-upperDeck)):
                         glm::vec2(crewCar,(LiftFloor()-deck)/(upperDeck-deck));
    }
    void StartLift(Route next,float seconds){
        route=next;pickup=feet;pickupHeight=suit.Height();stride={};
        // Enter the car's local floor coordinates once, keeping a jump or
        // an unfinished walking step intact through the transfer.
        if(next==Route::Ring && !ring.aboard){
            suit.TranslateSupport(-deck-RingDeck::lip);
            ring.Ride(0,deck);
            ring.offset=feet-glm::vec2(0,RingDeck::padZ);
        }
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
    static constexpr float doorTravel=.55f;
    bool PassengerRide()const{return liftTime>0 && route==Route::Passenger;}
    bool AtPassengerLift()const{
        return grand && carrier && walking && !downed && liftTime<=0 && passenger<0 && pendingSeat<0 &&
               CruiseDeck::PassengerStop(CruiseLevel()) && std::abs(feet.x)<=.62f &&
               std::abs(feet.y-CruiseDeck::passengerZ)<=.60f;
    }
    bool RidePassengerLift(int destination){
        if(!AtPassengerLift() || !CruiseDeck::PassengerStop(destination) || destination==CruiseLevel() ||
           amenities.Busy() || suit.Airborne())return false;
        const float rise=std::abs(CruiseDeck::levels[destination].floor-UpperFloor());
        liftDestination=destination;
        StartLift(Route::Passenger,2*doorTravel+1.f+rise*.36f);
        return true;
    }
    bool AtLift()const{
        return carrier && !sky && (!grand || (CruiseLevel()>=4 && CruiseLevel()!=5)) && walking && passenger<0 && pendingSeat<0 &&
               std::abs(feet.x)<.82f && std::abs(feet.y+2.5f)<.85f;
    }
    bool CallLift(){
        if(liftTime>0 || !AtLift() || downed || amenities.Busy())return false;
        if(grand)return SelectDeck(upper?7:4);
        StartLift(Route::Vertical,crewTravel+boarding);
        return true;
    }
    bool SelectDeck(int destination){
        if(!grand || downed || liftTime>0 || amenities.Busy() || destination==CruiseLevel())return false;
        const bool high=AtSkyLift();
        if(high){
            if(destination<1 || destination>4)return false;
        }else if(!AtLift() || (upper?destination!=7:destination!=4 && destination!=6))return false;
        liftDestination=destination;
        StartLift(high?Route::Sky:Route::Vertical,(high?skyTravel:crewTravel)+boarding);
        return true;
    }
    float RingTime()const{return glm::clamp(ring.aboard?liftTime:RingDeck::duration-liftTime,0.f,RingDeck::duration);}
    float TramProgress()const{
        const float t=glm::smoothstep(0.f,2.83f,liftTime);
        return route==Route::ToFlight?1.f-t:t;
    }
    float LiftFloor()const{
        if(RingRide())return ring.aboard || ring.riding?ring.Point(0).y:deck;
        if(Tram())return CargoDeck::Passage(feet.y)+tramRise*glm::smoothstep(0.f,.42f,liftDuration-liftTime);
        if(liftTime<=0)return upper?UpperFloor():carrier?CargoDeck::Passage(feet.y):deck;
        if(grand && liftDestination){
            const float t=PassengerRide()?glm::smoothstep(doorTravel,liftDuration-doorTravel,liftTime):
                glm::smoothstep(0.f,SkyRide()?skyTravel:crewTravel,liftTime);
            return glm::mix(CruiseDeck::levels[liftDestination].floor,CruiseDeck::levels[CruiseLevel()].floor,t);
        }
        if(SkyRide()){
            const float t=glm::smoothstep(0.f,skyTravel,liftTime);
            return glm::mix(upperDeck,GrandDeck::floor,sky?t:1.f-t);
        }
        const float t=glm::smoothstep(0.f,crewTravel,liftTime);
        return glm::mix(deck,upperDeck,upper?t:1.f-t);
    }
    void StandOn(float floor){
        const auto style=suit.style;
        const float height=suit.adultScale;
        suit={};suit.style=style;suit.adultScale=height;
        suit.Advance(0,{},glm::vec2(0,1),false,9.81f,0,[&](glm::vec2){return floor;});
    }
    void ReturnToPromenade(){
        if(!grand || CruiseLevel()!=3 || liftTime>0)return;
        SetCruiseLevel(4);
        passenger=pendingSeat=departingChair=-1;
        seatTime=0;liftDestination=0;
        walking=true;helmSeated=pilotTransfer=bedTransfer=leavingSeat=false;
        amenities={};gesture={};
        feet=CruiseDeck::publicLanding;
        StandOn(upperDeck);
    }
    void StartClimb(glm::vec3 from){
        pickup=feet=glm::vec2(from.x,from.z);
        pickupHeight=from.y;
        route=Route::Climb;
        liftDuration=liftTime=1.8f;
        StandOn(pickupHeight-RingDeck::hip);
    }
    void ClimbSill(float dt){
        // Centre outside the pressure door and lift the boots clear before
        // crossing the threshold. Return to the ground on an early closure.
        if((!open || door<.999f) && feet.y<outerStop){
            liftTime=std::min(liftDuration,liftTime+dt);
            if(liftTime==liftDuration){feet=pickup;StandOn(pickupHeight-RingDeck::hip);liftTime=0;return;}
        }else liftTime=std::max(0.f,liftTime-dt);
        const float t=1.f-liftTime/liftDuration;
        const glm::vec2 approach(0,outerStop-.07f);
        feet=glm::mix(pickup,approach,glm::smoothstep(0.f,.33f,t));
        feet=glm::mix(feet,glm::vec2(0,innerStop+.05f),glm::smoothstep(.63f,1.f,t));
        const float floor=glm::mix(pickupHeight-RingDeck::hip,deck,glm::smoothstep(.29f,.63f,t));
        StandOn(floor+.045f*glm::smoothstep(.43f,.63f,t)*(1.f-glm::smoothstep(.86f,1.f,t)));
    }
    // Integrate in the car frame. An open landing permits walking or
    // jumping off. Between landings the shaft walls constrain the suit.
    glm::vec2 StepOnCar(float dt,glm::vec2 input,glm::vec2 forward,float floor){
        if(glm::dot(input,input)==0 && !suit.Stepping())return {};
        return suit.Advance(dt,input,forward,false,9.81f,0,[&](glm::vec2){return floor;},!thirdPerson);
    }
    void AcceptStep(glm::vec2 requested,glm::vec2 moved){
        suit.ConstrainMotion(requested,moved);
        gait=std::fmod(gait+glm::length(moved)*4.f,RingDrive::turn);
        stride+=moved;
    }
    bool HopOff(glm::vec2 input,glm::vec2 step)const{
        return suit.Airborne() && glm::dot(input,input)>.01f && glm::length(stride+step)>.115f &&
               glm::dot(stride+step,step)>0;
    }
    // A stopped stance keeps its original foot contacts until the next
    // stride. Release those contacts when the platform leaves a raised lip.
    void StepDown(float floor){
        if(suit.Airborne())return;
        for(int i=0;i<2;++i){
            const auto& boot=suit.Boot(i);
            if(boot.planted && boot.height>floor+.002f){
                suit.SetAirborneMotion(suit.Height(),Velocity());
                return;
            }
        }
    }
    void LeaveRingCar(bool atRing){
        if(atRing){
            ring.lane=ring.offset.x;
            ring.arc=ring.offset.y;
            // Retain the small vertical gap if the rider steps out early.
            const float gap=RingDrive::radius-RingDeck::hip-glm::length(glm::vec2(ring.car.x,ring.car.z));
            suit.TranslateSupport(gap);
        }else{
            feet={ring.car.x+ring.offset.x,ring.car.z+ring.offset.y};
            suit.TranslateSupport(ring.car.y-RingDeck::hip);
        }
        StepDown(atRing?0.f:deck);
        ring.aboard=atRing;
        ring.riding=false;
        liftTime=0;
    }
    void RideRing(float dt,glm::vec2 input,glm::vec2 forward){
        const float before=liftTime;
        liftTime=std::max(0.f,liftTime-dt);
        auto stepUp=[&](float remaining){
            return ring.aboard?1.f-glm::smoothstep(0.f,ringBoarding,remaining-RingDeck::duration):
                glm::smoothstep(0.f,RingDeck::boarding,RingDeck::duration-remaining);
        };
        const float rise=stepUp(liftTime);
        suit.TranslateSupport(RingDeck::lip*(rise-stepUp(before)));
        const bool boardingRing=ring.aboard && liftTime>RingDeck::duration;
        if(ring.aboard && !boardingRing && !ring.riding)suit.TranslateSupport(-RingDeck::lip);
        const auto step=StepOnCar(dt,input,forward,RingDeck::lip*(rise-(boardingRing?0.f:1.f)));
        if(liftTime>RingDeck::duration){
            const float t=glm::smoothstep(0.f,ringBoarding,liftTime-RingDeck::duration);
            const auto start=pickup*t+stride;
            ring.lane=start.x;ring.arc=start.y;
            const bool hop=HopOff(input,step);
            // The last braking steps of a sprint can travel farther than the
            // boarding pad. Keep that drift inside the car unless steering off.
            const bool steering=glm::dot(input,input)>.01f;
            const auto travel=steering?step:glm::clamp(stride+step,glm::vec2(-.34f),glm::vec2(.34f))-stride;
            AcceptStep(step,ring.Move(travel));
            if(hop || glm::any(glm::greaterThan(glm::abs(stride),glm::vec2(.37f)))){
                liftTime=0;
                StepDown(0);
            }
            return;
        }
        const float time=RingTime();
        ring.Ride(time,deck);
        const float approach=1.f-glm::smoothstep(0.f,RingDeck::boarding,time);
        const auto start=ring.aboard?glm::vec2(0):(pickup-glm::vec2(0,RingDeck::padZ))*approach;
        const auto next=start+stride+step;
        const bool pad=time<=RingDeck::approach;
        const bool bay=glm::length(glm::vec2(ring.car.x,ring.car.z))>=RingDrive::radius-RingDeck::hip-RingDeck::lip-.04f;
        const glm::vec2 cabinPoint(next.x,ring.car.z+next.y);
        const bool steppingOff=glm::any(glm::greaterThan(glm::abs(stride+step),pad?glm::vec2(.14f,.19f):glm::vec2(.34f,.4f)));
        if((steppingOff || HopOff(input,step)) && (bay || (pad && CanStand(cabinPoint) && cabinPoint.y>=innerStop))){
            ring.offset=next;
            AcceptStep(step,step);
            LeaveRingCar(bay);
            return;
        }
        // The boarding aisle and the rotating joint are the narrowest parts.
        const float room=glm::smoothstep(RingDeck::coupled,RingDeck::coupled+1.2f,time);
        const auto limit=glm::mix(glm::vec2(.14f,.19f),glm::vec2(.34f,.4f),room);
        auto allowed=glm::clamp(stride+step,-limit,limit);
        if(pad){
            const auto p=glm::vec2(allowed.x+start.x,ring.car.z+start.y+allowed.y);
            if(!CanStand(p))allowed={};
        }
        AcceptStep(step,allowed-stride);
        ring.offset=start+stride;
        if(liftTime==0)LeaveRingCar(!ring.aboard);
    }
    void RideLift(float dt,glm::vec2 input={},glm::vec2 forward={0,1}){
        if(liftTime<=0)return;
        if(Climbing()){ClimbSill(dt);return;}
        if(RingRide()){RideRing(dt,input,forward);return;}
        const float before=LiftFloor();
        if(PassengerRide()){
            liftTime=std::max(0.f,liftTime-dt);
            if(!liftTime){
                SetCruiseLevel(liftDestination);
                liftDestination=0;
            }
            const float floor=LiftFloor();
            suit.TranslateSupport(floor-before);
            const auto step=StepOnCar(dt,input,forward,floor);
            const glm::vec2 center(0,CruiseDeck::passengerZ);
            const auto next=center+glm::clamp(feet+step-center,glm::vec2(-.60f),glm::vec2(.60f));
            AcceptStep(step,next-feet);
            feet=next;
            if(suit.Height()>floor+1.26f)suit.ConstrainHeight(floor+1.26f);
            if(!liftTime)StepDown(floor);
            return;
        }
        if(Tram()){
            if(door<.999f || !open){
                if(!open){
                    liftTime=0;
                    StepDown(CargoDeck::Passage(feet.y));
                }
                return;
            }
            liftTime=std::max(0.f,liftTime-dt);
            const float z=glm::mix(CargoDeck::landing,-2.5f,TramProgress());
            const float from=route==Route::ToFlight?CargoDeck::landing:-2.5f;
            const float t=glm::smoothstep(2.83f,3.25f,liftTime);
            const auto center=glm::vec2(0,z)+(pickup-glm::vec2(0,from))*t;
            const auto step=StepOnCar(dt,input,forward,before);
            const auto next=center+stride+step;
            const bool clear=CanStand(next) && next.y>=CargoDeck::front;
            const bool leave=clear && (HopOff(input,step) || glm::any(glm::greaterThan(glm::abs(stride+step),glm::vec2(.41f))));
            // Guide the entire tram through the narrow throat of the hatch.
            auto allowed=glm::clamp(stride+step,glm::vec2(-.4f),glm::vec2(.4f));
            if(!clear)allowed={};
            AcceptStep(step,leave?step:allowed-stride);
            feet=center+stride;
            const float rise=tramRise*glm::smoothstep(0.f,.42f,liftDuration-liftTime);
            suit.TranslateSupport(CargoDeck::Passage(feet.y)+rise-before);
            // Blend the jump limit down as the car approaches the lintel.
            const float crown=.024f+.37f*glm::smoothstep(.42f,1.34f,std::abs(feet.y-sill));
            if(suit.Height()>crown)suit.ConstrainHeight(crown);
            if(leave)liftTime=0;
            if(!liftTime)StepDown(CargoDeck::Passage(feet.y));
            return;
        }

        const bool lounge=SkyRide(),descending=lounge?sky:upper;
        const float travel=lounge?skyTravel:crewTravel;
        liftTime=std::max(0.f,liftTime-dt);
        const glm::vec2 pad(0,lounge?GrandDeck::origin:-2.5f);
        const auto center=glm::mix(pad,pickup,glm::smoothstep(travel,travel+boarding,liftTime));
        const bool cruise=grand && liftDestination;
        const float start=cruise?CruiseDeck::levels[CruiseLevel()].floor:0.f;
        const float goal=cruise?CruiseDeck::levels[liftDestination].floor:0.f;
        const float lower=cruise?std::min(start,goal):lounge?upperDeck:deck;
        const float higher=cruise?std::max(start,goal):lounge?GrandDeck::floor:upperDeck;
        const float floor=glm::mix(lower,higher,(cruise?start>goal:descending)?glm::smoothstep(0.f,travel,liftTime):
                                   1.f-glm::smoothstep(0.f,travel,liftTime));
        suit.TranslateSupport(floor-before);
        const auto step=StepOnCar(dt,input,forward,floor);
        const float limit=lounge?.29f:.47f;
        const auto next=center+stride+step;
        const bool bottom=floor-lower<.065f,top=higher-floor<.004f;
        const int landing=cruise?((top==(goal>start))?liftDestination:CruiseLevel()):0;
        const bool canExit=cruise?(top || bottom) && (landing==7?std::abs(next.x)<.86f:
            landing==4?!SkyPost(next) && Wayfarer::CanStand(next,true):
            landing==1?!SkyPost(next) && GrandDeck::CanStand(next):
            CruiseDeck::Clear(landing,next) && (!lounge || !SkyPost(next))):
            !SkyPost(next) && (top?Wayfarer::CanStand(next,grand):bottom && CanStand(next));
        const bool leave=canExit && (HopOff(input,step) || glm::any(glm::greaterThan(glm::abs(stride+step),glm::vec2(limit))));
        auto allowed=glm::clamp(stride+step,glm::vec2(-limit),glm::vec2(limit));
        if(lounge && SkyPost(center+allowed))allowed=stride;
        AcceptStep(step,leave?step:allowed-stride);
        feet=center+stride;
        if(leave || liftTime==0){
            if(cruise){SetCruiseLevel(landing);liftDestination=0;}
            else if(lounge)sky=top;
            else upper=top;
            liftTime=0;
            if(top && floor<higher)suit.TranslateSupport(higher-floor);
            StepDown(top?higher:lower);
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
        if(!chairs || std::abs(p.x)<seatAisle+CrewWidth())return false;
        if(kite || ibex)return p.x<0 && std::abs(p.y-PassengerSeats::Origin(0).z)<.74f;
        for(int i=0;i<PassengerSeats::count;i+=2)
            if(std::abs(p.y-PassengerSeats::Origin(i).z)<.74f)return true;
        return false;
    }
    // The cabin mesh, suit, chase camera and cargo share these footprints.
    static constexpr CombatDeck::Bay lyraDaybed{-1.54f,-.77f,-3.24f,-1.f};
    static constexpr CombatDeck::Bay lyraConsole{1.13f,1.54f,-2.4f,-.97f};
    static constexpr CombatDeck::Bay kiteEquipment{1.04f,1.55f,-3.39f,-.98f};
    static constexpr CombatDeck::Bay ibexArchive{.94f,1.55f,-3.39f,-.94f};
    static constexpr CombatDeck::Bay cirrusTunnel{.84f,1.55f,-3.39f,-.96f};
    static constexpr CombatDeck::Bay cirrusProbes{-1.55f,-.98f,-2.95f,-.10f};
    static constexpr CombatDeck::Bay siroccoSamples{-1.55f,-1.00f,-3.40f,-.96f};
    static constexpr CombatDeck::Bay siroccoBench{.94f,1.55f,-2.92f,-.24f};
    bool FixtureBlock(glm::vec2 p,float radius)const{
        if(foldingRamp)return lyraDaybed.Blocks(p,radius) || lyraConsole.Blocks(p,radius);
        if(kite)return kiteEquipment.Blocks(p,radius);
        if(ibex)return ibexArchive.Blocks(p,radius);
        if(cirrus)return cirrusTunnel.Blocks(p,radius) || cirrusProbes.Blocks(p,radius);
        if(sirocco)return siroccoSamples.Blocks(p,radius) || siroccoBench.Blocks(p,radius);
        return CombatDeck::Blocked(combat,p,radius);
    }
    void SetGravity(bool enabled){
        gravity=enabled;
        if(endurance)ring.drive.off=!enabled;
    }
    bool FreeToFly()const{
        return walking && !helmSeated && passenger<0 && pendingSeat<0 && !downed &&
               seatTime<=0 && liftTime<=0 && !inPortLift && !amenities.Sleeping();
    }
    glm::vec3 Velocity()const{
        if(helmSeated || passenger>=0 || amenities.Sleeping())return {};
        const auto stride=suit.Velocity();
        return {stride.x,suit.VerticalSpeed(),stride.y};
    }
    LuxuryAmenities Resting()const{
        auto rest=amenities;
        if(ring.aboard)rest.sleepSlot=1; // Every bunk has a single, centred pillow.
        return rest;
    }
    SuitPhysics::Pose WalkingPose(glm::vec3 look)const{
        if(amenities.Sleeping()){
            auto bones=Resting().RestPose(suit.Size(),BedSurface());
            if(ResidenceBed() || ring.aboard){
                // The renderer applies the tangent frame once, after blending.
                const auto axes=glm::transpose(ring.Frame())*BedAxes();
                for(auto& bone:bones)bone=glm::mat4(axes)*bone;
            }
            return bones;
        }
        auto pose=suit.Bones(PoolStroke(),gait,glm::min(1.f,glm::length(suit.Velocity())),0);
        if(!thirdPerson)SuitPhysics::AimHead(pose,look);
        if(Climbing()){
            const float t=1.f-liftTime/liftDuration;
            const float reach=glm::smoothstep(.16f,.34f,t)*(1.f-glm::smoothstep(.57f,.79f,t));
            CabinMotion::Brace(pose,reach,t*8.f);
        }else if(liftTime>0 && !suit.Airborne()){
            const float elapsed=liftDuration-liftTime;
            const float weight=glm::smoothstep(.32f,.82f,elapsed)*glm::smoothstep(0.f,.48f,liftTime);
            CabinMotion::Brace(pose,weight*(1.f-glm::smoothstep(.05f,.8f,glm::length(suit.Velocity()))),elapsed*2.4f);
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
    static constexpr float helmDuration=2.65f,chairDuration=1.12f,bedDuration=1.85f;
    float seatTime=0;
    bool pilotTransfer=false,bedTransfer=false,leavingSeat=false;
    bool manualSeatLook=false;
    glm::vec3 seatStart{},seatLook{},startPelvis{},startAnchor{};
    // Last rendered in-cabin view, in hull metres. A passenger's orbit
    // camera or a pilot looking down at the panel can differ from Eye().
    struct SeatView {glm::vec3 eye{},look{};float fov=0;};
    SeatView lastView{};
    float seatFov=0;
    SuitPhysics::Pose startBones{};
    glm::vec3 PilotAnchor()const{
        return AstronautMesh::Scale(suit.style)<1.f?glm::vec3(0,.79f,.42f):glm::vec3(0);
    }
    glm::vec3 ChairAnchor()const{
        // Scale smaller suits about the front of the cushion so their
        // lower legs hang over the lip, clear of the seat frame.
        if(!upper)return .29f*PassengerSeats::Facing(passenger)+glm::vec3(0,-.17f,0);
        return {0,-.12f,0};
    }
    SuitPhysics::Pose ChairPose(CabinMotion::ArmRig rig=CabinMotion::ArmRig::Suit)const{
        auto bones=SeatedSuit::Pose(PassengerSeats::Side(passenger),upper);
        // Rest hands over the thighs, allowing for the width of the suit.
        for(int i=0;i<2;++i){
            const float spread=rig==CabinMotion::ArmRig::Suit?.225f:.164f;
            CabinMotion::Reach(bones,i,{i?-spread:spread,1.003f,.316f},1.f,rig);
        }
        auto root=glm::translate(glm::mat4(1),glm::vec3(0,-.60f,0));
        if(GrandSalon())root=glm::rotate(root,swivel,glm::vec3(0,1,0));
        else if(upper && PassengerSeats::Board(passenger))
            root=glm::rotate(root,CruiseLiving::Facing(passenger-PassengerSeats::firstBoard),glm::vec3(0,1,0));
        for(auto& bone:bones)bone=root*bone;
        return bones;
    }
    float TransferDuration()const{return pilotTransfer?helmDuration:bedTransfer?bedDuration:chairDuration;}
    float Progress()const{return glm::clamp(1.f-seatTime/TransferDuration(),0.f,1.f);}
    void Transfer(glm::vec3 eye,glm::vec3 look,bool helm=false,bool bed=false,
                  CabinMotion::ArmRig rig=CabinMotion::ArmRig::Suit){
        pilotTransfer=helm;bedTransfer=bed;
        manualSeatLook=false;
        leavingSeat=helm?(!walking || helmSeated):bed?amenities.Sleeping():passenger>=0;
        departingChair=!helm && !bed && GrandSalon() && passenger>=0 && passenger<GrandDeck::officeSeats?passenger:-1;
        seatStart=lastView.fov>0?lastView.eye:eye;
        seatLook=lastView.fov>0?lastView.look:look;
        seatFov=lastView.fov;
        lastView={};
        startPelvis=helm && leavingSeat?HelmPelvis():Pelvis();
        if(bed && ring.aboard){
            // Store both endpoints in the aisle frame. The ring can turn
            // by nearly 45 degrees over the course of a transfer.
            const auto inverse=glm::transpose(ring.Frame());
            startPelvis=inverse*(startPelvis-ring.Point(0));
            seatStart=inverse*(seatStart-ring.Point(0));
            seatLook=inverse*seatLook;
            look=inverse*look;
        }
        startAnchor=!leavingSeat?glm::vec3(0,suit.FootAnchor(),0):helm?PilotAnchor():
                    bed?glm::vec3(0):ChairAnchor();
        startBones=passenger>=0?ChairPose(rig):WalkingPose(look);
        seatTime=TransferDuration();
        gesture={};
    }
    void SleepInBed(glm::vec3 look,int slot,CabinMotion::ArmRig rig){
        Transfer(Eye(),look,false,true,rig);
        amenities={LuxuryAmenities::bed,0,slot,rig};
        // Keep the unobstructed aisle position, but discard approach momentum.
        StandOn(ring.aboard?0.f:LiftFloor());
    }
    void WakeFromBed(glm::vec3 look){
        // Capture the fitted resting pose before restoring the standing anchor.
        Transfer(Eye(),look,false,true,amenities.rig);
        amenities={};
    }
    std::uint8_t SleepSlot()const{
        if(!amenities.Sleeping() || (seatTime>0 && Progress()<(ring.aboard?.98f:.80f)))return 0;
        return std::uint8_t(amenities.sleepSlot+1);
    }
    float SeatWeight()const{
        if(seatTime<=0)return helmSeated || !walking?1.f:0.f;
        return glm::smoothstep(0.f,1.f,leavingSeat?1.f-Progress():Progress());
    }
    float PoseProgress()const{
        if(departingChair>=0)return glm::smoothstep(.23f,.82f,Progress());
        const float t=leavingSeat?1.f-Progress():Progress();
        const float sit=pilotTransfer?glm::smoothstep(.46f,.74f,t):
            bedTransfer && ring.aboard?glm::smoothstep(.12f,.63f,t):
            glm::smoothstep(bedTransfer?.22f:.19f,1.f,t);
        return leavingSeat?1.f-sit:sit;
    }
    // Pivot with the seat before standing, then let it return to the table
    // once the rider has stepped clear of the arms and backrest.
    float ExitTurn()const{
        const auto yaw=std::atan2(feet.x-startPelvis.x,feet.y-startPelvis.z);
        return std::remainder(yaw-swivel,6.2831853f)*glm::smoothstep(0.f,.24f,Progress());
    }
    float ExitSwivel()const{
        const auto yaw=swivel+ExitTurn()-GrandDeck::Facing(departingChair);
        return std::remainder(yaw,6.2831853f)*(1.f-glm::smoothstep(.74f,1.f,Progress()));
    }
    float PilotYaw()const{
        if(!pilotTransfer || seatTime<=0)return 0;
        const float t=leavingSeat?1.f-Progress():Progress();
        const float side=(!leavingSeat && startPelvis.x<0)?-1.f:1.f;
        return side*PilotSeat::turnout*glm::smoothstep(.13f,.48f,t)*(1.f-glm::smoothstep(.735f,.985f,t));
    }
    glm::vec3 SeatPelvis()const{
        using V=glm::vec3;
        if(seatTime<=0)return SeatedPilot()?HelmPelvis():Pelvis();
        const V destination=pilotTransfer && !leavingSeat?HelmPelvis():Pelvis();
        if(bedTransfer && ring.aboard){
            const auto frame=ring.Frame();
            const V origin=ring.Point(0),to=glm::transpose(frame)*(destination-origin);
            const V stand=leavingSeat?to:startPelvis,bed=leavingSeat?startPelvis:to;
            const float t=leavingSeat?1.f-Progress():Progress();
            // Recline in the aisle, then slide under the low shelf.
            V p=glm::mix(stand,bed,glm::smoothstep(.02f,.60f,t));
            p.x=glm::mix(stand.x,bed.x,glm::smoothstep(.56f,.98f,t));
            return origin+frame*p;
        }
        const V stand=leavingSeat?destination:startPelvis,seat=leavingSeat?startPelvis:destination;
        const float t=leavingSeat?1.f-Progress():Progress();
        auto ease=[&](float a,float b){return glm::smoothstep(a,b,t);};
        if(pilotTransfer){
            // Step around the rear grip, turn out into the aisle, then sit.
            // The occupied pan carries the hips back to the control axis.
            const float side=stand.x<0?-1.f:1.f;
            const auto offset=HelmOffset();
            const V rear=offset+V(.81f*side,0,.71f),front=offset+V(.87f*side,0,1.50f);
            const V vRear(1.46f*side,0,1.95f),vFront(-1.55f*side,0,.62f);
            const auto cushion=offset+CabinMotion::Point(PilotSeat::Turn(PilotYaw()),PilotSeat::pelvis);
            auto arc=[&](float a,float b,V p,V v,V q,V w){
                const float u=(t-a)/(b-a);
                return glm::mix(p,q,u*u*(3-2*u))+(b-a)*u*(1-u)*((1-u)*v-u*w);
            };
            V p=t<.30f?arc(0,.30f,stand,V(0),rear,vRear):
                t<.495f?arc(.30f,.495f,rear,vRear,front,vFront):
                t<.735f?arc(.495f,.735f,front,vFront,cushion,V(0)):cushion;
            // The plinth supports the chair, not the walking suit. Keep the
            // weight on the aisle foot until the hips reach the raised pan.
            const float raised=glm::mix(stand.y,seat.y+.11f,ease(.51f,.607f));
            p.y=glm::mix(raised,seat.y,ease(.607f,.735f));
            return p;
        }
        if(bedTransfer){
            // Line up with the free mattress lane before crossing its edge.
            auto approach=V(seat.x+1.48f,stand.y,seat.z);
            if(ResidenceBed()){
                const auto center=BedCenter();
                const auto& bed=Wayfarer::Rooms::bed;
                const bool side=stand.z<center.z+bed.length*.5f &&
                    (seat.x-center.x)*(stand.x-center.x)>0;
                approach=side?V(center.x+std::copysign(bed.width*.5f+.4f,stand.x-center.x),stand.y,seat.z):
                    V(seat.x,stand.y,center.z+bed.length*.5f+.4f);
            }
            auto p=glm::mix(glm::mix(stand,approach,ease(0,.27f)),seat,ease(.27f,1.f));
            p.y=glm::mix(p.y,seat.y,ease(.27f,.64f))+.265f*ease(.30f,.60f)*(1-ease(.76f,1.f));
            return p;
        }
        if(departingChair>=0){
            auto p=glm::mix(seat,stand,glm::smoothstep(.23f,.93f,Progress()));
            p.y=glm::mix(seat.y,stand.y,glm::smoothstep(.21f,.60f,Progress()));
            return p;
        }
        auto p=glm::mix(stand,seat,ease(0,1.f));
        p.y=glm::mix(stand.y,seat.y,ease(.48f,1.f));
        return p;
    }
    void AnimateCrew(SuitPhysics::Pose& pose,glm::vec3& pelvis,glm::vec3& anchor,glm::vec4 sticks,
                     CabinMotion::ArmRig rig=CabinMotion::ArmRig::Suit)const{
        if(seatTime>0){
            const float t=leavingSeat?1.f-Progress():Progress();
            const float step=std::sin(t*(pilotTransfer?30.f:16.f))*(1.f-glm::smoothstep(.32f,.72f,t))*
                             glm::smoothstep(0.f,.16f,t);
            const float w=PoseProgress();
            pelvis=SeatPelvis();
            anchor=glm::mix(startAnchor,anchor,w);
            auto seated=leavingSeat?startBones:pose;
            if(departingChair>=0){
                const auto turn=glm::rotate(glm::mat4(1),ExitTurn(),glm::vec3(0,1,0));
                for(auto& bone:seated)bone=turn*bone;
            }
            CabinMotion::Blend(pose,departingChair>=0?seated:startBones,w,step);
            if(pilotTransfer){
                const auto offset=HelmOffset();
                const auto yaw=PilotYaw();
                const auto turn=glm::translate(glm::mat4(1),offset)*PilotSeat::Turn(yaw);
                const auto cushion=CabinMotion::Point(turn,PilotSeat::pelvis);
                const float bodyYaw=yaw*glm::smoothstep(.29f,.55f,t);
                const auto rotate=glm::rotate(glm::mat4(1),bodyYaw,glm::vec3(0,1,0));
                CabinMotion::Settle(pose,seated,glm::transpose(glm::mat3(rotate))*(cushion-pelvis),
                    glm::clamp((t-.41f)/.325f,0.f,1.f),true,rig);
                for(auto& bone:pose)bone=rotate*bone;
                anchor=glm::mat3(rotate)*anchor;
                // Solve both arms against the moving hardware in the
                // unscaled bind frame, releasing the pads at the controls.
                const auto inverse=glm::inverse(pose[AstronautMesh::Body]);
                const float size=suit.Size();
                for(int i=0;i<2;++i){
                    const float side=i?-1.f:1.f;
                    const float reach=glm::smoothstep(.008f,.104f,t)*(1.f-glm::smoothstep(.15f,.32f,t));
                    const float settle=glm::smoothstep(.34f,.52f,t)*(1.f-glm::smoothstep(.88f,.994f,t));
                    const auto goal=CabinMotion::Point(turn,PilotSeat::Hold(side,t<.33f));
                    const auto local=(goal-pelvis-anchor*(1.f-size))/size;
                    CabinMotion::Reach(pose,i,CabinMotion::Point(inverse,local),reach+settle,rig);
                }
            }else if(!bedTransfer){
                CabinMotion::Settle(pose,seated,(leavingSeat?startPelvis:Pelvis())-pelvis,t,false,rig);
            }
        }else if(!amenities.Busy() && !downed){
            gesture.Apply(pose,SeatedPilot()?pelvis-HelmOffset():pelvis,suit.Size(),anchor,sticks,rig);
        }
    }
    void BlendSeat(glm::vec3& eye,glm::vec3& look,float* fov=nullptr)const{
        if(seatTime<=0)return;
        const auto goal=pilotTransfer && !leavingSeat?HelmPelvis():Pelvis();
        const float t=glm::smoothstep(0.f,1.f,Progress());
        const auto frame=bedTransfer && ring.aboard?ring.Frame():glm::mat3(1);
        eye=SeatPelvis()+glm::mix(frame*(seatStart-startPelvis),eye-goal,t);
        if(fov && seatFov>0)*fov=glm::mix(seatFov,*fov,t);
        if(manualSeatLook)return;
        look=glm::transpose(frame)*look;
        // Interpolate yaw across the shortest arc, including a 180 degree turn.
        const float yaw=std::atan2(seatLook.x,seatLook.z);
        float turn=std::remainder(std::atan2(look.x,look.z)-yaw,6.2831853f);
        // Rounding through a moving hull basis can flip the sign at pi.
        if(turn< -3.1414f)turn+=6.2831853f;
        const float phase=leavingSeat?1.f-Progress():Progress();
        const float follow=glm::smoothstep(.28f,.57f,phase)*(1.f-glm::smoothstep(1.2f,3.14f,std::abs(turn)));
        const float a=yaw+t*turn+PilotYaw()*follow;
        const float y=glm::clamp(glm::mix(seatLook.y,look.y,t),-.995f,.995f);
        const float r=std::sqrt(1-y*y);
        look=frame*glm::vec3(r*std::sin(a),y,r*std::cos(a));
    }

    bool Inside(glm::vec2 p)const{return upper || (p.y>sill && p.y<3 && std::abs(p.x)<(luxury?3.75f:1.65f+CrewWidth()));}
    bool Inside()const{return Inside(feet);}
    bool CoveredDeck()const{
        // The exposed boarding ramp and the lowered cargo gate also use the ship's frame.
        return ring.aboard || Inside() || InTunnel(feet.y) || (CargoFloor(feet) && feet.y>=CargoDeck::rear);
    }
    bool AtControls()const{
        if(liftTime>0 || ring.aboard)return false;
        if(GrandSalon())return passenger<0 && (GrandDeck::AtChair(feet) || GrandDeck::Controls(feet));
        return !upper && Inside() && PilotSeat::InReach(Pelvis(),!gravity);
    }
    bool HelmReady()const{
        return walking && !downed && !inPortLift && passenger<0 && pendingSeat<0 && !amenities.Busy() &&
               seatTime<=0 && AtControls();
    }
    bool CanSitAtHelm()const{
        return HelmReady() && !helmSeated && (!GrandSalon() || GrandDeck::AtChair(feet));
    }
    bool SitAtHelm(glm::vec3 look){
        if(!CanSitAtHelm())return false;
        Transfer(Eye(),look,true);
        helmSeated=true;
        thirdPerson=false;
        return true;
    }
    bool CanTakeControl()const{
        return HelmReady() && (helmSeated || (GrandSalon() && !GrandDeck::AtChair(feet)));
    }
    void StartAtBridge(){
        // Only a newly spawned yacht starts here. Boarding a parked ship
        // still uses its doors, lifts and the ordinary control request.
        carrier=grand=upper=sky=true;
        intermediate=0;
        walking=consolePilot=false;
        feet={0,GrandDeck::helmStand};
        StandOn(GrandDeck::floor);
    }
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
    glm::vec3 HelmOffset()const{return GrandSalon()?GrandDeck::helmOffset:glm::vec3(0);}
    glm::vec3 HelmPelvis()const{return HelmOffset()+PilotSeat::pelvis;}
    glm::vec3 HelmEye()const{
        return HelmOffset()+PilotSeat::eye+(suit.adultScale-1.f)*(PilotSeat::eye-PilotSeat::pelvis);
    }
    glm::vec3 PilotEye()const{return consolePilot?Eye():HelmEye();}
    bool AtDoor()const{return !upper && std::abs(feet.x)<2.8f && feet.y>=-15 && feet.y<-2;}
    float RampTip()const{
        return glm::mix(sill,edge,foldingRamp?FoldingExtension(door,ramp,rampFoot):RampExtension(ramp));
    }
    bool OnThreshold(glm::vec2 p)const{
        return !upper && std::abs(p.x)<rampClearance && p.y>=outerStop && p.y<=innerStop;
    }
    bool OnThreshold()const{return OnThreshold(feet);}
    bool OnRamp(glm::vec2 p)const{
        return !upper && (foldingRamp?door>=.999f:ramp>0) &&
               std::abs(p.x)<rampClearance && p.y>RampTip()-.38f && p.y<=innerStop+.06f;
    }
    bool OnRamp()const{return OnRamp(feet);}
    bool LeftGroundRamp()const{
        if(!FreeToFly() || Inside() || ring.aboard || CargoFloor(feet) || OnRamp())return false;
        // OnRamp extends a boot length past the toe and either side. That
        // margin prevents a shuffle at the edge from repeatedly reboarding.
        return glm::length(feet)>18.f || (ramp>=.999f && feet.y<outerStop &&
            (feet.y<edge || std::abs(feet.x)>=rampClearance));
    }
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
        return CanReachPad(grounded) && (!open || (!OnThreshold() && (!foldingRamp || !OnRamp())));
    }
    bool ToggleDoor(bool grounded){
        if(!CanToggleDoor(grounded))return false;
        open=!open;
        if(foldingRamp)rampEnabled=open;
        return true;
    }
    bool CanToggleRamp(bool grounded)const{
        return foldingRamp?CanToggleDoor(grounded):CanReachPad(grounded) && (!rampEnabled || !OnRamp());
    }
    bool ToggleRamp(bool grounded){
        if(foldingRamp)return ToggleDoor(grounded);
        if(!CanToggleRamp(grounded))return false;
        rampEnabled=!rampEnabled;
        return true;
    }
    void AnimateCrewTime(float seconds){
        seatTime=std::max(0.f,seatTime-seconds);
        gesture.Advance(seconds);
    }
    static void AdvanceAirlock(bool folding,bool open,bool extend,float& door,float& ramp,float seconds){
        if(folding){
            // One reversible stroke. The sliding stages can only leave the
            // door once it is down. Preserve leftover time across the hinge.
            const float travel=glm::clamp(door+ramp+(open?seconds:-seconds)*.85f,0.f,2.f);
            door=std::min(travel,1.f);
            ramp=travel-door;
        }else{
            door=glm::clamp(door+(open?seconds:-seconds)*.85f,0.f,1.f);
            ramp=glm::clamp(ramp+(extend?seconds:-seconds)*.85f,0.f,1.f);
        }
    }
    void Animate(float seconds){
        AnimateCrewTime(seconds);
        AdvanceAirlock(foldingRamp,open,rampEnabled,door,ramp,seconds);
    }
    bool SkyPost(glm::vec2 p)const{
        if(!grand)return false;
        const auto corner=glm::abs(p-glm::vec2(0,GrandDeck::origin))-glm::vec2(.86f);
        return glm::length(corner)<.5f;
    }
    bool CanStand(glm::vec2 p)const{
        if(grand && CruiseLevel()==4 && CruiseDeck::PassengerWall(p))return false;
        if(upper && intermediate){
            if(intermediate<=3 && SkyPost(p))return false;
            if(intermediate>=5 && (CruiseDeck::Stairs(p) || CruiseDeck::Stairs(feet)) &&
               std::abs(CruiseDeck::Surface(intermediate,p)-CruiseDeck::Surface(intermediate,feet))>.38f)return false;
            return CruiseDeck::Clear(intermediate,p);
        }
        if(upper)return !SkyPost(p) && (GrandSalon()?GrandDeck::CanStand(p):Wayfarer::CanStand(p,grand));
        float x=std::abs(p.x),z=p.y;
        if(Inside() && z>PilotSeat::rearClearance && z<3.f && x<.78f)return false;
        if(luxury && Inside() && z>innerStop)return LuxuryMesh::CanStand(p,luxury==2);
        if(ChairBlock(p) && z<3.f && x<1.65f+CrewWidth())return false;
        if(FixtureBlock(p,suitRadius))return false;
        if(carrier && z<outerStop && (CargoFloor(feet) || OnRamp())){
            // Keep shoulders inside the gate while crossing the hinge, and
            // let a grounded suit walk beyond the deployed toe to disembark.
            if(z<CargoDeck::rear+suitRadius)
                return loading && x<CargoDeck::rampWidth*.5f-suitRadius;
            if(z>CargoDeck::front-suitRadius)return x<CargoDeck::railX-CargoDeck::railHalf-suitRadius;
            return x<CargoDeck::halfWidth-suitRadius;
        }
        if(Inside()){
            if(z>2.18f || x>WalkLimit(z,p.x))return false;
            if(z>innerStop)return true;
        }else if(z>outerStop){
            // Permit walking around the nose and wings, never through them.
            if(z>6.9f || x>6.94f)return true;
            if(z>5.25f-1.12f*x && x>1.86f && (x>3.48f || z>3.3f))return true;
            if(z>innerStop)return false;
        }else if(z<-5.8f)return true;
        if(x>1.03f && x<3.42f+CrewWidth() && z>-5.8f)return false;
        if(z<outerStop)return true;
        return door>=.999f && (!foldingRamp || ramp>=.999f) && x<hatchClearance;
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
            return (!InTunnel(p.y) || std::abs(p.x)<=.61f) && CanStand(p) && CanStand((feet+p)*.5f);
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
        if(upper || std::abs(feet.x)>=rampClearance ||
           std::abs(move.y)<1e-6f || std::abs(move.x)>std::abs(move.y))return move;
        if(combat==CombatDeck::Layout::Interceptor && Inside() &&
           feet.y>=innerStop && feet.y<=.48f && std::abs(move.x)<.16f*std::abs(move.y)){
            // Follow the floor markings only for near-axial travel. Spend
            // movement on the turn and run the ordinary collision sweep.
            const float travel=glm::length(move);
            const float across=CombatDeck::InterceptorLane(feet.y+move.y)-feet.x;
            const glm::vec2 guided(glm::clamp(across,-travel,travel),move.y);
            return guided*(travel/glm::length(guided));
        }
        // In a linked cabin the helm opens onto two narrow rows of seats.
        // Slide along the end of a row before reaching the hatch bevel.
        const float aisle=(kite || ibex) && feet.x>0?
            (ibex?ibexArchive:kiteEquipment).x0-suitRadius:seatAisle+CrewWidth();
        if(enclosedBridge && chairs && (Inside() || InTunnel(feet.y)) &&
           std::abs(move.x)<.45f*std::abs(move.y) && std::abs(feet.x+move.x)>aisle-.03f){
            // A head-on impact kills forward velocity. Keep sidestepping
            // toward the aisle at walking pace until both shoulders clear.
            const float available=std::max(glm::length(move),.94f*glm::clamp(seconds,0.f,.1f));
            const float shift=glm::clamp(std::copysign(aisle-.03f,feet.x)-feet.x,-available,available);
            if(std::abs(feet.x)>=aisle)return {shift,0};
            return {shift,move.y};
        }
        if(door<.999f)return move;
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
        if(chairs && entering)limit=std::min(limit,aisle-.03f+.55f*std::max(0.f,innerStop-next));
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
        if(InTunnel(p.y) && std::abs(p.x)>.61f){
            // A remote latch can narrow the gate while someone is on it.
            // Allow recovery toward the centreline or back into the bay.
            if(!InTunnel(feet.y) || std::abs(p.x)>std::abs(feet.x) || p.y<feet.y)return false;
        }
        if(upper || feet.y< -5.8f || feet.y>innerStop || CanStand(feet))return CanStand(p);
        const bool inside=feet.y>sill;
        if((p.y>sill)!=inside)return false;
        if(CanStand(p))return true;
        if(door>=.999f && p.y==feet.y && std::abs(feet.x)<rampClearance)
            return std::abs(p.x)<std::abs(feet.x);
        return inside?p.y>feet.y:p.y<feet.y;
    }
    float Floor(glm::vec2 p,float ground)const{
        if(upper && intermediate)return CruiseDeck::Surface(intermediate,p);
        if(upper)return UpperFloor()+(GrandSalon()?GrandDeck::SpaHeight(p):grand?Wayfarer::Pool::Height(p):0.f);
        if(std::abs(p.x)<(luxury?3.75f:1.4f+CrewWidth()) && p.y>=sill && p.y<=3.1f)return deck;
        if(carrier && CargoFloor(p))return float(CargoDeck::Level({p.x,0,p.y}));
        if(std::abs(p.x)<rampHalfWidth && p.y>=RampTip() && p.y<sill)
            return glm::mix(rampFoot,deck,(p.y-edge)/(sill-edge));
        return ground;
    }
    using Sweep=std::function<glm::vec3(glm::vec3)>;
    float WalkingGravity(glm::vec3 acceleration,bool pack,bool inTransit,bool suited=true)const{
        const float gravity=std::max(0.f,-acceleration.y);
        if(gravity>=.04f || !suited || pack || inTransit || !FreeToFly() ||
           !MagneticBoots::LowGravity(glm::length(acceleration)))return gravity;
        const bool covered=CoveredDeck();
        if(!covered && !OnRamp() && !CargoFloor(feet))return gravity;
        const float floor=ring.aboard?0.f:Floor(feet,rampFoot);
        if(MagneticBoots::OnDeck(suit,floor,pack,true))return MagneticBoots::traction;
        return covered?MagneticBoots::Settle(suit.VerticalSpeed()):gravity;
    }
    float HeightLimit(glm::vec2 p)const{
        if(InTunnel(p.y))return Floor(p,rampFoot)+1.13f;
        if(upper && intermediate>=5 && CruiseDeck::Stairs(p))return CruiseDeck::levels[5].ceiling-1.15f;
        if(upper)return UpperCeiling()-1.15f;
        if(CargoFloor(p) && p.y<sill-.38f){
            // Clear the arch with the outer edge of the helmet, including
            // the short overlap before the suit centre crosses the jamb.
            if(p.y>CargoDeck::front-suitRadius && std::abs(p.x)<CargoDeck::archWidth+suitRadius)
                return CargoDeck::PassageCeiling(std::abs(p.x)+.18f)-.97f;
            return 5.44f;
        }
        return CameraCeiling(p.y,p.x)-.88f-.12f*glm::smoothstep(aisleHalfWidth-.24f,aisleHalfWidth,std::abs(p.x));
    }
    // Suit thrusters apply acceleration in the hull frame. Releasing
    // the controls preserves momentum until the suit meets a surface.
    SuitImpact::Contact Float(float seconds,glm::vec3 input,glm::vec3 look,bool run,const Sweep& constrain={},
                              glm::vec3 up={0,1,0},glm::vec3 acceleration={}){
        const float dt=glm::clamp(seconds,0.f,.1f);
        look=glm::length(look)>.001f?glm::normalize(look):glm::vec3(0,0,1);
        auto flat=glm::vec2(look.x,look.z);
        flat=glm::length(flat)>.001f?glm::normalize(flat):glm::vec2(0,1);
        const auto floor=[&](glm::vec2 delta){return Floor(feet+delta,rampFoot);};
        if(!suit.Airborne())suit.Advance(0,{},flat,false,0,0,floor);
        if(dt<=0)return {};
        SuitImpact::Contact impact;
        const auto drive=SuitPack::Direction(input,look,up);
        const auto initial=Velocity();
        auto speed=initial+drive*(run?5.f:2.5f)*dt;
        const auto limit=std::max(glm::length(initial),run?3.6f:1.6f);
        speed*=std::min(1.f,limit/std::max(.001f,glm::length(speed)));
        speed+=acceleration*dt;
        const auto travel=.5f*(initial+speed)*dt;
        const auto guided=GuideHatch({travel.x,travel.z},dt);
        if(enclosedBridge && (travel.x-guided.x)*speed.x>0)speed.x=0;
        glm::vec3 requested(guided.x,travel.y,guided.y);
        // An EVA suit can approach the dock above the low lintel. Redirect
        // the blocked part of a deliberate approach down the bevel. Keep
        // the sweep, travel budget and the player's view in the same frame.
        if(!floorDock && !upper && door>=.999f &&
           std::abs(feet.x)<hatchClearance && std::abs(feet.y-sill)<.38f+std::abs(requested.z) &&
           (feet.y-sill)*requested.z<0 && drive.z*requested.z>0 && input.y<=0){
            const auto limit=HeightLimit({feet.x,sill-.38f});
            if(suit.Height()>limit && requested.y>limit-suit.Height()){
                requested.y=-std::min(suit.Height()-limit,glm::length(glm::vec2(requested.y,requested.z)));
                requested.z=0;
                speed.y=std::min(0.f,speed.y);
            }
        }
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
        if((upper || InTunnel(next.y) || CargoFloor(next) || next.y>=sill-.38f) && y>HeightLimit(next)){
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
            if(std::abs(p.x)<(luxury?3.75f:1.4f+CrewWidth()) && p.y>=sill && p.y<=3.1f)return deck;
            return Floor(p,terrain(p));
        };
        const auto start=Pelvis();
        const float stroke=PoolStroke();
        const float depth=PoolDeck() && !suit.Airborne()?Wayfarer::Pool::Depth(feet):0.f;
        const float immersion=glm::mix(.40f*depth,1.f,stroke);
        auto delta=suit.Advance(seconds,input,forward,run && (depth==0 || stroke>.96f),localGravity,
                                immersion,floor,!thirdPerson,elevation);
        if(immersion>=.99f)
            suit.ConstrainHeight(upperDeck+Wayfarer::Pool::water-.21f+.017f*std::sin(gait));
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
        if(upper && intermediate>=5 && CruiseDeck::Stairs(feet))
            intermediate=feet.y<(CruiseDeck::top+CruiseDeck::bottom)*.5f?5:6;
        if(Inside() || CargoFloor(feet) || (OnRamp() && (InTunnel(feet.y) || feet.y>sill-.38f))){
            // Keep the crown of the helmet below the hatch and canted coves.
            const float limit=HeightLimit(feet);
            if(suit.Height()>limit){
                impact.Record(incoming.y,incoming);
                suit.ConstrainHeight(limit);
            }
        }
        gait=std::fmod(gait+glm::length(accepted)*4.f+stroke*seconds*1.17f,6.2831853f);
        return impact;
    }
    glm::vec3 Pelvis()const{
        if(inPortLift)return portPelvis;
        if(helmSeated || (GrandSalon() && !walking && !consolePilot))return HelmPelvis();
        if(amenities.Sleeping())return BedAnchor(suit.Size(),amenities.sleepSlot,amenities.rig);
        if(ring.riding || ring.aboard)return ring.Point(suit.Height());
        if(GrandSalon() && passenger>=0)return GrandDeck::Seat(passenger);
        return passenger>=0?PassengerSeats::Pelvis(passenger,upper,Escort()):glm::vec3(feet.x,suit.Height(),feet.y);
    }
    glm::dvec3 OccupantPosition()const{
        return walking || consolePilot || GrandSalon()?glm::dvec3(Pelvis()):glm::dvec3(0,0,helmsman);
    }
    glm::vec3 Eye()const{
        if(inPortLift)return portPelvis+portAxes[1]*suit.EyeOffset();
        if(helmSeated)return HelmEye();
        if(amenities.Sleeping())return Pelvis()+BedAxes()*Resting().RestEye(suit.Size(),BedSurface());
        if(ring.aboard || ring.riding)return Pelvis()+ring.Frame()[1]*suit.EyeOffset();
        if(passenger>=0){
            const auto facing=GrandSalon()?glm::vec3(std::sin(swivel),0,std::cos(swivel)):PassengerSeats::Facing(passenger,upper);
            const auto eye=.22f*facing+glm::vec3(0,.81f,0);
            return Pelvis()+glm::mix(ChairAnchor(),eye,suit.Size());
        }
        return Pelvis()+glm::vec3(0,glm::mix(suit.EyeOffset(),.47f,PoolStroke()),0);
    }
    // Initial framing in deck metres. The seat fixes the pivot, not the gaze.
    struct CrewView {
        glm::vec3 pivot,boom;
        bool spa=false;
    };
    bool BedView()const{return amenities.Sleeping() || (bedTransfer && seatTime>0);}
    CrewView CrewFraming()const{
        if(ring.aboard && BedView())
            return {Pelvis(),ring.BunkFrame(amenities.sleepSlot)*glm::vec3(-2.05f,.27f,.12f)};
        if(BedView()){
            return {BedCenter()+glm::vec3(0,1.06f,0),BedAxes()*glm::vec3(1.99f,1.34f,.18f)};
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
        if(amenities.Sleeping())return BedAxes()*glm::normalize(glm::vec3(1,.48f,0));
        if(!GrandSalon())return PassengerSeats::Facing(passenger,upper);
        if(passenger>=GrandDeck::officeSeats)return glm::normalize(GrandDeck::television-Eye());
        return {std::sin(swivel),0,std::cos(swivel)};
    }
    // Clip the short chase boom against the cabin lining and the aperture.
    // A fully obstructed boom falls back to the crew member's eye.
    glm::vec3 ChaseOffset(glm::vec3 forward,glm::vec3 start)const{
        const auto step=-forward*.075f;
        glm::vec3 p=start;
        for(int i=0;i<46;++i){
            auto next=p+step;
            if(carrier && !upper && next.z<sill && CargoFloor(feet) &&
               (!CanStand({next.x,next.z}) || next.y>HeightLimit({next.x,next.z})+.84f))break;
            if(InTunnel(next.z) && (std::abs(next.x)>.8f ||
               next.y>Floor({next.x,next.z},rampFoot)+1.9f))break;
            if(upper){
                if(next.y>UpperCeiling()-.2f || next.y<Floor({next.x,next.z},0)+.2f || !CanStand({next.x,next.z}))break;
            }else if(next.z>=sill-.2f && next.z<=3.1f){
                if(ChairBlock({next.x,next.z}))break;
                if(FixtureBlock({next.x,next.z},.14f))break;
                if(next.z>PilotSeat::origin.z-.63f && std::abs(next.x)<.60f && next.y<.89f)break;
                if(std::abs(next.z-sill)<.2f && (door<.999f || std::abs(next.x)>.79f))break;
                if(next.y>CameraCeiling(next.z,next.x) || next.y<deck+.14f || next.z>2.25f ||
                   (luxury?!LuxuryMesh::CanStand({next.x,next.z},luxury==2):std::abs(next.x)>WalkLimit(next.z,next.x)))break;
            }else if(next.y<Floor({next.x,next.z},rampFoot)+.25f)break;
            p=next;
        }
        return glm::length(p-start)<.68f?glm::vec3(0):p-start;
    }
};
