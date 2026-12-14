#pragma once
#include <glm/glm.hpp>

namespace CameraMotion
{
void Look(glm::vec3 &front, glm::vec3 &up, float yaw, float pitch, bool surfaceUpright);
void Roll(glm::vec3 &front, glm::vec3 &up, float radians);
void Carry(glm::dvec3 &position, glm::vec3 &front, glm::vec3 &up, const glm::dvec3 &oldCenter,
           const glm::dvec3 &newCenter, const glm::dmat3 &rotationDelta);

// Free flight shares Space with pause and Ctrl with keyboard shortcuts.
// Only the press that started a short tap may pause on release.
struct VerticalKeys {
    static constexpr double hold=.18;
    double rise=-1,descend=-1;
    bool pauseOnTap=false;
    void PressSpace(double now,bool canPause){
        rise=now;
        pauseOnTap=canPause && descend<0;
    }
    bool ReleaseSpace(double now){
        const bool pause=pauseOnTap && rise>=0 && now-rise<hold;
        rise=-1;
        pauseOnTap=false;
        return pause;
    }
    void PressControl(double now){
        if(descend<0)descend=now;
        pauseOnTap=false;
    }
    int Axis(double now)const{
        if(rise>=0 && descend>=0)return 0;
        return (rise>=0 && (!pauseOnTap || now-rise>=hold))-(descend>=0 && now-descend>=hold);
    }
};

// Keep a landed pose on the rotating body without feeding rounded world
// coordinates or rendered wave heights back into the next frame.
struct SurfaceAnchor {
    glm::dvec3 direction{0,0,1};
    double radiusAu=0;

    void Set(const glm::dmat3& rotation,const glm::dvec3& offset,const glm::vec3& front);
    void CaptureLook(const glm::dmat3& rotation,const glm::vec3& front);
    void Walk(const glm::dmat3& rotation,const glm::dvec3& displacement);
    void SetSurfaceRadius(double surfaceRadiusAu,double waterDepthMetres,double descentDeltaMetres=0);
    double DepthBelowWater() const;
    double DescentMetres() const {return descentMetres;}
    void Place(const glm::dmat3& rotation,const glm::dvec3& centre,
        glm::dvec3& position,glm::vec3& front,glm::vec3& up);

private:
    glm::dvec3 localFront{0,0,-1};
    glm::vec3 lastWorldFront{0,0,-1};
    double descentMetres=0;
};
} // namespace CameraMotion
