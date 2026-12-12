#pragma once

#include "BodyPhysics.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// The viewer has no model-unit metadata. Fit the longest side to one metre
// only during the physics preview, leaving the imported vertex data intact.
class ModelPhysics {
    using V=glm::dvec3;
    BodyPhysics::Body body{};
    glm::dquat rotation{1,0,0,0};
    V centre{0},half{0};
    double scale=1,remaining=0,quiet=0;
    bool active=false;
    static constexpr double tick=1./120.,sleepAfter=.25;

    void Advance(){
        body.velocity.y-=9.81*tick;
        body.position+=body.velocity*tick;
        body.angularVelocity*=std::exp(-.16*tick);
        double spin=glm::length(body.angularVelocity);
        if(spin>1.e-8)
            rotation=glm::normalize(glm::angleAxis(spin*tick,body.angularVelocity/spin)*rotation);

        // A static floor can contact one corner, an edge or a whole face.
        // Project once, then iterate velocity impulses over the contact set.
        std::array<V,8> points;
        double lowest=glm::length(half);
        for(int i=0;i<8;++i){
            points[i]=rotation*(half*V(i&1?1:-1,i&2?1:-1,i&4?1:-1));
            lowest=std::min(lowest,points[i].y);
        }
        if(body.position.y+lowest>floorY){quiet=0;return;}
        body.position.y=floorY-lowest;
        BodyPhysics::Body floor{};
        int count=0;
        for(const auto& offset:points)
            if(offset.y<=lowest+.001)points[count++]=body.position+offset;
        const double bounce=body.velocity.y<-.55?.38:0.;
        // A level landing distributes the load symmetrically. Solve its
        // resultant first so the ordering of the corners cannot tip a box.
        if(count==4){
            V centreOfPressure=(points[0]+points[1]+points[2]+points[3])*.25;
            BodyPhysics::Resolve(body,floor,centreOfPressure,V(0,1,0),0,bounce,.58);
        }
        for(int pass=0;pass<6;++pass){
            for(int i=0;i<count;++i){
                const auto& contact=points[pass%2?count-1-i:i];
                BodyPhysics::Resolve(body,floor,contact,V(0,1,0),0,pass?0.:bounce,.58);
            }
        }
        if(glm::length(body.velocity)<.025 && glm::length(body.angularVelocity)<.06)
            quiet+=tick;
        else quiet=0;
        if(quiet>=sleepAfter)body.velocity=body.angularVelocity=V(0);
    }

public:
    static constexpr double floorY=-.95;
    bool Active()const{return active;}
    void Reset(){*this=ModelPhysics{};}
    void Toggle(const std::vector<float>& vertices){
        if(active){Reset();return;}
        if(vertices.empty() || vertices.size()%6)return;
        V lo(vertices[0],vertices[1],vertices[2]),hi=lo;
        for(size_t i=0;i<vertices.size();i+=6){
            V p(vertices[i],vertices[i+1],vertices[i+2]);
            if(!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z))return;
            lo=glm::min(lo,p);
            hi=glm::max(hi,p);
        }
        const V size=hi-lo;
        double longest=std::max({size.x,size.y,size.z});
        if(longest<1.e-12)return;
        centre=(hi+lo)*.5;
        scale=1./longest;
        half=glm::max(size*(scale*.5),V(.001));
        body.inverseMass=1;
        // Mean of the principal moments of a unit-mass rectangular solid.
        body.inverseInertia=4.5/glm::dot(half,half);
        active=true;
    }
    void Kick(glm::vec3 cameraFront){
        if(!active)return;
        V up(0,1,0),forward(cameraFront.x,0,cameraFront.z);
        forward=glm::length(forward)>.001?glm::normalize(forward):V(0,0,-1);
        V side=glm::cross(forward,up);
        // Off-centre impulse transfers both linear and angular momentum.
        body.ApplyImpulse(3.5*up+.65*forward,body.position+.31*glm::length(half)*side);
        quiet=0;
    }
    void Step(float seconds){
        if(!active || !(seconds>0))return;
        remaining+=std::min(double(seconds),.25);
        while(remaining>=tick){
            if(quiet<sleepAfter)Advance();
            remaining-=tick;
        }
    }
    glm::mat4 Transform()const{
        auto m=glm::translate(glm::dmat4(1),body.position)*glm::mat4_cast(rotation);
        return glm::mat4(glm::translate(glm::scale(m,V(scale)),-centre));
    }
};
