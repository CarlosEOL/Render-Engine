#pragma once
#include <array>
#include <functional>
#include <span>
#include <glm/glm.hpp>
#include "SuitPhysics.h"
#include "SuitRagdoll.h"
#include "Multiplayer.h"
#include "CameraOptics.h"
#include "ExplorerExhaust.h"
#include "FighterEffects.h"

class Astronaut {
public:
    bool Prepare();
    bool Begin(glm::vec3 localFront,glm::vec3 localUp,double water,double initialDepth,double radiusAu);
    void Jump(){if(swim<.5f && !limp && !recovering)physics.Jump();}
    bool Airborne() const {return Carried() || ((limp || recovering)?ragdoll.Airborne():physics.Airborne());}
    float Height() const {return Carried()?carryHeight:(limp || recovering)?ragdoll.Height():physics.Height();}
    bool Ragdoll() const {return limp;}
    bool Recovering() const {return recovering;}
    bool Carried() const {return carried!=0;}
    void SetRagdoll(bool enabled);
    // 0 = no passenger, 1 = back, 2 = shoulder. Attach uses planet-fixed axes
    // and velocity, with height in metres above the same datum as Step.
    void SetCarrying(unsigned style){carrying=limp?0:style;}
    void Attach(unsigned style,glm::mat3 axes,float height,glm::vec3 velocity={},glm::vec3 up={});
    void Detach();
    static void CarryPose(Multiplayer::Pose& passenger,const Multiplayer::Pose& carrier,unsigned style);
    bool SwimmingFully() const {return swim>=.99f;}
    void ConstrainVertical(double rejected,bool swimming){
        if(Carried() || std::abs(rejected)<1e-6)return;
        if(swimming){
            depth=std::max(0.,depth+rejected);
            if(vertical*rejected<0)vertical=0;
        }else{
            const float height=Height()-float(rejected);
            if(limp)ragdoll.ConstrainHeight(height);
            else physics.ConstrainHeight(height);
            if(rejected>0)cameraHeight=std::min(cameraHeight,height);
        }
    }
    void ConstrainMotion(glm::vec3 attempted,glm::vec3 accepted){
        auto local=[&](glm::vec3 v){return glm::vec2(glm::dot(v,basis[0]),glm::dot(v,basis[2]));};
        if(Carried())return;
        if(limp)ragdoll.ConstrainMotion(local(attempted),local(accepted));
        else physics.ConstrainMotion(local(attempted),local(accepted));
    }
    void Release();
    // Local tangent motion is integrated in metres and real seconds.
    glm::vec3 Step(glm::vec3 input,bool hurry,float seconds,glm::vec3 localFront,
                   glm::vec3 localUp,double water,float gravity,const std::function<float(glm::vec3)>& floor);
    using CameraSweep=std::function<double(glm::dvec3,glm::dvec3)>;
    glm::dvec3 Follow(glm::vec3& front,glm::vec3 up,const glm::mat3& frame,
                     double water,double descent,double anchorRadiusAu,float dt,const CameraSweep& sweep);
    void Draw(const glm::mat4& viewProjection,glm::vec3 light) const;
    void UpdateSuitResidue(float elapsedRealSeconds,bool full,float immersion,float splatter,float rain=0.f);
    void LightVisors(const glm::mat3& view,std::span<const CameraOptics::Flashlight> lights);
    bool HasModels()const{return active || !visitors.empty() || !ships.empty() || !rocks.empty() || parkedCount!=0 || !pulses.Empty();}
    void ClearVisitors(){
        visitors.clear();ships.clear();rocks.clear();pulses.Clear();
        for(auto& mesh:vehicleMeshes)mesh.count=0;
        parkedCount=0;
    }
    void AddVehicle(int index,const glm::mat4& cameraRelativeMetres,float wear=0,float health=1);
    glm::mat4 HoldPickup(int model);
    glm::vec3 HoldAnimal();
    void StrikePose(float phase,bool heavy);
    SuitInventory inventory;
    void ShowInventory(){if(active)AddWorn(inventory,root,pose,helmetView);}
    void AddRock(int material,glm::vec3 relative,glm::mat3 axes,float radius);
    void ExtractBeam(glm::vec3 origin,glm::mat3 axes,glm::vec3 end,bool industrial,float age);
    void AddPulse(glm::vec3 origin,glm::mat3 axes,glm::vec3 endpoint,float age,bool hit);
    void AddVisitor(const Multiplayer::Pose& visitor,glm::vec3 relative,bool self=false,
                    glm::vec3 thrust={0,0,1},float density=0,float groundDistance=1.e6f,float cargoRamp=0,
                    glm::vec4 sticks={},bool holographic=false,float platformOffset=0);
    bool ShipFootprint(glm::vec3 delta,float radius)const;
    void Export(Multiplayer::Pose& target)const;
    float Speed() const;
    std::array<glm::vec3,2> Soles() const;
    static void BindShadows(unsigned shader,const Astronaut* player);
    const char* Activity() const;
    bool active=false,firstPerson=false,headlamp=false;
    float range=4.1f;
    double depth=0;
    int TriangleCount() const {return closeModel.joints.back()/3;}
private:
    struct Guest {glm::mat4 transform;SuitPhysics::Pose joints;bool headlamp=false;glm::vec4 visorLight{};};
    glm::vec4 visorLight{};
    // Exposure at boots, thighs, chest and helmet, from bottom to top.
    glm::vec4 suitBlood{},suitWater{};
    std::vector<Guest> visitors;
    struct Ship {
        glm::mat4 transform;
        glm::vec3 radial;
        float throttle,hatch,rampFoot;
        glm::vec3 thrust;
        float density,groundDistance;
        bool fighter,carrier;
        float cargoRamp;
        unsigned variant;
        glm::vec4 sticks;
        bool holographic;
        float platformOffset;
    };
    struct Rock {glm::mat4 transform;int material;float radius;};
    std::vector<Rock> rocks;
    std::vector<Ship> ships;
    void AddWorn(const SuitInventory& items,const glm::mat4& transform,const SuitPhysics::Pose& bones,bool helmet=false);
    static constexpr unsigned MaxParked=(Multiplayer::VehiclesPerPlayer+1+SuitInventory::count)*Multiplayer::MaxPlayers;
    struct VehicleInstance {
        glm::mat4 transform;
        float wear,damage;
    };
    struct Bounds {
        glm::vec3 center,extent;
        static Bounds Fit(std::span<const AstronautMesh::Vertex> vertices);
    };
    struct VehicleMesh {
        unsigned vao=0,vbo=0;
        int nearCount=0,farCount=0;
        Bounds bounds{};
        std::array<VehicleInstance,MaxParked> instances{};
        unsigned count=0;
    };
    std::vector<VehicleMesh> vehicleMeshes;
    unsigned parkedCount=0;
    ExplorerExhaust exhaust;
    FighterEffects pulses;
    struct ModelRanges {
        std::array<int,AstronautMesh::JointCount+1> joints{};
        std::array<Bounds,AstronautMesh::JointCount> bounds{};
        struct Hull {
            int shipStart=0,doors=0,ramp=0,shipEnd=0,cargoEnd=0;
            Bounds fixedBounds{};
        } explorer,fighter,carrier;
        std::array<Hull,4> variants{};
        struct Deposit {int start,count; Bounds bounds;};
        std::array<Deposit,3> deposits{};
        int platform=0,console=0,leftGrip=0,rightGrip=0,gripEnd=0;
    } closeModel,farModel;
    unsigned vao=0,vbo=0,ebo=0,program=0,weaveMap=0;
    SuitPhysics physics;
    SuitRagdoll ragdoll;
    bool limp=false,recovering=false,priorFirstPerson=false;
    unsigned carried=0,carrying=0;
    glm::mat3 carryAxes{1};
    glm::vec3 carryVelocity{};
    float carryHeight=0;
    SuitPhysics::Pose pose{};
    glm::mat3 basis{1};
    glm::vec3 upAxis{0,1,0};
    double datumAu=0;
    glm::mat4 root{1};
    float boomFraction=1;
    bool helmetView=false;
    float phase=0,effort=0,sprint=0,swim=0,vertical=0,cameraHeight=0;
};
