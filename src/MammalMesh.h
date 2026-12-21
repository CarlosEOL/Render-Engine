#pragma once
#include "MammalRig.h"
#include <glm/gtc/constants.hpp>
#include <cmath>
#include <span>
#include <vector>
#include <utility>

namespace Mammal {
// Rest-space weight and its two derivatives in body lengths and widths.
// The skin and its follicles share the same field across triangle edges.
struct Flex {
    unsigned char weight=0;
    signed char dx=0,dy=0;
};
struct Vertex {
    V position,normal,color;
    unsigned bone;
    bool horn=false,bare=false;
    // Baked weight on the next joint of this limb, packed in existing padding.
    unsigned char blend=0,ear=0;
    Flex flex{};
    float Weight()const{return blend*(1.f/255.f);}
};

namespace Anatomy {
struct Coat{V base,back,belly;};
inline Coat hide(Species s){
   switch(s){
    case Wolf:return {{.27f,.235f,.18f},{.055f,.058f,.056f},{.74f,.675f,.53f}};
    case Fox:return {{.55f,.115f,.025f},{.33f,.068f,.011f},{.92f,.82f,.65f}};
    case Deer:return {{.41f,.183f,.072f},{.21f,.082f,.035f},{.82f,.67f,.46f}};
    case BrownBear:return {{.126f,.065f,.032f},{.25f,.139f,.06f},{.083f,.038f,.021f}};
    case Rabbit:return {{.29f,.215f,.148f},{.143f,.092f,.061f},{.77f,.68f,.55f}};
    case Moose:return {{.129f,.074f,.044f},{.075f,.042f,.024f},{.214f,.135f,.088f}};
    case Elk:return {{.46f,.27f,.133f},{.28f,.148f,.062f},{.66f,.47f,.246f}};
    case Bison:return {{.172f,.085f,.042f},{.106f,.041f,.015f},{.082f,.037f,.014f}};
    case Boar:return {{.139f,.088f,.056f},{.065f,.045f,.039f},{.186f,.119f,.082f}};
    case Horse:return {{.325f,.096f,.038f},{.183f,.047f,.026f},{.372f,.128f,.061f}};
    case MountainGoat:return {{.79f,.724f,.583f},{.68f,.62f,.527f},{.715f,.655f,.566f}};
    case Coyote:return {{.396f,.248f,.114f},{.109f,.082f,.055f},{.74f,.62f,.427f}};
    case Lynx:return {{.427f,.252f,.121f},{.257f,.159f,.087f},{.821f,.731f,.558f}};
    case BlackBear:return {{.031f,.028f,.026f},{.051f,.045f,.041f},{.021f,.018f,.016f}};
    case Hare:return {{.424f,.279f,.145f},{.217f,.137f,.084f},{.803f,.724f,.596f}};
    case Raccoon:return {{.227f,.191f,.145f},{.11f,.094f,.075f},{.554f,.49f,.384f}};
    case Badger:return {{.159f,.15f,.141f},{.302f,.278f,.241f},{.054f,.047f,.041f}};
    case Sheep:return {{.788f,.731f,.607f},{.702f,.628f,.484f},{.622f,.545f,.43f}};
    case Ibex:return {{.297f,.164f,.085f},{.117f,.071f,.056f},{.684f,.537f,.372f}};
    case Cougar:return {{.442f,.238f,.095f},{.346f,.158f,.05f},{.76f,.622f,.439f}};
    default:return {{.26f,.139f,.06f},{.12f,.051f,.024f},{.42f,.297f,.185f}};
   }
}


// Loft closed elliptical rings along each bone. The longitudinal and
// circumferential tangents account for varying muscle width and offset.
struct Ring { float t,h,w,lift=0; unsigned bone=JointCount; };
struct Frame {
    V x,y,z;
    explicit Frame(V d) {
        x=glm::normalize(d);
        y=glm::normalize(std::abs(x.z)<.99f?V(-x.y,x.x,0):V(0,1,0));
        z=glm::normalize(glm::cross(x,y));
        y=glm::cross(z,x);
    }
};

struct Sculpt {
    bool fine;
    std::vector<Vertex> vertices;
    bool bare=false;
    void tri(const Vertex& a,const Vertex& b,const Vertex& c){
        V n=glm::cross(b.position-a.position,c.position-a.position);
        if(glm::dot(n,n)<1e-23f)return;
        if(glm::dot(n,a.normal+b.normal+c.normal)<0)vertices.insert(vertices.end(),{a,c,b});
        else vertices.insert(vertices.end(),{a,b,c});
    }

    template<std::size_t N,typename Dye>
    void loft(unsigned bone,V p,V direction,V y,V z,const Ring (&rings)[N],int sides,Dye dye,float cup=0,float taper=0) {
        std::array<Vertex,24> previous{},current{};
        const auto at=[&](const Ring& r,float c,float s){
            const float bowl=glm::max(c,0.f);
            return p+direction*r.t+y*(r.lift+r.h*(c-cup*bowl*bowl*bowl-taper*c*s*s))+z*(r.w*s);
        };
        for(std::size_t i=0;i<N;++i){
            if(!fine && (i%2) && N>5 && i+1<N)continue;
            const Ring& r=rings[i];
            for(int j=0;j<sides;++j){
                const float a=j*glm::two_pi<float>()/sides;
                const float c=std::cos(a),s=std::sin(a);
                const V pos=at(r,c,s);
                V slope(0);
                if(i>0)slope+=glm::normalize(pos-at(rings[i-1],c,s));
                if(i+1<N)slope+=glm::normalize(at(rings[i+1],c,s)-pos);
                const float rim=1.f-3.f*cup*glm::max(c,0.f)*glm::max(c,0.f)+taper*(2.f-3.f*s*s);
                const V normal=r.h>0 && r.w>0
                    ?glm::normalize(glm::cross(z*(r.w*c)-y*(r.h*s*rim),slope))
                    :glm::normalize(glm::cross(y,z))*(i?1.f:-1.f);
                current[j]=Vertex{pos,normal,dye(r.t,c,s),r.bone==JointCount?bone:r.bone,false,bare};
            }
            if(i)for(int j=0;j<sides;++j){
                const int k=(j+1)%sides;
                tri(previous[j],previous[k],current[j]);
                tri(current[j],previous[k],current[k]);
            }
            previous=current;
        }
    }

    // Cut the corners of the silhouette before revolving it. Subdivide
    // both sides of each joint without changing the end caps or adding
    // unsupported bone combinations to the guard-hair interpolation.
    template<std::size_t N,typename Dye>
    void rounded(unsigned bone,V p,V direction,V y,V z,const Ring (&rings)[N],int sides,Dye dye){
        if(!fine){loft(bone,p,direction,y,z,rings,sides,dye);return;}
        Ring smooth[N*2-2];
        smooth[0]=rings[0];
        smooth[N*2-3]=rings[N-1];
        for(std::size_t i=1;i+1<N;++i){
            const auto& r=rings[i];
            const auto trim=[&](const Ring& q){
                return Ring{glm::mix(r.t,q.t,.25f),glm::mix(r.h,q.h,.25f),
                            glm::mix(r.w,q.w,.25f),glm::mix(r.lift,q.lift,.25f),r.bone};
            };
            smooth[2*i-1]=trim(rings[i-1]);
            smooth[2*i]=trim(rings[i+1]);
        }
        loft(bone,p,direction,y,z,smooth,sides,dye);
    }

    void oval(unsigned bone,V centre,V radii,V tint,int sides=8,glm::mat3 frame=glm::mat3(1)) {
        constexpr Ring shape[]={{-1,0,0},{-.924f,.383f,.383f},{-.707f,.707f,.707f},
            {-.383f,.924f,.924f},{0,1,1},{.383f,.924f,.924f},{.707f,.707f,.707f},
            {.924f,.383f,.383f},{1,0,0}};
        loft(bone,centre,frame[0]*radii.x,frame[1]*radii.y,frame[2]*radii.z,shape,sides,
             [=](float,float,float){return tint;});
    }
    void rod(unsigned bone,V a,V b,float start,float finish,V tint) {
        const Frame f(b-a);
        const float n=.6f*start/glm::length(b-a);
        const Ring shape[]={{-n,0,0},{0,start,start},{.86f,finish,finish},{1,0,0}};
        loft(bone,a,b-a,f.y,f.z,shape,fine?7:4,[=](float t,float,float){
            return tint*(.79f+.23f*glm::clamp(t,0.f,1.f));});
    }
};

// The dock rises from the croup. A hanging skirt of uneven strands then
// follows the mobile tail instead of continuing in a straight cone.
inline void HorseTail(Sculpt& mesh,const Pose& joint,float w){
    const V root=joint[Hip]+V(-.34f,.326f,0)*w;
    const float drop=root.y-joint[Tip].y;
    const float mid=(joint[Tail].x-root.x)/w,tip=(joint[Tip].x-root.x)/w;
    const V hair(.043f,.017f,.011f);
    const Ring fall[]={{-.036f,0,0},{0,.117f,.113f,-.038f},{.049f,.188f,.159f,mid*.53f},
        {.158f,.135f,.122f,mid*.87f},{.317f,.134f,.143f,mid*.97f},{.454f,.167f,.169f,mid},
        {.582f,.192f,.177f,glm::mix(mid,tip,.28f),Tip},{.74f,.184f,.172f,tip*.967f,Tip},
        {.838f,.158f,.129f,tip,Tip},{.943f,.113f,.096f,tip+.039f*w,Tip},{1,.044f,.039f,tip+.112f*w,Tip},
        {1.026f,0,0,tip+.139f*w,Tip}};
    mesh.rounded(Tail,root,V(0,-drop,0),V(w,0,0),V(0,0,w),fall,mesh.fine?18:7,
        [&](float t,float x,float z){return hair*(.66f+.55f*t+.16f*std::sin(15*x+12*z));});
    if(mesh.fine)for(int i=0;i<19;++i){
        const float a=i*glm::two_pi<float>()/19;
        const V radial(std::cos(a),0,std::sin(a));
        const V p=root+V(mid*w,-.386f*drop,0)+radial*w*.106f;
        const V r=joint[Tip]+V(.095f*w,drop*(.008f+.101f*std::sin(7*a)),0)+radial*w*(.091f+.044f*std::sin(3*a));
        const V tint=hair*(.92f+.4f*std::sin(5*a));
        const Frame strand(r-p);
        const float bend=glm::dot(radial,strand.y)*.103f-.088f;
        const Ring lock[]={{0,0,0},{.195f,.052f,.055f,bend*.63f},{.484f,.052f,.046f,bend},
            {.702f,.042f,.044f,bend*.77f},{.913f,.027f,.025f,bend*.24f},{1,0,0}};
        mesh.loft(Tip,p,r-p,strand.y*w,strand.z*w,lock,6,[&](float t,float,float){return tint*(.87f+.181f*t);});
    }
}

// Sample the actual rump or ribcage triangles at the start of a muscle.
// Do this in the cached bind mesh so even a low-detail torso supplies its
// own position, shading normal and coat markings to the shoulder seam.
inline Vertex Socket(std::span<const Vertex> torso,V centre,V ray,unsigned root){
    for(std::size_t k=0;k<torso.size();k+=3){
        const auto& a=torso[k];const auto& b=torso[k+1];const auto& c=torso[k+2];
        if(centre.x<a.position.x && centre.x<b.position.x && centre.x<c.position.x)break;
        if(centre.x>a.position.x && centre.x>b.position.x && centre.x>c.position.x)continue;
        const V e=b.position-a.position,f=c.position-a.position;
        const V n=glm::cross(e,f);
        const float det=glm::dot(n,ray);
        if(det<1e-10f)continue;
        const V d=centre-a.position,q=glm::cross(d,ray);
        const float u=-glm::dot(f,q)/det,v=glm::dot(e,q)/det;
        if(u<-.00001f || v<-.00001f || u+v>1.00001f)continue;
        const float w=1-u-v;
        return {w*a.position+u*b.position+v*c.position,glm::normalize(w*a.normal+u*b.normal+v*c.normal),
                w*a.color+u*b.color+v*c.color,root};
    }
    return {centre,V(0),torso.front().color,root};
}

// One skin from the scapula or croup to the foot. Longitudinal stations
// describe local muscle bulk and tendon profiles, independently of how
// long the links are. No capped cylinders collide at the elbow or hock.
inline void Limb(Sculpt& mesh,const Pose& joints,std::size_t torsoSize,int i,Species species,
                 float tendon,float thigh,V coat,V sock,V paw,bool hoofed){
    const unsigned root=Leg(i);
    const V a=joints[root],b=joints[root+1],c=joints[root+2],d=joints[root+3];
    const bool hind=i>=2,horse=species==Horse,bear=species==BrownBear || species==BlackBear;
    const bool bound=species==Rabbit || species==Hare;
    const float w=Info(species).width,sign=i%2?1.f:-1.f;
    const int sides=mesh.fine?18:8;
    using Loop=std::array<Vertex,18>;
    std::array<Loop,30> rows;
    const float knee=hind?1.74f:1.41f;
    const float girth=hind?(bound?.252f:.229f):bear?.208f:.189f;
    const auto axis=[](V delta){return glm::normalize(V(-delta.y,delta.x,0));};
    const V x1=axis(b-a),x2=axis(c-b),x3=axis(d-c);
    const V centres[]={x1,x2,x3,x3};
    int count=0;
    for(int j=0;j<sides;++j){
        const float angle=glm::two_pi<float>()*j/sides;
        const float x=std::cos(angle),z=std::sin(angle),outer=z*sign;
        const float shoulder=hind?.515f*x+.097f:.462f*x-.122f;
        const float arc=1.731f-.98f*outer;
        const V ray(0,std::cos(arc),sign*std::sin(arc));
        auto sample=Socket({mesh.vertices.data(),torsoSize},
            V(a.x+w*shoulder,a.y,0),ray,root);
        if(glm::dot(sample.normal,sample.normal)<.01f)sample.normal=ray;
        const auto tint=[&](V q){
            const float drop=(a.y-q.y)/(a.y-b.y);
            const float fade=glm::smoothstep(.54f,horse?1.68f:1.46f,drop-.13f*x+.068f*z);
            V color=glm::mix(coat,sock,fade);
            if(species==Lynx && std::sin(39*drop+3*x)*std::sin(9*z+5*x)>.61f)color*=.31f;
            return color*(.955f+.038f*x+.052f*outer);
        };
        count=0;
        const auto station=[&](V q,float r,float depth,unsigned link,unsigned char weight){
            const V cross=glm::mix(centres[link-1],centres[link],weight/255.f);
            const V edge=glm::normalize(glm::mix(V(1,0,0),cross,bound && hind?.86f:.66f));
            q+=w*(x*r*edge+V(0,0,z*depth));
            rows[count++][j]={q,{},tint(q),root+link,false,false,weight};
        };
        const auto band=[&](V q,float r,unsigned link,unsigned char weight){
            station(q,r*tendon,r*tendon*.87f,link,weight);
        };
        // Sweep the outside over the shoulder blade and tuck the inside
        // edge under the abdomen. The top edge moves with the socket even
        // when the lower leg is folded tightly during suspension.
        const float web=hind?glm::max(0.f,x):0.f;
        const float full=hind && (bear || horse)?.055f:.024f;
        const V muscle=a+w*V(x*thigh+(hind?(bound?.047f:-.009f):-.017f),.185f*outer-.234f,
            z*girth+sign*.021f*web);
        const V anchor=glm::mix(a,b,.54f)+w*V(x*thigh*.87f-(hind?.083f:-.019f),
            .074f*outer+.035f*web,z*girth*.89f+sign*web*full);
        const auto shoulderBand=[&](V q,float mix,unsigned char weight){
            rows[count++][j]={q,sample.normal,glm::mix(sample.color,tint(q),mix),root,false,false,weight};
        };
        shoulderBand(sample.position-sample.normal*(w*.029f),0,0);
        const float recess=glm::max(0.f,glm::dot(sample.position-muscle,sample.normal));
        shoulderBand(glm::mix(sample.position,muscle,.27f)+sample.normal*(.21f*recess),.07f,0);
        shoulderBand(glm::mix(sample.position,muscle,.65f)+sample.normal*(w*.007f+.30f*recess),.31f,40);
        shoulderBand(muscle,.67f,96);
        shoulderBand(glm::mix(muscle,anchor,.56f)+V(0,0,.010f*z*w),.87f,150);
        shoulderBand(anchor,1.f,205);
        station(glm::mix(a,b,.692f)+V(hind?-.049f:.018f,0,sign*web*full*.74f)*w,
            glm::mix(thigh,knee*tendon,.41f),glm::mix(girth,knee*tendon*.86f,.51f),1,0);
        // Keep the transition shallow across the narrow knee crease.
        // Both detail levels retain a rigid station between joint pairs.
        band(glm::mix(a,b,.82f)+V(0,0,sign*web*full*.36f)*w,knee*1.17f,1,69);
        band(glm::mix(a,b,.913f),knee*1.09f,1,109);
        band(b,knee,1,128);
        // Continue the leading thigh into the flank on digitigrade hunters.
        // A shallow fold of skin spans the groin as the stifle swings forward.
        if(hind && (species==Fox || species==Wolf || species==Coyote || species==Lynx || species==Cougar)){
            const float fold=w*web*web;
            rows[3][j].position+=fold*V(-.008f,.012f,0);
            rows[4][j].position+=fold*V(-.019f,.031f,0);
            rows[5][j].position+=fold*V(-.036f,.054f,0);
            rows[6][j].position+=fold*V(-.056f,.063f,0);
            rows[7][j].position.x-=fold*.083f;
            rows[8][j].position.x-=fold*.057f;
        }
        // Carry the calf behind the bowed tibia, then taper to the
        // tendon and heel. Keep the front shin straighter than the hind.
        const V calf(-w*(hind?.047f:.021f),0,0);
        band(glm::mix(b,c,.09f)+calf*.29f,knee*1.014f,1,147);
        band(glm::mix(b,c,.195f)+calf*.73f,knee*1.013f,1,188);
        band(glm::mix(b,c,.302f)+calf,hind?1.73f:1.38f,2,0);
        band(glm::mix(b,c,.492f)+calf*.71f,hind?1.41f:1.19f,2,0);
        // Carry flexion into the shin and pastern. A tight cluster of
        // weights at the hock folds the inner surface back on itself.
        band(glm::mix(b,c,.688f),1.01f,2,32);
        band(glm::mix(b,c,.824f),1.012f,2,72);
        band(glm::mix(b,c,.94f),1.18f,2,104);
        band(c,hind?1.35f:1.24f,2,128);
        band(glm::mix(c,d,.106f),1.14f,2,154);
        if(hoofed){
            band(glm::mix(c,d,.234f),.902f,2,198);
            const V ankle=horse && hind?V(c.x+.008f,.193f,d.z):glm::mix(c,d,.768f);
            band(glm::mix(c,ankle,.57f),.805f,3,0);
            band(glm::mix(c,ankle,.844f),.846f,3,0);
            band(ankle,horse?1.124f:.936f,3,0);
            band(glm::mix(ankle,d,.58f),.89f,3,0);
            band(d,horse?1.06f:.93f,3,0);
            band(d-V(0,.47f*d.y,0),0,3,0);
        }else{
            // Carry the ankle into the heel, then broaden over the toe
            // roots. A bear stands on its sole, a cat or dog on its toes.
            const float length=bear?(hind?.201f:.166f)*w:(bound && hind?2.06f:1.237f)*d.y;
            const float width=bear?.129f*w:d.y;
            const auto pad=[&](float y,float rear,float toe,float side){
                const float dx=.5f*((toe-rear)+x*(toe+rear));
                const V q=d+V(length*dx,d.y*y,width*side*z);
                rows[count++][j]={q,{},paw*(.93f+.05f*x),root+3};
            };
            band(glm::mix(c,d,.31f),bear?.98f:.876f,2,199);
            band(glm::mix(c,d,.56f),bear?1.f:.819f,3,0);
            const float heel=bear?1.33f:1.05f;
            pad(.58f,heel,.41f,.81f);
            pad(.19f,heel,.86f,.94f);
            pad(-.31f,heel*.95f,1,1);
            pad(-.76f,1,1,.96f);
            pad(-.95f,.89f,.84f,.79f);
            pad(-.99f,.56f,.57f,.49f);
            pad(-1,0,0,0);
        }
    }
    // Round each change of direction over a short arc rather than
    // pinching a hard point into the outside of a bent joint.
    for(int j=0;j<sides;++j){
        for(int pass=0;pass<(hind?5:4);++pass){
            V previous=rows[1][j].position;
            for(int k=2;k+2<count && (pass<2 || k<20);++k){
                auto& q=rows[k][j].position;
                const V next=rows[k+1][j].position;
                const V smooth=.25f*(previous+next)+.5f*q;
                previous=q;
                q=smooth;
            }
        }
    }
    for(int k=1;k<count;++k)for(int j=0;j<sides;++j){
        auto& v=rows[k][j];
        if(k==count-1){v.normal=V(0,-1,0);continue;}
        const V arc=rows[k][(j+1)%sides].position-rows[k][(j+sides-1)%sides].position;
        const V along=glm::normalize(v.position-rows[k-1][j].position)+
                      glm::normalize(rows[k+1][j].position-v.position);
        V n=glm::normalize(glm::cross(arc,along));
        if(k<10){
            const V centre(v.position.x,a.y,0);
            const auto surface=Socket({mesh.vertices.data(),torsoSize},centre,glm::normalize(v.position-centre),root);
            if(glm::dot(surface.normal,surface.normal)>.01f){
                const float distance=glm::dot(v.position-surface.position,surface.normal)/w;
                const float released=glm::smoothstep(4.f,9.f,float(k));
                const float t=glm::mix(glm::smoothstep(.006f,.172f,distance),1.f,released);
                n=glm::normalize(glm::mix(surface.normal,n,t));
                // Let countershading continue underneath the belly without
                // painting a horizontal white band across the upper arm.
                const float outer=glm::smoothstep(.26f,.52f,sign*v.position.z/w);
                const float pigment=outer*glm::smoothstep(1.f,5.f,float(k));
                v.color=glm::mix(surface.color,v.color,glm::mix(t,1.f,pigment));
            }
        }
        v.normal=n;
    }
    // A buried closing fan prevents an open shell on a detached limb.
    const V inward(0,.34f,-.94f*sign);
    const Vertex centre{a+inward*(.21f*w),glm::normalize(inward),coat,root,false,true};
    for(int j=0;j<sides;++j){
        auto p=rows[0][j],q=rows[0][(j+1)%sides];
        p.normal=q.normal=centre.normal;
        mesh.tri(centre,p,q);
    }
    int last=0;
    for(int k=1;k<count;++k){
        if(!mesh.fine && (k%2) && k+1<count)continue;
        for(int j=0;j<sides;++j){
            const int l=(j+1)%sides;
            mesh.tri(rows[last][j],rows[last][l],rows[k][j]);
            mesh.tri(rows[k][j],rows[last][l],rows[k][l]);
        }
        last=k;
    }
}

inline void HorseHoof(Sculpt& mesh,const Pose& j,int i,float w){
    const unsigned foot=Leg(i,3);
    const V d=j[foot];
    // A single sloped hoof wall, raised heel, coronet and dark flat sole.
    const Ring hoof[]={{-1,0,0,0},{-.997f,.93f,.908f,0},{-.953f,1,.989f,.009f},
        {-.75f,1,.988f,.017f},{-.136f,.914f,.937f,-.109f},{.35f,.806f,.811f,-.236f},
        {.412f,.748f,.729f,-.274f},{.622f,.586f,.533f,-.316f},{.716f,0,0,-.325f}};
    mesh.bare=true;
    mesh.loft(foot,d,V(0,d.y,0),V(w*.13f,0,0),V(0,0,-w*.115f),hoof,mesh.fine?16:7,
        [](float t,float x,float){return (t<-.97f?V(.018f,.016f,.014f):t>.39f?V(.04f,.019f,.013f):
            V(.115f,.092f,.071f))*(.89f+.11f*x);});
    mesh.bare=false;
}

inline void Digits(Sculpt& mesh,const Pose& j,int i,Species s,V coat){
    if(!mesh.fine)return;
    const unsigned foot=Leg(i,3);
    const bool hind=i>=2,bear=s==BrownBear || s==BlackBear;
    const bool feline=s==Cougar || s==Lynx,bunny=s==Hare || s==Rabbit;
    const bool digging=s==Badger && !hind;
    const int toes=bear || s==Raccoon || s==Badger?5:4;
    const V d=j[foot];
    const float r=d.y,w=Info(s).width;
    const float length=bear?(hind?.201f:.166f)*w:(bunny && hind?2.06f:1.237f)*r;
    const float span=bear?.104f*w:.681f*r;
    // Broad, flat contact pads taper into the knuckles. The outer digits
    // slope back and splay away from the pair that bears most of the load.
    constexpr Ring pad[]={{-1,0,0},{-.988f,.65f,.71f},{-.867f,.87f,.926f,.04f},
        {-.56f,1,1,.07f},{-.256f,.97f,.934f,.025f},{.019f,.819f,.82f,-.132f},
        {.211f,.587f,.612f,-.27f},{.306f,.314f,.346f,-.382f},{.332f,0,0,-.43f}};
    constexpr Ring nail[]={{0,0,0},{.19f,1,1},{.53f,.803f,.77f,-.25f},
        {.81f,.43f,.396f,-.921f},{1,0,0,-1.88f}};
    for(int k=0;k<toes;++k){
        const float u=2.f*k/(toes-1)-1.f;
        const float size=1.f-.13f*u*u;
        const float depth=size*(bear?.069f*w:s==Raccoon?.848f*r:feline?.625f*r:.683f*r);
        const float width=size*span*(feline?.55f:1.47f/(toes-1));
        const V centre=d+V(length*(.946f-.205f*u*u),0,span*u);
        const V axis=glm::normalize(V(1,0,u*(s==Raccoon?.261f:.145f)));
        const V up(0,1,0),lateral=glm::cross(up,axis);
        mesh.loft(foot,centre,up*r,axis*depth,lateral*width,pad,8,
            [&](float t,float x,float){
                const float shade=glm::smoothstep(-.99f,-.71f,t);
                return glm::mix(coat*(bear?.63f:.91f),V(.043f,.032f,.028f),
                    (1-shade)*(bunny?.14f:.85f))*(.922f+.078f*x);
            });
        if(feline || bunny)continue;
        const float reach=(bear?.088f*w:digging?1.27f*r:.68f*r)*size;
        const float radius=width*(bear || digging?.394f:.321f);
        mesh.bare=true;
        mesh.loft(foot,centre+axis*(.673f*depth)-up*(.37f*r),axis*reach,up*radius,-lateral*radius,nail,6,
            [](float t,float,float){return V(.125f,.096f,.063f)*(.57f+.87f*t);});
        mesh.bare=false;
    }
}

// Use the same sections for the head, lids and mouth. Surface coordinates
// are in units of skull length; +x runs forward and +y is up the bridge.
struct Face {
    V origin;
    Frame axes;
    float scale;
    std::span<const Ring> sections;

    V point(float x,float y,float z) const {
        return origin+(axes.x*x+axes.y*y+axes.z*z)*scale;
    }
    // A fraction of the local section's height keeps a feature attached
    // as the skull narrows from the cheek towards the nose.
    V flank(float x,float height,float side) const {
        unsigned i=1;
        while(i+1<sections.size() && sections[i].t<x)++i;
        const Ring& a=sections[i-1];
        const Ring& b=sections[i];
        const float t=glm::clamp((x-a.t)/(b.t-a.t),0.f,1.f);
        const float z=std::sqrt(glm::max(0.f,1.f-height*height));
        return point(x,glm::mix(a.lift,b.lift,t)+height*glm::mix(a.h,b.h,t),side*z*glm::mix(a.w,b.w,t));
    }
    V normal(float x,float height,float side) const {
        const V along=flank(x+.034f,height,side)-flank(x-.034f,height,side);
        const V up=flank(x,height+.025f,side)-flank(x,height-.025f,side);
        return glm::normalize(glm::cross(along,up))*side;
    }

    void eye(Sculpt& mesh,Species s,float x,float height,float size,float side,V brow,bool grazer) const {
        const bool rabbit=s==Rabbit || s==Hare;
        const bool cat=s==Cougar || s==Lynx;
        const bool dog=s==Wolf || s==Coyote || s==Fox;
        const bool round=rabbit || s==BrownBear || s==BlackBear || s==Raccoon;
        const V out=normal(x,height,side);
        const V vertical=glm::mix(axes.y,V(0,1,0),grazer?.97f:.38f);
        const V across=glm::normalize(glm::cross(out,vertical)),up=glm::cross(across,out);
        const float r=size*scale;
        const float wide=round?1.f:cat?1.08f:grazer?1.153f:1.188f;
        const float opening=rabbit?.904f:cat?.755f:round?.786f:grazer?.743f:.71f;
        const V line(.019f,.010f,.008f),pupil(.002f,.004f,.006f);
        const V iris=s==Lynx?V(.433f,.451f,.136f):s==Cougar?V(.555f,.322f,.093f):
            dog?V(.707f,.338f,.061f):s==BrownBear || s==BlackBear?V(.214f,.078f,.034f):
            s==Sheep || s==Ibex || s==MountainGoat?V(.545f,.337f,.113f):V(.417f,.149f,.043f);
        const float px=grazer?.597f:s==Fox?.351f:cat?.468f:.528f;
        const float py=grazer?.329f:round?.609f:.656f;

        // Project the eyelids down onto the curvature of the face. The
        // horizontal offset of the iris points both eyes along the snout.
        const V center=flank(x,height,side);
        const auto socket=[&](float a,float b,float lift){
            const V q=center+(across*a+up*b)*r;
            const float t=glm::dot(q-origin,axes.x)/scale;
            const float f=glm::clamp(glm::dot(q-flank(t,0,side),axes.y)/
                glm::dot(flank(t,1,side)-flank(t,0,side),axes.y),-.96f,.96f);
            const V surface=flank(t,f,side);
            // Around the bridge the surface turns quickly. Keep the iris
            // round in its own tangent plane and fit the lid to the skull.
            const float conform=glm::smoothstep(.51f,1.12f,a*a+b*b/(opening*opening));
            return glm::mix(q+out*glm::dot(surface-q,out),surface,conform)+out*(r*lift);
        };
        const float gaze=-side*(cat?.207f:dog?.164f:.042f);
        const float apex=round?.257f:.212f;
        // width, height, relief and pupil shift, from brow to cornea.
        struct Layer {float w,h,d,shift;};
        const Layer rings[]={{wide*1.29f,1.262f,mesh.fine?-.126f:-.452f,0},{wide*1.16f,1.142f,.024f,0},
            {wide*1.053f,1.f,.082f,0},{wide,.907f,.041f,0},
            {wide*.949f,.822f,.036f,0},{wide*.867f,.78f,.065f,gaze*.29f},
            {.794f,.75f,.098f,gaze*.84f},{.733f,.71f,.12f,gaze},
            {px,py,.164f,gaze},{px*.911f,py*.909f,.175f,gaze},{0,0,apex,gaze}};
        const int count=mesh.fine?22:8;
        std::array<Vertex,22> previous{},current{};
        for(unsigned i=0;i<std::size(rings);++i){
            if(!mesh.fine && (i==1 || i==3 || i==5 || i==8))continue;
            const Layer l=rings[i];
            for(int j=0;j<count;++j){
                const float a=glm::two_pi<float>()*j/count;
                const float u=std::sin(a),v=std::cos(a);
                const float almond=round || i>=6?0.f:cat?.23f:.365f;
                const float tilt=cat?.079f:dog?.146f:round?.042f:.103f;
                const float dx=l.w*u+l.shift;
                const float dy=l.h*v*opening*(1.f-almond*u*u)+tilt*side*dx;
                const V p=socket(dx,dy,l.d);
                V tint;
                if(i<2){
                    const float rim=cat?.429f:grazer?.298f:dog?.195f:0.f;
                    tint=glm::mix(brow,V(.79f,.668f,.474f),rim*glm::max(-v,0.f));
                }
                else if(i==2)tint=glm::mix(line,brow,.49f-.36f*v);
                else if(i<=6)tint=line*(.56f-.24f*v);
                else if(i<=8)tint=iris*((i==7?.511f:.324f)-.306f*v);
                else tint=pupil+V(.043f,.058f,.071f)*glm::max(v,0.f);
                const float slope=i<2?.382f:i<4?-.211f:.52f;
                const V n=glm::normalize(out+(across*(dx-l.shift)+up*dy)*slope);
                current[j]={p,n,tint,Nose,false,true};
            }
            if(i)for(int j=0;j<count;++j){
                const int k=(j+1)%count;
                mesh.tri(previous[j],previous[k],current[j]);
                mesh.tri(current[j],previous[k],current[k]);
            }
            previous=current;
        }
        if(mesh.fine){
            mesh.bare=true;
            mesh.oval(Nose,socket(gaze+.149f,.158f,apex-.064f),V(.097f*r),V(1.21f,1.28f,1.31f),6);
            mesh.oval(Nose,socket(gaze+.31f,.046f,.161f),V(.047f*r),V(.52f,.652f,.79f),5);
            mesh.bare=false;
        }
    }

    // Wrap the lip into the rounded end of the snout, gradually fading
    // the raised corner into the cheek. A loose rod would float off the
    // cheek on profiles with a narrow jaw.
    void lip(Sculpt& mesh,float side,float start,float end,float depth) const {
        constexpr int count=23;
        Vertex oldUpper{},oldLower{};
        for(int i=0;i<=count;++i){
            const float t=float(i)/count;
            const float x=glm::mix(start,end,1.f-(1.f-t)*(1.f-t));
            const float y=depth+.139f*std::pow(1.f-t,4.f)-.127f*std::pow(t,3.f);
            const V n=i==count?axes.x:normal(x,y,side);
            const V p=flank(x,y,side)+n*(.0028f*scale);
            const float span=.007f*scale*glm::smoothstep(0.f,.27f,t);
            const V color=V(.043f,.025f,.011f)*(1.f+1.93f*(1.f-t));
            const Vertex upper{p+axes.y*span,n,color,Nose,false,true};
            const Vertex lower{p-axes.y*span,n,color,Nose,false,true};
            if(i){mesh.tri(oldUpper,oldLower,upper);mesh.tri(upper,oldLower,lower);}
            oldUpper=upper;oldLower=lower;
        }
    }

    // A parallel-transport frame bends with the antler, avoiding the
    // intersecting collars that separate cone caps would leave behind.
    template<typename Curve>
    void antler(Sculpt& mesh,Curve beam,float radius,V tint) const {
        const int slices=mesh.fine?12:6,spokes=mesh.fine?10:5;
        std::array<Vertex,10> previous{},current{};
        V u=Frame(beam(.025f)-beam(0)).y;
        for(int i=0;i<=slices;++i){
            const float t=float(i)/slices;
            const V tangent=glm::normalize(beam(t+.004f)-beam(t-.004f));
            const V v=glm::normalize(glm::cross(tangent,u));
            u=glm::cross(v,tangent);
            const V p=beam(t);
            const float r=i==slices?0.f:radius*(1.f-t*.933f);
            for(int j=0;j<spokes;++j){
                const float a=glm::two_pi<float>()*j/spokes;
                const V dir=u*std::cos(a)+v*std::sin(a);
                const V n=i==slices?tangent:glm::normalize(dir+tangent*.073f);
                current[j]={p+dir*r,n,tint*(.793f+t*.367f+.053f*std::sin(3*a)),Nose,true,true};
            }
            if(i)for(int j=0;j<spokes;++j){
                const int k=(j+1)%spokes;
                mesh.tri(previous[j],previous[k],current[j]);
                mesh.tri(current[j],previous[k],current[k]);
            }
            previous=current;
        }
    }
};
} // namespace Anatomy

inline std::vector<Vertex> Build(Species s,bool detailed,bool includeEyes=true,std::array<V,2>* earRoots=nullptr){
    using namespace Anatomy;
    Sculpt mesh{detailed,{}};
    mesh.vertices.reserve(detailed?36000:4800);
    const auto joint=Rest(s);
    const auto& info=Info(s);
    const float w=info.width,h=info.head*(s==BlackBear?1.08f:s==BrownBear?1.21f:s==Deer || s==Moose || s==Elk?1.14f:s==Bison?1.19f:1.f);
    const auto [base,back,belly]=hide(s);
    const V black(.009f,.007f,.005f),ivory(.77f,.681f,.514f),charcoal(.033f,.022f,.016f);
    const bool canine=s==Wolf || s==Coyote || s==Fox;
    const bool bear=s==BrownBear || s==BlackBear;
    const bool feline=s==Lynx || s==Cougar;
    const bool bunny=s==Rabbit || s==Hare;
    const bool cervid=s==Deer || s==Moose || s==Elk;
    const bool goat=s==Ibex || s==MountainGoat;
    const bool hoofed=cervid || goat || s==Horse || s==Sheep || s==Bison || s==Boar;
    const bool thick=bear || s==Sheep || s==Bison || s==Boar || s==Badger;
    const auto bodyColor=[&](float t,float y,float z) {
        const float saddle=glm::smoothstep(.05f,.90f,y);
        const float flank=glm::smoothstep(.28f,.89f,std::abs(z))*
            (1.f-glm::smoothstep(.037f,.229f,glm::min(std::abs(t),std::abs(1-t))));
        const float counter=glm::smoothstep(-.89f,-.36f,y+.365f*flank);
        const float guard=.98f+.016f*std::sin(26.f*t+7.f*z+14.f*y);
        V tone=glm::mix(belly,glm::mix(base,back,saddle),counter);
        if(s==Elk || s==Bison)tone=glm::mix(tone,tone*.34f,glm::smoothstep(.59f,.97f,t));
        if(cervid && s!=Moose)tone=glm::mix(tone,belly,1.f-glm::smoothstep(-.21f,-.05f,t));
        if(s==Lynx)tone*=1-.51f*glm::smoothstep(.48f,.92f,std::sin(43*t-y*7)*std::sin(11*y+7*z));
        return tone*guard;
    };
    const V forward=joint[Chest]-joint[Hip];
    const float bulge=s==Bison?1.29f:s==Moose?1.14f:s==BrownBear?1.13f:canine?1.06f:1.f;
    const float tuck=thick?0.f:canine?.172f:feline?.131f:bunny?.02f:.086f;
    const float depth=thick?.637f:bunny?.629f:.58f;
    const float arch=bunny?.184f:feline?.072f:.019f;
    const float rump=w/info.length;
    const Ring body[]={
        {-.49f*rump,0,0,.025f},{-.46f*rump,.201f,.204f,.031f},{-.38f*rump,.355f,.336f,.03f},
        {-.19f*rump,.46f,.439f,.036f},{0,.52f,.478f,.03f+arch*.53f},
        {.13f,depth-.047f,.466f,.036f+arch*.88f},{.25f,depth-tuck*.54f,.441f,.025f+tuck*.42f+arch},
        {.34f,depth-tuck*.55f,.433f,.028f+tuck*.44f+arch*.72f},
        {.42f,depth-tuck*.41f,.45f,.035f+tuck*.22f+arch*.37f},
        {.49f,depth-.029f,.466f,.013f},{.65f,depth+(bulge-1.f)*.39f,.491f,(bulge-1.f)*.247f-.009f},
        {.76f,depth+(bulge-1.f)*.56f,.503f,(bulge-1.f)*.394f},
        {.86f,depth*bulge,.51f,(bulge-1.f)*.448f},{1,depth*bulge*.927f,.48f,(bulge-1.f)*.354f},
        {1+.18f*rump,.494f+(bulge-1.f)*.294f,.398f,(bulge-1.f)*.22f},{1+.37f*rump,.343f,.254f,-.025f},{1+.44f*rump,0,0,-.005f}};
    if(s==Horse){
        const Ring barrel[]={
            {-.55f*rump,0,0,.043f},{-.51f*rump,.207f,.186f,.045f},
            {-.402f*rump,.381f,.341f,.078f},{-.243f*rump,.464f,.438f,.082f},
            {-.10f*rump,.495f,.483f,.077f},{.044f,.509f,.493f,.067f},
            {.173f,.496f,.471f,.035f},{.29f,.479f,.449f,.009f},
            {.412f,.493f,.473f,-.047f},{.546f,.527f,.506f,-.078f},
            {.685f,.57f,.516f,-.089f},{.794f,.602f,.491f,-.044f},
            {.884f,.617f,.454f,.007f},{.99f,.576f,.403f,.024f},
            {1+.163f*rump,.494f,.369f,.002f},{1+.316f*rump,.352f,.253f,-.019f},
            {1+.398f*rump,0,0,-.038f}};
        mesh.rounded(Chest,joint[Hip],forward,V(0,w,0),V(0,0,w),barrel,detailed?22:8,bodyColor);
    }else if(s==BlackBear){
        const Ring rumpHigh[]={
            {-.512f*rump,0,0,.024f},{-.48f*rump,.243f,.234f,.001f},
            {-.367f*rump,.441f,.393f,-.014f},{-.18f*rump,.535f,.49f,.003f},
            {0,.571f,.53f,.005f},{.139f,.572f,.498f,-.03f},
            {.265f,.582f,.475f,-.068f},{.401f,.608f,.48f,-.087f},
            {.552f,.639f,.526f,-.084f},{.674f,.65f,.547f,-.076f},
            {.813f,.634f,.543f,-.049f},{.97f,.591f,.494f,.001f},
            {1+.154f*rump,.52f,.428f,.016f},{1+.316f*rump,.408f,.315f,.009f},{1+.465f*rump,0,0,0}};
        mesh.rounded(Chest,joint[Hip],forward,V(0,w,0),V(0,0,w),rumpHigh,detailed?22:8,bodyColor);
    }else mesh.rounded(Chest,joint[Hip],forward,V(0,w,0),V(0,0,w),body,detailed?24:10,bodyColor);


    // Each cross-section follows one joint, with triangles spanning the
    // transition. This keeps the coat continuous as the neck bends.
    const V throat=(s==Bison || s==Elk)?base*.32f:base;
    const auto throatStart=mesh.vertices.size();
    auto throatEnd=throatStart;
    {
        const V start=joint[Chest],axis=joint[Head]-start;
        const Frame f(axis);
        const float middle=w*(thick?.391f:canine?.369f:.301f);
        const float a=w*.524f,b=glm::min(middle,h*.427f);
        const float r=a/glm::length(axis),e=b/glm::length(axis);
        const float lift=glm::dot(joint[Neck]-start,f.y);
        const float lower=glm::mix(a,middle,.61f),upper=glm::mix(middle,b,.53f);
        Ring shape[]={{-.48f*r,0,0},{-.21f*r,a*.78f,a*.69f},{.018f,a,a*.91f},
            {.127f,a*.966f,a*.891f,lift*.42f},{.294f,lower,lower*.893f,lift*.82f},
            {.408f,middle*1.071f,middle*.965f,lift*.968f},{.583f,middle*.944f,middle*.849f,lift,Head},
            {.719f,upper,upper*.89f,lift*.799f,Head},{.879f,b*1.054f,b*.94f,lift*.451f,Head},
            {.977f,b,b*.875f,0,Head},{1+.61f*e,0,0,0,Head}};
        // Shape the crest and hanging bib directly in the neck rings.
        // Their roots then stay continuous as the animal grazes.
        if(s==Moose || s==Bison)for(auto& ring:shape){
            const float falloff=glm::max(0.f,4.f*ring.t*(1.f-ring.t));
            const float extra=(s==Moose?.048f:.091f)*w*falloff;
            ring.h+=extra;
            ring.lift+=s==Moose?extra:-extra;
        }
        if(s==Horse){
            // Arched neck crest, deep throat latch and a swept mane with
            // thinner tips lying against one side of the neck.
            const Ring neck[]={{-.32f*r,0,0},{-.14f*r,.397f,.349f},
                {.048f,.522f,.424f},{.218f,.494f,.37f,.041f},
                {.351f,.449f,.311f,.084f},{.444f,.414f,.267f,.118f},
                {.576f,.368f,.235f,.149f,Head},{.727f,.308f,.197f,.159f,Head},
                {.842f,.268f,.165f,.141f,Head},{.96f,.211f,.131f,.102f,Head},{1.082f,0,0,0,Head}};
            mesh.rounded(Neck,start,axis,f.y*w,f.z*w,neck,detailed?18:8,[&](float t,float y,float){
                return glm::mix(base,back,.484f*glm::smoothstep(.35f,.98f,y))*(.931f+.105f*t);
            });
            throatEnd=mesh.vertices.size();
            const Ring mane[]={{.05f,0,0,.48f},{.121f,.058f,.068f,.529f},{.284f,.081f,.078f,.541f},
                {.411f,.089f,.079f,.532f},{.538f,.087f,.076f,.511f,Head},
                {.706f,.09f,.074f,.463f,Head},{.811f,.088f,.068f,.415f,Head},
                {.94f,.076f,.068f,.32f,Head},{1.067f,0,0,.207f,Head}};
            mesh.loft(Neck,start,axis,f.y*w,f.z*w,mane,detailed?10:5,[&](float t,float y,float){
                return charcoal*(.88f+.27f*y+.15f*t);
            });
            if(detailed)for(int k=0;k<31;k++){
                const float t=.141f+.0258f*k;
                const float rise=.54f-.402f*std::pow(glm::max(t-.257f,0.f),2.f);
                const unsigned bone=t<.53f?Neck:Head;
                const V p=start+axis*t+f.y*w*rise;
                const V q=p+w*(-f.x*(.081f+.036f*t)+f.y*.034f-f.z*.082f);
                const V r=q+w*(-f.x*.276f-f.y*(.18f+.049f*std::sin(27*t))-f.z*(.186f-.124f*t));
                const V tint=charcoal*(.955f+.245f*std::sin(52*t));
                mesh.rod(bone,p,q,.046f*w,.039f*w,tint);
                mesh.rod(bone,q,r,.044f*w,.009f*w,tint);
            }
        }else mesh.rounded(Neck,start,axis,f.y,f.z,shape,detailed?20:7,[&](float t,float y,float){
            V top=glm::mix(throat,back,glm::smoothstep(.31f,.94f,y)*.53f);
            if(s==Moose)top=glm::mix(top,charcoal,glm::smoothstep(.78f,.98f,y));
            const float bib=glm::smoothstep(-.84f,-.28f,y);
            return glm::mix(s==Bison || s==Elk?throat*.67f:belly,top,bib)*(.94f+.051f*t);
        });
        if(s!=Horse)throatEnd=mesh.vertices.size();
        if(goat || s==Bison){
            // A single swept beard grows from beneath the jaw. Its rounded
            // layers carry the same short soft coat as the neighbouring bib.
            const float fall=s==Ibex?.79f:s==Bison?.86f:1.03f;
            const V pigment=s==Ibex?back:s==Bison?throat:belly;
            const Ring beard[]={{0,0,0},{.18f,.169f,.153f,.018f},{.36f,.178f,.157f,.063f},
                {.51f,.141f,.13f,.07f},{.68f,.104f,.094f,.042f},{.84f,.067f,.063f,-.013f},
                {.96f,.039f,.032f,-.067f},{1,0,0,-.087f}};
            mesh.loft(Head,joint[Head]+V(.04f,-.096f,0)*h,V(0,-fall*h,0),V(h,0,0),V(0,0,h),
                      beard,detailed?12:6,[&](float t,float,float z){
                return pigment*(.82f+.19f*t+.058f*std::cos(14.f*z+2.f*t));});
        }
    }
    const Frame head(joint[Nose]-joint[Head]);
    const auto mark=[&](float t,float y,float side){
        return joint[Head]+(t*head.x+y*head.y+side*head.z)*h;
    };
    const bool horse=s==Horse;
    const bool smallSnout=bunny || feline;
    const float cheek=bunny?.55f:s==Lynx?.611f:s==Cougar?.547f:bear?.52f:s==Bison?.515f:hoofed?.364f:s==Fox?.396f:.43f;
    const float jaw=(s==Moose || s==Boar || s==Bison)?.264f:
        s==Horse?.17f:bunny?.22f:feline?.264f:bear?.228f:s==Fox?.149f:canine?.183f:.191f;
    // Full zygomatic arches and a dipped bridge. Rabbits and cats have
    // a shorter rostrum and carry most of the mass behind the nose.
    const float stop=canine?.626f:.728f;
    const Ring skull[]={{-.47f,0,0},{-.432f,cheek*.39f,cheek*.426f},{-.35f,cheek*.71f,cheek*.75f},
        {-.24f,cheek*.894f,cheek*.908f},{-.14f,cheek*.99f,cheek},
        {.013f,cheek*1.048f,cheek*1.052f,.008f},{.129f,cheek*1.037f,cheek*1.061f,.009f},
        {.22f,cheek*1.012f,cheek,.007f},{.29f,cheek*.958f,cheek*.907f,.003f},
        {.357f,cheek*.874f,cheek*.801f,-.003f},{.417f,cheek*.735f,cheek*.686f,-.028f},
        {.488f,cheek*stop,cheek*.593f,-.057f},
        {.563f,glm::mix(cheek*stop,jaw*1.19f,.64f),glm::mix(cheek*.593f,jaw*1.08f,.64f),-.068f},
        {.661f,jaw*1.21f,jaw*1.08f,-.079f},{.734f,jaw*1.16f,jaw*1.06f,-.081f},
        {.828f,jaw*1.10f,jaw*1.045f,-.068f},{.907f,jaw*.992f,jaw*.969f,-.054f},
        {.96f,jaw*.807f,jaw*.833f,-.049f},{1.005f,jaw*.519f,jaw*.553f,-.061f},{1.029f,0,0,-.076f}};
    const Ring shortFace[]={{-.56f,0,0},{-.49f,.312f,.299f},{-.342f,.454f,.445f},
        {-.13f,cheek*.961f,cheek*.968f},{.056f,cheek,cheek*1.033f},{.171f,cheek*.98f,cheek,.005f},
        {.266f,cheek*.923f,cheek*.943f,-.002f},{.348f,cheek*.859f,cheek*.832f,-.021f},
        {.419f,cheek*.769f,cheek*.721f,-.055f},{.479f,cheek*.688f,cheek*.609f,-.089f},
        {.54f,cheek*.596f,jaw*1.19f,-.133f},{.604f,jaw*1.157f,jaw*1.169f,-.166f},
        {.668f,jaw*.982f,jaw*1.105f,-.179f},{.74f,jaw*.835f,jaw*.976f,-.168f},
        {.782f,jaw*.687f,jaw*.795f,-.153f},{.81f,jaw*.449f,jaw*.495f,-.168f},{.827f,0,0,-.193f}};
    // A lynx carries a wide cheek ruff. Cougars have a longer, narrower
    // bridge. Bring both orbits forward before widening into the lip pads.
    const float snout=s==Cougar?.052f:0.f;
    const Ring catFace[]={{-.537f,0,0},{-.465f,.298f,.299f},{-.34f,.432f,.441f},
        {-.15f,.511f,cheek*.916f},{.013f,.555f,cheek},{.169f,.542f,cheek*1.034f,-.01f},
        {.243f,.509f,cheek,-.032f},{.309f,.486f,cheek*.927f,-.046f},
        {.389f,.451f,cheek*.816f,-.057f},{.46f,.394f,.369f,-.086f},
        {.505f,.35f,.305f,-.11f},{.549f,.314f,.249f,-.134f},
        {.601f,.277f,.227f,-.155f},{.662f+snout*.45f,.242f,.241f,-.17f},
        {.727f+snout*.77f,.211f,.246f,-.181f},{.776f+snout,.186f,.221f,-.188f},
        {.816f+snout,.149f,.168f,-.191f},{.836f+snout,.104f,.094f,-.188f},
        {.847f+snout,0,0,-.196f}};
    const Ring equine[]={{-.356f,0,0},{-.261f,.171f,.139f,.026f},{-.104f,.285f,.226f,.023f},
        {.039f,.308f,.251f,.019f},{.152f,.312f,.241f,.005f},
        {.251f,.293f,.221f,.009f},{.357f,.267f,.194f,.023f},
        {.477f,.224f,.159f,.047f},{.62f,.185f,.131f,.058f},
        {.742f,.168f,.137f,.052f},{.852f,.179f,.156f,.024f},
        {.937f,.147f,.149f,.01f},{.992f,.104f,.117f,-.009f},{1.037f,0,0,-.017f}};
    const Ring ursine[]={{-.56f,0,0},{-.488f,.247f,.231f},{-.41f,.346f,.317f},{-.287f,.479f,.468f},
        {-.013f,.542f,.557f},{.167f,.53f,.534f},{.314f,.471f,.441f,-.011f},
        {.394f,.405f,.368f,-.037f},{.469f,.342f,.314f,-.057f},{.616f,.292f,.287f,-.044f},
        {.781f,.254f,.252f,-.031f},{.919f,.209f,.204f,-.013f},{.981f,.126f,.153f,-.006f},{1.015f,0,0}};
    const float eyeX=horse?.236f:bunny?.387f:feline?.504f:bear?.435f:hoofed?.249f:canine?.431f:.423f;
    const float eyeY=horse?.453f:bunny?.243f:feline?.496f:bear?.467f:hoofed?.298f:.358f;
    const float eyeR=horse?.058f:bunny?.106f:feline?.112f:bear?.076f:cervid?.088f:hoofed?.076f:.088f;
    const auto paint=[&](float t,float y,float z){
        const float axial=std::abs(z);
        const float under=glm::smoothstep(-.69f,-.23f,y);
        V c=glm::mix(belly,throat,under);
        const float stripe=glm::smoothstep(.18f,.324f,t)*(1.f-glm::smoothstep(.44f,.649f,t));
        const float mask=stripe*(1.f-glm::smoothstep(.06f,.51f,std::abs(y-eyeY)));
        const float browLight=stripe*(1.f-glm::smoothstep(.04f,.33f,std::abs(y-eyeY-.39f)));
        const float muzzle=glm::smoothstep(.27f,.71f,t)*(1.f-glm::smoothstep(-.05f,.68f,y));
        if(canine || feline){
            const float brow=glm::smoothstep(.17f,.81f,y);
            c=glm::mix(c,back,s==Fox?.63f*brow:.81f*brow);
            c=glm::mix(c,belly,.83f*muzzle);
            c=glm::mix(c,charcoal,.79f*mask);
            c=glm::mix(c,belly,(s==Fox?.23f:.307f)*browLight);
            if(s==Wolf){
                const float bridge=1.f-glm::smoothstep(.10f,.49f,axial);
                c=glm::mix(c,back,.843f*bridge*glm::smoothstep(.23f,.81f,y));
                c=glm::mix(c,belly,browLight*.35f*glm::smoothstep(.17f,.55f,axial));
            }
            if(feline){
                // Light chin, dark mouth corners, and a narrow tear line
                // from the inner eye to the outer edge of the muzzle.
                const float lip=glm::smoothstep(.59f,.734f,t);
                const float tear=1-glm::smoothstep(.015f,.095f,std::abs(t-.624f+.168f*y));
                c=glm::mix(c,ivory,lip*(1-glm::smoothstep(.18f,.56f,y)));
                c=glm::mix(c,charcoal,.91f*tear*glm::smoothstep(-.63f,-.28f,y)*(1-glm::smoothstep(.35f,.67f,y)));
                c=glm::mix(c,ivory,browLight*.331f*glm::smoothstep(.22f,.63f,axial));
                if(s==Lynx){
                    const float ruff=1-glm::smoothstep(.228f,.51f,t);
                    const float band=glm::smoothstep(.26f,.88f,std::cos(13*y+7*t));
                    c=glm::mix(c,ivory,ruff*(1-glm::smoothstep(-.42f,.14f,y))*.66f);
                    c=glm::mix(c,charcoal,ruff*band*glm::smoothstep(.47f,.85f,axial)*.585f);
                    const float crown=glm::smoothstep(.66f,.91f,y)*(1-glm::smoothstep(.411f,.59f,t));
                    c=glm::mix(c,charcoal,crown*.48f*glm::smoothstep(.24f,.91f,std::cos(19*axial+8*t)));
                }
            }
        }else if(horse){
            c=glm::mix(base,charcoal,glm::smoothstep(.611f,.966f,t));
            const float blaze=glm::smoothstep(.94f,.994f,y)*(1.f-glm::smoothstep(.772f,.927f,t));
            c=glm::mix(c,ivory,blaze);
        }else if(bear){
            c=glm::mix(base,s==BrownBear?V(.404f,.23f,.123f):V(.311f,.162f,.078f),
                       glm::smoothstep(.406f,.754f,t-.138f*y));
            c=glm::mix(c,black,mask*.656f);
            c=glm::mix(c,V(.328f,.197f,.106f),.27f*browLight);
        }else if(s==Raccoon || s==Badger){
            const float band=s==Raccoon?1.f-glm::smoothstep(.42f,.63f,t):1.f;
            c=glm::mix(ivory,charcoal,glm::smoothstep(.05f,.18f,.53f-std::abs(y-.18f))*
                glm::smoothstep(.39f,.77f,axial)*band);
        }else if(s==Sheep){
            c=glm::mix(charcoal,V(.139f,.086f,.055f),.56f*browLight+.47f*muzzle);
        }else{
            c=glm::mix(c,back,.59f*glm::smoothstep(.01f,.8f,y));
            if(!thick)c=glm::mix(c,belly,.76f*muzzle+.42f*browLight);
            if(cervid && s!=Moose){
                float rim=glm::smoothstep(.048f,.232f,t)*(1-glm::smoothstep(.329f,.52f,t));
                c=glm::mix(c,belly,rim*(1-glm::smoothstep(.267f,.571f,std::abs(y-eyeY)))*.71f);
                c=glm::mix(c,charcoal,.66f*rim*(1-glm::smoothstep(.075f,.287f,std::abs(y-eyeY))));
                c=glm::mix(c,charcoal,.92f*glm::smoothstep(.721f,.966f,t)*glm::smoothstep(-.25f,.39f,y));
            }
        }
        return c*(.953f+.073f*y);
    };
    const auto skullStart=mesh.vertices.size();
    const auto sculpt=[&](const auto& rings)->std::span<const Ring>{
        mesh.loft(Nose,joint[Head],head.x*h,head.y*h,head.z*h,rings,detailed?24:10,paint);
        return rings;
    };
    const Face face{joint[Head],head,h,horse?sculpt(equine):feline?sculpt(catFace):bunny?sculpt(shortFace):
                    bear?sculpt(ursine):sculpt(skull)};
    // Across the nape, use a common shading normal for both the poll
    // and the upper neck. Keep the throat and the turning head on
    // separate joints so a grazing pose can still flex at the poll.
    const Frame napeAxis(joint[Head]-joint[Neck]);
    const float radius=horse?.289f:cheek;
    const float nape=horse?.251f:glm::min(w*(thick?.391f:canine?.369f:.301f)/h,.427f);
    for(auto i=throatStart;i<mesh.vertices.size();++i){
        if(i>=throatEnd && i<skullStart)continue;
        auto& v=mesh.vertices[i];
        const V p=(v.position-joint[Head])/h;
        if(s==Lynx && i>=skullStart){
            // Sweep the ruff out and down below the ears. Its compact
            // support leaves the eyelids and nose untouched. Transport
            // the normal with the same profile to carry the fur smoothly.
            const float u=(glm::dot(p,head.x)-.072f)/.298f;
            const float lateral=(glm::dot(p,head.y)+.144f)/.406f;
            const float k=1-u*u-lateral*lateral;
            if(k>0){
                const V offset=head.z*(glm::dot(p,head.z)<0?-.092f:.092f)-head.y*.046f;
                const V slope=(-4*k)*(head.x*(u/.298f)+head.y*(lateral/.406f));
                v.position+=offset*(k*k*h);
                v.normal=glm::normalize(v.normal-slope*(glm::dot(v.normal,offset)/(1+glm::dot(slope,offset))));
            }
        }
        const float d=glm::dot(p,napeAxis.x);
        const V perp=p-napeAxis.x*glm::min(d,0.f)-napeAxis.y*(horse?.135f:.036f);
        const V q=perp+napeAxis.z*((horse?.56f:.12f)*glm::dot(perp,napeAxis.z));
        const float neck=glm::length(q)-nape*(1.f-.215f*d);
        const float skull=glm::length(p)-radius;
        const float blend=(1.f-glm::smoothstep(.042f,.221f,glm::max(std::abs(skull),std::abs(neck))))*
            (1.f-glm::smoothstep(.003f,.161f,glm::dot(p,head.x)));
        if(blend<.001f)continue;
        const V radial=glm::mix(q,p,glm::smoothstep(-.31f,.31f,neck-skull));
        if(glm::dot(radial,radial)<.0001f)continue;
        const V n=glm::normalize(radial);
        v.normal=glm::normalize(glm::mix(v.normal,n,blend));
        const V mid=horse || bear?base:glm::mix(belly,throat,glm::smoothstep(-.786f,-.184f,n.y));
        if(s!=Sheep && s!=Badger && s!=Raccoon)v.color=glm::mix(v.color,mid,blend*.941f);
    }
    const V nose=s==Boar?V(.361f,.123f,.085f):bunny?V(.387f,.126f,.085f):
        s==Lynx?V(.246f,.081f,.056f):s==Cougar?V(.123f,.046f,.029f):black;
    const glm::mat3 muzzle(head.x,head.y,head.z);
    const float noseWidth=bear?.187f:bunny?.095f:feline?.127f:jaw*.833f;
    const V bridge=feline?mark(.826f+snout,-.066f,0):bunny?mark(.792f,-.073f,0):
                   mark(.984f,bear?.064f:.019f,0);
    mesh.bare=true;
    if(!horse){
        // Rounded upper wings and a narrower keel under the nostrils.
        const float r=noseWidth*h;
        const Ring pad[]={{-.65f,0,0},{-.311f,.486f,.433f,-.16f},
            {-.08f,.684f,.866f,-.035f},{.079f,.682f,1},{.294f,.593f,.922f,.014f},
            {.456f,.433f,.747f,.027f},{.537f,.304f,.461f,.013f},{.574f,0,0,-.024f}};
        const auto noseStart=mesh.vertices.size();
        mesh.loft(Nose,bridge,head.x*r,head.y*r*(feline?.763f:1.f),head.z*r,pad,detailed?18:7,
            [&](float t,float y,float){return nose*(1.f+.34f*y+.14f*t);});
        if(s!=Boar)for(auto i=noseStart;i<mesh.vertices.size();++i){
            auto& v=mesh.vertices[i];
            const V q=v.position-bridge;
            const float taper=(feline?.57f:.36f)*glm::smoothstep(-.14f,.63f,-glm::dot(q,head.y)/r);
            v.position-=head.z*(glm::dot(q,head.z)*taper);
            v.normal=glm::normalize(v.normal+head.z*(glm::dot(v.normal,head.z)*taper));
        }
        if(detailed && (smallSnout || canine)){
            const V a=feline?mark(.855f+snout,-.109f,0):bunny?mark(.818f,-.112f,0):mark(1.024f,-.041f,0);
            mesh.rod(Nose,a,face.flank(face.sections.back().t,0,1),.006f*h,.006f*h,charcoal);
        }
    }
    mesh.bare=false;
    for(float side:{-1.f,1.f}){
        mesh.bare=true;
        if(horse){
            mesh.oval(Nose,mark(.89f,.092f,side*.138f),V(.059f,.039f,.023f)*h,black,detailed?12:5,muzzle);
        }else if(detailed){
            const float n=noseWidth*h;
            // Seat flat nostrils against the sloping wings of the pad.
            const V out=glm::normalize(head.x+.317f*side*head.z);
            mesh.oval(Nose,bridge+(head.x*.483f+head.z*(side*.564f)+head.y*.061f)*n,
                V(.063f,feline?.109f:.154f,.202f)*n,black*.16f,8,
                glm::mat3(out,head.y,glm::cross(out,head.y)));
            if(s==Boar)mesh.rod(Nose,mark(.73f,-.214f,side*.217f),mark(.81f,.017f,side*.39f),.065f*h,.023f*h,ivory);
        }
        mesh.bare=false;
        if(detailed)face.lip(mesh,side,feline?.607f+snout:bunny?.649f:horse?.754f:.635f,
            face.sections.back().t,horse?-.55f:feline?-.437f:bunny?-.35f:-.442f);
        if(detailed && (feline || canine)){
            // Whisker follicles follow the curve of the whisker pad.
            mesh.bare=true;
            for(unsigned j=0;j<5;++j){
                const float x=(feline?.701f+snout:.81f)+(j%3+.34f*(j/3))*(feline?.037f:.052f);
                const float y=.091f+.056f*(j%3)-.246f*(j/3);
                const V root=face.flank(x,y,side);
                // Bury the root in the pad and arch each vibrissa away
                // from its neighbours. Keep the finer tips below fur width.
                const float span=feline?.442f:.248f;
                const V whisker=glm::normalize(head.z*side+head.x*(.164f+.118f*(j%3))+
                    head.y*(-.027f-.291f*(j/3)+.194f*(j%3)));
                const V edge=glm::normalize(glm::cross(whisker,head.y)),up=glm::cross(edge,whisker);
                const Ring hair[]={{-.037f,0,0},{0,.009f,.009f},{.025f,.003f,.003f,.003f},
                    {.27f,.0026f,.0026f,.009f},{.54f,.0019f,.0019f,.01f},
                    {.81f,.0013f,.0013f,.003f},{1,0,0,-.014f}};
                mesh.loft(Nose,root,whisker*(span*h*(1-.062f*j)),up*h,edge*h,hair,4,
                    [&](float t,float,float){return t<.025f?charcoal:belly*.51f;});
            }
            mesh.bare=false;
        }
        if(includeEyes){
            V brow=paint(eyeX,eyeY,.932f);
            face.eye(mesh,s,eyeX,eyeY,eyeR,side,brow,hoofed);
        }
        const bool round=bear || s==Cougar || s==Raccoon;
        const float ear=horse?.347f:bear?.439f:bunny?(s==Hare?1.78f:1.36f):round?.408f:s==Fox?.608f:canine || feline?.516f:cervid?.542f:s==Sheep?.484f:.36f;
        const bool stag=s==Deer || s==Elk;
        const V root=horse?mark(-.119f,.211f,side*.129f):stag?mark(-.177f,.303f*cheek,side*.703f*cheek):
                     mark(-.071f,.593f*cheek,side*.634f*cheek);
        const float splay=bear?.524f:stag?2.52f:s==Moose || s==Sheep || s==Bison?1.02f:bunny?.29f:.397f;
        const V axis=glm::normalize(V(horse?.113f:bear?-.076f:canine?-.125f:-.29f,s==Sheep?.036f:1.f,splay*side));
        const V screen(1,0,side*(bunny?.638f:bear?.611f:.38f));
        const V front=glm::normalize(screen-axis*glm::dot(axis,screen)),edge=glm::cross(axis,front);
        const float width=(horse?.097f:bear?.213f:round?.201f:bunny?.222f:s==Fox || s==Lynx?.207f:.166f)*h;
        const Ring pinna[]={{-.28f,0,0},{0,.41f,.796f},{.21f,.47f,.98f},
            {.357f,.442f,round || bunny?1.068f:.925f},{.51f,.403f,bunny?1.09f:round?1.059f:.768f},
            {.676f,.336f,round?.974f:bunny?.988f:.56f},{.803f,.29f,round?.812f:bunny?.845f:.387f},
            {.91f,.195f,round?.59f:bunny?.6f:.247f},{.972f,.119f,round?.338f:bunny?.321f:.129f},{1,0,0}};
        const auto earStart=mesh.vertices.size();
        mesh.loft(Nose,root,axis*(h*ear),front*width,edge*width,pinna,detailed?20:7,
            [&](float t,float f,float){
                const V outer=s==Fox || s==Lynx || s==Sheep?charcoal:back;
                const V inner=bunny?V(.613f,.315f,.219f):bear?base*2.18f:
                    s==Sheep?V(.212f,.102f,.081f):glm::mix(belly,V(.491f,.224f,.166f),.46f);
                const float edgeShade=glm::smoothstep(.36f,.786f,f);
                const float tip=s==Lynx || s==Fox?glm::smoothstep(.516f,.926f,t):
                    s==Hare || canine?glm::smoothstep(.689f,.952f,t):0.f;
                return glm::mix(glm::mix(outer,inner*(.97f-.64f*glm::smoothstep(.78f,1.f,f)),
                    edgeShade),charcoal,tip);
            },1.18f);
        if(s==Lynx)mesh.rod(Nose,root+axis*(h*ear*.84f),root+axis*(h*ear*1.56f),h*.037f,h*.006f,black);
        // Keep the root buried in the skull. Only the pinna and its
        // tuft swivel, independently of the nearby horns and eyes.
        const unsigned char index=side<0?0:1;
        if(earRoots)(*earRoots)[index]=root;
        for(auto k=earStart;k<mesh.vertices.size();++k)mesh.vertices[k].ear=index+1;
        // A main beam and individually tapered tines. Moose carry a palm
        // between the tines, ibex carry unbranched, recurved horns.
        if(cervid || goat || s==Bison){
            const auto firstHorn=mesh.vertices.size();
            // Bury the entire open root under the poll, even on ibex
            // whose horns are wide relative to the cranium.
            const V basepoint=mark(-.012f,cheek*(goat?.456f:.619f),side*cheek*.476f);
            const auto beam=[&](float u){
                if(s==Ibex)return basepoint+V(-1.75f*u*u,1.62f*std::sin(u*2.15f),side*.441f*u)*h;
                if(s==MountainGoat)return basepoint+V(-.51f*u*u,.835f*u,side*.168f*u)*h;
                if(s==Bison)return basepoint+V(.28f*u,.51f*u*u,side*.724f*std::sin(2.21f*u))*h;
                const float height=s==Moose?.432f:s==Deer?1.26f:1.821f;
                return basepoint+V(-1.03f*u*u,height*u,side*(s==Moose?1.49f:.924f)*std::sin(1.93f*u))*h;
            };
            const V antler=goat || s==Bison?charcoal:V(.374f,.257f,.148f);
            const float beamRadius=h*(s==Ibex || s==Bison?.136f:s==Moose?.12f:.068f);
            face.antler(mesh,beam,beamRadius,antler);
            if(s==Moose){
                // The palm rises out of the beam, broadens and fans
                // outwards. Each point grows from inside the same blade.
                const V root=beam(.616f);
                const Frame blade(V(-.30f,.81f,side*.72f));
                const Ring palm[]={{-.22f,0,0},{-.11f,.209f,.061f},{.09f,.426f,.089f},
                    {.316f,.565f,.075f},{.486f,.597f,.066f},{.64f,.483f,.046f},
                    {.771f,.224f,.022f},{.794f,0,0}};
                mesh.rounded(Nose,root,blade.x*h,blade.y*h,blade.z*h,palm,detailed?14:7,
                    [&](float t,float x,float){return antler*(.854f+.29f*t+.07f*std::cos(15*x));});
                for(int i=-3;i<=3;++i){
                    const float x=i/3.f;
                    const V start=root+h*(blade.x*(.56f-.234f*x*x)+blade.y*(.445f*x));
                    const V end=start+h*(blade.x*(.506f-.167f*x*x+.048f*std::cos(7*x))+blade.y*(.29f*x));
                    mesh.rod(Nose,start,end,.077f*h,.009f*h,antler*1.15f);
                }
                mesh.rod(Nose,beam(.24f),beam(.24f)+V(.417f,.391f,side*.157f)*h,.079f*h,.012f*h,antler);
            }else if(cervid){
                const int n=s==Deer?3:5;
                for(int i=0;i<n;++i){
                    const float t=.22f+.722f*i/n;
                    const V a=beam(t),b=a+V(.226f+(i==0?.293f:0.f),.39f+.18f*std::sin(t*3),side*.124f)*h;
                    mesh.rod(Nose,a,b,.052f*h,.012f*h,antler*1.22f);
                }
            }
            for(auto n=firstHorn;n<mesh.vertices.size();++n)mesh.vertices[n].horn=mesh.vertices[n].bare=true;
        }
    }

    const auto tailStart=mesh.vertices.size();
    if(s==Horse)HorseTail(mesh,joint,w);
    else if(s==BlackBear){
        mesh.oval(Tail,joint[Hip]+V(-.464f,.06f,0)*w,V(.138f,.109f,.113f)*w,base,detailed?12:6);
    }else{
        const V start=joint[Hip],axis=joint[Tip]-start;
        const Frame f(axis);
        const float thickness=w*(s==Fox?.316f:bunny?.277f:canine?.243f:s==Raccoon?.233f:
            s==Cougar?.091f:s==Boar?.054f:s==Bison?.068f:.17f);
        const float root=thickness/glm::length(axis);
        const float arc=glm::dot(joint[Tail]-start,f.y)/thickness;
        const float curl=s==Cougar?1.41f:canine?.35f:0.f;
        const Ring shape[]={{-.44f*root,0,0},{0,.681f,.681f},{.114f,.714f,.673f,.397f*arc},
            {.242f,.79f,.752f,.731f*arc},{.393f,.933f,.879f,.953f*arc},
            {.49f,.998f,.963f,arc},{.60f,1,1,.957f*arc,Tip},{.691f,.961f,.954f,.831f*arc,Tip},
            {.81f,.848f,.824f,.617f*arc-.084f*curl,Tip},{.925f,.613f,.582f,.274f*arc-.49f*curl,Tip},
            {1,.391f,.384f,-curl,Tip},{1+.39f*root,.164f,.164f,-.05f*arc-1.14f*curl,Tip},
            {1+.53f*root,0,0,-.064f*arc-1.18f*curl,Tip}};
        mesh.rounded(Tail,start,axis,f.y*thickness,f.z*thickness,shape,detailed?14:6,
            [&](float t,float y,float){
                if(bunny)return ivory;
                if(s==Raccoon)return glm::mix(belly,charcoal,glm::smoothstep(-.48f,.48f,std::cos(t*26.f)));
                if(s==Horse || (t>.78f && (s==Cougar || s==Lynx || s==Coyote)))return charcoal;
                const V tint=glm::mix(back,base,.53f+.44f*y);
                return s==Fox?glm::mix(tint,ivory,glm::smoothstep(.71f,.824f,t+.028f*y)):tint;
            });
    }
    // Spread the two rigid tail links over the flexible root and brush.
    // Use the same blend for the horse's long trailing locks.
    if(s!=BlackBear){
        const V axis=joint[Tip]-joint[Hip];
        const V along=axis/glm::dot(axis,axis);
        for(auto i=tailStart;i<mesh.vertices.size();++i){
            auto& v=mesh.vertices[i];
            const float fraction=glm::dot(v.position-joint[Hip],along);
            const float t=glm::smoothstep(.21f,.79f,fraction);
            v.bone=Tail;
            v.blend=static_cast<unsigned char>(t*255.f+.5f);
        }
    }
    const auto limbs=mesh.vertices.size();
    const float tendon=bear?.139f:hoofed?(thick?.105f:.08f):thick?.129f:canine?.099f:.112f;
    const V sock=(s==Fox || s==Horse || s==Bison || s==Sheep || s==Raccoon || s==Badger)?charcoal:
        (s==Wolf || s==Deer || s==Moose || s==Coyote)?glm::mix(base,belly,.63f):bear?base*.68f:base;
    for(int i=0;i<4;++i){
        const bool hind=i>=2;
        const float muscle=hind?(bunny?.465f:horse?.407f:.364f):bear?.279f:.244f;
        const unsigned bone=Leg(i,3);
        const V p=joint[bone];
        const float r=p.y;
        const V foot=hoofed || s==Fox || s==Raccoon || s==Badger?charcoal:
            canine || bunny?glm::mix(base,belly,.615f):bear?sock:base;
        Limb(mesh,joint,throatStart,i,s,tendon,muscle,base,sock,foot,hoofed);
        if(horse){ HorseHoof(mesh,joint,i,w); continue; }
        if(hoofed){
            const Ring claw[]={{-1,0,0,.113f},{-.989f,1.12f,.431f,.123f},{-.811f,1.17f,.458f,.122f},
                {-.465f,1.06f,.474f,.049f},{-.077f,.914f,.442f,-.058f},{.24f,.733f,.403f,-.132f},
                {.484f,.473f,.29f,-.16f},{.622f,0,0,-.17f}};
            mesh.bare=true;
            for(float side:{-1.f,1.f})
                mesh.loft(bone,p+V(0,0,.417f*side*r),V(0,r,0),V(r,0,0),V(0,0,-r),claw,detailed?12:6,
                    [&](float t,float x,float){return foot*(.89f+.28f*t+.094f*x);});
            mesh.bare=false;
            continue;
        }
        Digits(mesh,joint,i,s,bear?base:foot);
    }
    // Blend the nape and chest at their common tangent. Pin the throat
    // root to the rib cage, releasing it gradually as the neck bends.
    const V neckAxis=glm::normalize(joint[Head]-joint[Chest]);
    const float release=glm::min(.61f,(detailed?.35f:.27f)*glm::length(joint[Head]-joint[Chest])/w);
    for(std::size_t i=0;i<mesh.vertices.size();++i){
        if(i==throatEnd)i=limbs;
        auto& v=mesh.vertices[i];
        if(i>=limbs && v.bone>=Leg(2))break;
        const V q=(v.position-joint[Chest])/w;
        const float reach=glm::dot(q,neckAxis);
        if(i>=throatStart && i<throatEnd && v.bone==Neck && reach<release){
            v.bone=Chest;
            v.blend=static_cast<unsigned char>(255*glm::smoothstep(0.f,release,reach));
        }
        const float proximity=1-glm::smoothstep(.52f,.93f,glm::length(q));
        if(proximity<=0)continue;
        const V chest=q-V(glm::min(0.f,q.x),0,0);
        const V throatRadial=q-neckAxis*glm::max(0.f,reach);
        const float t=glm::smoothstep(-.34f,.43f,glm::length(chest)-glm::length(throatRadial));
        const V radial=glm::mix(chest,throatRadial,t);
        if(glm::dot(radial,radial)<.01f)continue;
        const V normal=glm::normalize(radial);
        const float fade=proximity*(1-glm::smoothstep(.19f,.56f,-q.x))
            *(1-glm::smoothstep(.35f,.71f,-q.y));
        const V mid=glm::mix(s==Bison || s==Elk?throat*.67f:belly,throat,glm::smoothstep(-.81f,-.32f,normal.y));
        v.normal=glm::normalize(glm::mix(v.normal,normal,fade));
        v.color=glm::mix(v.color,mid,fade*.91f);
    }
    if(detailed)for(auto& v:mesh.vertices){
        const unsigned j=v.bone;
        const bool socket=j>=Leg0 && j<Withers && (j-Leg0)%4==0;
        if(j!=Chest && !socket)continue;
        // Fade into both girdles and the back. Carry the skin attachment
        // at the top of each leg, leaving all lower limb joints stationary.
        const float x=v.position.x/(.48f*info.length);
        if(std::abs(x)>=1.f)continue;
        const float y=glm::clamp((.28f+(info.height-v.position.y)/w)/.78f,0.f,1.f);
        const float axial=1.f-x*x,radial=y*y*(3.f-2.f*y),free=1.f-v.Weight();
        v.flex.weight=static_cast<unsigned char>(255.f*free*axial*axial*radial+.5f);
        v.flex.dx=static_cast<signed char>(-30.f*free*4.f*x*axial*radial/.48f);
        v.flex.dy=static_cast<signed char>(-30.f*free*axial*axial*6.f*y*(1.f-y)/.78f);
    }
    return std::move(mesh.vertices);
}
} // namespace Mammal
