#pragma once
#include "AstronautMesh.h"
#include "SuitImpact.h"
#include <array>
#include <functional>

// Metres in a planet-fixed tangent frame. Horizontal positions are relative
// to the explorer, vertical positions are elevations above the planet datum.
class SuitPhysics {
public:
    using Floor=std::function<float(glm::vec2)>;
    using Pose=std::array<glm::mat4,AstronautMesh::JointCount>;
    AstronautMesh::Style style=AstronautMesh::Style::Man;
    float strideScale=1.f;
    float adultScale=1.f;
    float Size()const{
        return style==AstronautMesh::Style::Man || style==AstronautMesh::Style::Woman?
            adultScale:AstronautMesh::Scale(style);
    }
    // The physics root rises and falls during a step or crouch. Keep the
    // loaded sole at its actual floor elevation while scaling the skeleton.
    float FootAnchor()const{
        if(!initialized || airborne || Size()==1.f || AstronautMesh::Scale(style)<1.f)return -.91f;
        if(feet[0].planted!=feet[1].planted)return feet[feet[1].planted?1:0].height-pelvis;
        return glm::min(feet[0].height,feet[1].height)-pelvis;
    }
    float EyeOffset(float support=1.f)const{
        return .78f*adultScale+FootAnchor()*support*(1.f-adultScale);
    }
    // Set the requested ground stance before Advance. Height already includes
    // the suspension response. StanceDrop is for independent camera rigs.
    void SetMovement(const Appearance::Look& look,bool crouch,bool sneak);
    void KeepHeadingForStep(){keepHeading=true;}
    float StanceDrop()const{return .25f*stance.x+.115f*stance.y;}
    float StanceSpeed()const{return targetStance.x>0?.55f:targetStance.y>0?.70f:1.f;}
    static void SizePose(Pose& pose,AstronautMesh::Style style,glm::vec3 anchor,
                         const Appearance::Look& look={});
    struct Foot {
        glm::vec2 offset{},forward{0,1};
        glm::vec3 normal{0,1,0};
        float height=0;
        bool planted=false;
    };
    // forward is the view's horizontal direction, input is right/forward.
    // In first person the gaze also guides the stance. Elevation is in radians.
    glm::vec2 Advance(float seconds,glm::vec2 input,glm::vec2 forward,bool run,
                      float gravity,float immersion,const Floor& floor,
                      bool firstPerson=false,float elevation=0);
    void Jump();
    Pose Bones(float swim,float phase,float effort,float divePitch) const;
    static Pose EvaPose(float thrust=0);
    static void AimHead(Pose& pose,glm::vec3 look);
    static constexpr float helmetPitch=glm::radians(4.f);
    static constexpr glm::vec3 helmetCenter{0,1.755f,0};
    static void TrackHead(Pose& pose,glm::vec3 look,bool helmeted);
    // Apply the seal constraint without overriding a passive animation's gaze.
    static void SeatHelmet(Pose& pose){TrackHead(pose,glm::vec3(pose[AstronautMesh::Head][2]),true);}
    const Foot& Boot(int side) const {return feet[side];}
    // Per-step events are reset once per Advance, outside the 120 Hz substeps.
    int Footfall() const {return footfall;}
    const SuitImpact::Contact& Impact() const {return contact;}
    bool RunningStep() const {return runningStep;}
    void SetDescent(float density,bool enabled){airDensity=density;packEnabled=enabled;}
    float BrakeOutput() const {return brakeOutput;}
    double BrakeDeltaV() const {return brakeDeltaV;}
    bool Airborne() const {return airborne;}
    // A moving support translates both stance contacts and the swing origin.
    // Takeoff offsets are already relative to the pelvis.
    void TranslateSupport(float dy){
        pelvis+=dy;
        for(auto& boot:feet)boot.height+=dy;
        liftOff.height+=dy;
        pushOff.height+=dy;
    }
    // Opposing ramps differ by half a turn. Keep stance and swing contacts
    // fixed in space when switching the local frame in the middle of a step.
    void ReorientDeck(glm::mat2 rotation,float dy){
        heading=rotation*heading;
        velocity=rotation*velocity;
        auto rotate=[rotation](Foot& foot){
            foot.offset=rotation*foot.offset;
            foot.forward=rotation*foot.forward;
            const auto n=rotation*glm::vec2(foot.normal.x,foot.normal.z);
            foot.normal.x=n.x;
            foot.normal.z=n.y;
        };
        for(auto& foot:feet)rotate(foot);
        for(auto& foot:takeoff)rotate(foot);
        rotate(liftOff);
        rotate(pushOff);
        TranslateSupport(dy);
    }
    void ReverseDeck(float dy){ReorientDeck(glm::mat2(-1.f),dy);}
    bool Stepping()const{
        return jumpRequested || airborne || swing>=0 || glm::length(velocity)>.001f ||
               glm::length(targetStance-stance)>.001f || std::abs(verticalSpeed)>.001f;
    }
    float Height() const {return pelvis;}
    void ConstrainHeight(float acceptedHeight){
        if((pelvis-acceptedHeight)*verticalSpeed>0)verticalSpeed=0;
        pelvis=acceptedHeight;
    }
    // Transfer the actual momentum and pose from a freely moving cabin
    // occupant to the gait solver. Gravity can resume midair at any time.
    void SetAirborneMotion(float height,glm::vec3 speed){
        contact={};
        if(!airborne){
            swing=-1;
            lead=next;
            flightTime=0;
            flightDrop=StanceDrop();
            for(int i=0;i<2;++i){
                feet[i].planted=false;
                takeoff[i]=feet[i];
                takeoff[i].height-=pelvis;
            }
            airborne=true;
        }
        for(auto& foot:feet)foot.height+=height-pelvis;
        pelvis=height;
        velocity={speed.x,speed.z};
        verticalSpeed=speed.y;
        jumpRequested=false;
    }
    float VerticalSpeed() const {return verticalSpeed;}
    glm::vec2 Velocity() const {return velocity;}
    glm::vec2 Facing() const {return heading;}
    // Advance already moved the planted feet relative to the proposed
    // pelvis. Undo rejected travel and remove only speed into the wall.
    void ConstrainMotion(glm::vec2 attempted,glm::vec2 accepted){
        const auto blocked=attempted-accepted;
        const float distance=glm::length(blocked);
        if(distance<1e-6f)return;
        const auto normal=blocked/distance;
        velocity-=normal*glm::max(0.f,glm::dot(normal,velocity));
        if(!airborne){
            for(auto& foot:feet)if(foot.planted)foot.offset+=blocked;
            if(swing>=0){
                liftOff.offset+=blocked;
                pushOff.offset+=blocked;
            }
        }
    }
private:
    struct Movement {
        float step=1,lift=1,swing=1,sway=1;
        float lean=0,spread=0,elbow=0,track=0;
        bool civilian=false,runway=false;
    };
    Movement movement;
    glm::vec2 stance{},targetStance{}; // crouch, sneak
    float flightDrop=0;
    struct Motor {
        float angle=0,rate=0;
        void Drive(float target,float acceleration,float frequency,float dt);
    };
    static Foot Probe(glm::vec2 offset,glm::vec2 forward,const Floor& floor);
    Foot LoadedFoot(Foot contact) const;
    void Integrate(float dt,glm::vec2 desired,bool run,float gravity,float immersion,const Floor& floor,
                   glm::vec2 forward,bool firstPerson,float elevation);
    void FaceView(float dt,glm::vec2 forward,float elevation,bool moving);
    void Gait(float dt,float gravity,float run,float speed,const Floor& floor,bool firstPerson);
    static float LegHeight(const glm::mat4& body,int i,const Foot& foot);
    float SupportHeight(const glm::mat4& body) const;
    glm::mat4 BodyAxes(float weight,bool pelvisFrame=false) const;
    void Balance(float dt,float gravity,glm::vec2 acceleration,float run,float speed,float immersion);
    Foot feet[2],liftOff,pushOff,takeoff[2];
    SuitImpact::Contact contact;
    int footfall=-1;
    bool runningStep=false,packEnabled=false;
    float airDensity=0,brakeOutput=0;
    double brakeDeltaV=0;
    int swing=-1,next=0,lead=0;
    float stride=0,duration=0,clearance=0,flightTime=0;
    // Fraction of a step spent on the supporting foot, then heel recovery.
    float supportEnd=1;
    glm::vec2 heading{0,1},velocity{};
    bool keepHeading=false;
    float pelvis=0,verticalSpeed=0,impact=0;
    bool initialized=false,airborne=false,jumpRequested=false;
    Motor pitch,roll,twist,neck,shoulders[2],elbows[2],spread,hipShift,hipTurn,hipTilt;
    float runwayWeight=0;
    Motor lookYaw,lookPitch;
    bool pivoting=false;
    float breath=0;
};
