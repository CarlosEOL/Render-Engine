#pragma once
#include "MammalRig.h"
#include <algorithm>
#include <cmath>

namespace Mammal {
// One particle per animation joint, in metres in the animal's original
// tangent frame. Detached chains keep their own positions and momentum.
struct Ragdoll {
    Pose pose{},velocity{};
    unsigned detached=0; // One bit per leg, starting at the shoulder/hip socket.
    bool sleeping=false;

    void Begin(Species species,const Pose& live,V motion,float scale=1.f){
        pose=live;
        detached=0;
        sleeping=false;
        quiet=0;
        remainder=0;
        // A juvenile's head, trunk and legs grow at different rates. Preserve
        // its actual segment lengths instead of shrinking an adult bind pose.
        bodyScale=std::max(.01f,scale);
        speedScale=std::sqrt(bodyScale);
        const Pose bind=bodyScale==1.f?Rest(species):live;
        const auto frame=Frame();
        for(unsigned i=0;i<JointCount;++i){
            radius[i]=Radius(species,i)*bodyScale;
            length[i]=glm::distance(bind[i],bind[Parent(i)]);
            // Relative inverse masses. The spine carries most of the weight.
            weight[i]=(i==Chest || i==Hip)?.16f:i==Withers?.35f:
                (i==Head || i==Neck)?.52f:1.f;
            // A small roll breaks the standing pose even on level ground.
            velocity[i]=motion+glm::cross(frame[0]*(1.5f/speedScale),live[i]-live[Chest]);
        }
        for(int i=0;i<4;++i){
            socket[i]=glm::transpose(frame)*(live[Leg(i)]-live[i<2?Chest:Hip]);
            weight[Leg(i)]=.55f;
        }
        withers=glm::transpose(frame)*(live[Withers]-live[Chest]);
    }

    // Restore closed limb chains when switching to reduced or disabled gore.
    // Translate each chain as a unit, retaining its current joint angles.
    void Reattach(){
        if(!detached)return;
        const auto frame=Frame();
        for(int i=0;i<4;++i)if(detached&(1u<<i)){
            const unsigned body=i<2?Chest:Hip;
            const V shift=pose[body]+frame*socket[i]-pose[Leg(i)];
            for(int k=0;k<4;++k){
                pose[Leg(i,k)]+=shift;
                velocity[Leg(i,k)]=velocity[body];
            }
        }
        detached=0;
        sleeping=false;
        quiet=0;
    }

    // impulse is the change of speed in m/s after mass scaling. Severity is
    // damage divided by maximum health. A lethal hit need not break a joint.
    void Hit(int joint,V impulse,float severity){
        sleeping=false;
        quiet=0;
        const unsigned hit=joint>=0 && joint<int(JointCount)?unsigned(joint):Chest;
        const V centre=pose[hit];
        const float reach=std::max(.05f*bodyScale,length[Chest]);
        const unsigned part=Part(hit);
        impulse=Limit(impulse,13.f*speedScale);
        for(unsigned i=0;i<JointCount;++i){
            if(Part(i)!=part)continue;
            const V d=(pose[i]-centre)/reach;
            velocity[i]+=impulse*(.28f+.98f/(1.f+8.f*glm::dot(d,d)));
        }
        if(part)return;
        const auto axis=Frame()[2];
        const int breaks=severity>=2.f?2:severity>=1.25f?1:0;
        for(int n=0;n<breaks;++n){
            int best=-1;
            float nearest=0;
            for(int i=0;i<4;++i)if(!(detached&(1u<<i))){
                for(int k=0;k<4;++k){
                    const V d=pose[Leg(i,k)]-centre;
                    const float r2=glm::dot(d,d);
                    if(best<0 || r2<nearest){nearest=r2;best=i;}
                }
            }
            if(best<0)break;
            detached|=1u<<best;
            const V away=(best%2?axis:-axis)*std::min(3.f,severity);
            for(int k=0;k<4;++k)
                velocity[Leg(best,k)]+=(away*(1.2f-.15f*k)+V(0,.4f,0))*speedScale;
        }
    }

    // floor(x,z) returns local ground Y. Releasing the grip leaves the body
    // with the momentum it acquired while hanging from the chest.
    template<class Floor>
    void Step(float dt,float gravity,const Floor& floor,const V* grip=nullptr){
        if(grip){sleeping=false;quiet=0;}
        if(sleeping || !(dt>0))return;
        constexpr float h=1.f/120;
        // Free motion scales with sqrt(g * length). Carried animals must
        // still follow the same world-space hand speed as their carrier.
        const float speedLimit=std::max(grip?12.f:0.f,22.f*speedScale);
        remainder+=std::min(dt,.1f);
        while(remainder+1.e-7f>=h){
            remainder-=h;
            const auto before=pose;
            std::array<float,JointCount> support{};
            for(unsigned i=0;i<JointCount;++i){
                velocity[i].y-=gravity*h;
                pose[i]+=Limit(velocity[i],speedLimit)*h;
                support[i]=floor(pose[i].x,pose[i].z)+radius[i];
            }
            // Move the grip by at most one physical step. A teleport or a
            // fast camera turn cannot impart a frame-sized stretch.
            const V target=grip?before[Chest]+Limit(*grip-before[Chest],12.f*h):V(0);
            for(int pass=0;pass<8;++pass){
                if(grip)pose[Chest]=target;
                Solve();
                for(unsigned i=0;i<JointCount;++i){
                    const float depth=support[i]-pose[i].y;
                    if(depth<=0)continue;
                    V slip=pose[i]-before[i];
                    slip.y=0;
                    pose[i]-=Limit(slip,.61f*depth);
                    pose[i].y=support[i];
                }
            }
            float fastest=0;
            bool contact=false;
            for(unsigned i=0;i<JointCount;++i){
                V v=(pose[i]-before[i])/h;
                if(pose[i].y<=support[i]+.0001f*bodyScale){
                    contact=true;
                    // The positional correction on a steep rise is not
                    // an upward impulse. Retain only a little restitution.
                    v.y=std::clamp(-velocity[i].y*.065f,0.f,speedScale);
                }
                velocity[i]=Limit(v,speedLimit)*.990f;
                fastest=std::max(fastest,glm::dot(v,v));
            }
            quiet=(!grip && contact && fastest<.08f*.08f*bodyScale)?quiet+h:0;
            if(quiet>.42f){
                sleeping=true;
                velocity.fill(V(0));
                remainder=0;
                break;
            }
        }
    }

private:
    std::array<float,JointCount> radius{},length{},weight{};
    std::array<V,4> socket{};
    V withers{};
    float bodyScale=1.f,speedScale=1.f;
    float quiet=0,remainder=0;

    static V Limit(V v,float maximum){
        const float q=glm::dot(v,v);
        return q>maximum*maximum?v*(maximum/std::sqrt(q)):v;
    }
    static V Unit(V v,V fallback){
        const float q=glm::dot(v,v);
        return q>1.e-12f?v/std::sqrt(q):fallback;
    }
    unsigned Part(unsigned i)const{
        return i>=Leg0 && i<Withers?detached&(1u<<((i-Leg0)/4)):0;
    }
    glm::mat3 Frame()const{
        const V x=Unit(pose[Chest]-pose[Hip],{1,0,0});
        const V up=std::abs(x.y)<.95f?V(0,1,0):V(1,0,0);
        const V z=Unit(glm::cross(x,pose[Withers]-pose[Chest]),glm::normalize(glm::cross(x,up)));
        return {x,glm::cross(z,x),z};
    }
    void Project(unsigned a,unsigned b,V error){
        const V offset=error/(weight[a]+weight[b]);
        pose[a]+=offset*weight[a];
        pose[b]-=offset*weight[b];
    }
    void Span(unsigned a,unsigned b,float low,float high){
        const V d=pose[b]-pose[a];
        const float q=glm::dot(d,d);
        if(q>=low*low && q<=high*high)return;
        Project(a,b,d-Unit(d,{0,-1,0})*(q<low*low?low:high));
    }
    void Bone(unsigned b){Span(Parent(b),b,length[b],length[b]);}
    // Limit folding and hyperextension by bounding the chord across a hinge.
    void Hinge(unsigned a,unsigned b,unsigned c,float bend){
        const float combined=length[b]+length[c];
        const float diff=std::abs(length[b]-length[c]);
        Span(a,c,std::max(diff,combined*bend),combined*.998f);
    }
    void Solve(){
        Bone(Chest);
        const auto frame=Frame();
        Project(Chest,Withers,pose[Withers]-pose[Chest]-frame*withers);
        for(int i=0;i<4;++i){
            const unsigned root=Leg(i),body=i<2?Chest:Hip;
            if(!(detached&(1u<<i)))
                Project(body,root,pose[root]-pose[body]-frame*socket[i]);
            for(int k=1;k<4;++k)Bone(root+k);
            Hinge(root,root+1,root+2,.33f);
            Hinge(root+1,root+2,root+3,.36f);
            for(int k=1;k<4;++k){
                const unsigned j=root+k;
                Span(body,j,.79f*(radius[body]+radius[j]),1.e6f);
                if(i%2)Span(j-4,j,radius[j-4]+radius[j],1.e6f);
            }
        }
        Bone(Neck);Bone(Head);Bone(Nose);
        Hinge(Chest,Neck,Head,.63f);
        Hinge(Neck,Head,Nose,.56f);
        Span(Hip,Head,radius[Hip]+radius[Head],1.e6f);
        Bone(Tail);Bone(Tip);
        Hinge(Hip,Tail,Tip,.37f);
    }
};
} // namespace Mammal
