#pragma once
#include "SuitPhysics.h"
#include "PassengerSeats.h"
#include "CargoDeck.h"
#include "LuxuryLayout.h"
#include "WayfarerLayout.h"
#include <algorithm>
#include <cmath>

// Door, deck and ramp use the same metre coordinates as the hull. The
// player's feet stay in this frame, even while the parent ship is moving.
struct ExplorerCabin {
    static constexpr float sill=-4.8f, deck=-1.05f, edge=-10.8f, halfDoor=.94f;
    static constexpr float belly=2.25f, helmsman=1.85f, rampHalfWidth=1.05f;
    static constexpr float hatchClearance=halfDoor-.23f, outerStop=sill-.33f, innerStop=sill+.32f;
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
    static float LeafOffset(int leaf,float opening){
        const float travel=halfDoor+.02f-(leaf%2)*leafPitch;
        return (leaf<2?-travel:travel)*glm::smoothstep(0.f,1.f,opening);
    }
    // Front of the fixed jamb keypad, in the ship's local frame.
    static glm::vec3 HatchPad(float side,bool inside){
        return inside?glm::vec3(1.075f*side,.29f,-4.59f):glm::vec3(1.315f*side,-.155f,-5.025f);
    }
    glm::vec2 feet{0,-14};
    SuitPhysics suit;
    float door=0, gait=0, rampFoot=-belly;
    bool walking=false,open=false,thirdPerson=false,gravity=true;
    unsigned luxury=0;
    bool chairs=false,carrier=false,loading=false;
    int passenger=-1,pendingSeat=-1;
    bool upper=false;
    static constexpr float upperDeck=8.20f,upperCeiling=11.65f;
    float liftTime=0;
    bool AtLift()const{
        return carrier && walking && passenger<0 && pendingSeat<0 &&
               std::abs(feet.x)<.82f && std::abs(feet.y+2.5f)<.85f;
    }
    bool CallLift(){
        if(liftTime>0 || !AtLift())return false;
        thirdPerson=false;
        liftTime=2.8f;
        seatTime=0;
        feet={0,-2.5f};
        return true;
    }
    float LiftFloor()const{
        if(liftTime<=0)return upper?upperDeck:deck;
        const float t=glm::smoothstep(0.f,2.8f,liftTime);
        return glm::mix(deck,upperDeck,upper?t:1.f-t);
    }
    void RideLift(float dt){
        if(liftTime<=0)return;
        liftTime=std::max(0.f,liftTime-dt);
        if(liftTime==0)upper=!upper;
        suit={};
        suit.Advance(0,{},glm::vec2(0,1),false,9.81f,0,[&](glm::vec2){return LiftFloor();});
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
        const auto stride=suit.Velocity();
        return {stride.x,suit.VerticalSpeed(),stride.y};
    }
    // Eye positions stay relative to the moving hull during seat transfers.
    float seatTime=0;
    glm::vec3 seatStart{},seatLook{};
    void Transfer(glm::vec3 eye,glm::vec3 look){
        seatTime=.55f;
        seatStart=eye;
        seatLook=look;
    }
    void BlendSeat(glm::vec3& eye,glm::vec3& look)const{
        if(seatTime<=0)return;
        const float t=glm::smoothstep(0.f,.55f,seatTime);
        eye=glm::mix(eye,seatStart,t);
        eye.y-=.09f*4*t*(1-t);
        auto direction=glm::mix(look,seatLook,t);
        if(glm::dot(direction,direction)>.001f)look=glm::normalize(direction);
    }

    bool Inside()const{return upper || (feet.y>sill && feet.y<3 && std::abs(feet.x)<(luxury?3.75f:1.65f));}
    bool AtControls()const{return !upper && Inside() && feet.y>1.1f;}
    bool AtDoor()const{return !upper && std::abs(feet.x)<2.8f && feet.y>=-15 && feet.y<-2;}
    bool OnRamp()const{return !upper && door>0 && std::abs(feet.x)<rampClearance && feet.y>edge-.38f && feet.y<=innerStop+.06f;}
    bool SteppedOffRamp(bool grounded)const{
        if(upper || CargoFloor(feet))return false;
        // The closing interlock includes a margin for the suit. Support
        // ends at the actual edge of the deck, including either side.
        return !grounded && walking && open && door>=.999f && feet.y<sill &&
               (feet.y<edge || std::abs(feet.x)>=rampHalfWidth);
    }
    bool CanToggleDoor(bool grounded)const{
        return walking && AtDoor() && !OnRamp() && (grounded || Inside());
    }
    bool ToggleDoor(bool grounded){
        if(!CanToggleDoor(grounded))return false;
        open=!open;
        return true;
    }
    void Animate(float seconds){
        seatTime=std::max(0.f,seatTime-seconds);
        door=glm::clamp(door+(open?seconds:-seconds)*.85f,0.f,1.f);
    }
    bool CanStand(glm::vec2 p)const{
        if(upper)return Wayfarer::CanStand(p);
        float x=std::abs(p.x),z=p.y;
        if(luxury && Inside() && z>innerStop)return LuxuryMesh::CanStand(p,luxury==2);
        if(ChairBlock(p) && z<3.f && x<1.65f)return false;
        if(carrier && z<edge+.2f && (CargoFloor(feet) || OnRamp())){
            if(z<CargoDeck::rear-CargoDeck::rampLength)return loading;
            return CargoFloor(p) && x<CargoDeck::halfWidth-.38f;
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
        if(upper || feet.y< -5.8f || feet.y>innerStop || CanStand(feet))return CanStand(p);
        const bool inside=feet.y>sill;
        if((p.y>sill)!=inside)return false;
        if(CanStand(p))return true;
        if(door>=.999f && p.y==feet.y && std::abs(feet.x)<rampClearance)
            return std::abs(p.x)<std::abs(feet.x);
        return inside?p.y>feet.y:p.y<feet.y;
    }
    float Floor(glm::vec2 p,float ground)const{
        if(upper)return upperDeck;
        if(std::abs(p.x)<(luxury?3.75f:1.4f) && p.y>=sill && p.y<=3.1f)return deck;
        if(door>=.999f && std::abs(p.x)<rampHalfWidth && p.y>=edge && p.y<sill)
            return glm::mix(rampFoot,deck,(p.y-edge)/(sill-edge));
        if(CargoFloor(p))return float(CargoDeck::Level({p.x,0,p.y}));
        return ground;
    }
    using Sweep=std::function<glm::vec3(glm::vec3)>;
    float HeightLimit(glm::vec2 p)const{
        if(upper)return upperCeiling-1.15f;
        return CameraCeiling(p.y)-.88f-.12f*glm::smoothstep(.96f,aisleHalfWidth,std::abs(p.x));
    }
    // Suit thrusters apply acceleration in the hull frame. Releasing
    // the controls preserves momentum until the suit meets a surface.
    void Float(float seconds,glm::vec3 input,glm::vec3 look,bool run,const Sweep& constrain={}){
        const float dt=glm::clamp(seconds,0.f,.1f);
        const glm::vec3 up(0,1,0);
        look=glm::length(look)>.001f?glm::normalize(look):glm::vec3(0,0,1);
        auto flat=glm::vec2(look.x,look.z);
        flat=glm::length(flat)>.001f?glm::normalize(flat):glm::vec2(0,1);
        const glm::vec3 right(-flat.y,0,flat.x);
        const auto floor=[&](glm::vec2 delta){return Floor(feet+delta,rampFoot);};
        if(!suit.Airborne())suit.Advance(0,{},flat,false,0,0,floor);
        if(dt<=0)return;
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
        if(!clear({feet.x+motion.x,feet.y}))motion.x=speed.x=0;
        if(!clear({feet.x+motion.x,feet.y+motion.z}))motion.z=speed.z=0;
        const auto next=feet+glm::vec2(motion.x,motion.z);
        const float bottom=Floor(next,rampFoot)+.88f;
        float y=height+motion.y;
        if(y<bottom){y=bottom;speed.y=std::max(0.f,speed.y);}
        if((upper || next.y>=sill-.38f) && y>HeightLimit(next)){
            y=HeightLimit(next);
            speed.y=std::min(0.f,speed.y);
        }
        // Retain the usual joint and gaze animation. The free-flight
        // solver owns translation, including momentum at gravity restore.
        suit.SetAirborneMotion(height,initial);
        suit.Advance(dt,{},flat,false,0,0,floor,!thirdPerson,std::asin(glm::clamp(look.y,-1.f,1.f)));
        suit.SetAirborneMotion(y,speed);
        feet=next;
    }
    template<class Terrain>
    void Walk(float seconds,glm::vec2 input,glm::vec2 forward,bool run,float localGravity,Terrain terrain,
              const Sweep& constrain={},float elevation=0){
        auto floor=[&](glm::vec2 delta){
            auto p=feet+delta;
            if(upper)return upperDeck;
            if(std::abs(p.x)<(luxury?3.75f:1.4f) && p.y>=sill && p.y<=3.1f)return deck;
            return Floor(p,terrain(p));
        };
        const auto start=Pelvis();
        auto delta=suit.Advance(seconds,input,forward,run,localGravity,0,floor,!thirdPerson,elevation);
        auto accepted=GuideHatch(delta,seconds);
        if(seconds>0 && constrain){
            const auto move=constrain({accepted.x,suit.Height()-start.y,accepted.y});
            accepted={move.x,move.z};
            const float height=start.y+move.y;
            if(std::abs(height-suit.Height())>1e-6f)suit.ConstrainHeight(height);
        }
        // Retest the local hull after sliding along outside obstacles.
        if(!HatchStep({feet.x+accepted.x,feet.y}))accepted.x=0;
        if(!HatchStep({feet.x+accepted.x,feet.y+accepted.y}))accepted.y=0;
        suit.ConstrainMotion(delta,accepted);
        feet+=accepted;
        if(Inside() || (OnRamp() && feet.y>sill-.38f)){
            // Keep the crown of the helmet below the hatch and canted coves.
            const float limit=HeightLimit(feet);
            if(suit.Height()>limit)suit.ConstrainHeight(limit);
        }
        gait=std::fmod(gait+glm::length(accepted)*4.f,6.2831853f);
    }
    glm::vec3 Pelvis()const{return passenger>=0?PassengerSeats::Pelvis(passenger,upper):glm::vec3(feet.x,suit.Height(),feet.y);}
    glm::vec3 Eye()const{
        if(passenger>=0)return Pelvis()+.22f*PassengerSeats::Facing(passenger,upper)+glm::vec3(0,.81f,0);
        return Pelvis()+glm::vec3(0,.78f,0);
    }
    // Clip the short chase boom against the cabin lining and the aperture.
    // A fully obstructed boom falls back to the crew member's eye.
    glm::vec3 ChaseOffset(glm::vec3 forward)const{
        const auto start=Eye();
        const auto step=-forward*.075f;
        glm::vec3 p=start;
        for(int i=0;i<46;++i){
            auto next=p+step;
            if(upper){
                if(next.y>upperCeiling-.2f || next.y<upperDeck+.2f || !Wayfarer::CanStand({next.x,next.z}))break;
            }else if(next.z>=sill-.2f && next.z<=3.1f){
                if(ChairBlock({next.x,next.z}))break;
                if(std::abs(next.z-sill)<.2f && (door<.999f || std::abs(next.x)>.79f))break;
                if(next.y>CameraCeiling(next.z) || next.y<deck+.14f || next.z>2.25f ||
                   (luxury?!LuxuryMesh::CanStand({next.x,next.z},luxury==2):std::abs(next.x)>WalkLimit(next.z)))break;
            }else if(next.y<Floor({next.x,next.z},rampFoot)+.25f)break;
            p=next;
        }
        return glm::length(p-start)<.68f?glm::vec3(0):p-start;
    }
};
