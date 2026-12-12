#pragma once
#include <array>
#include <glm/glm.hpp>
#include "SuitPhysics.h"

class Astronaut {
public:
    bool Begin(glm::vec3 localFront,glm::vec3 localUp,double water,double initialDepth,double radiusAu);
    void Jump(){if(swim<.5f)physics.Jump();}
    bool Airborne() const {return physics.Airborne();}
    void Release();
    // Local tangent motion is integrated in metres and real seconds.
    glm::vec3 Step(glm::vec3 input,bool hurry,float seconds,glm::vec3 localFront,
                   glm::vec3 localUp,double water,float gravity,const std::function<float(glm::vec3)>& floor);
    glm::dvec3 Follow(glm::vec3& front,glm::vec3 up,const glm::mat3& frame,
                     double water,double descent,double anchorRadiusAu);
    void Draw(const glm::mat4& viewProjection,glm::vec3 light) const;
    float Speed() const;
    std::array<glm::vec3,2> Soles() const;
    static void BindShadows(unsigned shader,const Astronaut* player);
    const char* Activity() const;
    bool active=false;
    float range=4.1f;
    double depth=0;
    int TriangleCount() const {return starts.back()/3;}
private:
    bool Upload();
    unsigned vao=0,vbo=0,program=0;
    std::array<int,AstronautMesh::JointCount+1> starts{};
    SuitPhysics physics;
    SuitPhysics::Pose pose{};
    glm::mat3 basis{1};
    glm::vec3 upAxis{0,1,0};
    double datumAu=0;
    glm::mat4 root{1};
    float phase=0,effort=0,sprint=0,swim=0,vertical=0,cameraHeight=0;
};
