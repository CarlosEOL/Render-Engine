#pragma once
#include "SuitPhysics.h"
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <cmath>

// Positions are relative to the pelvis in the same planet tangent frame as
// SuitPhysics. Only the origin carries the (potentially large) terrain datum.
class SuitRagdoll {
    using V=glm::vec3;
    using M=glm::mat3;
    using Pose=SuitPhysics::Pose;
    enum Node {Hip, Shoulder=2, Neck=4, Buckle, Chest, Tank, Pack, Helmet,
               Elbow, Glove=12, Knee=14, Ankle=16, Toe=18, Count=20};
    // Centres of the collision spheres in bind space. The pack extends much
    // farther back than the suit itself. Keep it in the rigid torso cluster.
    static constexpr V bind[Count]={
        {.145f,.91f,0},{-.145f,.91f,0},{.29f,1.48f,0},{-.29f,1.48f,0},
        {0,1.59f,0},{0,1.01f,.10f},{0,1.37f,.09f},{0,1.14f,-.29f},
        {0,1.48f,-.29f},{0,1.755f,0},
        {.34f,1.16f,0},{-.34f,1.16f,0},{.34f,.82f,.02f},{-.34f,.82f,.02f},
        {.145f,.49f,0},{-.145f,.49f,0},{.145f,.13f,0},{-.145f,.13f,0},
        {.145f,.092f,.135f},{-.145f,.092f,.135f}
    };
    static constexpr float radius[Count]={.14f,.14f,.132f,.132f,.162f,.124f,
        .146f,.128f,.133f,.206f,.099f,.099f,.102f,.102f,.16f,.16f,.13f,.13f,.10f,.10f};
    static constexpr V pelvis{0,.91f,0};
    struct Particle {V pos{},speed{};};
    Particle point[Count];
    M body{1};
    double height=0;
    bool airborne=false;
    SuitImpact::Contact impact{};

    static int JointFor(int i){
        using namespace AstronautMesh;
        const int side=i%2;
        return i<Helmet?Body:i==Helmet?Head:i<Glove?ArmX+2*side:
               i<Knee?ForearmX+2*side:i<Ankle?ThighX+2*side:i<Toe?ShinX+2*side:BootX+side;
    }

    static V Unit(V v,V fallback){
        return glm::dot(v,v)>1.e-10f?glm::normalize(v):fallback;
    }
    static M Turn(V from,V to){
        return glm::mat3_cast(glm::quat(Unit(from,{0,1,0}),Unit(to,{0,1,0})));
    }
    static glm::mat4 Bone(M axes,V pivot,V at){
        glm::mat4 result(axes);
        result[3]=glm::vec4(at-axes*pivot,1);
        return result;
    }
    V Centre()const{return (point[Hip].pos+point[Hip+1].pos)*.5f;}

    // Fit the torso's translation and small rotation after the limbs and
    // contacts displace its anchors. This lets a planted hand tip the body.
    void FitTorso(){
        struct Cluster {
            V centre{};
            M inverse{};
            Cluster(){
                for(int i=0;i<Helmet;++i)centre+=bind[i]/float(Helmet);
                M inertia(0);
                for(int i=0;i<Helmet;++i){
                    V r=bind[i]-centre;
                    inertia+=M(glm::dot(r,r))-glm::outerProduct(r,r);
                }
                inverse=glm::inverse(inertia);
            }
        };
        static const Cluster cluster;
        V centre(0),moment(0);
        for(int i=0;i<Helmet;++i)centre+=point[i].pos/float(Helmet);
        for(int i=0;i<Helmet;++i)
            moment+=glm::cross(body*(bind[i]-cluster.centre),point[i].pos-centre);
        const V angle=cluster.inverse*(glm::transpose(body)*moment);
        const float a=glm::length(angle);
        if(a>1.e-7f)body=glm::mat3_cast(glm::normalize(glm::quat_cast(body)*glm::angleAxis(glm::min(a,.45f),angle/a)));
        for(int i=0;i<Helmet;++i)point[i].pos=centre+body*(bind[i]-cluster.centre);
    }
    void Link(int a,int b,V direction){
        auto& p=point[a].pos;
        auto& q=point[b].pos;
        const V error=(q-p)-direction*glm::distance(bind[a],bind[b]);
        p+=error*.5f;
        q-=error*.5f;
    }
    // Upper links swing in a cone. Elbows flex towards the visor and knees
    // flex the other way. Solve hinge limits in each limb's moving frame.
    void Limb(int i,bool arm){
        const int a=(arm?Shoulder:Hip)+i,b=(arm?Elbow:Knee)+i,c=(arm?Glove:Ankle)+i;
        const float side=i?-1.f:1.f;
        V upper=glm::transpose(body)*(point[b].pos-point[a].pos);
        const float swing=glm::clamp(std::atan2(upper.z,-upper.y),arm?-1.15f:-.48f,arm?2.6f:1.25f);
        const float spread=glm::clamp(Unit(upper,{0,-1,0}).x*side,arm?.10f:-.035f,arm?.98f:.79f);
        const float inPlane=std::sqrt(1-spread*spread);
        upper={side*spread,-inPlane*std::cos(swing),inPlane*std::sin(swing)};
        Link(a,b,body*upper);
        const M frame=body*Turn({0,-1,0},upper);
        const V lower=glm::transpose(frame)*(point[c].pos-point[b].pos);
        const float bend=glm::clamp(std::atan2(lower.z,-lower.y),arm?.035f:-1.9f,arm?2.35f:-.018f);
        const V direction={0,-std::cos(bend),std::sin(bend)};
        Link(b,c,frame*direction);
        if(!arm){
            const M shin=frame*Turn({0,-1,0},direction);
            const V foot=glm::transpose(shin)*(point[Toe+i].pos-point[c].pos);
            const float pitch=glm::clamp(std::atan2(foot.y,foot.z),-.8f,.17f);
            Link(c,Toe+i,shin*V(0,std::sin(pitch),std::cos(pitch)));
        }
    }
    void Separate(int a,int b){
        auto& p=point[a].pos;
        auto& q=point[b].pos;
        const V d=p-q;
        const float span=radius[a]+radius[b];
        if(glm::dot(d,d)<span*span){
            const V correction=.5f*(span*Unit(d,body[0])-d);
            p+=correction;
            q-=correction;
        }
    }
    void Solve(){
        V head=Unit(point[Helmet].pos-point[Neck].pos,body[1]);
        const float lift=glm::dot(head,body[1]);
        if(lift<.86f)head=.86f*body[1]+.5103f*Unit(head-body[1]*lift,body[2]);
        Link(Neck,Helmet,head);
        for(int i=0;i<2;++i){
            Limb(i,true);
            Limb(i,false);
            for(int j:{Elbow+i,Glove+i}){
                for(int obstacle:std::array<int,7>{Buckle,Chest,Tank,Pack,Hip+i,Knee+i,Helmet})Separate(j,obstacle);
            }
        }
        for(int j:{Glove,Knee,Ankle,Toe})Separate(j,j+1);
        FitTorso();
    }
public:
    // Sweep the action against the same contact spheres as the lying
    // player. Fill the spaces between limb joints in the published pose.
    static double HitFraction(const Pose& pose,glm::dvec3 start,glm::dvec3 travel){
        const double length=glm::length(travel);
        if(!(length>0))return 1;
        const auto ray=travel/length;
        double best=length;
        auto test=[&](glm::dvec3 centre,double r){
            if(!(glm::dot(centre,centre)<4.))return;
            const auto delta=centre-start;
            const double along=glm::dot(delta,ray);
            const double d=r*r-glm::dot(delta,delta)+along*along;
            if(d<0 || along+std::sqrt(d)<0)return;
            best=std::min(best,std::max(0.,along-std::sqrt(d)));
        };
        glm::dvec3 centres[Count];
        for(int i=0;i<Count;++i){
            const auto& bone=pose[JointFor(i)];
            centres[i]=V(bone*glm::vec4(bind[i],1));
            const double scale=glm::clamp(double(glm::length(V(bone[0]))),.55,1.);
            test(centres[i],scale*radius[i]);
            if(i>=Elbow && i<Toe){
                const int parent=i<Glove?Shoulder+i%2:i<Knee?Elbow+i%2:i<Ankle?Hip+i%2:Knee+i%2;
                test((centres[parent]+centres[i])*.5,scale*std::min(radius[parent],radius[i]));
            }
        }
        return best/length;
    }
    const SuitImpact::Contact& Impact()const{return impact;}
    void Begin(const Pose& pose,float pelvisHeight,V velocity,bool impulse=true){
        using namespace AstronautMesh;
        impact={};
        body=M(pose[Body]);
        height=pelvisHeight;
        airborne=true;
        // The initial torque breaks the unstable symmetry of a standing
        // suit without changing linear momentum. A dropped suit needs none.
        const V spin=impulse?body*V(2.f,0,-.9f):V(0);
        V mean(0);
        for(int i=0;i<Count;++i){
            const int joint=JointFor(i);
            auto& p=point[i];
            p.pos=V(pose[joint]*glm::vec4(bind[i],1));
            p.speed=glm::cross(spin,p.pos);
            mean+=p.speed/float(Count);
        }
        // Settle differences between the animated pose and the passive
        // joint limits before measuring velocity on the first time step.
        for(int k=0;k<10;++k)Solve();
        const V centre=Centre();
        for(auto& p:point){p.pos-=centre;p.speed+=velocity-mean;}
    }
    float Height()const{return float(height);}
    V Velocity()const{return .5f*(point[Hip].speed+point[Hip+1].speed);}
    bool Airborne()const{return airborne;}
    void ConstrainMotion(glm::vec2 attempted,glm::vec2 accepted){
        const auto blocked=attempted-accepted;
        const V normal=Unit({blocked.x,0,blocked.y},{});
        impact.Record(glm::dot(Velocity(),normal),Velocity());
        for(auto& p:point)p.speed-=normal*glm::max(0.f,glm::dot(p.speed,normal));
    }
    void ConstrainHeight(float acceptedHeight){
        if(height!=acceptedHeight)impact.Record(height>acceptedHeight?Velocity().y:-Velocity().y,Velocity());
        for(auto& p:point)if(p.speed.y*(height-acceptedHeight)>0)p.speed.y=0;
        height=acceptedHeight;
    }
    glm::vec2 Advance(float seconds,float gravity,const SuitPhysics::Floor& floor){
        impact={};
        const float dt=glm::clamp(seconds,0.f,.1f);
        if(dt<=0)return {};
        const int steps=int(std::ceil(dt*120));
        const float h=dt/steps;
        glm::vec2 travel(0);
        for(int step=0;step<steps;++step){
            V start[Count];
            float support[Count];
            V incoming(0);
            for(int i=0;i<Count;++i){
                auto& p=point[i];
                start[i]=p.pos;
                p.speed.y-=gravity*h;
                incoming+=p.speed/float(Count);
                p.pos+=p.speed*h;
                // Project the rigid chest instruments and belt corners on the
                // vertical, including when the torso rolls onto one side.
                float r=radius[i];
                if(i==Chest)r=glm::max(r,.124f*std::abs(body[0].y)+.087f*std::abs(body[1].y)-.159f*body[2].y);
                if(i==Buckle)r=glm::max(r,.23f*std::abs(body[0].y)-.06f*body[2].y);
                if(i==Knee || i==Knee+1)r=.171f;
                if(i==Toe || i==Toe+1){
                    const float pitch=(point[i-2].pos.y-p.pos.y)/.14f;
                    r+=.036f*glm::clamp(pitch-.24f,0.f,.76f);
                }
                support[i]=float(floor(travel+glm::vec2(p.pos.x,p.pos.z))-height)+r;
            }
            airborne=true;
            for(int pass=0;pass<9;++pass){
                Solve();
                for(int i=0;i<Count;++i){
                    auto& p=point[i].pos;
                    const float depth=support[i]-p.y;
                    if(depth<0)continue;
                    airborne=false;
                    // Coulomb friction opposes slip only up to the available
                    // normal reaction. Preserve momentum above the surface.
                    V slip=p-start[i];slip.y=0;
                    p-=slip*glm::min(1.f,.49f*depth/glm::max(1.e-6f,glm::length(slip)));
                    p.y=support[i];
                }
            }
            // A collision is one event across all particles and solver
            // iterations. Ignore internal limb motion and resting friction.
            if(!airborne)impact.Record(-incoming.y,incoming);
            const V shift=Centre();
            height+=shift.y;
            travel+=glm::vec2(shift.x,shift.z);
            V mean(0);
            for(int i=0;i<Count;++i){
                auto& p=point[i];
                p.speed=(p.pos-start[i])/h;
                if(p.pos.y<=support[i] && p.speed.y<0)p.speed.y=0;
                p.pos-=shift;
                mean+=p.speed/float(Count);
            }
            const float damping=std::exp(-h*(airborne?.6f:3.4f));
            for(auto& p:point)p.speed=glm::mix(mean,p.speed,damping);
        }
        return travel;
    }
    Pose Bones()const{
        using namespace AstronautMesh;
        Pose result;
        result[Body]=Bone(body,pelvis,{});
        auto attach=[&](int parent,int child,int a,int b){
            const M frame(result[parent]);
            const V target=point[b].pos-point[a].pos;
            const M axes=Turn(frame*(bind[b]-bind[a]),target)*frame;
            result[child]=Bone(axes,bind[a],V(result[parent]*glm::vec4(bind[a],1)));
        };
        attach(Body,Head,Neck,Helmet);
        for(int i=0;i<2;++i){
            attach(Body,ArmX+2*i,Shoulder+i,Elbow+i);
            attach(ArmX+2*i,ForearmX+2*i,Elbow+i,Glove+i);
            attach(Body,ThighX+2*i,Hip+i,Knee+i);
            attach(ThighX+2*i,ShinX+2*i,Knee+i,Ankle+i);
            attach(ShinX+2*i,BootX+i,Ankle+i,Toe+i);
        }
        return result;
    }
    // Both offsets start at the carrier's pelvis, in the carrier's body
    // frame. Leave clearance for the oxygen pack behind the shoulders.
    static V CarryOffset(bool shoulder){return shoulder?V(.24f,.95f,-.43f):V(0,.22f,-.64f);}
    static Pose Carried(bool shoulder){
        using namespace AstronautMesh;
        Pose result;
        const M axes=shoulder?M(V(0,0,1),V(-1,0,0),V(0,-1,0)):
            glm::mat3_cast(glm::angleAxis(.125f,V(1,0,0)));
        result[Body]=Bone(axes,pelvis,{});
        const auto aim=[&](int parent,int child,int a,int b,V direction){
            const M frame(result[parent]);
            result[child]=Bone(Turn(frame*(bind[b]-bind[a]),direction)*frame,bind[a],
                               V(result[parent]*glm::vec4(bind[a],1)));
        };
        aim(Body,Head,Neck,Helmet,axes*V(0,1,.23f));
        for(int i=0;i<2;++i){
            const float side=i?-1.f:1.f;
            const int arm=ArmX+2*i,thigh=ThighX+2*i;
            // The near sleeve clears the rescuer's helmet and rests in their
            // hand. Let the far sleeve hang freely behind the life support pack.
            const V upper=i?V(-.11f,-.30f,-.038f):V(-.135f,-.29f,.039f);
            const V lower=i?V(-.142f,-.31f,-.018f):V(-.178f,-.29f,.036f);
            aim(Body,arm,Shoulder+i,Elbow+i,shoulder?upper:V(.14f*side,.02f,.29f));
            aim(arm,arm+1,Elbow+i,Glove+i,shoulder?lower:V(0,-.18f,.29f));
            aim(Body,thigh,Hip+i,Knee+i,shoulder?V(.29f,-.31f,.04f*side):V(.24f*side,-.11f,.32f));
            aim(thigh,thigh+1,Knee+i,Ankle+i,shoulder?V(.29f,-.22f,.02f*side):V(.02f*side,-.31f,-.18f));
            aim(thigh+1,BootX+i,Ankle+i,Toe+i,shoulder?V(-.03f,-.14f,0):V(0,-.10f,.10f));
        }
        return result;
    }
};
