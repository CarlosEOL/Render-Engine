#include "SuitPhysics.h"
#include "SuitPack.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace {
using glm::vec2;
using glm::vec3;
using glm::mat4;
constexpr float upper=.42f, lower=.36f, sole=.13f, hipWidth=.145f;
constexpr vec3 up(0,1,0);
vec2 Side(vec2 f){return {f.y,-f.x};}
vec3 Horizontal(vec2 p){return {p.x,0,p.y};}
vec2 Turn(vec2 f,vec2 target,float limit){
    float a=glm::clamp(std::atan2(glm::dot(Side(f),target),glm::dot(f,target)),-limit,limit);
    return glm::normalize(f*std::cos(a)+Side(f)*std::sin(a));
}
vec3 UnitOr(vec3 v,vec3 fallback){
    return glm::dot(v,v)>1e-8f?glm::normalize(v):fallback;
}
mat4 Shift(vec3 p){return glm::translate(mat4(1),p);}
mat4 Pivot(vec3 joint,float pitch,float roll=0){
    auto m=glm::rotate(Shift(joint),pitch,{1,0,0});
    if(roll!=0)m=glm::rotate(m,roll,{0,0,1});
    return glm::translate(m,-joint);
}
mat4 Segment(vec3 start,vec3 end,vec3 bind,vec3 lateral){
    vec3 y=glm::normalize(start-end);
    vec3 z=UnitOr(glm::cross(lateral,y),glm::cross(lateral,up));
    return Shift(start)*mat4(glm::mat3(glm::cross(y,z),y,z))*Shift(-bind);
}

// Support distances of the boot sole in the separating plane. Keep the
// inside edges apart even when a foot pivots across the other boot's toe.
float BootExtent(vec2 forward,vec2 axis){
    float z=glm::dot(forward,axis);
    return .104f*std::abs(glm::dot(Side(forward),axis))+std::max(.226f*z,-.126f*z);
}
vec2 ClearBoot(vec2 offset,vec2 forward,vec2 outward,const SuitPhysics::Foot& stance){
    float gap=glm::dot(offset-stance.offset,outward);
    float need=BootExtent(stance.forward,outward)+BootExtent(forward,-outward);
    return offset+outward*std::max(0.f,need-gap);
}

// Short capsules follow the padded sleeves and leg segments. Their axes
// end at joint centres, so connected parts of a limb are never tested.
struct Capsule {
    vec3 a,b;
    float radius;
    // Most sleeves and lower legs are separated vertically. Compute the
    // occupied interval once per capsule, before the pairwise tests.
    float low=std::min(a.y,b.y)-radius,high=std::max(a.y,b.y)+radius;
};
struct Contact {
    vec3 point{};
    float depth=0;
    void Test(const Capsule& limb,const Capsule& obstacle){
        if(limb.low>obstacle.high || obstacle.low>limb.high)return;
        const float span=limb.radius+obstacle.radius;
        const vec3 u=limb.b-limb.a,v=obstacle.b-obstacle.a,r=limb.a-obstacle.a;
        const float uu=glm::dot(u,u),vv=glm::dot(v,v),uv=glm::dot(u,v);
        const float ur=glm::dot(u,r),vr=glm::dot(v,r),det=uu*vv-uv*uv;
        float s=det>1e-8f?glm::clamp((uv*vr-vv*ur)/det,0.f,1.f):0.f;
        const float t=glm::clamp((uv*s+vr)/vv,0.f,1.f);
        s=glm::clamp((uv*t-ur)/uu,0.f,1.f);
        vec3 delta=r+u*s-v*t;
        float d2=glm::dot(delta,delta);
        if(d2>=span*span)return;
        const float overlap=span-std::sqrt(d2);
        if(overlap>depth){
            depth=overlap;
            point=limb.a+u*s;
        }
    }
};

struct Leg {
    vec3 hip,ankle,center,bend,axis;
    vec3 Knee() const {return center+bend;}
    Capsule Thigh() const {return {hip,Knee(),.119f};}
    Capsule Shin() const {return {Knee(),ankle,.104f};}
};

void SeparateKnees(Leg& a,Leg& b,vec3 lateral){
    // Rotating around the hip-ankle line preserves both bone lengths and
    // both sole contacts. Limit the swivel on nearly extended legs.
    for(int pass=0;pass<4;++pass){
        Contact hit;
        for(auto first:{a.Thigh(),a.Shin()})
            for(auto second:{b.Thigh(),b.Shin()})hit.Test(first,second);
        if(hit.depth<.0001f)return;
        const float turn=glm::min(.14f,1.1f*hit.depth/(glm::length(a.bend)+glm::length(b.bend)));
        const float cosine=std::cos(turn),sine=std::sin(turn);
        for(auto* leg:{&a,&b}){
            const vec3 out=leg==&a?lateral:-lateral;
            vec3 tangent=glm::cross(leg->axis,leg->bend);
            if(glm::dot(tangent,out)<0)tangent=-tangent;
            leg->bend=leg->bend*cosine+tangent*sine;
        }
    }
}

void ClearSleeves(SuitPhysics::Pose& pose,const Leg (&legs)[2]){
    using namespace AstronautMesh;
    auto point=[&](int joint,vec3 p){return vec3(pose[joint]*glm::vec4(p,1));};
    const auto boot=[&](int i){
        const float side=i?-hipWidth:hipWidth;
        return Capsule{point(BootX+i,{side,.085f,-.04f}),point(BootX+i,{side,.085f,.14f}),.104f};
    };
    const Capsule boots[]{boot(0),boot(1)};
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        const int arm=ArmX+2*i,forearm=ForearmX+2*i;
        const vec3 shoulder=point(arm,{s*.29f,1.48f,0});
        const vec3 out=vec3(pose[Body][0])*s;
        const int opposite=ArmX+2*(1-i);
        const vec3 otherElbow=point(opposite,{-s*.34f,1.16f,0});
        const Capsule otherArm{point(opposite,{-s*.29f,1.48f,0}),otherElbow,.091f};
        const Capsule otherSleeve{otherElbow,point(opposite+1,{-s*.34f,.755f,.025f}),.09f};
        for(int pass=0;pass<5;++pass){
            const vec3 elbow=point(arm,{s*.34f,1.16f,0});
            const vec3 wrist=point(forearm,{s*.355f,.932f,.016f});
            const vec3 fingers=point(forearm,{s*.34f,.755f,.025f});
            Contact hit;
            for(auto sleeve:{Capsule{shoulder,elbow,.091f},Capsule{elbow,wrist,.09f},Capsule{wrist,fingers,.081f}}){
                for(const auto& leg:legs){
                    hit.Test(sleeve,leg.Thigh());
                    hit.Test(sleeve,leg.Shin());
                }
                for(const auto& boot:boots)hit.Test(sleeve,boot);
                hit.Test(sleeve,otherArm);
                hit.Test(sleeve,otherSleeve);
            }
            if(hit.depth<.0001f)break;
            // Abduct at the shoulder instead of translating the glove.
            const vec3 axis=glm::cross(hit.point-shoulder,out);
            const float lever=glm::length(axis);
            if(lever<.001f)break;
            const float angle=glm::min(.2f,1.1f*hit.depth/lever);
            const mat4 adjust=glm::rotate(Shift(shoulder),angle,axis/lever)*Shift(-shoulder);
            pose[arm]=adjust*pose[arm];
            pose[forearm]=adjust*pose[forearm];
        }
    }
}
}

SuitPhysics::Foot SuitPhysics::Probe(vec2 p,vec2 f,const Floor& floor){
    // Fit the sole to the footprint, then lift it clear of the highest
    // residual. A ledge under the toe must not drive the heel underground.
    const vec2 x=Side(f)*.09f;
    const vec2 front=p+f*.21f,back=p-f*.11f;
    float toe=floor(front),heel=floor(back);
    float a=floor(front+x),b=floor(front-x),c=floor(back+x),d=floor(back-x);
    vec2 slope=f*((a+b+toe-c-d-heel)/.96f)+Side(f)*((a-b+c-d)/.36f);
    slope*=.82f/std::max(.82f,glm::length(slope));
    const float bank=glm::dot(slope,x),grade=glm::dot(slope,f);
    float h=std::max({floor(p),floor(p+x)-bank,floor(p-x)+bank,
                      std::max({toe,a-bank,b+bank})-.21f*grade,
                      std::max({heel,c-bank,d+bank})+.11f*grade});
    return {p,f,glm::normalize(up-Horizontal(slope)),h,true};
}

void SuitPhysics::SetMovement(const Appearance::Look& look,bool crouch,bool sneak){
    targetStance={float(crouch),float(sneak && !crouch)};
    using namespace Appearance;
    // Vary the work done per step, never the requested world velocity or
    // the jump impulse. Positive lean is forward, negative elbow is flexion.
    static constexpr Movement profiles[]={
        // length, lift, swing, sway, lean, spread, elbow, track
        {},
        {1.01f,.82f,.82f,1.18f, .045f,-.016f, .087f, .003f}, // relaxed
        {1.06f,1.08f,1.16f,.91f,-.035f,.052f,-.081f, .011f}, // confident
        {.95f,1.22f,1.25f,1.09f,.032f, .023f,-.178f, .001f}, // energetic
        {.90f,.89f,.66f,.78f, .062f,-.029f,-.043f,-.008f} // reserved
    };
    static_assert(std::size(profiles)==options[Personality].Max()+1);
    movement=profiles[look[Personality]<std::size(profiles)?look[Personality]:0];
    const float build=.63f*look.Unit(Muscle)+.24f*look.Unit(Thighs)+.13f*look.Unit(Calves);
    const float bulk=.52f*look.Unit(Fat)+.24f*look.Unit(Chest)+.12f*look.Unit(Breast)+.12f*look.Unit(Shoulders);
    const float width=.54f*look.Unit(Hips)+.26f*look.Unit(Thighs)+.20f*look.Unit(Fat);
    movement.step+=.025f*build-.04f*bulk;
    movement.lift+=.11f*build-.095f*bulk;
    movement.sway+=.13f*width+.09f*bulk;
    movement.lean+=.039f*bulk-.026f*build;
    movement.spread+=.047f*bulk+.038f*build+.025f*width;
    movement.elbow-=.062f*build+.04f*bulk;
    movement.track+=.018f*width+.006f*build;
}

void SuitPhysics::Jump(){
    if(initialized && !airborne && (feet[0].planted || feet[1].planted))jumpRequested=true;
}

vec2 SuitPhysics::Advance(float seconds,vec2 input,vec2 forward,bool run,float g,float immersion,const Floor& floor,
                          bool firstPerson,float elevation){
    footfall=-1;
    contact={};
    brakeOutput=0;
    if(style!=AstronautMesh::Style::Man && style!=AstronautMesh::Style::Woman)movement={};
    if(!initialized || (!airborne && !feet[0].planted && !feet[1].planted && immersion<.99f)){
        if(!initialized)heading=forward;
        for(int i=0;i<2;++i)feet[i]=Probe(Side(heading)*((i?-1.f:1.f)*(.16f+movement.track)),heading,floor);
        pelvis=std::min(feet[0].height,feet[1].height)+.88f;
        initialized=true;
    }
    vec2 desired=forward*input.y-Side(forward)*input.x;
    desired/=std::max(1.f,glm::length(desired));
    vec2 travel(0);
    const Floor local=[&](vec2 p){return floor(travel+p);};
    const float dt=glm::clamp(seconds,0.f,.1f);
    const int steps=std::max(1,int(std::ceil(dt*120.f)));
    g=std::max(.01f,g);
    const float h=dt/steps;
    const float gravityScale=glm::clamp(std::sqrt(g/9.81f),.53f,1.16f);
    const float settle=1.f-std::exp(-14.f*h);
    for(int n=0;n<steps && dt>0;++n){
        // Do not move the touchdown plane in mid-air when a key changes.
        if(immersion>=.99f)stance={};
        else if(!airborne && !jumpRequested)
            stance=glm::mix(stance,targetStance*(1.f-glm::smoothstep(.35f,.95f,immersion)),settle);
        const vec2 before=velocity;
        Integrate(h,desired,run,g,immersion,local,forward,firstPerson,elevation);
        const vec2 delta=velocity*h;
        travel+=delta;
        // The origin follows the player. Stance contacts stay fixed in the
        // planet frame, including through camera or heading changes.
        if(swing>=0)liftOff.offset-=delta;
        const float pace=glm::smoothstep(1.65f,3.8f,glm::length(velocity)/gravityScale);
        if(immersion>=.99f){
            airborne=false;
            swing=-1;
            verticalSpeed=impact=0;
            for(int i=0;i<2;++i){
                feet[i]=Foot{};
                feet[i].offset=Side(heading)*(i?-.16f:.16f);
                feet[i].forward=heading;
                feet[i].height=pelvis-.88f;
            }
        }else{
            if(!airborne && !jumpRequested)
                for(auto& foot:feet)foot.offset-=delta;
            Gait(h,g,pace,local);
        }
        jumpRequested=false;
        Balance(h,g,(velocity-before)/h,pace,immersion);
        if(!airborne && immersion<.99f){
            // Project after joint integration too. Torso roll changes the
            // vertical and lateral position of each hip independently.
            const float limit=SupportHeight();
            if(pelvis>limit){
                pelvis=limit;
                verticalSpeed=std::min(0.f,verticalSpeed);
            }
        }
    }
    return travel;
}

void SuitPhysics::FaceView(float dt,vec2 forward,float elevation,bool moving){
    auto yaw=[&](){return std::atan2(glm::dot(Side(heading),forward),glm::dot(heading,forward));};
    const float angle=std::abs(yaw());
    // Hysteresis lets a committed turn finish without shuffling at the
    // threshold. Keep a little independent head travel after the pivot.
    if(angle>glm::radians(50.f))pivoting=true;
    if(angle<glm::radians(9.f))pivoting=false;
    if(pivoting || moving){
        const float rate=std::min(glm::radians(280.f),angle*(moving?10.f:7.f));
        heading=Turn(heading,forward,rate*dt);
        if(!airborne && swing>=0)heading=Turn(feet[next].forward,heading,.95f);
    }
    // The first few degrees belong to the neck. The chest follows the
    // remaining angle with damped yaw and a smaller forward/back lean.
    const float residual=yaw();
    const float twistTarget=glm::clamp(residual*.42f,-.40f,.40f)
        *glm::smoothstep(glm::radians(12.f),glm::radians(42.f),std::abs(residual));
    lookYaw.Drive(twistTarget,0,19,dt);
    lookPitch.Drive(-.22f*elevation*glm::smoothstep(.32f,1.f,std::abs(elevation)),0,14,dt);
}

void SuitPhysics::Integrate(float dt,vec2 desired,bool run,float g,float water,const Floor& floor,
                            vec2 forward,bool firstPerson,float elevation){
    const float scale=glm::clamp(std::sqrt(g/9.81f),.53f,1.16f);
    const float pace=run && StanceSpeed()==1.f?4.3f:1.55f*StanceSpeed();
    float speed=glm::mix(pace*scale*strideScale,run?2.15f:1.15f,water);
    vec2 change=desired*speed-velocity;
    float traction=glm::mix((airborne?.14f:1.35f)*g,5.f,water);
    // Entering a low stance during a sprint must not erase momentum in
    // one tick. The same traction that accelerates us limits braking.
    const float limit=StanceSpeed()<1.f?std::max(speed,glm::length(velocity)-traction*dt):speed;
    float response=1-std::exp(-dt*glm::mix(14.f,4.4f,water));
    velocity+=change*std::min(response,traction*dt/std::max(.0001f,glm::length(change)));
    const bool moving=glm::length(desired)>.001f;
    if(firstPerson){
        FaceView(dt,forward,elevation,moving);
    }else{
        pivoting=false;
        lookYaw.Drive(0,0,19,dt);
        lookPitch.Drive(0,0,14,dt);
        // In chase view the direction of travel controls the hips.
        if(moving){
            vec2 aim=glm::length(velocity)>.18f?glm::normalize(velocity):desired;
            heading=Turn(heading,aim,dt*8.f);
            if(!airborne && swing>=0)heading=Turn(feet[next].forward,heading,.95f);
        }
    }
    if(glm::length(velocity)<.004f)velocity=vec2(0);
    else if(water<.95f){
        vec2 dir=glm::normalize(velocity);
        float base=floor(vec2(0));
        if(airborne)base=std::max(base,pelvis-.88f);
        const float rise=floor(dir*.32f)-base;
        // Reject a ledge taller than the suit can step over. Grade also
        // reduces horizontal speed for a given distance along the ground.
        if(rise>.40f){
            // The gait blocks tall ledges before a mesh sweep. Estimate the
            // face direction at the riser so skating along it is harmless.
            if(SuitImpact::Hard(glm::length(velocity))){
                float nearEdge=0,farEdge=.32f;
                for(int i=0;i<5;++i){
                    const float mid=.5f*(nearEdge+farEdge);
                    if(floor(dir*mid)>base+.40f)farEdge=mid;
                    else nearEdge=mid;
                }
                const vec2 edge=dir*(.5f*(nearEdge+farEdge));
                const vec2 x(.08f,0),z(0,.08f);
                const vec3 normal(floor(edge-x)-floor(edge+x),0,floor(edge-z)-floor(edge+z));
                const vec3 incoming(velocity.x,verticalSpeed,velocity.y);
                contact.Record(SuitImpact::NormalSpeed(incoming,normal),incoming);
            }
            velocity=vec2(0);
        }
        else if(!airborne){
            float slope=rise/.32f;
            velocity*=std::min(1.f,limit/(glm::length(velocity)*std::sqrt(1+slope*slope)));
            if(swing>=0 && feet[next].planted){
                // Brake into a tight pivot if the loaded ankle would fall
                // too far behind the hip before the other foot lands.
                const vec2 span=Side(heading)*(next?-hipWidth:hipWidth)-feet[next].offset;
                const float length=glm::length(span);
                if(length>.36f){
                    const vec2 away=span/length;
                    const float available=std::max(0.f,.52f-length);
                    const float remaining=std::max(dt,(1-stride)*duration);
                    velocity-=away*std::max(0.f,glm::dot(velocity,away)-available/remaining);
                }
            }
        }
    }
}

void SuitPhysics::Gait(float dt,float gravity,float run,const Floor& floor){
    const vec2 side=Side(heading);
    const float wide=.16f+movement.track+.025f*stance.x;
    auto home=[&](int i){return side*(i?-wide:wide);};
    impact*=std::exp(-dt*8);
    auto beginFlight=[&](){
        airborne=true;
        swing=-1;
        flightTime=0;
        flightDrop=StanceDrop();
        lead=glm::dot(feet[0].offset-feet[1].offset,heading)>=0?0:1;
        for(int i=0;i<2;++i){
            feet[i].planted=false;
            takeoff[i]=feet[i];
            takeoff[i].height-=pelvis;
        }
    };
    if(jumpRequested && !airborne){
        beginFlight();
        verticalSpeed=2.15f;
    }
    if(airborne){
        if(verticalSpeed<0){
            if(packEnabled)verticalSpeed+=float(SuitPack::Brake(-verticalSpeed,gravity,airDensity,dt,brakeOutput));
            verticalSpeed/=1.f+float(SuitPack::drag(airDensity))*(-verticalSpeed)*dt;
        }
        pelvis+=dt*(verticalSpeed-.5f*gravity*dt);
        verticalSpeed-=gravity*dt;
        flightTime+=dt;
        // Carry the departing stride into the jump, then open the legs
        // for contact as the ground approaches, even in low gravity.
        float blend=glm::smoothstep(0.f,std::min(.16f,1.9f/gravity),flightTime);
        // Match the departing leg's reach to the ground-stride profile.
        // Keep the same body-specific tuck on a jump from rest.
        const bool woman=style==AstronautMesh::Style::Woman;
        const float split=.085f*movement.step*(1.f+.26f*run)*(woman?.91f:1.f);
        vec2 landing[2],facing[2];
        for(int i=0;i<2;++i){
            const auto& start=takeoff[i];
            landing[i]=glm::mix(start.offset,home(i)+heading*(i==lead?split:-split),blend);
            facing[i]=Turn(start.forward,heading,3.142f*blend);
        }
        float gap=glm::dot(landing[0]-landing[1],side);
        float need=BootExtent(facing[0],-side)+BootExtent(facing[1],side);
        vec2 push=side*(.5f*std::max(0.f,need-gap));
        for(int i=0;i<2;++i)feet[i]=Probe(landing[i]+(i?-push:push),facing[i],floor);
        // Absorb an uneven touchdown with the higher knee. A single tall
        // foothold must not keep resetting flight before the other foot lands.
        const int low=feet[0].height<=feet[1].height?0:1;
        const float highSupport=feet[1-low].height-.31f;
        const float extension=.87f-flightDrop;
        const float touchdown=extension+std::max(feet[low].height,highSupport);
        const bool landed=verticalSpeed<=0 && pelvis<=touchdown;
        if(landed){
            // Back out gravity accrued after crossing the support plane,
            // before the knee spring limits downward speed. Only a real
            // airborne touchdown counts, never the planted stride's bob.
            const auto normal=feet[highSupport>feet[low].height?1-low:low].normal;
            vec3 incoming(velocity.x,verticalSpeed,velocity.y);
            const double closing=SuitImpact::NormalSpeed(incoming,normal);
            const double acceleration=gravity*normal.y;
            const double distance=(touchdown-pelvis)*normal.y;
            const double hitSpeed=std::sqrt(std::max(0.,closing*closing-2*acceleration*distance));
            const double delta=std::min(double(dt)*acceleration,closing-hitSpeed);
            incoming.y+=float(delta/normal.y);
            contact.Record(closing-delta,incoming);
        }
        for(int i=0;i<2;++i){
            auto& foot=feet[i];
            // Tuck the leading foot on ascent, then reach for the local
            // surface. A compressed takeoff already flexed both knees.
            const float tuck=glm::smoothstep(0.f,.28f,pelvis-foot.height-extension);
            const float lift=movement.lift*tuck*(1.f-2.f*flightDrop)*(i==lead?.20f:.085f)*(woman?1.07f:1.f);
            float soleHeight=pelvis+glm::mix(takeoff[i].height,-extension+lift,blend);
            if(!landed)foot.normal=glm::normalize(glm::mix(takeoff[i].normal,foot.normal,blend));
            foot.planted=landed && soleHeight<=foot.height+.001f;
            foot.height=std::max(foot.height,soleHeight);
        }
        if(!landed)return;
        airborne=false;
        impact=glm::clamp(-verticalSpeed*.32f,0.f,1.f);
        verticalSpeed=std::max(-3.f,verticalSpeed);
        next=feet[lead].planted?1-lead:lead;
    }

    float speed=glm::length(velocity);
    const bool small=AstronautMesh::Scale(style)<1;
    const float strideScale=small?.64f:style==AstronautMesh::Style::Aurora?.84f:
                            style==AstronautMesh::Style::Woman?.91f:1.f;
    // Low stances take shorter, quieter steps with a longer support phase.
    const float stepLength=glm::mix(.55f,.70f,run)*strideScale*movement.step*
                           (1.f-.27f*stance.x-.18f*stance.y);
    const float period=glm::clamp(.39f*std::sqrt(9.81f/gravity),.26f,.65f)*strideScale*
                       movement.step*(1.f+.24f*stance.x+.2f*stance.y);
    // Short pivot steps let the hips catch up to a direction change before
    // the stance leg is stretched across the path of the swinging foot.
    const float alignment=glm::dot(heading,velocity)/std::max(.01f,speed);
    const float turn=glm::smoothstep(.05f,.55f,speed)*(1-glm::smoothstep(.35f,.98f,alignment));
    const float stepTime=glm::mix(std::min(pivoting?.20f:period,stepLength/std::max(.1f,speed)),.145f,turn);
    if(swing<0){
        auto misplaced=[&](int i){
            return !feet[i].planted || glm::length(feet[i].offset-home(i))>.065f ||
                   glm::dot(feet[i].forward,heading)<.96f;
        };
        if(speed<.09f && !misplaced(next))next=1-next;
        if(speed>=.09f || misplaced(next)){
            swing=next;
            next=1-next;
            liftOff=feet[swing];
            stride=0;
            duration=stepTime;
            clearance=.022f+movement.lift*(.013f+.055f*glm::smoothstep(0.f,.45f,speed*duration)+.095f*run)*
                      (1.f-.4f*stance.x-.62f*stance.y);
            // Probe the mid-step before lifting over a rock or a ridge.
            auto middle=.5f*(liftOff.offset+home(swing)+velocity*(1.5f*duration));
            // The swing already interpolates up the slope. Add clearance
            // only for a ridge above that path, not the entire uphill rise.
            const float end=floor(2.f*middle-liftOff.offset);
            clearance+=glm::clamp(floor(middle)-.5f*(liftOff.height+end),0.f,.22f);
        }
    }
    float stepDown=0;
    if(swing>=0){
        auto& foot=feet[swing];
        // Accelerating or turning mid-step can exhaust the support leg's
        // reach before the original swing duration elapses.
        duration=std::min(duration,stepTime);
        // Only a trailing support boot can run out of reach. A newly
        // planted boot is just as far ahead at the start of the stride.
        float trailing=glm::dot(home(next)-feet[next].offset,velocity)/std::max(.01f,speed);
        float travel=glm::smoothstep(std::min(.20f*strideScale,.36f*stepLength),.5f*stepLength+.05f,trailing);
        // A reversal can make the new support boot trail immediately.
        // Bound the rate of transfer instead of skipping the entire swing.
        float rate=1.f/duration;
        stride=std::min(1.f,stride+glm::clamp(travel-stride,dt*rate,dt*(rate+3.f)));
        // Include the remaining travel so the target is stationary in
        // world space at steady speed. Ease into and out of each plant.
        vec2 outward=swing?-side:side;
        vec2 destination=home(swing)+velocity*(duration*(1.5f-stride-.32f*turn));
        auto goal=Probe(ClearBoot(destination,heading,outward,feet[next]),heading,floor);
        float t=glm::smoothstep(0.f,1.f,stride);
        float drop=feet[next].height-goal.height;
        if(drop>0 && drop<=.4f)
            stepDown=glm::mix(std::max(0.f,feet[next].height-liftOff.height),drop,t);
        foot.forward=Turn(liftOff.forward,heading,3.142f*t);
        foot.offset=ClearBoot(glm::mix(liftOff.offset,goal.offset,t),foot.forward,outward,feet[next]);
        float arc=4.f*stride*(1.f-stride);
        arc*=arc;
        // A running foot trails toe-down after lift-off and opens into a
        // slight heel lead before contact. Both ends meet the terrain flat.
        const float early=1.f-glm::smoothstep(.22f,.74f,stride);
        const float toeRoll=arc*((.51f+.38f*run)*(.62f-stride)+.31f*run*early)
                            *(1.f-.35f*stance.x-.56f*stance.y);
        foot.normal=glm::normalize(glm::mix(liftOff.normal,goal.normal,t)+Horizontal(foot.forward)*toeRoll);
        // Keep the swinging toe and heel clear too, including when a turn
        // takes the foot over a different rock than the initial prediction.
        vec2 slope=-vec2(foot.normal.x,foot.normal.z)/foot.normal.y;
        float grade=glm::dot(slope,foot.forward);
        foot.height=std::max({floor(foot.offset),floor(foot.offset+.21f*foot.forward)-.21f*grade,
            floor(foot.offset-.11f*foot.forward)+.11f*grade,
            glm::mix(liftOff.height,goal.height,t)+clearance*arc});
        foot.planted=false;
        if(stride>=1){
            foot=goal;
            footfall=swing;
            runningStep=run>.4f;
            swing=-1;
        }
    }

    // The loaded leg is a unilateral spring. It can push up, but cannot
    // pull the pelvis down over a drop. Gravity supplies the downward force.
    float reach=SupportHeight();
    if(pelvis>reach+.16f){
        beginFlight();
        return;
    }
    float rest=reach-.018f-.07f*impact-.035f*run-(swing>=0?stepDown:0.f);
    if(swing>=0){
        // Start bending before the next boot takes weight. Otherwise the
        // reach constraint snaps a nearly straight knee down at contact.
        float halfStep=.5f*speed*stepTime;
        float passing=std::sin(3.14159265f*stride);
        float flex=halfStep*halfStep/(2.f*(upper+lower));
        rest=std::min(rest,feet[next].height+.88f-flex*(1.f-.6f*passing)-.035f*run);
    }
    rest-=StanceDrop();
    float force=std::max(0.f,gravity+650.f*(rest-pelvis)-39.f*verticalSpeed);
    verticalSpeed+=(force-gravity)*dt;
    pelvis+=verticalSpeed*dt;
    const float compressed=reach-.29f-.085f*stance.x;
    if(pelvis<compressed){
        pelvis=compressed;
        verticalSpeed=std::max(0.f,verticalSpeed);
    }
}

mat4 SuitPhysics::BodyAxes(float weight) const {
    mat4 axes(glm::mat3(Horizontal(Side(heading)),up,Horizontal(heading)));
    axes=glm::rotate(axes,twist.angle*weight+lookYaw.angle,up);
    return glm::rotate(axes,roll.angle*weight,{0,0,1});
}

float SuitPhysics::SupportHeight() const {
    const vec3 lateral=vec3(BodyAxes(1)[0])*hipWidth;
    float reach=1e20f;
    for(int i=0;i<2;++i)if(feet[i].planted){
        vec3 span=Horizontal(feet[i].offset)+feet[i].normal*sole-(i?-lateral:lateral);
        constexpr float length=upper+lower-.001f;
        float leg=std::sqrt(std::max(.04f,length*length-span.x*span.x-span.z*span.z));
        reach=std::min(reach,feet[i].height+span.y+leg);
    }
    return reach;
}

// Torque per unit inertia of an actively balanced, damped joint.
void SuitPhysics::Motor::Drive(float target,float acceleration,float frequency,float dt){
    rate+=dt*(frequency*frequency*(target-angle)-1.7f*frequency*rate+acceleration);
    angle+=dt*rate;
}

void SuitPhysics::Balance(float dt,float gravity,vec2 acceleration,float run,float water){
    const float g=glm::clamp(gravity,.8f,35.f);
    const vec2 side=Side(heading);
    float forward=glm::clamp(glm::dot(acceleration,heading)/g,-1.f,1.f);
    float lateral=glm::clamp(glm::dot(acceleration,side)/g,-1.f,1.f);
    float slope=-glm::dot((feet[0].normal+feet[1].normal)*.5f,Horizontal(heading));
    float support=float(feet[0].planted)-float(feet[1].planted);
    float bank=glm::clamp(feet[0].height-feet[1].height,-.22f,.22f);
    float strideAngle=glm::clamp(glm::dot(feet[0].offset-feet[1].offset,heading)*1.45f,-1.f,1.f);
    float weight=(1-water)*(airborne?0.f:1.f);
    const float air=airborne?1.f-water:0.f;
    const float reach=air*glm::smoothstep(-1.7f,1.7f,verticalSpeed);
    const bool woman=style==AstronautMesh::Style::Woman;
    const float low=stance.x,quiet=stance.y;
    const float brace=.32f*low+.16f*quiet;
    const float lowSwing=1.f-.41f*low-.49f*quiet;
    breath=std::fmod(breath+dt*1.55f,6.2831853f);
    float idle=std::sin(breath)*(1-glm::smoothstep(0.f,.55f,glm::length(velocity)));
    pitch.Drive(weight*(.14f*forward+.21f*slope+.16f*run+.34f*impact+.009f*idle)+
                (1-water)*(brace+movement.lean)+air*((woman?.067f:.04f)+.09f*run),g*std::sin(pitch.angle),15,dt);
    const bool small=AstronautMesh::Scale(style)<1;
    const bool aurora=style==AstronautMesh::Style::Aurora;
    const float flourish=aurora?1.f-run:0.f;
    const float transfer=small?.10f:aurora?.076f+.049f*flourish:woman?.076f:.06f;
    roll.Drive(weight*(.38f*bank-transfer*movement.sway*lowSwing*support-.12f*lateral),g*std::sin(roll.angle),15,dt);
    // Counter-rotate the chest against the leading leg. Follow the faster
    // footfalls at a run without losing the damped response on stops.
    float cadence=30.f+18.f*run;
    twist.Drive(((woman || aurora?.138f:.105f)+.066f*flourish)*strideAngle*weight*movement.swing*lowSwing,0,cadence,dt);
    neck.Drive(-.78f*pitch.angle,-forward*4,18,dt);
    const float wings=.54f*air-.25f*reach;
    const float posture=std::max(.035f,(small?.34f:.10f)+movement.spread);
    spread.Drive(posture+.32f*std::abs(bank)+.25f*std::abs(lateral)+wings+.25f*impact+.22f*brace,0,14,dt);
    for(int i=0;i<2;++i){
        auto& arm=shoulders[i];
        // Preserve the opposing arm through lift-off. Both hands rise to
        // balance the takeoff and fall outward for the approaching ground.
        const float cycle=(i?-1.f:1.f)*strideAngle*(.58f+.16f*run+.114f*flourish)*lowSwing;
        const float leap=(i==lead?.23f:-.23f)*air*run-.38f*reach;
        arm.Drive((cycle*movement.swing-.025f*idle)*weight+leap*movement.swing-.86f*brace,
                  (forward-std::sin(arm.angle))*g/.34f,cadence,dt);
        const float flex=(small?-.58f:aurora?-.30f-.14f*flourish:woman?-.295f:-.21f)+movement.elbow;
        elbows[i].Drive(flex-.79f*run-.35f*impact-.43f*low-.29f*quiet-.28f*reach,-arm.rate*3.f,18,dt);
    }
}

void SuitPhysics::SizePose(Pose& pose,AstronautMesh::Style style,vec3 anchor){
    const float scale=AstronautMesh::Scale(style);
    if(scale==1.f)return;
    const auto transform=glm::scale(Shift(anchor*(1.f-scale)),vec3(scale));
    for(auto& joint:pose)joint=transform*joint;
}

void SuitPhysics::AimHead(Pose& pose,vec3 look){
    // Pose coordinates are Y-up in both the planet tangent and ship frame.
    // Rotate about the animated neck so camera, helmet lamps and peers agree.
    auto& head=pose[AstronautMesh::Head];
    constexpr vec3 neck(0,1.59f,0);
    const vec3 pivot(head*glm::vec4(neck,1));
    const vec3 front=UnitOr(look,{0,0,1});
    const vec3 side=UnitOr(glm::cross(up,front),{1,0,0});
    head=Shift(pivot)*mat4(glm::mat3(side,glm::cross(front,side),front))*Shift(-neck);
}

void SuitPhysics::TrackHead(Pose& pose,vec3 look){
    // Limit the helmet relative to the animated chest, including reclined
    // seats and spinning decks. The camera itself can turn independently.
    const auto& body=pose[AstronautMesh::Body];
    auto& head=pose[AstronautMesh::Head];
    const float scale=glm::length(vec3(head[2]));
    const float torso=glm::length(vec3(body[2]));
    if(torso<.001f || scale<.001f)return;
    const auto axes=glm::mat3(body)/torso;
    const auto local=UnitOr(glm::transpose(axes)*look,{0,0,1});
    const float horizontal=std::hypot(local.x,local.z);
    const float angle=horizontal>.001f?std::atan2(local.x,local.z):0.f;
    // Ease back towards neutral directly behind the shoulders to avoid
    // snapping from one yaw limit to the opposite as the view crosses 180°.
    const float yaw=glm::clamp(angle,-glm::radians(78.f),glm::radians(78.f))*
        (1.f-glm::smoothstep(glm::radians(145.f),glm::radians(180.f),std::abs(angle)));
    const float pitch=glm::clamp(std::atan2(local.y,horizontal),-glm::radians(55.f),glm::radians(50.f));
    const vec3 side(std::cos(yaw),0,-std::sin(yaw));
    const vec3 front(std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch));
    constexpr vec3 neck(0,1.59f,0);
    const vec3 pivot(head*glm::vec4(neck,1));
    head=Shift(pivot)*mat4(axes*glm::mat3(side,glm::cross(front,side),front)*scale)*Shift(-neck);
}

SuitPhysics::Pose SuitPhysics::EvaPose(float thrust){
    // The suit axes already carry the full attitude. Do not apply the last
    // walking heading again. Tuck the wrists forward, clear of the hip clips.
    using namespace AstronautMesh;
    const auto torso=Shift({0,-.91f,0});
    Pose pose;
    pose[Body]=pose[Head]=torso;
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        const auto arm=torso*Pivot({s*.29f,1.48f,0},-.25f-.13f*thrust,s*.025f);
        pose[ArmX+2*i]=arm;
        pose[ForearmX+2*i]=arm*Pivot({s*.34f,1.16f,0},-.65f-.27f*thrust);
        const auto thigh=torso*Pivot({s*hipWidth,.91f,0},-.12f-.09f*thrust);
        pose[ThighX+2*i]=thigh;
        pose[ShinX+2*i]=pose[BootX+i]=thigh*Pivot({s*hipWidth,.49f,0},.25f+.19f*thrust);
    }
    return pose;
}

SuitPhysics::Pose SuitPhysics::Bones(float swim,float phase,float effort,float divePitch) const {
    using namespace AstronautMesh;
    Pose pose;
    const vec3 x=Horizontal(Side(heading));
    const float lean=glm::mix(pitch.angle+lookPitch.angle,.86f+.26f*effort+divePitch,swim);
    auto axes=BodyAxes(1-swim);
    mat4 root=glm::rotate(axes,lean,{1,0,0})*Shift({0,-.91f,0});
    // Sit back over the heels as the chest leans forward. Leave the
    // controller and camera at their support point. Each leg limits the
    // available hip travel on slopes and during the first half of a squat.
    const vec3 forward=Horizontal(heading);
    float setback=(.165f*stance.x+.058f*stance.y)*(1.f-swim);
    if(setback>0){
        constexpr float reach=upper+lower-.0001f;
        for(int i=0;i<2;++i){
            const Foot& foot=feet[i];
            const vec3 hip(root*glm::vec4(i?-hipWidth:hipWidth,.91f,0,1));
            const vec3 ankle=Horizontal(foot.offset)+(foot.height-pelvis)*up+foot.normal*sole;
            const vec3 span=ankle-hip;
            const float along=glm::dot(span,forward);
            const float limit=std::sqrt(std::max(0.f,reach*reach-glm::dot(span,span)+along*along))-along;
            setback=std::min(setback,limit);
        }
        root[3]-=glm::vec4(forward*std::max(0.f,setback),0);
    }
    pose[Body]=root;
    pose[Head]=root*Pivot({0,1.59f,0},glm::mix(neck.angle,-.69f,swim),-.65f*roll.angle*(1-swim));
    Leg legs[2];
    const float stroke=swim!=0?std::sin(phase):0;
    const float kickLift=swim!=0?std::cos(phase):0;
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        const float wave=s*stroke,lift=s*kickLift;
        float shoulder=glm::mix(shoulders[i].angle,-1.18f-.97f*wave*(.32f+.68f*effort),swim);
        float elbow=glm::mix(elbows[i].angle,-.78f-.37f*lift,swim);
        auto arm=root*Pivot({s*.29f,1.48f,0},shoulder,s*glm::mix(spread.angle,.67f+.41f*lift,swim));
        pose[ArmX+2*i]=arm;
        pose[ForearmX+2*i]=arm*Pivot({s*.34f,1.16f,0},elbow);

        const vec3 bindHip(s*hipWidth,.91f,0),bindAnkle(s*hipWidth,sole,0);
        const Foot& foot=feet[i];
        const vec3 hip(root*glm::vec4(bindHip,1));
        vec3 ground=Horizontal(foot.offset)+(foot.height-pelvis)*up+foot.normal*sole;
        if(!foot.planted && swim<1){
            // Keep a raised ankle out of the opposite thigh during a
            // pivot. The planted foot always retains its terrain target.
            const float raised=glm::smoothstep(-.46f,-.20f,ground.y);
            ground+=s*x*(raised*std::max(0.f,.11f-s*glm::dot(ground,x)));
            // Pull the trailing heel up as the leg extends. Clamping the
            // full 3D vector instead pulls it sideways into the other boot.
            vec3 span=ground-hip;
            constexpr float reach=upper+lower-.001f;
            const float horizontal=span.x*span.x+span.z*span.z;
            ground.y=std::max(ground.y,hip.y-std::sqrt(std::max(.04f,reach*reach-horizontal)));
        }
        vec3 target=ground,normal=foot.normal;
        vec3 right=glm::normalize(glm::cross(foot.normal,Horizontal(foot.forward)));
        if(swim!=0){
            const vec3 bindKnee(s*hipWidth,.49f,0);
            const mat4 kick=root*Pivot(bindHip,-.23f*wave,.045f*s)*Pivot(bindKnee,.27f+.21f*lift);
            target=glm::mix(ground,vec3(kick*glm::vec4(bindAnkle,1)),swim);
            normal=glm::mix(normal,vec3(kick[1]),swim);
            right=glm::mix(right,vec3(kick[0]),swim);
        }
        // Two rigid links solve each leg independently. Project the knee
        // pole into the plane normal to the hip-to-ankle axis.
        float distance=glm::length(target-hip);
        vec3 dir=distance>.0001f?(target-hip)/distance:-up;
        float d=glm::clamp(distance,.21f,upper+lower-.0001f);
        float along=(upper*upper-lower*lower+d*d)/(2*d);
        // Track the toe as well as the hip. A slight outward bias leaves
        // space for the kneepads when the support leg is compressed.
        const float out=.10f+1.6f*movement.track+.19f*stance.x+.06f*stance.y;
        vec3 bend=Horizontal(heading+.55f*(1-swim)*(foot.forward-heading))+out*s*x;
        auto pole=UnitOr(bend-dir*glm::dot(bend,dir),glm::cross(dir,x));
        vec3 ankle=hip+dir*d;
        legs[i]={hip,ankle,hip+dir*along,pole*std::sqrt(std::max(0.f,upper*upper-along*along)),dir};
        normal=UnitOr(normal,up);
        right=UnitOr(right,x);
        auto toe=UnitOr(glm::cross(right,normal),Horizontal(heading));
        pose[BootX+i]=Shift(ankle)*mat4(glm::mat3(glm::cross(normal,toe),normal,toe))*Shift(-bindAnkle);
    }
    SeparateKnees(legs[0],legs[1],x);
    for(int i=0;i<2;++i){
        const auto& leg=legs[i];
        const float side=i?-hipWidth:hipWidth;
        pose[ThighX+2*i]=Segment(leg.hip,leg.Knee(),{side,.91f,0},x);
        pose[ShinX+2*i]=Segment(leg.Knee(),leg.ankle,{side,.49f,0},x);
    }
    ClearSleeves(pose,legs);
    return pose;
}
