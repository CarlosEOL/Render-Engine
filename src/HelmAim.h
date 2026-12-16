#pragma once
#include <glm/glm.hpp>
#include <cmath>

// The F interaction view is local to the cockpit. Cursor movement and
// camera movement must never feed the ship's flight controller.
struct HelmAim {
    glm::vec3 front{0,0,1};

    static glm::vec3 Ray(glm::vec3 look,glm::vec3 up,glm::vec2 cursor,glm::vec2 size,float fov){
        if(size.x<=0 || size.y<=0)return look;
        auto right=glm::cross(look,up);
        if(glm::dot(right,right)<1e-8f)return look;
        right=glm::normalize(right);
        const auto p=(cursor-size*.5f)*(2.f*std::tan(glm::radians(fov*.5f))/size.y);
        return glm::normalize(look+right*p.x-glm::cross(right,look)*p.y);
    }

    void Move(glm::vec2& cursor,glm::vec2 delta,glm::vec2 size,float fov,bool look,bool dragging){
        if(size.x<=0 || size.y<=0)return;
        if(!look || dragging){
            const auto wanted=cursor+delta;
            cursor=glm::clamp(wanted,glm::vec2(0),size);
            // Only excess motion past an edge pans the view. Resting a
            // pointer there or dragging a control must not cause drift.
            delta=wanted-cursor;
            if(dragging || delta==glm::vec2(0))return;
        }
        const float scale=2.f*std::tan(glm::radians(.5f*fov))/size.y;
        const float yaw=std::atan2(front.x,front.z)-delta.x*scale;
        const float pitch=glm::clamp(std::asin(glm::clamp(front.y,-1.f,1.f))-delta.y*scale,
                                     -glm::radians(85.f),glm::radians(85.f));
        front={std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)};
    }
};
