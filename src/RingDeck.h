#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <cstdint>

// Rotor state in the hull snapshot. One turn uses the full 16-bit range.
// Keep the pressure deck, controls and docking collar in the stationary frame.
struct RingDrive {
    static constexpr float moduleRadius=50.f,radius=54.f,axisHeight=9.1f,earthG=9.80665f;
    static constexpr float outerRadius=64.f,envelope=67.f;
    static constexpr float deckHeight=4.25f,halfWidth=2.66f;
    static constexpr float turn=glm::two_pi<float>();
    static constexpr double rampSeconds=8.;
    // Integrate the ramp only until it reaches its target. Mission playback
    // can cover the entire ramp and a long coast in one time step.
    struct Motion {
        double angle=0,speed=0;
        Motion After(double seconds,bool enabled,double fullSpeed)const{
            const double target=enabled?fullSpeed:0.;
            const double duration=std::abs(target-speed)*rampSeconds/fullSpeed;
            const double ramp=glm::min(duration,seconds);
            const double next=ramp<duration?glm::mix(speed,target,ramp/duration):target;
            const double travel=.5*(speed+next)*ramp+target*(seconds-ramp);
            return {std::remainder(angle+travel,glm::two_pi<double>()),next};
        }
    };
    std::uint16_t phase=0,rate=0,off=1;
    float Angle()const{return phase*(turn/65536.f);}
    static float FullSpeed(){return std::sqrt(earthG/radius);}
    float Speed()const{return rate/65535.f*FullSpeed();}
    float Gravity(float height=0)const{return Speed()*Speed()*(radius-height);}
    void Advance(float dt){
        if(!(dt>0))return;
        const auto motion=Motion{Angle(),Speed()}.After(dt,!off,FullSpeed());
        rate=std::uint16_t(std::lround(motion.speed/FullSpeed()*65535));
        phase=std::uint16_t(std::lround(motion.angle*(65536./turn)));
    }
    glm::mat3 Rotation()const{return glm::mat3(glm::rotate(glm::mat4(1),-Angle(),glm::vec3(0,1,0)));}
    static bool InRing(glm::vec3 crew){
        const float r=glm::length(glm::vec2(crew.x,crew.z));
        return r>radius-deckHeight-.1f && r<radius && std::abs(crew.y-axisHeight)<halfWidth+.14f;
    }
};
static_assert(sizeof(RingDrive)==6);

struct RingDeck {
    RingDrive drive;
    bool aboard=false;
    float arc=0,lane=0;
    static constexpr float circumference=RingDrive::turn*RingDrive::radius;
    static constexpr float pitch=circumference/12.f;
    static constexpr float wall=RingDrive::halfWidth-.09f;
    static constexpr float maxHeight=RingDrive::deckHeight-1.15f;
    static float BayArc(int module){return -(module+.5f)*pitch;}
    static float Along(float a,float b){return std::remainder(a-b,circumference);}
    static glm::mat3 Basis(float a){
        const glm::vec3 axis(0,1,0),up(-std::cos(a),0,-std::sin(a));
        return {axis,up,glm::cross(axis,up)};
    }
    static glm::vec2 Address(glm::vec3 local){
        return {local.y-RingDrive::axisHeight,RingDrive::radius*std::atan2(local.z,local.x)};
    }
    static int Module(float arc){
        int m=int(std::floor(-arc/pitch));
        return (m%12+12)%12;
    }
    // Longitudinal distances wrap at the opposite side of the transfer
    // bay. Meshes, placement and wall sliding all use this same plan.
    enum class Fixture { Bench, Galley, Garden, Bunk, Medical };
    struct Bay { Fixture type; float lane,arc,width,length; };
    // Four sleeping modules, two alcoves each, lower then upper. Slot
    // identity stays fixed even while the rotor turns between packets.
    static constexpr int bunkCount=16;
    static constexpr float bunkLane=wall-.32f,bunkSpacing=3.8f;
    static constexpr float bunkBase[]={.254f,1.385f};
    static float BunkArc(int slot){
        return BayArc(3*(slot/4)+2)+(slot&2?bunkSpacing:-bunkSpacing);
    }
    int BunkPair()const{
        if(!aboard || riding || lane<bunkLane-1.68f)return -1;
        const int m=Module(arc);
        const float delta=Along(arc,BayArc(m));
        if(m%3!=2 || std::abs(std::abs(delta)-bunkSpacing)>1.23f)return -1;
        return 4*(m/3)+(delta>0?2:0);
    }
    glm::mat3 BunkFrame(int slot)const{
        return Basis(drive.Angle()+BunkArc(slot)/RingDrive::radius);
    }
    glm::vec3 BunkPoint(int slot,float scale,float back)const{
        // Pillow centre is .892 m aft. Support the hips on top of the
        // folded quilt and leave room for the pack beside the back wall.
        const float height=bunkBase[slot&1]+.353f+back;
        return glm::vec3(0,RingDrive::axisHeight+bunkLane-.091f,0)+
               BunkFrame(slot)*glm::vec3(0,height-RingDrive::radius,-.892f+.845f*scale);
    }
    template<class Emit> static void Furnish(int m,Emit emit){
        const float centre=BayArc(m);
        for(float s:{-1.f,1.f}){
            if(m%3==0){
                for(float t:{-1.f,1.f})emit(Bay{Fixture::Bench,s*(wall-.28f),centre+t*4.65f,.32f,1.08f});
            }else if(m%3==1)
                emit(Bay{s>0?Fixture::Galley:Fixture::Garden,s*(wall-.30f),centre,.35f,1.44f});
            else for(float t:{-1.f,1.f})
                emit(Bay{s>0?Fixture::Bunk:Fixture::Medical,s*bunkLane,centre+t*bunkSpacing,.37f,1.26f});
        }
    }
    static bool Clear(float lane,float arc,float margin=.48f){
        if(std::abs(lane)>wall-margin)return false;
        bool clear=true;
        Furnish(Module(arc),[&](Bay f){
            // Arc lengths shorten towards the ceiling.
            if(std::abs(lane-f.lane)<f.width+margin &&
               std::abs(Along(arc,f.arc))<(f.length+margin)*1.14f)clear=false;
        });
        return clear;
    }
    bool AtGalley()const{
        const int m=Module(arc);
        return aboard && !riding && m%3==1 && std::abs(Along(arc,BayArc(m)))<1.36f && lane>-.32f;
    }
    bool AtTransfer()const{return std::abs(arc)<1.6f;}
    // The car climbs the stationary axis, turns in the hub, then follows
    // the rotating spoke. Only the hub can safely change reference frames.
    static constexpr float padZ=-2.86f,boarding=.72f,approach=boarding+2.4f,hub=approach+4.8f,
        coupled=hub+4.f,duration=coupled+9.f,hip=.88f,lip=.105f;
    bool riding=false;
    glm::vec2 offset{};
    glm::vec3 car{};
    glm::mat3 carFrame{1};
    float yaw=0,previousAngle=0,roll=0;
    glm::mat3 DeckFrame()const{
        if(!aboard)return glm::mat3(1);
        return Basis(drive.Angle()+arc/RingDrive::radius);
    }
    glm::mat3 Frame()const{return riding?carFrame:DeckFrame();}
    glm::vec3 Point(float height)const{
        if(riding)return car+carFrame*glm::vec3(offset.x,height-hip,offset.y);
        return glm::vec3(0,RingDrive::axisHeight+lane,0)-Frame()[1]*(RingDrive::radius-height);
    }
    static glm::mat3 CarAxes(float angle,float tilt){
        auto axes=glm::rotate(glm::mat4(1),-angle,glm::vec3(0,1,0));
        return glm::mat3(glm::rotate(axes,tilt*glm::half_pi<float>(),glm::vec3(0,0,1)));
    }
    // The car origin is independent of the walking/jumping occupant. Use
    // the same track for the local simulation and remote renderers.
    static glm::mat4 CarTransform(float time,float deck,float swivel){
        const float tilt=glm::smoothstep(hub,coupled,time);
        glm::mat4 result(CarAxes(swivel,tilt));
        const float y=glm::mix(deck+hip+lip,RingDrive::axisHeight,glm::smoothstep(approach,hub,time));
        const float radius=(RingDrive::radius-hip-lip)*glm::smoothstep(coupled,duration,time);
        const float z=padZ*(1.f-glm::smoothstep(boarding,approach,time));
        result[3]=glm::vec4(0,y,z,1)-radius*result[1];
        return result;
    }
    void Ride(float time,float deck){
        const float angle=drive.Angle();
        // Unwrap the phase at the swivel so crossing zero cannot reverse the car.
        if(!riding || time<=hub || time>=coupled)
            yaw=std::remainder(angle,RingDrive::turn);
        else yaw+=std::remainder(angle-previousAngle,RingDrive::turn);
        previousAngle=angle;
        riding=true;
        roll=glm::smoothstep(hub,coupled,time);
        const auto track=CarTransform(time,deck,roll*yaw);
        carFrame=glm::mat3(track);
        car=glm::vec3(track[3]);
    }
    glm::vec2 Move(glm::vec2 delta){
        const float old=lane;
        const float next=glm::clamp(lane+delta.x,.48f-wall,wall-.48f);
        if(Clear(next,arc))lane=next;
        const float along=Along(arc+delta.y,0);
        if(Clear(lane,along))arc=along;
        else delta.y=0;
        return {lane-old,delta.y};
    }
};
