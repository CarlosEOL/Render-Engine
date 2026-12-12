#include "SuitPhysics.h"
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
    return glm::translate(glm::rotate(m,roll,{0,0,1}),-joint);
}
mat4 Segment(vec3 start,vec3 end,vec3 bind,vec3 lateral){
    vec3 y=glm::normalize(start-end);
    vec3 z=UnitOr(glm::cross(lateral,y),glm::cross(lateral,up));
    return Shift(start)*mat4(glm::mat3(glm::cross(y,z),y,z))*Shift(-bind);
}
}

SuitPhysics::Foot SuitPhysics::Probe(vec2 p,vec2 f,const Floor& floor){
    // Fit the sole to the footprint, then lift it clear of the highest
    // residual. A ledge under the toe must not drive the heel underground.
    const vec2 x=Side(f)*.09f;
    float toe=floor(p+f*.21f),heel=floor(p-f*.11f);
    float left=floor(p+x),right=floor(p-x);
    vec2 slope=f*((toe-heel)/.32f)+Side(f)*((left-right)/.18f);
    slope*=.82f/std::max(.82f,glm::length(slope));
    float h=std::max({floor(p),toe-.21f*glm::dot(slope,f),heel+.11f*glm::dot(slope,f),
                      left-glm::dot(slope,x),right+glm::dot(slope,x)});
    return {p,f,glm::normalize(up-Horizontal(slope)),h,true};
}

void SuitPhysics::Jump(){
    if(initialized && !airborne && (feet[0].planted || feet[1].planted))jumpRequested=true;
}

vec2 SuitPhysics::Advance(float seconds,vec2 input,vec2 forward,bool run,float g,float immersion,const Floor& floor){
    if(!initialized || (!airborne && !feet[0].planted && !feet[1].planted && immersion<.99f)){
        if(!initialized)heading=forward;
        for(int i=0;i<2;++i)feet[i]=Probe(Side(heading)*(i?-.16f:.16f),heading,floor);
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
    for(int n=0;n<steps && dt>0;++n){
        float h=dt/steps;
        const vec2 before=velocity;
        Integrate(h,desired,run,g,immersion,local);
        const vec2 delta=velocity*h;
        travel+=delta;
        // The origin follows the player. Stance contacts stay fixed in the
        // planet frame, including through camera or heading changes.
        if(swing>=0)liftOff.offset-=delta;
        const float pace=glm::smoothstep(1.65f,3.8f,glm::length(velocity)/glm::clamp(std::sqrt(g/9.81f),.53f,1.16f));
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

void SuitPhysics::Integrate(float dt,vec2 desired,bool run,float g,float water,const Floor& floor){
    const float scale=glm::clamp(std::sqrt(g/9.81f),.53f,1.16f);
    float speed=glm::mix((run?4.3f:1.55f)*scale,run?2.15f:1.15f,water);
    if(glm::length(desired)>.001f)heading=Turn(heading,desired,dt*8.f);
    vec2 change=desired*speed-velocity;
    float traction=glm::mix((airborne?.14f:1.35f)*g,5.f,water);
    float response=1-std::exp(-dt*glm::mix(14.f,4.4f,water));
    velocity+=change*std::min(response,traction*dt/std::max(.0001f,glm::length(change)));
    if(glm::length(velocity)<.004f)velocity=vec2(0);
    else if(water<.95f){
        vec2 dir=glm::normalize(velocity);
        float rise=floor(dir*.32f)-floor(vec2(0));
        if(airborne)rise-=std::max(0.f,pelvis-.88f-floor(vec2(0)));
        // Reject a ledge taller than the suit can step over. Grade also
        // reduces horizontal speed for a given distance along the ground.
        if(rise>.40f)velocity=vec2(0);
        else if(!airborne){
            float slope=rise/.32f;
            velocity*=std::min(1.f,speed/(glm::length(velocity)*std::sqrt(1+slope*slope)));
        }
    }
}

void SuitPhysics::Gait(float dt,float gravity,float run,const Floor& floor){
    const vec2 side=Side(heading);
    auto home=[&](int i){return side*(i?-.16f:.16f);};
    impact*=std::exp(-dt*8);
    auto beginFlight=[&](){
        airborne=true;
        swing=-1;
        flightTime=0;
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
        pelvis+=dt*(verticalSpeed-.5f*gravity*dt);
        verticalSpeed-=gravity*dt;
        flightTime+=dt;
        // Carry the departing stride into the jump, then open the legs
        // for contact as the ground approaches, even in low gravity.
        float blend=glm::smoothstep(0.f,std::min(.16f,1.9f/gravity),flightTime);
        for(int i=0;i<2;++i){
            const auto& start=takeoff[i];
            vec2 landing=home(i)+heading*(i==lead?.085f:-.085f);
            feet[i]=Probe(glm::mix(start.offset,landing,blend),Turn(start.forward,heading,3.142f*blend),floor);
        }
        // Absorb an uneven touchdown with the higher knee. A single tall
        // foothold must not keep resetting flight before the other foot lands.
        float low=std::min(feet[0].height,feet[1].height);
        float high=std::max(feet[0].height,feet[1].height);
        bool landed=verticalSpeed<=0 && pelvis<=.87f+std::max(low,high-.31f);
        for(int i=0;i<2;++i){
            auto& foot=feet[i];
            float tuck=glm::smoothstep(0.f,.28f,pelvis-foot.height-.87f);
            float soleHeight=pelvis+glm::mix(takeoff[i].height,-.87f+tuck*(i==lead?.2f:.085f),blend);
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
    const float stepLength=glm::mix(.55f,.70f,run);
    const float period=glm::clamp(.39f*std::sqrt(9.81f/gravity),.26f,.65f);
    const float stepTime=std::min(period,stepLength/std::max(.1f,speed));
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
            clearance=.035f+.055f*glm::smoothstep(0.f,.45f,speed*duration)+.095f*run;
            // Probe the mid-step before lifting over a rock or a ridge.
            auto middle=.5f*(liftOff.offset+home(swing)+velocity*(1.5f*duration));
            clearance+=glm::clamp(floor(middle)-liftOff.height,0.f,.32f);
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
        float travel=glm::smoothstep(.20f,.5f*stepLength+.05f,trailing);
        stride=std::min(1.f,std::max(travel,stride+dt/duration));
        // Include the remaining travel so the target is stationary in
        // world space at steady speed. Ease into and out of each plant.
        auto goal=Probe(home(swing)+velocity*(duration*(1.5f-stride)),heading,floor);
        float t=glm::smoothstep(0.f,1.f,stride);
        float drop=feet[next].height-goal.height;
        if(drop>0 && drop<=.4f)
            stepDown=glm::mix(std::max(0.f,feet[next].height-liftOff.height),drop,t);
        foot.offset=glm::mix(liftOff.offset,goal.offset,t);
        foot.forward=Turn(liftOff.forward,heading,3.142f*t);
        float arc=4.f*stride*(1.f-stride);
        arc*=arc;
        float toeRoll=(.40f+.29f*run)*arc*(.60f-stride);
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
    float force=std::max(0.f,gravity+650.f*(rest-pelvis)-39.f*verticalSpeed);
    verticalSpeed+=(force-gravity)*dt;
    pelvis+=verticalSpeed*dt;
    if(pelvis<reach-.29f){
        pelvis=reach-.29f;
        verticalSpeed=std::max(0.f,verticalSpeed);
    }
}

mat4 SuitPhysics::BodyAxes(float weight) const {
    mat4 axes(glm::mat3(Horizontal(Side(heading)),up,Horizontal(heading)));
    axes=glm::rotate(axes,twist.angle*weight,up);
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
    breath=std::fmod(breath+dt*1.55f,6.2831853f);
    float idle=std::sin(breath)*(1-glm::smoothstep(0.f,.55f,glm::length(velocity)));
    pitch.Drive(weight*(.14f*forward+.21f*slope+.16f*run+.34f*impact+.009f*idle),g*std::sin(pitch.angle),15,dt);
    roll.Drive(weight*(.38f*bank-.06f*support-.12f*lateral),g*std::sin(roll.angle),15,dt);
    // Counter-rotate the chest against the leading leg. Follow the faster
    // footfalls at a run without losing the damped response on stops.
    float cadence=30.f+18.f*run;
    twist.Drive(.105f*strideAngle*weight,0,cadence,dt);
    neck.Drive(-.78f*pitch.angle,-forward*4,18,dt);
    spread.Drive(.10f+.32f*std::abs(bank)+.25f*std::abs(lateral)+(airborne?.55f:0.f)+.25f*impact,0,14,dt);
    for(int i=0;i<2;++i){
        auto& arm=shoulders[i];
        arm.Drive(((i?-1.f:1.f)*strideAngle*(.58f+.16f*run)-.025f*idle)*weight,
                  (forward-std::sin(arm.angle))*g/.34f,cadence,dt);
        elbows[i].Drive(-.21f-.79f*run-.35f*impact,-arm.rate*3.f,18,dt);
    }
}

SuitPhysics::Pose SuitPhysics::Bones(float swim,float phase,float effort,float divePitch) const {
    using namespace AstronautMesh;
    Pose pose;
    const vec3 x=Horizontal(Side(heading));
    const float lean=glm::mix(pitch.angle,.86f+.26f*effort+divePitch,swim);
    auto axes=BodyAxes(1-swim);
    const mat4 root=glm::rotate(axes,lean,{1,0,0})*Shift({0,-.91f,0});
    pose[Body]=root;
    pose[Head]=root*Pivot({0,1.59f,0},glm::mix(neck.angle,-.69f,swim),-.65f*roll.angle*(1-swim));
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        float wave=s*std::sin(phase),lift=s*std::cos(phase);
        float shoulder=glm::mix(shoulders[i].angle,-1.18f-.97f*wave*(.32f+.68f*effort),swim);
        float elbow=glm::mix(elbows[i].angle,-.78f-.37f*lift,swim);
        auto arm=root*Pivot({s*.29f,1.48f,0},shoulder,s*glm::mix(spread.angle,.67f+.41f*lift,swim));
        pose[ArmX+2*i]=arm;
        pose[ForearmX+2*i]=arm*Pivot({s*.34f,1.16f,0},elbow);

        const vec3 bindHip(s*hipWidth,.91f,0),bindKnee(s*hipWidth,.49f,0),bindAnkle(s*hipWidth,sole,0);
        const mat4 kick=root*Pivot(bindHip,-.23f*wave,.045f*s)*Pivot(bindKnee,.27f+.21f*lift);
        const Foot& foot=feet[i];
        const vec3 hip(root*glm::vec4(bindHip,1));
        const vec3 ground=Horizontal(foot.offset)+(foot.height-pelvis)*up+foot.normal*sole;
        vec3 target=glm::mix(ground,vec3(kick*glm::vec4(bindAnkle,1)),swim);
        // Two rigid links solve each leg independently. Project the knee
        // pole into the plane normal to the hip-to-ankle axis.
        float distance=glm::length(target-hip);
        vec3 dir=distance>.0001f?(target-hip)/distance:-up;
        float d=glm::clamp(distance,.21f,upper+lower-.0001f);
        float along=(upper*upper-lower*lower+d*d)/(2*d);
        auto pole=UnitOr(glm::cross(dir,x),Horizontal(heading));
        vec3 knee=hip+dir*along+pole*std::sqrt(std::max(0.f,upper*upper-along*along));
        vec3 ankle=hip+dir*d;
        pose[ThighX+2*i]=Segment(hip,knee,bindHip,x);
        pose[ShinX+2*i]=Segment(knee,ankle,bindKnee,x);
        auto normal=UnitOr(glm::mix(foot.normal,vec3(kick[1]),swim),up);
        auto side=glm::normalize(glm::cross(foot.normal,Horizontal(foot.forward)));
        auto right=UnitOr(glm::mix(side,vec3(kick[0]),swim),x);
        auto toe=UnitOr(glm::cross(right,normal),Horizontal(heading));
        pose[BootX+i]=Shift(ankle)*mat4(glm::mat3(glm::cross(normal,toe),normal,toe))*Shift(-bindAnkle);
    }
    return pose;
}
