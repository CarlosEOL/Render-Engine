#pragma once
#include <array>
#include <glm/glm.hpp>
#include "SuitPhysics.h"
#include "Multiplayer.h"
#include "CameraOptics.h"

class Astronaut {
public:
    bool Prepare();
    bool Begin(glm::vec3 localFront,glm::vec3 localUp,double water,double initialDepth,double radiusAu);
    void Jump(){if(swim<.5f)physics.Jump();}
    bool Airborne() const {return physics.Airborne();}
    float Height() const {return physics.Height();}
    bool SwimmingFully() const {return swim>=.99f;}
    void ConstrainVertical(double rejected,bool swimming){
        if(std::abs(rejected)<1e-6)return;
        if(swimming){
            depth=std::max(0.,depth+rejected);
            if(vertical*rejected<0)vertical=0;
        }else{
            physics.ConstrainHeight(physics.Height()-float(rejected));
            if(rejected>0)cameraHeight=std::min(cameraHeight,physics.Height());
        }
    }
    void ConstrainMotion(glm::vec3 attempted,glm::vec3 accepted){
        auto local=[&](glm::vec3 v){return glm::vec2(glm::dot(v,basis[0]),glm::dot(v,basis[2]));};
        physics.ConstrainMotion(local(attempted),local(accepted));
    }
    void Release();
    // Local tangent motion is integrated in metres and real seconds.
    glm::vec3 Step(glm::vec3 input,bool hurry,float seconds,glm::vec3 localFront,
                   glm::vec3 localUp,double water,float gravity,const std::function<float(glm::vec3)>& floor);
    glm::dvec3 Follow(glm::vec3& front,glm::vec3 up,const glm::mat3& frame,
                     double water,double descent,double anchorRadiusAu);
    void Draw(const glm::mat4& viewProjection,glm::vec3 light) const;
    void LightVisors(const glm::mat3& view,std::span<const CameraOptics::Flashlight> lights);
    bool HasModels()const{return active || !visitors.empty() || !ships.empty();}
    void ClearVisitors(){visitors.clear();ships.clear();}
    void AddVisitor(const Multiplayer::Pose& visitor,glm::vec3 relative,bool self=false);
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
    std::vector<Guest> visitors;
    struct Ship {glm::mat4 transform;glm::vec3 radial;float throttle,hatch,rampFoot;};
    std::vector<Ship> ships;
    struct ModelRanges {
        std::array<int,AstronautMesh::JointCount+1> joints{};
        struct Bounds { glm::vec3 center,extent; };
        std::array<Bounds,AstronautMesh::JointCount> bounds{};
        int shipStart=0,doors=0,ramp=0,shipEnd=0;
    } closeModel,farModel;
    unsigned vao=0,vbo=0,ebo=0,program=0,weaveMap=0;
    SuitPhysics physics;
    SuitPhysics::Pose pose{};
    glm::mat3 basis{1};
    glm::vec3 upAxis{0,1,0};
    double datumAu=0;
    glm::mat4 root{1};
    float phase=0,effort=0,sprint=0,swim=0,vertical=0,cameraHeight=0;
};
