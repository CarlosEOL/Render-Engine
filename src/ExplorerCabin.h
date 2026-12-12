#pragma once
#include "SuitPhysics.h"
#include <algorithm>
#include <cmath>

// Door, deck and ramp use the same metre coordinates as the hull. The
// player's feet stay in this frame, even while the parent ship is moving.
struct ExplorerCabin {
    static constexpr float sill=-4.8f, deck=-1.05f, edge=-10.8f, halfDoor=.94f;
    static constexpr float belly=2.25f, helmsman=1.85f;
    // Front of the fixed jamb keypad, in the ship's local frame.
    static glm::vec3 HatchPad(float side,bool inside){
        return inside?glm::vec3(1.075f*side,.29f,-4.59f):glm::vec3(1.315f*side,-.155f,-5.025f);
    }
    glm::vec2 feet{0,-14};
    SuitPhysics suit;
    float door=0, gait=0, rampFoot=-belly;
    bool walking=false,open=false,thirdPerson=false;

    bool Inside()const{return feet.y>sill && feet.y<3 && std::abs(feet.x)<1.65f;}
    bool AtControls()const{return Inside() && feet.y>1.1f;}
    bool AtDoor()const{return std::abs(feet.x)<2.8f && feet.y>=-15 && feet.y<-2;}
    bool OnRamp()const{return door>0 && std::abs(feet.x)<1.26f && feet.y>edge-.38f && feet.y<sill+.28f;}
    bool ToggleDoor(bool grounded){
        if(!walking || !grounded || !AtDoor() || OnRamp())return false;
        open=!open;
        return true;
    }
    void Animate(float seconds){
        door=glm::clamp(door+(open?seconds:-seconds)*.85f,0.f,1.f);
    }
    bool CanStand(glm::vec2 p)const{
        float x=std::abs(p.x),z=p.y;
        if(Inside()){
            if(z>2.18f || x>(z>.55f?.71f:1.02f))return false;
            if(z>sill+.32f)return true;
        }else if(z>sill-.33f){
            // Permit walking around the nose and wings, never through them.
            if(z>6.9f || x>6.94f)return true;
            if(z>5.25f-1.12f*x && x>1.86f && (x>3.48f || z>3.3f))return true;
            if(z>sill+.32f)return false;
        }else if(z<-5.8f)return true;
        if(x>1.03f && x<3.42f && z>-5.8f)return false;
        if(z<sill-.33f)return true;
        return door>=.999f && x<halfDoor-.23f;
    }
    float Floor(glm::vec2 p,float ground)const{
        if(std::abs(p.x)<1.4f && p.y>=sill && p.y<=3.1f)return deck;
        if(door>.999f && std::abs(p.x)<1.05f && p.y>=edge && p.y<sill)
            return glm::mix(rampFoot,deck,(p.y-edge)/(sill-edge));
        return ground;
    }
    using Sweep=std::function<glm::vec3(glm::vec3)>;
    template<class Terrain>
    void Walk(float seconds,glm::vec2 input,glm::vec2 forward,bool run,float gravity,Terrain terrain,
              const Sweep& constrain={}){
        auto floor=[&](glm::vec2 delta){
            auto p=feet+delta;
            if(std::abs(p.x)<1.4f && p.y>=sill && p.y<=3.1f)return deck;
            return Floor(p,terrain(p));
        };
        const auto start=Pelvis();
        auto delta=suit.Advance(seconds,input,forward,run,gravity,0,floor);
        auto accepted=delta;
        if(seconds>0 && constrain){
            const auto move=constrain({delta.x,suit.Height()-start.y,delta.y});
            accepted={move.x,move.z};
            const float height=start.y+move.y;
            if(std::abs(height-suit.Height())>1e-6f)suit.ConstrainHeight(height);
        }
        // Retest the local hull after sliding along outside obstacles.
        if(!CanStand({feet.x+accepted.x,feet.y}))accepted.x=0;
        if(!CanStand({feet.x+accepted.x,feet.y+accepted.y}))accepted.y=0;
        suit.ConstrainMotion(delta,accepted);
        feet+=accepted;
        gait=std::fmod(gait+glm::length(accepted)*4.f,6.2831853f);
    }
    glm::vec3 Pelvis()const{return {feet.x,suit.Height(),feet.y};}
    glm::vec3 Eye()const{return Pelvis()+glm::vec3(0,.78f,0);}
    // Clip the short chase boom against the cabin lining and the aperture.
    // A fully obstructed boom falls back to the crew member's eye.
    glm::vec3 ChaseOffset(glm::vec3 forward)const{
        const auto start=Eye();
        const auto step=-forward*.075f;
        glm::vec3 p=start;
        for(int i=0;i<46;++i){
            auto next=p+step;
            if(next.z>=sill-.2f && next.z<=3.1f){
                if(std::abs(next.z-sill)<.2f && (door<.999f || std::abs(next.x)>.79f))break;
                if(next.y>1.03f || next.y<deck+.14f || next.z>2.25f ||
                   std::abs(next.x)>(next.z>.6f?.68f:1.f))break;
            }else if(next.y<Floor({next.x,next.z},rampFoot)+.25f)break;
            p=next;
        }
        return glm::length(p-start)<.68f?glm::vec3(0):p-start;
    }
};
