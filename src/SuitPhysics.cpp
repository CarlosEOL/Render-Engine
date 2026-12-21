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
// Keep a small bend at full extension. Near a locked knee a millimetre
// of ankle travel otherwise produces a large change in shin angle.
constexpr float legReach=upper+lower-.008f;
constexpr float maxStepHeight=.40f;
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
mat4 Pivot(vec3 joint,float pitch,float roll=0,float yaw=0){
    auto m=Shift(joint);
    if(yaw!=0)m=glm::rotate(m,yaw,up);
    m=glm::rotate(m,pitch,{1,0,0});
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
float BootExtent(vec2 forward,vec2 axis,float radius=.104f){
    float z=glm::dot(forward,axis);
    return radius*std::abs(glm::dot(Side(forward),axis))+std::max(.226f*z,-.126f*z);
}
vec2 ClearBoot(vec2 offset,vec2 forward,vec2 outward,const SuitPhysics::Foot& stance,float radius){
    float gap=glm::dot(offset-stance.offset,outward);
    float need=BootExtent(stance.forward,outward,radius)+BootExtent(forward,-outward,radius);
    if(gap>=need)return offset;
    // During a turn the boots can already be apart heel to toe. Avoid
    // shoving a foot sideways by the entire length of the opposite boot.
    vec2 along=Side(outward);
    const float separation=glm::dot(offset-stance.offset,along);
    if(separation<0)along=-along;
    float depth=BootExtent(stance.forward,along,radius)+BootExtent(forward,-along,radius);
    need=glm::mix(need,2.f*radius,glm::smoothstep(depth-.08f,depth+.085f,std::abs(separation)));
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
    Capsule Thigh(float inset=0) const {return {hip,Knee(),.119f-inset};}
    Capsule Shin(float inset=0) const {return {Knee(),ankle,.104f-inset};}
};

void SeparateKnees(Leg& a,Leg& b,vec3 lateral,float inset){
    // Rotating around the hip-ankle line preserves both bone lengths and
    // both sole contacts. Limit the swivel on nearly extended legs.
    for(int pass=0;pass<4;++pass){
        Contact hit;
        for(auto first:{a.Thigh(inset),a.Shin(inset)})
            for(auto second:{b.Thigh(inset),b.Shin(inset)})hit.Test(first,second);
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

// Leave the floor contact in terrain space for collision, braking and cabin
// step-down checks. Only the joint solver rolls the stance leg over the toe.
SuitPhysics::Foot SuitPhysics::LoadedFoot(Foot contact) const {
    if(!contact.planted || (style!=AstronautMesh::Style::Man && style!=AstronautMesh::Style::Woman))
        return contact;
    const float behind=-glm::dot(contact.offset,contact.forward);
    const float pace=glm::dot(velocity,contact.forward);
    if(behind<=.05f || pace<=.45f)return contact;
    const float push=glm::smoothstep(.05f,style==AstronautMesh::Style::Woman?.285f:.315f,behind)
        *glm::smoothstep(.45f,1.25f,pace)*glm::smoothstep(.78f,.98f,contact.normal.y)
        *glm::smoothstep(.75f,.97f,glm::dot(heading,contact.forward))*(1.f-stance.x-stance.y);
    const float angle=push*((movement.civilian?.27f:.20f)+.19f*glm::smoothstep(1.7f,3.8f,pace));
    const auto right=glm::normalize(glm::cross(contact.normal,Horizontal(contact.forward)));
    const auto toe=glm::cross(right,contact.normal);
    const auto rotated=contact.normal*std::cos(angle)+toe*std::sin(angle);
    const auto shift=.21f*(toe-glm::cross(right,rotated));
    contact.offset+=vec2(shift.x,shift.z);
    contact.height+=shift.y;
    contact.normal=rotated;
    return contact;
}

void SuitPhysics::SetMovement(const Appearance::Look& look,bool crouch,bool sneak){
    adultScale=unsigned(style)<2?Appearance::HeightScale(look):1.f;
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
        {.90f,.89f,.66f,.78f, .062f,-.029f,-.043f,-.008f}, // reserved
        {1.05f,1.12f,.91f,1.06f,-.040f,.010f,-.044f,-.010f} // feminine
    };
    static_assert(std::size(profiles)==options[Personality].Max()+1);
    movement=profiles[look[Personality]<std::size(profiles)?look[Personality]:0];
    movement.runway=look[Personality]==feminine;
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
    movement.civilian=look[Mode]!=0;
    if(movement.civilian){
        // Shoes can pass closer together. A longer, narrower stride needs
        // less lateral weight transfer. Keep space for a skirt at the hips.
        movement.track=std::max(-.05f,movement.track-.037f);
        movement.sway*=.72f;
        movement.spread-=look[Bottom]>=4 && look[Bottom]<Briefs?.016f:.075f;
        movement.elbow+=.072f;
    }
}

void SuitPhysics::Jump(){
    if(initialized && !airborne && (swing>=0 || feet[0].planted || feet[1].planted))jumpRequested=true;
}

vec2 SuitPhysics::Advance(float seconds,vec2 input,vec2 forward,bool run,float g,float immersion,const Floor& floor,
                          bool firstPerson,float elevation){
    footfall=-1;
    contact={};
    brakeOutput=0;
    brakeDeltaV=0;
    if(style!=AstronautMesh::Style::Man && style!=AstronautMesh::Style::Woman)movement={};
    vec2 travel(0);
    const Floor local=[&](vec2 p){return floor(travel+p);};
    // A turning boot can overhang the edge of a ramp. A high surface beyond
    // it is a wall, not a foothold. Keep the full terrain for collision checks.
    float support=0;
    const Floor footing=[&](vec2 p){
        const float height=local(p);
        return height>support+maxStepHeight?support:height;
    };
    if(!initialized || (!airborne && swing<0 && !feet[0].planted && !feet[1].planted && immersion<.99f)){
        if(!initialized)heading=forward;
        support=local({});
        for(int i=0;i<2;++i)feet[i]=Probe(Side(heading)*((i?-1.f:1.f)*(.16f+movement.track)),heading,footing);
        pelvis=std::min(feet[0].height,feet[1].height)+.88f;
        initialized=true;
    }
    vec2 desired=forward*input.y-Side(forward)*input.x;
    desired/=std::max(1.f,glm::length(desired));
    // A small spacing correction is a shuffle, even in chase view.
    // Use the ordinary strafe contacts without turning the camera or hips.
    if(keepHeading && !firstPerson){
        forward=heading;
        firstPerson=true;
        elevation=0;
    }
    keepHeading=false;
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
        if(swing>=0){
            liftOff.offset-=delta;
            pushOff.offset-=delta;
        }
        const float speed=glm::length(velocity);
        const float pace=glm::smoothstep(1.65f,3.8f,speed/gravityScale);
        // Let the stance open up again when backing up, turning, or crouching.
        runwayWeight=0;
        if(movement.runway && !airborne && !jumpRequested){
            const float forwardTravel=glm::dot(velocity,heading)/std::max(.01f,speed);
            runwayWeight=glm::smoothstep(.18f,1.1f,speed/gravityScale)*glm::smoothstep(.65f,.98f,forwardTravel)
                         *(1.f-stance.x-stance.y)*(1.f-immersion);
        }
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
            support=local({});
            if(airborne)support=std::max(support,pelvis-.88f);
            Gait(h,g,pace,speed,footing,firstPerson);
        }
        jumpRequested=false;
        Balance(h,g,(velocity-before)/h,pace,speed,immersion);
        if(!airborne && immersion<.99f && (feet[0].planted || feet[1].planted)){
            // Project after joint integration too. Torso roll changes the
            // vertical and lateral position of each hip independently.
            const float limit=SupportHeight(BodyAxes(1,true));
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
    const float inputLength=glm::length(desired);
    const bool moving=inputLength>.001f;
    // Brake into a reversal and turn on the loaded foot before driving
    // off in the new direction. In first person the hips stay under the
    // view, so a fast side shuffle or backpedal has a shorter reach.
    if(moving && !airborne && water<.95f){
        const float alignment=glm::dot(heading,desired)/inputLength;
        if(!firstPerson){
            speed*=1.f-.94f*(1.f-glm::smoothstep(-.58f,.83f,alignment));
        }else if(run && StanceSpeed()==1.f){
            const float shuffle=.53f+.19f*glm::smoothstep(.2f,.92f,-alignment);
            speed*=glm::mix(shuffle,1.f,glm::smoothstep(.35f,.96f,alignment));
        }
    }
    vec2 change=desired*speed-velocity;
    float traction=glm::mix((airborne?.14f:1.35f)*g,5.f,water);
    // Releasing sprint or changing grade cannot shed more speed than
    // the available traction permits in a single step.
    const float brakingLimit=glm::length(velocity)-traction*dt;
    float response=1-std::exp(-dt*glm::mix(14.f,4.4f,water));
    velocity+=change*std::min(response,traction*dt/std::max(.0001f,glm::length(change)));
    const float travel=glm::length(velocity);
    if(firstPerson){
        FaceView(dt,forward,elevation,moving);
    }else{
        pivoting=false;
        lookYaw.Drive(0,0,19,dt);
        lookPitch.Drive(0,0,14,dt);
        // Turn into the requested heading more slowly while carrying
        // sprint momentum. Switching between velocity and input as each
        // crosses an angle threshold makes the hips oscillate in a turn.
        if(moving){
            const vec2 aim=airborne && travel>.18f?velocity/travel:desired;
            const float rate=8.f-4.6f*glm::smoothstep(1.3f,3.6f,travel);
            heading=Turn(heading,aim,dt*rate);
        }
    }
    if(!airborne && swing>=0)
        heading=Turn(feet[next].forward,heading,.95f);
    if(travel<.004f)velocity=vec2(0);
    else if(water<.95f){
        const vec2 dir=velocity/travel;
        float base=floor(vec2(0));
        if(airborne)base=std::max(base,pelvis-.88f);
        const float rise=floor(dir*.32f)-base;
        // Reject a ledge taller than the suit can step over. Grade also
        // reduces horizontal speed for a given distance along the ground.
        if(rise>maxStepHeight){
            // The gait blocks tall ledges before a mesh sweep. Estimate the
            // face direction at the riser so skating along it is harmless.
            if(SuitImpact::Hard(travel)){
                float nearEdge=0,farEdge=.32f;
                for(int i=0;i<5;++i){
                    const float mid=.5f*(nearEdge+farEdge);
                    if(floor(dir*mid)>base+maxStepHeight)farEdge=mid;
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
            const float limit=std::max(brakingLimit,speed/std::sqrt(1+slope*slope));
            velocity*=std::min(1.f,limit/travel);
            if(swing>=0 && feet[next].planted){
                // Brake into a tight pivot if the loaded ankle would fall
                // too far behind the hip before the other foot lands.
                const vec2 span=Side(heading)*(next?-hipWidth:hipWidth)-feet[next].offset;
                const float length=glm::length(span);
                if(length>.24f){
                    const vec2 away=span/length;
                    const float available=std::max(0.f,.52f-length);
                    const float remaining=std::max(dt,(supportEnd-stride)*duration);
                    const float excess=glm::dot(velocity,away)-available/remaining;
                    // Give the swinging leg time to finish its shortened
                    // step. Avoid an abrupt velocity cut at the threshold.
                    velocity-=away*glm::clamp(excess,0.f,traction*dt);
                }
            }
        }
    }
}

void SuitPhysics::Gait(float dt,float gravity,float run,float speed,const Floor& floor,bool firstPerson){
    const vec2 side=Side(heading);
    // Only steer the swinging foot. Leave enough space between the soles
    // for the actual footwear, even when two narrow steps pass each other.
    const float width=.16f+movement.track+.025f*stance.x;
    const float radius=movement.runway && movement.civilian?.075f:.116f;
    const float wide=width-runwayWeight*std::min(.046f-.015f*run,width-radius-.005f);
    auto home=[&](int i){return side*(i?-wide:wide);};
    impact*=std::exp(-dt*8);
    auto beginFlight=[&](){
        airborne=true;
        swing=-1;
        flightTime=0;
        flightDrop=StanceDrop();
        lead=glm::dot(feet[0].offset-feet[1].offset,heading)>=0?0:1;
        for(int i=0;i<2;++i){
            takeoff[i]=LoadedFoot(feet[i]);
            feet[i].planted=false;
            takeoff[i].planted=false;
            takeoff[i].height-=pelvis;
        }
    };
    if(jumpRequested && !airborne){
        beginFlight();
        verticalSpeed=2.15f;
    }
    if(airborne){
        if(verticalSpeed<0){
            if(packEnabled){
                const double burn=SuitPack::Brake(-verticalSpeed,gravity,airDensity,dt,brakeOutput);
                brakeDeltaV+=burn;
                verticalSpeed+=float(burn);
            }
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
            const float lift=movement.lift*tuck*(1.f-2.f*flightDrop)*(i==lead?.20f:.085f)*(woman?1.07f:1.f)
                            *(movement.civilian?1.16f:1.f);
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

    const bool small=AstronautMesh::Scale(style)<1;
    const float strideScale=small?.64f:style==AstronautMesh::Style::Aurora?.84f:
                            style==AstronautMesh::Style::Woman?.91f:1.f;
    // Low stances take shorter, quieter steps with a longer support phase.
    // Keep the sprint at its normal reach so the loaded ankle never
    // triggers braking just because the player changed outfits.
    const float stepScale=movement.civilian?std::min(1.055f,movement.step+.04f*(1.f-run)):movement.step;
    const float alignment=glm::dot(heading,velocity)/std::max(.01f,speed);
    const float upright=(small || style==AstronautMesh::Style::Aurora)?0.f:
        glm::smoothstep(.68f,.98f,alignment)*(1.f-stance.x-stance.y);
    // At a run, step length includes the distance travelled between toe-off
    // and the other heel landing. Only the contact interval limits leg reach.
    const float stepLength=glm::mix(.55f+.10f*upright,.70f+.69f*upright,run)*strideScale*stepScale*
                           (1.f-.27f*stance.x-.18f*stance.y);
    const float period=glm::clamp((.39f+.08f*upright)*std::sqrt(9.81f/gravity),.26f,.65f)*strideScale*stepScale*
                       (1.f+.24f*stance.x+.2f*stance.y);
    // Short pivot steps let the hips catch up to a direction change before
    // the stance leg is stretched across the path of the swinging foot.
    const float lateral=glm::dot(velocity,side);
    const bool strafe=firstPerson && !pivoting;
    const float plantedYaw=glm::dot(heading,feet[swing<0?1-next:next].forward);
    const float turn=glm::smoothstep(.05f,.55f,speed)*
        (1-glm::smoothstep(.66f,.97f,strafe?plantedYaw:std::min(plantedYaw,alignment)));
    // First-person side steps close and reopen the stance. Give the
    // leading foot room before asking the trailing foot to follow.
    const float sideTime=strafe?.42f/std::max(.1f,std::abs(lateral)):period;
    const float stepTime=glm::mix(std::min({pivoting?.20f:period,stepLength/std::max(.1f,speed),sideTime}),.145f,turn);
    if(swing<0){
        auto misplaced=[&](int i){
            return !feet[i].planted || glm::length(feet[i].offset-home(i))>.065f ||
                   glm::dot(feet[i].forward,heading)<.96f;
        };
        if(speed<.09f && !misplaced(next))next=1-next;
        if(strafe && std::abs(lateral)>.8f*speed && !misplaced(0) && !misplaced(1))
            next=lateral>0?0:1;
        if(speed>=.09f || misplaced(next)){
            swing=next;
            next=1-next;
            liftOff=LoadedFoot(feet[swing]);
            stride=0;
            // From rest there is no forward lead on the first support foot.
            // A short collecting step avoids stretching it through a full stride.
            duration=speed<.09f?std::min(.23f,stepTime):stepTime*(speed<.35f?.62f:1.f);
            supportEnd=1.f-.54f*run*upright;
            // Probe the mid-step before lifting over a rock or a ridge.
            auto middle=.5f*(liftOff.offset+home(swing)+velocity*(1.5f*duration));
            // The swing already interpolates up the slope. Add clearance
            // only for a ridge above that path, not the entire uphill rise.
            const float end=floor(2.f*middle-liftOff.offset);
            clearance=glm::clamp(floor(middle)-.5f*(liftOff.height+end),0.f,.22f);
        }
    }
    // The hip frame is unchanged until Balance integrates the joints.
    const auto hips=BodyAxes(1,true);
    float stepDown=0,landingLimit=1e20f;
    if(swing>=0){
        auto& foot=feet[swing];
        // Accelerating or turning mid-step can exhaust the support leg's
        // reach before the original swing duration elapses.
        // Do not switch an already loaded foot to mid-recovery when the
        // player accelerates. Finish the short step before lengthening.
        duration=std::min({duration,stepTime,.74f/(std::max(.1f,speed)*supportEnd)});
        // Only a trailing support boot can run out of reach. A newly
        // planted boot is just as far ahead at the start of the stride.
        float trailing=glm::dot(home(next)-feet[next].offset,velocity)/std::max(.01f,speed);
        const float plantedStep=std::min(.74f,stepLength*supportEnd);
        // The pivoting rear foot extends support beyond the hip. Land
        // closer to the centre of mass instead of reaching equally far in
        // both directions and forcing the incoming knee straight.
        const float leadFraction=.5f-(.063f+.037f*run)*upright*glm::smoothstep(.5f,1.35f,speed)*(1.f-turn);
        float travel=glm::smoothstep(std::min(.20f*strideScale,.36f*plantedStep),
                                    (1.f-leadFraction)*plantedStep+.05f,trailing);
        // A reversal can make the new support boot trail immediately.
        // Bound the rate of transfer instead of skipping the entire swing.
        const float settle=1.f-glm::smoothstep(.08f,.70f,speed);
        float rate=1.f/duration+1.65f*settle;
        if(stride<supportEnd && trailing>0){
            const float timeLeft=std::max(dt,(.44f-trailing)/std::max(.01f,speed));
            rate+=glm::clamp((supportEnd-stride)/timeLeft-rate,0.f,4.f);
        }
        const float phase=stride+glm::clamp(travel*supportEnd-stride,dt*rate,dt*(rate+3.f));
        stride=std::min(1.f,phase);
        auto& support=feet[next];
        const vec2 outward=swing?-side:side;
        auto clearGround=[&](Foot& shoe,float margin=0.f){
            const vec2 slope=-vec2(shoe.normal.x,shoe.normal.z)/shoe.normal.y;
            const float grade=glm::dot(slope,shoe.forward);
            shoe.height=std::max(shoe.height,margin+std::max({floor(shoe.offset),
                floor(shoe.offset+.21f*shoe.forward)-.21f*grade,
                floor(shoe.offset-.11f*shoe.forward)+.11f*grade}));
        };
        if(supportEnd<1 && stride>=supportEnd){
            // Roll off the toe, then fold the trailing shin. Keep the anchor
            // in the ground frame until the foot has actually released.
            if(support.planted){
                pushOff=LoadedFoot(support);
                support.planted=false;
                const float rise=-glm::dot(Horizontal(velocity),support.normal)/support.normal.y;
                verticalSpeed=glm::clamp(rise,-1.6f,1.6f)+std::min(1.1f,.5f*gravity*duration*(1-supportEnd));
            }
            const float u=(stride-supportEnd)/(1-supportEnd);
            const float fold=glm::smoothstep(0.f,1.f,u);
            const float amount=(1-supportEnd)/.54f;
            const vec2 back=home(next)-heading*(.47f*strideScale);
            // The toe starts stationary in world space. Match that velocity
            // and then let the foot follow the hips as the knee folds.
            const float elapsed=duration*(stride-supportEnd);
            vec2 heel=glm::mix(pushOff.offset,back,fold*amount)
                      +velocity*(2.f*elapsed*u*(1.f-u)*(1.f-u)*amount);
            // The body may turn while both feet are off the ground. Guide
            // the recovering heel back to its own side before touchdown.
            heel-=outward*fold*std::max(0.f,glm::dot(heel,outward)+radius);
            const vec2 correction=heel-support.offset;
            support.offset+=correction*std::min(1.f,dt*8.f/std::max(.0001f,glm::length(correction)));
            support.height=pushOff.height+amount*fold*movement.lift*(movement.civilian?.26f:.24f);
            support.normal=glm::normalize(pushOff.normal+Horizontal(support.forward)*(.87f*fold*amount));
            clearGround(support);
        }
        // Include the remaining travel so the target is stationary in
        // world space at steady speed. Ease into and out of each plant.
        // Keep the final fractional tick in the travel estimate. Snapping
        // it to one slides the landing foot forward on the last frame.
        vec2 destination=home(swing)+velocity*(duration*(1.f-phase+leadFraction*supportEnd-.32f*turn));
        auto goal=Probe(ClearBoot(destination,heading,outward,feet[next],radius),heading,floor);
        // Anticipate the new reach constraint during the weight transfer.
        // In a corner the next foot can land well outside its usual track.
        // Leave jumps, drops and the flight phase of a run ballistic.
        const float remaining=(1.f-stride)/rate;
        if(support.planted && remaining<.15f && goal.height>=support.height-.10f){
            Foot landing=goal;
            landing.offset-=velocity*remaining;
            const float transfer=8.f-4.5f*upright*(1.f-run);
            landingLimit=LegHeight(hips,swing,landing)+transfer*remaining*remaining;
        }
        float t=glm::smoothstep(0.f,1.f,stride);
        const float supportHeight=support.planted?support.height:pushOff.height;
        float drop=supportHeight-goal.height;
        if(drop>0 && drop<=.4f)
            stepDown=glm::mix(std::max(0.f,supportHeight-liftOff.height),drop,t);
        foot.forward=Turn(liftOff.forward,heading,3.142f*t);
        const float recovery=liftOff.planted?0.f:glm::smoothstep(.02f,.28f,liftOff.height-goal.height);
        const float walk=liftOff.planted?upright*(1-run)*(1-settle):0.f;
        const float liftPhase=stride+.34f*walk*stride*(1.f-stride);
        float arc=4.f*liftPhase*(1.f-liftPhase);
        arc*=arc;
        // A running foot trails toe-down after lift-off and opens into a
        // slight heel lead before contact. Both ends meet the terrain flat.
        const float early=1.f-glm::smoothstep(.22f,.74f,stride);
        // Flexible shoes release the heel sooner and lead with the heel
        // again on approach. No rotation remains when the foot plants.
        const float rollOff=movement.civilian?(.24f+.72f*run+.16f*runwayWeight)*(early-.28f):0.f;
        // The heel lifts while the toe is still near its push-off point.
        // Let the toe clear and present the heel on the last approach.
        const float rock=glm::smoothstep(0.f,.21f,stride)*(1-glm::smoothstep(.22f,.58f,stride))
                        -.6f*glm::smoothstep(.54f,.80f,stride)*(1-glm::smoothstep(.80f,1.f,stride));
        const float ankle=arc*((.51f+.38f*run)*(.56f-stride)+.31f*run*early+rollOff)
                          +.094f*rock*upright*(1-run);
        const float toeRoll=ankle*(1.f-.78f*settle)
                            *(1.f-.88f*recovery*early)
                            *(1.f-.35f*stance.x-.56f*stance.y);
        const float unroll=glm::mix(t,glm::smoothstep(.05f,.69f,stride),recovery);
        foot.normal=glm::normalize(glm::mix(liftOff.normal,goal.normal,unroll)+Horizontal(foot.forward)*toeRoll);
        // Walk off the toe and onto the heel. While the boot rotates at
        // either end, move its centre just enough to keep that edge still.
        const float pivot=(toeRoll>0?.21f:-.11f)*(1.f-1.f/std::sqrt(1.f+toeRoll*toeRoll));
        const vec2 path=goal.offset-liftOff.offset;
        // A running heel is already moving with the body. Match that
        // speed along the new swing and ease to zero at contact.
        const float carry=glm::clamp(glm::dot(velocity,path)/std::max(.001f,rate*glm::dot(path,path)),0.f,1.f);
        const float pass=glm::mix(t,glm::smoothstep(.07f,.98f,stride),walk)+recovery*carry*stride*(1-stride)*(1-stride);
        // Bound late corrections in the ground frame, including on a reversal.
        const vec2 shift=liftOff.offset+path*pass+foot.forward*(walk*pivot)-foot.offset;
        const float span=glm::length(shift),limit=dt*10.f;
        foot.offset=ClearBoot(foot.offset+shift*std::min(1.f,limit/std::max(.0001f,span)),
                              foot.forward,outward,support,radius);
        if(span>limit && stride>=1)goal=Probe(foot.offset,heading,floor);
        // The first step starts near zero speed. Follow the acceleration
        // during swing while retaining the ridge allowance from lift-off.
        const float lift=movement.lift*(movement.civilian?.73f+.51f*run:1.f);
        const float height=clearance+.022f+lift*(.013f+.055f*glm::smoothstep(0.f,.45f,speed*duration)+.095f*run)*
                           (1.f-.4f*stance.x-.62f*stance.y);
        // Keep the swinging toe and heel clear too, including when a turn
        // takes the foot over a different rock than the initial prediction.
        foot.height=glm::mix(liftOff.height,goal.height,t)+height*arc*(1-.83f*recovery)*(1-.55f*settle);
        if(stride>=1){
            foot=goal;
            footfall=swing;
            runningStep=run>.4f;
            swing=-1;
        }else{
            clearGround(foot,.018f*walk*4.f*stride*(1.f-stride));
            foot.planted=false;
        }
    }

    // A short running flight is part of the stride, not a jump or a fall.
    if(!feet[0].planted && !feet[1].planted){
        const float rise=std::min(2.4f*dt,floor(vec2(0))+.68f-StanceDrop()-pelvis);
        pelvis+=std::max(rise,dt*(verticalSpeed-.5f*gravity*dt));
        verticalSpeed-=gravity*dt;
        return;
    }
    // The loaded leg is a unilateral spring. It can push up, but cannot
    // pull the pelvis down over a drop. Gravity supplies the downward force.
    float reach=SupportHeight(hips);
    if(pelvis>reach+.16f){
        beginFlight();
        return;
    }
    // Without a suit, stand taller over the ankle instead of holding a
    // braced half-squat between steps. Retain flexion for running and loads.
    const float extension=(1.f-run)*(1.f-stance.x-stance.y)*
        (movement.civilian?.017f:.012f*upright*glm::smoothstep(.2f,1.2f,speed));
    float rest=reach-.018f+extension-.07f*impact-.035f*run-(swing>=0?stepDown:0.f);
    if(swing>=0){
        // Start bending before the next boot takes weight. Otherwise the
        // reach constraint snaps a nearly straight knee down at contact.
        float halfStep=.5f*speed*stepTime*supportEnd;
        float passing=std::sin(3.14159265f*stride/supportEnd);
        float flex=halfStep*halfStep/(2.f*(upper+lower));
        rest=std::min(rest,feet[next].height+.88f+extension-flex*(1.f-.86f*passing)-.035f*run);
        rest-=.023f*upright*run*passing;
    }
    rest-=StanceDrop();
    float force=std::max(0.f,gravity+650.f*(rest-pelvis)-39.f*verticalSpeed);
    verticalSpeed+=(force-gravity)*dt;
    pelvis+=verticalSpeed*dt;
    if(pelvis>landingLimit){
        pelvis=std::max(landingLimit,pelvis-dt*1.4f);
        verticalSpeed=std::min(0.f,verticalSpeed);
    }
    const float compressed=reach-.29f-.085f*stance.x;
    if(pelvis<compressed){
        // Releasing a stretched trailing leg changes the limit immediately.
        // Let the knee extend into it over time instead of popping upright.
        pelvis=std::min(compressed,pelvis+dt*2.4f);
        verticalSpeed=std::max(0.f,verticalSpeed);
    }
}

mat4 SuitPhysics::BodyAxes(float weight,bool pelvisFrame) const {
    mat4 axes(glm::mat3(Horizontal(Side(heading)),up,Horizontal(heading)));
    axes[3]+=axes[0]*(hipShift.angle*weight);
    const float yaw=twist.angle+(pelvisFrame?hipTurn.angle:0.f);
    const float bank=roll.angle+(pelvisFrame?hipTilt.angle:0.f);
    axes=glm::rotate(axes,yaw*weight+lookYaw.angle,up);
    return glm::rotate(axes,bank*weight,{0,0,1});
}

float SuitPhysics::LegHeight(const mat4& body,int i,const Foot& foot){
    const vec3 hip=vec3(body[3])+vec3(body[0])*(i?-hipWidth:hipWidth);
    const vec3 span=Horizontal(foot.offset)+foot.normal*sole-hip;
    return foot.height+span.y+std::sqrt(std::max(.04f,legReach*legReach-span.x*span.x-span.z*span.z));
}

float SuitPhysics::SupportHeight(const mat4& body) const {
    float reach=1e20f;
    for(int i=0;i<2;++i)if(feet[i].planted)
        reach=std::min(reach,LegHeight(body,i,LoadedFoot(feet[i])));
    return reach;
}

// Torque per unit inertia of an actively balanced, damped joint.
void SuitPhysics::Motor::Drive(float target,float acceleration,float frequency,float dt){
    rate+=dt*(frequency*frequency*(target-angle)-1.7f*frequency*rate+acceleration);
    angle+=dt*rate;
}

void SuitPhysics::Balance(float dt,float gravity,vec2 acceleration,float run,float speed,float water){
    const float g=glm::clamp(gravity,.8f,35.f);
    const vec2 side=Side(heading);
    float forward=glm::clamp(glm::dot(acceleration,heading)/g,-1.f,1.f);
    float lateral=glm::clamp(glm::dot(acceleration,side)/g,-1.f,1.f);
    // Only the loaded foot measures the slope. A raised heel should never
    // pull the chest backwards or roll the whole body to the other side.
    const vec3 ground=feet[0].planted && feet[1].planted?(feet[0].normal+feet[1].normal)*.5f:
                      feet[0].planted?feet[0].normal:feet[1].planted?feet[1].normal:up;
    float slope=-glm::dot(ground,Horizontal(heading));
    float support=float(feet[0].planted)-float(feet[1].planted);
    const float bank=glm::clamp(-.30f*glm::dot(ground,Horizontal(side)),-.22f,.22f);
    float strideAngle=glm::clamp(glm::dot(feet[0].offset-feet[1].offset,heading)*1.45f,-1.f,1.f);
    float weight=(1-water)*(airborne?0.f:1.f);
    const float air=airborne?1.f-water:0.f;
    const float reach=air*glm::smoothstep(-1.7f,1.7f,verticalSpeed);
    const bool woman=style==AstronautMesh::Style::Woman;
    const bool civilian=movement.civilian;
    const float low=stance.x,quiet=stance.y;
    const float brace=.37f*low+.245f*quiet;
    const float lean=civilian?.042f*run-.018f+.24f*brace+.086f*air:0.f;
    const float lowSwing=1.f-.52f*low-.43f*quiet;
    const float advancing=glm::smoothstep(.2f,.91f,glm::dot(velocity,heading))*weight;
    const float walking=advancing*(1.f-low-quiet);
    const float creeping=advancing*(.62f*low+.8f*quiet);
    if(advancing>0){
        // Glide from one support leg to the next and lead the damped arm
        // swing slightly so the opposing wrist arrives at heel strike.
        const float phase=3.14159265f*stride;
        const float sign=next?-1.f:1.f;
        support=glm::mix(support,sign*std::sin(phase+.48f),advancing);
        strideAngle=glm::mix(strideAngle,sign*std::cos(phase+.29f),(walking+creeping)*.84f);
    }
    breath=std::fmod(breath+dt*1.55f,6.2831853f);
    float idle=std::sin(breath)*(1-glm::smoothstep(0.f,.55f,speed));
    // Lean through the weight transfer and recover as the leg extends.
    const float loading=(walking+.36f*creeping)*(.038f+(.011f+.012f*run)*std::sin(6.2831853f*stride+.4f));
    pitch.Drive(weight*(.14f*forward+.21f*slope+.16f*run+.34f*impact+.009f*idle+loading)+
                (1-water)*(brace+movement.lean+lean)+air*((woman?.067f:.04f)+.09f*run),g*std::sin(pitch.angle),15,dt);
    const bool small=AstronautMesh::Scale(style)<1;
    const bool aurora=style==AstronautMesh::Style::Aurora;
    const float flourish=aurora?1.f-run:0.f;
    const float transfer=small?.10f:aurora?.076f+.049f*flourish:woman?.076f:.06f;
    // Shift over the supporting leg, then counterbalance through the torso.
    // Follow actual footfalls so the sway stays in phase on slopes and stops.
    const float runway=runwayWeight*weight;
    const bool adult=woman || style==AstronautMesh::Style::Man;
    // The view can stay forward when strafing or backing up. Use actual
    // travel speed and foot support for the hips in those directions too.
    const float gait=adult?glm::smoothstep(.2f,.91f,speed)*weight*
                           (1.f-low-quiet+.66f*(.62f*low+.8f*quiet)):0.f;
    const float shift=(.022f*walking+.024f*creeping+runway*(civilian?.036f:.019f)
                      +gait*(civilian?.016f:.008f))*support*(1.f-.47f*run);
    hipShift.Drive(shift,0,23.f+9.f*run,dt);
    roll.Drive(weight*(.38f*bank-transfer*movement.sway*lowSwing*support-.12f*lateral)
               +1.55f*hipShift.angle,g*std::sin(roll.angle),15,dt);
    // Counter-rotate the chest against the leading leg. Follow the faster
    // footfalls at a run without losing the damped response on stops.
    float cadence=30.f+18.f*run;
    const float rotation=(woman || aurora?.138f:.105f)+.066f*flourish+(civilian?.048f:0.f);
    const float turn=rotation*(1.f-walking*(.20f-.10f*run))+runway*(.059f-.042f*run);
    twist.Drive(turn*strideAngle*weight*movement.swing*lowSwing,0,cadence,dt);
    // Advance the leading hip against the shoulder swing. Lift the
    // weight-bearing side while the unsupported side drops into its step.
    const float freedom=civilian?1.f:.72f;
    const float lead=(woman?.113f:.095f)*freedom*(1.f-.22f*run)+.032f*runway;
    hipTurn.Drive(-gait*strideAngle*(turn*movement.swing*lowSwing+lead),0,cadence,dt);
    hipTilt.Drive(gait*support*freedom*(woman?.093f:.073f)*(1.f-.3f*run),0,cadence,dt);
    neck.Drive(-.78f*pitch.angle,-forward*4,18,dt);
    const float wings=civilian?.36f*air-.19f*reach:.54f*air-.25f*reach;
    const float posture=std::max(.035f,(small?.34f:.10f)+movement.spread);
    // The knees spread as the hips lower. Civilian arm sockets sit closer
    // to the torso, so they need more outward rotation to clear the thighs.
    const float clearance=(civilian?.085f:.055f)*low;
    spread.Drive(posture+clearance+.32f*std::abs(bank)+.25f*std::abs(lateral)+wings+.25f*impact+
                 (civilian?.38f:.24f)*brace,0,14,dt);
    const float arc=civilian?.38f+.21f*run:.50f+.14f*run+.114f*flourish;
    const float rest=civilian?.072f+.09f*run:0.f;
    for(int i=0;i<2;++i){
        auto& arm=shoulders[i];
        // Preserve the opposing arm through lift-off. Both hands rise to
        // balance the takeoff and fall outward for the approaching ground.
        const float cycle=(i?-1.f:1.f)*strideAngle*arc*lowSwing;
        const float leap=(i==lead?.23f:-.23f)*air*run-.38f*reach;
        const float swingScale=movement.swing+.13f*runway*run;
        arm.Drive((cycle*swingScale+rest-.025f*idle)*weight+leap*movement.swing-.86f*brace,
                  (forward-std::sin(arm.angle))*g/.34f,cadence,dt);
        const float flex=(small?-.58f:aurora?-.30f-.14f*flourish:woman?-.295f:-.21f)+movement.elbow;
        float bend=flex-.79f*run-.35f*impact-.43f*low-.29f*quiet-.28f*reach;
        bend-=runway*(.085f*run+.12f*std::max(0.f,-arm.angle));
        // Let the forearm trail the shoulder and fold on the forward pump.
        // A pressure sleeve has less give than an uncovered elbow.
        if(civilian)bend=std::min(-.045f,bend+.36f*arm.angle-.25f*run-.16f*quiet);
        else bend=std::min(-.06f,bend+walking*(.19f+.09f*run)*arm.angle);
        elbows[i].Drive(bend,-arm.rate*3.f,civilian?26.f:18.f,dt);
    }
}

void SuitPhysics::SizePose(Pose& pose,AstronautMesh::Style style,vec3 anchor,const Appearance::Look& look){
    const float scale=AstronautMesh::Scale(style,look);
    if(scale==1.f)return;
    const auto transform=glm::scale(Shift(anchor*(1.f-scale)),vec3(scale));
    for(auto& joint:pose)joint=transform*joint;
}

void SuitPhysics::AimHead(Pose& pose,vec3 look){
    // Pose coordinates are Y-up in both the planet tangent and ship frame.
    // Unrestricted intermediate aim. The worn rig tracks in torso space.
    auto& head=pose[AstronautMesh::Head];
    constexpr vec3 neck(0,1.59f,0);
    const vec3 pivot(head*glm::vec4(neck,1));
    const vec3 front=UnitOr(look,{0,0,1});
    const vec3 side=UnitOr(glm::cross(up,front),{1,0,0});
    head=Shift(pivot)*mat4(glm::mat3(side,glm::cross(front,side),front))*Shift(-neck);
}

void SuitPhysics::TrackHead(Pose& pose,vec3 look,bool helmeted){
    // Measure the gaze against the animated chest, including reclined
    // seats and spinning decks. The camera can turn independently.
    const auto& body=pose[AstronautMesh::Body];
    auto& head=pose[AstronautMesh::Head];
    const float torso=glm::length(vec3(body[2]));
    const float scale=helmeted?torso:glm::length(vec3(head[2]));
    if(torso<.001f || scale<.001f)return;
    const auto axes=glm::mat3(body)/torso;
    const auto local=UnitOr(glm::transpose(axes)*look,{0,0,1});
    const float horizontal=std::hypot(local.x,local.z);
    const float angle=horizontal>.001f?std::atan2(local.x,local.z):0.f;
    // Ease back towards neutral directly behind the shoulders to avoid
    // snapping from one yaw limit to the opposite as the view crosses 180°.
    const float yaw=glm::clamp(angle,-glm::radians(78.f),glm::radians(78.f))*
        (1.f-glm::smoothstep(glm::radians(145.f),glm::radians(180.f),std::abs(angle)));
    const float elevation=std::atan2(local.y,horizontal);
    const float pitch=helmeted?glm::clamp(elevation,-helmetPitch,helmetPitch):
                               glm::clamp(elevation,-glm::radians(55.f),glm::radians(50.f));
    const vec3 side(std::cos(yaw),0,-std::sin(yaw));
    const vec3 front(std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch));
    // A spherical shell rolls in its bearing. Pivoting at the throat instead
    // swings the helmet off the seal and exposes the neck through the back.
    const vec3 bind=helmeted?helmetCenter:vec3(0,1.59f,0);
    const vec3 pivot((helmeted?body:head)*glm::vec4(bind,1));
    head=Shift(pivot)*mat4(axes*glm::mat3(side,glm::cross(front,side),front)*scale)*Shift(-bind);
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
    const vec3 hipAxis=vec3(BodyAxes(1-swim,true)[0]);
    auto hipSocket=[&](float xOffset){
        return vec3(root[3])+.91f*vec3(root[1])+xOffset*hipAxis;
    };
    // Sit back over the heels as the chest leans forward. Leave the
    // controller and camera at their support point. Each leg limits the
    // available hip travel on slopes and during the first half of a squat.
    const vec3 forward=Horizontal(heading);
    float setback=(.165f*stance.x+.058f*stance.y)*(1.f-swim);
    if(setback>0){
        constexpr float reach=upper+lower-.0001f;
        for(int i=0;i<2;++i){
            const Foot foot=LoadedFoot(feet[i]);
            const vec3 hip=hipSocket(i?-hipWidth:hipWidth);
            const vec3 ankle=Horizontal(foot.offset)+(foot.height-pelvis)*up+foot.normal*sole;
            const vec3 span=ankle-hip;
            const float along=glm::dot(span,forward);
            const float limit=std::sqrt(std::max(0.f,reach*reach-glm::dot(span,span)+along*along))-along;
            setback=std::min(setback,limit);
        }
        root[3]-=glm::vec4(forward*std::max(0.f,setback),0);
    }
    pose[Body]=root;
    // Stabilize gaze against the alternating shoulder swing. Preserve
    // intentional look yaw and rotate about the base of the neck.
    constexpr vec3 throat(0,1.59f,0);
    pose[Head]=root*Pivot(throat,glm::mix(neck.angle,-.69f,swim),-.65f*roll.angle*(1-swim),
                          -.78f*twist.angle*(1-swim));
    Leg legs[2];
    const float stroke=swim!=0?std::sin(phase):0;
    const float kickLift=swim!=0?std::cos(phase):0;
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        const float wave=s*stroke,lift=s*kickLift;
        const float strokeArc=movement.civilian?1.26f:.97f;
        float shoulder=glm::mix(shoulders[i].angle,-1.18f-strokeArc*wave*(.32f+.68f*effort),swim);
        float elbow=glm::mix(elbows[i].angle,-.78f-(movement.civilian?.59f:.37f)*lift,swim);
        // Sweep the driving hand slightly inward and open the returning
        // arm, keeping the elbow and wrist on the same shoulder arc.
        const vec3 socket(s*.29f,1.48f,0);
        const float sweep=(movement.civilian?.24f:.11f)*glm::smoothstep(.04f,.64f,-shoulder-.22f*elbow)*(1-swim);
        auto arm=root*Pivot(socket,shoulder,s*glm::mix(spread.angle,.67f+.41f*lift,swim),-s*sweep);
        pose[ArmX+2*i]=arm;
        pose[ForearmX+2*i]=arm*Pivot({s*.34f,1.16f,0},elbow);

        const vec3 bindHip(s*hipWidth,.91f,0),bindAnkle(s*hipWidth,sole,0);
        const Foot foot=LoadedFoot(feet[i]);
        const vec3 hip=hipSocket(bindHip.x);
        vec3 ground=Horizontal(foot.offset)+(foot.height-pelvis)*up+foot.normal*sole;
        if(!foot.planted && swim<1){
            // Keep a raised ankle out of the opposite thigh during a
            // pivot. The planted foot always retains its terrain target.
            const float raised=glm::smoothstep(-.46f,-.20f,ground.y);
            ground+=s*x*(raised*std::max(0.f,hipWidth-s*glm::dot(ground,x)));
            // Pull the trailing heel up as the leg extends. Clamping the
            // full 3D vector instead pulls it sideways into the other boot.
            vec3 span=ground-hip;
            const float horizontal=span.x*span.x+span.z*span.z;
            const float limit=hip.y-std::sqrt(std::max(.04f,legReach*legReach-horizontal));
            // Round off the reach limit during swing. Taper at both ends
            // so the smoothing itself cannot lift a toe off its contact.
            const float width=swing==i?.046f*glm::smoothstep(0.f,.15f,std::min(stride,1.f-stride)):0.f;
            const float edge=std::max(0.f,width-std::abs(ground.y-limit));
            ground.y=std::max(ground.y,limit)+edge*edge/(4.f*std::max(.0001f,width));
        }
        vec3 target=ground,normal=foot.normal;
        vec3 right=glm::normalize(glm::cross(foot.normal,Horizontal(foot.forward)));
        if(swim!=0){
            const vec3 bindKnee(s*hipWidth,.49f,0);
            const float flutter=movement.civilian?.31f:.23f;
            const mat4 kick=root*Pivot(bindHip,-flutter*wave,.045f*s)*Pivot(bindKnee,.27f+.21f*lift);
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
        // With the heel folded up close to the hip the forward pole can
        // become nearly parallel to the shin. Guide this knee outward.
        const float folded=(1-swim)*glm::smoothstep(-.44f,-.19f,target.y);
        const float out=.10f+1.6f*movement.track+.19f*stance.x+.06f*stance.y+.32f*folded;
        vec3 bend=Horizontal(heading+.55f*(1-swim)*(foot.forward-heading))+out*s*x;
        auto pole=UnitOr(bend-dir*glm::dot(bend,dir),glm::cross(dir,x));
        vec3 ankle=hip+dir*d;
        legs[i]={hip,ankle,hip+dir*along,pole*std::sqrt(std::max(0.f,upper*upper-along*along)),dir};
        normal=UnitOr(normal,up);
        right=UnitOr(right,x);
        auto toe=UnitOr(glm::cross(right,normal),Horizontal(heading));
        pose[BootX+i]=Shift(ankle)*mat4(glm::mat3(glm::cross(normal,toe),normal,toe))*Shift(-bindAnkle);
    }
    SeparateKnees(legs[0],legs[1],x,movement.runway && movement.civilian?.030f:0.f);
    for(int i=0;i<2;++i){
        const auto& leg=legs[i];
        const float side=i?-hipWidth:hipWidth;
        pose[ThighX+2*i]=Segment(leg.hip,leg.Knee(),{side,.91f,0},x);
        pose[ShinX+2*i]=Segment(leg.Knee(),leg.ankle,{side,.49f,0},x);
    }
    ClearSleeves(pose,legs);
    return pose;
}
