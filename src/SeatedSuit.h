#pragma once
#include "SuitPhysics.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

namespace SeatedSuit {
// Relative to the deck beneath the pan centre. Work in the suit's +Z-forward
// bind frame, then face the aisle on either side of the Explorer cabin.
inline SuitPhysics::Pose Pose(float side,bool upper=false,float seated=1.f){
    using namespace AstronautMesh;
    using glm::mat4;
    using glm::vec3;
    constexpr vec3 right(1,0,0), up(0,1,0);
    const vec3 forward=upper?vec3(0,0,1):vec3(side>0 ? -1.f : 1.f,0,0);
    const mat4 seat(glm::mat3(glm::cross(up,forward),up,forward));
    auto shift=[](vec3 delta){return glm::translate(mat4(1),delta);};

    // Allow for the pressure pack behind the wearer and the thickness of
    // the suit on the 48 cm cushion. Keep the soles level on the deck.
    constexpr float hipHeight=.601f, shin=.36f, sole=.13f, thigh=.42f;
    const float thighPitch=-std::acos((hipHeight-shin-sole)/thigh)*seated;
    const mat4 torso=glm::translate(seat,vec3(0,hipHeight-.91f,.055f));
    SuitPhysics::Pose bones;
    bones[Body]=torso;
    constexpr vec3 neck(0,1.59f,0);
    bones[Head]=glm::rotate(glm::translate(torso,neck),.055f,right)*shift(-neck);
    for(int i=0;i<2;++i){
        const float s=i ? -1.f : 1.f;
        const vec3 hip(.145f*s,.91f,0), knee(.145f*s,.49f,0), ankle(.145f*s,.13f,0);
        const mat4 leg=glm::rotate(glm::translate(torso,hip),thighPitch,right)*shift(-hip);
        const mat4 calf=glm::rotate(glm::translate(leg,knee),-thighPitch,right)*shift(-knee);
        bones[ThighX+2*i]=leg;
        bones[ShinX+2*i]=calf;
        bones[BootX+i]=glm::rotate(glm::translate(calf,ankle),s*.088f,up)*shift(-ankle);

        // Bring the elbows forward along the armrests, then turn the gloves
        // inward over the knees. Rotate about each mesh's actual seam.
        const vec3 shoulder(.29f*s,1.48f,0), elbow(.34f*s,1.16f,0);
        const mat4 arm=glm::rotate(glm::translate(torso,shoulder),-.31f,right)*shift(-shoulder);
        const mat4 atElbow=glm::rotate(glm::translate(arm,elbow),.31f,right);
        bones[ArmX+2*i]=arm;
        bones[ForearmX+2*i]=glm::rotate(glm::rotate(atElbow,-s*.58f,up),-1.12f,right)*shift(-elbow);
    }
    return bones;
}
} // namespace SeatedSuit
