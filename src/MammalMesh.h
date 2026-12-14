#pragma once
#include "MammalRig.h"
#include <glm/gtc/constants.hpp>
#include <cmath>
#include <vector>
#include <utility>

namespace Mammal {
struct Vertex { V position,normal,color; unsigned bone; bool horn=false; };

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
    void tri(const Vertex& a,const Vertex& b,const Vertex& c){
        V n=glm::cross(b.position-a.position,c.position-a.position);
        if(glm::dot(n,n)<1e-23f)return;
        if(glm::dot(n,a.normal+b.normal+c.normal)<0)vertices.insert(vertices.end(),{a,c,b});
        else vertices.insert(vertices.end(),{a,b,c});
    }

    template<std::size_t N,typename Dye>
    void loft(unsigned bone,V p,V direction,V y,V z,const Ring (&rings)[N],int sides,Dye dye) {
        std::array<Vertex,24> previous{},current{};
        const auto at=[&](const Ring& r,float c,float s){
            return p+direction*r.t+y*(r.lift+r.h*c)+z*(r.w*s);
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
                const V normal=r.h>0 && r.w>0
                    ?glm::normalize(glm::cross(z*(r.w*c)-y*(r.h*s),slope))
                    :glm::normalize(direction)*(i?1.f:-1.f);
                current[j]=Vertex{pos,normal,dye(r.t,c,s),r.bone==JointCount?bone:r.bone};
            }
            if(i)for(int j=0;j<sides;++j){
                const int k=(j+1)%sides;
                tri(previous[j],previous[k],current[j]);
                tri(current[j],previous[k],current[k]);
            }
            previous=current;
        }
    }

    void oval(unsigned bone,V centre,V radii,V tint,int sides=8) {
        constexpr Ring shape[]={{-1,0,0},{-.707f,.707f,.707f},{0,1,1},{.707f,.707f,.707f},{1,0,0}};
        loft(bone,centre,V(radii.x,0,0),V(0,radii.y,0),V(0,0,radii.z),shape,sides,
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
    mesh.loft(Tail,root,V(0,-drop,0),V(w,0,0),V(0,0,w),fall,mesh.fine?18:7,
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

// Each longitudinal station follows a bone. Continuous rings carry the
// silhouette through the knee, hock and fetlock even at a full gallop.
inline void HorseLeg(Sculpt& mesh,const Pose& j,int i,float w,V coat){
    const bool hind=i>=2;
    const unsigned upper=Leg(i,1),middle=Leg(i,2),foot=Leg(i,3);
    const V a=j[Leg(i)],b=j[upper],c=j[middle],d=j[foot];
    const auto band=[&](V q,float radius,float width,unsigned bone){
        return Ring{a.y-q.y,radius*w,width*w,q.x-a.x,bone};
    };
    const V fetlock=hind?V(c.x+.008f,.193f,d.z):c;
    if(hind){
        // The broad gluteals wrap the pelvis. Carry the hamstrings down
        // behind the stifle, then taper into the gaskin and hock tendon.
        const auto thigh=[&](float dx,float dy,float r,float depth,unsigned bone){
            return band(a+V(dx,dy,0),r,depth,bone);
        };
        const unsigned pelvis=Leg(i);
        const Ring rear[]={
            thigh(-.046f,.306f,0,0,pelvis),
            thigh(-.052f,.263f,.211f,.112f,pelvis),
            thigh(-.057f,.194f,.349f,.181f,pelvis),
            thigh(-.067f,.092f,.435f,.213f,pelvis),
            thigh(-.060f,-.014f,.452f,.229f,pelvis),
            thigh(-.043f,-.116f,.447f,.222f,pelvis),
            thigh(-.009f,-.206f,.419f,.193f,upper),
            thigh(.025f,-.282f,.364f,.167f,upper),
            thigh(.027f,-.339f,.301f,.150f,upper),
            thigh(-.011f,-.396f,.255f,.127f,middle),
            thigh(-.076f,-.454f,.211f,.109f,middle),
            thigh(-.145f,-.522f,.167f,.087f,middle),
            thigh(-.212f,-.590f,.126f,.078f,middle),
            band(c+V(-.009f,.019f,0),.117f,.082f,middle),
            band(c,.117f,.081f,middle),
            band(c+V(.001f,-.048f,0),.094f,.074f,foot),
            band(glm::mix(c,fetlock,.34f),.070f,.058f,foot),
            band(glm::mix(c,fetlock,.70f),.067f,.058f,foot),
            band(glm::mix(c,fetlock,.89f),.080f,.070f,foot),
            band(fetlock,.095f,.083f,foot),
            band(glm::mix(fetlock,d,.25f),.084f,.077f,foot),
            band(glm::mix(fetlock,d,.61f),.073f,.069f,foot),
            band(d,.091f,.093f,foot),band(d-V(0,.37f*d.y,0),0,0,foot)};
        mesh.loft(upper,a,V(0,-1,0),V(1,0,0),V(0,0,1),rear,mesh.fine?18:8,
            [&](float t,float x,float z){
                const float sock=glm::smoothstep(.391f,.723f,t/a.y);
                return glm::mix(coat,V(.044f,.021f,.014f),sock)*(.95f+.037f*x+.071f*z*(i%2?1.f:-1.f));
            });
    }else{
    const Ring limb[]={
        band(a+V(0,w*.471f,0),0,0,Leg(i)),
        band(a+V(-.052f,.314f,0)*w,.209f,.169f,Leg(i)),
        band(a+V(-.059f,.124f,0)*w,.266f,.226f,Leg(i)),
        band(a,.259f,.243f,upper),
        band(glm::mix(a,b,.41f),.233f,.185f,upper),
        band(glm::mix(a,b,.78f),.133f,.128f,upper),
        band(b,.103f,.093f,upper),
        band(glm::mix(b,c,.17f),.078f,.077f,middle),
        band(glm::mix(b,c,.39f),.069f,.064f,middle),
        band(glm::mix(b,c,.75f),.072f,.067f,middle),
        band(glm::mix(b,c,.875f),.079f,.076f,middle),
        band(glm::mix(b,c,.967f),.092f,.081f,middle),
        band(glm::mix(c,d,.124f),.093f,.088f,foot),
        band(glm::mix(fetlock,d,.517f),.074f,.073f,foot),
        band(d,.087f,.09f,foot),band(d-V(0,.37f*d.y,0),0,0,foot)};
    mesh.loft(upper,a,V(0,-1,0),V(1,0,0),V(0,0,1),limb,mesh.fine?14:7,
        [&](float t,float x,float z){
            const float sock=glm::smoothstep(.347f,.685f,t/a.y);
            return glm::mix(coat,V(.039f,.019f,.012f),sock)*(.94f+.046f*x+.075f*z*(i%2?1.f:-1.f));
        });
    }
    // A single sloped hoof wall, raised heel, coronet and dark flat sole.
    const Ring hoof[]={{-1,0,0,0},{-.997f,.93f,.908f,0},{-.953f,1,.989f,.009f},
        {-.75f,1,.988f,.017f},{-.136f,.914f,.937f,-.109f},{.35f,.806f,.811f,-.236f},
        {.412f,.748f,.729f,-.274f},{.622f,.586f,.533f,-.316f},{.716f,0,0,-.325f}};
    mesh.loft(foot,d,V(0,d.y,0),V(w*.13f,0,0),V(0,0,-w*.115f),hoof,mesh.fine?16:7,
        [](float t,float x,float){return (t<-.97f?V(.018f,.016f,.014f):t>.39f?V(.04f,.019f,.013f):
            V(.115f,.092f,.071f))*(.89f+.11f*x);});
}

inline void BlackBearLeg(Sculpt& mesh,const Pose& j,int i,float w,V coat){
    const unsigned upper=Leg(i,1),middle=Leg(i,2),foot=Leg(i,3);
    const bool hind=i>=2;
    const V a=j[Leg(i)],b=j[upper],c=j[middle],d=j[foot];
    const auto band=[&](V q,float radius,unsigned bone){
        return Ring{a.y-q.y,radius*w,radius*w*.763f,q.x-a.x,bone};
    };
    const Ring limb[]={
        band(a+V(0,.402f*w,0),0,upper),
        band(a+V(0,.21f*w,0),hind?.302f:.221f,upper),
        band(a,hind?.406f:.307f,upper),
        band(glm::mix(a,b,.371f),hind?.412f:.299f,upper),
        band(glm::mix(a,b,.71f),hind?.36f:.257f,upper),
        band(b,hind?.273f:.22f,upper),
        band(glm::mix(b,c,.232f),hind?.258f:.20f,middle),
        band(glm::mix(b,c,.58f),hind?.217f:.181f,middle),
        band(glm::mix(b,c,.824f),hind?.169f:.15f,middle),
        band(glm::mix(b,c,.916f),hind?.145f:.141f,middle),
        band(glm::mix(c,d,.116f),hind?.124f:.133f,foot),
        band(glm::mix(c,d,.55f),.129f,foot),
        band(d,.125f,foot),band(d-V(0,d.y*.628f,0),0,foot)};
    mesh.loft(upper,a,V(0,-1,0),V(1,0,0),V(0,0,1),limb,mesh.fine?14:7,
        [&](float t,float x,float){return coat*(.98f-.287f*t/a.y+.075f*x);});
    // Broad heel pads support five digits. Rear tracks are longer.
    const Ring pad[]={{-1,0,0},{-.993f,.883f,.916f},{-.878f,.984f,1.f},
        {-.4f,1,1},{.106f,.932f,.936f,-.02f},{.675f,.694f,.844f,-.117f},
        {1.03f,.372f,.65f,-.23f},{1.26f,0,0,-.29f}};
    mesh.loft(foot,d,V(0,d.y,0),V((hind?.201f:.166f)*w,0,0),V(0,0,-.129f*w),pad,mesh.fine?14:7,
        [&](float t,float,float){return coat*(.66f+.237f*t);});
    if(mesh.fine)for(int k=0;k<5;++k){
        const float u=(k-2)*.5f;
        const V toe=d+V(w*((hind?.201f:.166f)-.036f*u*u),-.365f*d.y,w*.104f*u);
        mesh.oval(foot,toe,V(w*.069f,.605f*d.y,w*.042f),coat*.63f,8);
        const V root=toe+V(.032f*w,.063f*d.y,0);
        mesh.rod(foot,root,root+V(.088f*w,-.388f*d.y,0),.016f*w,.004f*w,V(.116f,.081f,.045f));
    }
}
} // namespace Anatomy

inline std::vector<Vertex> Build(Species s,bool detailed,bool includeEyes=true){
    using namespace Anatomy;
    Sculpt mesh{detailed,{}};
    mesh.vertices.reserve(detailed?23500:4000);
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
        const float counter=glm::smoothstep(-.83f,-.44f,y);
        const float guard=.97f+.035f*std::sin(69.f*t+17.f*z+32.f*y);
        V tone=glm::mix(belly,glm::mix(base,back,saddle),counter);
        if(s==Elk || s==Bison)tone=glm::mix(tone,tone*.34f,glm::smoothstep(.59f,.97f,t));
        if(cervid && s!=Moose)tone=glm::mix(tone,belly,1.f-glm::smoothstep(-.21f,-.05f,t));
        if(s==Lynx && std::sin(68*t-y*7)*std::sin(18*y+9*z)>.73f)tone*=.28f;
        return tone*guard;
    };
    const V forward=joint[Chest]-joint[Hip];
    const float bulge=(s==Bison?1.27f:s==Moose?1.13f:bear?1.071f:1.f);
    const float tuck=thick?0.f:canine?.139f:.075f;
    const float depth=thick?.637f:.58f;
    const float rump=w/info.length;
    const Ring body[]={
        {-.49f*rump,0,0,.025f},{-.38f*rump,.355f,.336f,.03f},
        {-.19f*rump,.46f,.439f,.036f},{0,.52f,.478f,.03f},
        {.17f,depth-.047f,.466f,.036f},{.34f,depth-tuck*.55f,.441f,.028f+tuck*.44f},
        {.49f,depth-.038f,.466f,.013f},{.68f,depth+(bulge-1.f)*.38f,.494f,(bulge-1.f)*.19f-.016f},
        {.84f,depth*bulge,.51f,(bulge-1.f)*.44f},{1,depth*bulge*.927f,.48f,(bulge-1.f)*.354f},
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
        mesh.loft(Chest,joint[Hip],forward,V(0,w,0),V(0,0,w),barrel,detailed?22:8,bodyColor);
    }else if(s==BlackBear){
        const Ring rumpHigh[]={
            {-.512f*rump,0,0,.024f},{-.48f*rump,.243f,.234f,.001f},
            {-.367f*rump,.441f,.393f,-.014f},{-.18f*rump,.535f,.49f,.003f},
            {0,.571f,.53f,.005f},{.139f,.572f,.498f,-.03f},
            {.265f,.582f,.475f,-.068f},{.401f,.608f,.48f,-.087f},
            {.552f,.639f,.526f,-.084f},{.674f,.65f,.547f,-.076f},
            {.813f,.634f,.543f,-.049f},{.97f,.591f,.494f,.001f},
            {1+.154f*rump,.52f,.428f,.016f},{1+.316f*rump,.408f,.315f,.009f},{1+.465f*rump,0,0,0}};
        mesh.loft(Chest,joint[Hip],forward,V(0,w,0),V(0,0,w),rumpHigh,detailed?22:8,bodyColor);
    }else mesh.loft(Chest,joint[Hip],forward,V(0,w,0),V(0,0,w),body,detailed?22:8,bodyColor);


    // Each cross-section follows one joint, with triangles spanning the
    // transition. This keeps the coat continuous as the neck bends.
    const V throat=(s==Bison || s==Elk)?base*.32f:base;
    {
        const V start=joint[Chest],axis=joint[Head]-start;
        const Frame f(axis);
        const float middle=w*(thick?.391f:canine?.369f:.301f);
        const float a=w*.524f,b=glm::min(middle,h*.427f);
        const float r=a/glm::length(axis),e=b/glm::length(axis);
        const float lift=glm::dot(joint[Neck]-start,f.y);
        const float lower=glm::mix(a,middle,.61f),upper=glm::mix(middle,b,.53f);
        const Ring shape[]={{-.48f*r,0,0},{-.21f*r,a*.78f,a*.69f},{.018f,a,a*.91f},
            {.127f,a*.966f,a*.891f,lift*.42f},{.294f,lower,lower*.893f,lift*.82f},
            {.408f,middle*1.071f,middle*.965f,lift*.968f},{.583f,middle*.944f,middle*.849f,lift,Head},
            {.719f,upper,upper*.89f,lift*.799f,Head},{.879f,b*1.054f,b*.94f,lift*.451f,Head},
            {.977f,b,b*.875f,0,Head},{1+.61f*e,0,0,0,Head}};
        if(s==Horse){
            // Arched neck crest, deep throat latch and a swept mane with
            // thinner tips lying against one side of the neck.
            const Ring neck[]={{-.32f*r,0,0},{-.14f*r,.397f,.349f},
                {.048f,.522f,.424f},{.218f,.494f,.37f,.041f},
                {.351f,.449f,.311f,.084f},{.444f,.414f,.267f,.118f},
                {.576f,.368f,.235f,.149f,Head},{.727f,.308f,.197f,.159f,Head},
                {.842f,.268f,.165f,.141f,Head},{.96f,.211f,.131f,.102f,Head},{1.082f,0,0,0,Head}};
            mesh.loft(Neck,start,axis,f.y*w,f.z*w,neck,detailed?18:8,[&](float t,float y,float){
                return glm::mix(base,back,.484f*glm::smoothstep(.35f,.98f,y))*(.931f+.105f*t);
            });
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
        }else mesh.loft(Neck,start,axis,f.y,f.z,shape,detailed?16:7,[&](float t,float y,float){
            V top=glm::mix(throat,back,glm::smoothstep(.31f,.94f,y)*.53f);
            const float bib=glm::smoothstep(-.84f,-.28f,y);
            return glm::mix(s==Bison || s==Elk?throat*.67f:belly,top,bib)*(.94f+.051f*t);
        });
        if(detailed && (s==Bison || canine || goat || s==Moose)){
            const int tufts=17;
            for(int k=0;k<tufts;++k){
                const float t=(k+.42f)/tufts;
                const float rad=t<.5f?glm::mix(a,middle,t*2):glm::mix(middle,b,t*2-1);
                const float side=k%2?1.f:-1.f;
                const bool mane=s==Moose;
                const float fur=canine?.34f:s==Moose?.26f:.61f;
                const V p=start+axis*t+f.y*((mane?.844f:-.79f)*rad+lift*4*t*(1-t))+f.z*(side*.211f*rad);
                mesh.rod(t<.5f?Neck:Head,p,p+(f.y*(mane?fur:-fur)-f.x*.573f+f.z*(side*.091f))*rad,
                    .169f*rad,.047f*rad,mane?charcoal:s==Bison?throat:belly);
            }
        }
    }
    const Frame head(joint[Nose]-joint[Head]);
    const auto mark=[&](float t,float y,float side){
        return joint[Head]+(t*head.x+y*head.y+side*head.z)*h;
    };
    const float cheek=(bunny || feline)?.57f:bear?.521f:s==Bison?.497f:hoofed?.339f:.396f;
    const float jaw=(s==Moose || s==Horse || s==Boar || s==Bison)?.27f:
        bunny || feline?.312f:canine?.149f:.191f;
    const Ring skull[]={{-.47f,0,0},{-.35f,cheek*.71f,cheek*.75f},{-.14f,cheek*.99f,cheek},
        {.09f,cheek*1.05f,cheek,.009f},{.27f,cheek*.96f,cheek*.912f,.003f},
        {.412f,cheek*.79f,cheek*.753f,-.015f},{.53f,cheek*.62f,cheek*.595f,-.046f},
        {.685f,jaw*1.21f,jaw*1.08f,-.067f},{.84f,jaw*1.09f,jaw,-.06f},
        {.94f,jaw*.82f,jaw*.89f,-.036f},{1.015f,0,0}};
    if(s==Horse){
        const Ring equine[]={{-.356f,0,0},{-.261f,.171f,.139f,.026f},{-.104f,.285f,.226f,.023f},
            {.039f,.308f,.251f,.019f},{.152f,.312f,.241f,.005f},
            {.251f,.293f,.221f,.009f},{.357f,.267f,.194f,.023f},
            {.477f,.224f,.159f,.047f},{.62f,.185f,.131f,.058f},
            {.742f,.168f,.137f,.052f},{.852f,.179f,.156f,.024f},
            {.937f,.147f,.149f,.01f},{.992f,.104f,.117f,-.009f},{1.037f,0,0,-.017f}};
        mesh.loft(Nose,joint[Head],head.x*h,head.y*h,head.z*h,equine,detailed?22:8,
            [&](float t,float y,float z){
                V pigment=glm::mix(base,charcoal,glm::smoothstep(.611f,.966f,t));
                if(y>.87f && std::abs(z)<.17f && t<.976f)pigment=ivory;
                return pigment*(.9f+.109f*y);
            });
    }else if(s==BlackBear){
        const Ring ursine[]={{-.56f,0,0},{-.41f,.346f,.317f},{-.287f,.479f,.468f},
            {-.013f,.519f,.52f},{.167f,.488f,.481f},{.314f,.439f,.409f,-.004f},
            {.469f,.362f,.322f,.005f},{.616f,.305f,.279f,.003f},
            {.781f,.239f,.235f,.009f},{.919f,.188f,.204f,.018f},{1.015f,0,0}};
        mesh.loft(Nose,joint[Head],head.x*h,head.y*h,head.z*h,ursine,detailed?20:8,
            [&](float t,float y,float){
                return glm::mix(base,V(.216f,.115f,.055f),glm::smoothstep(.384f,.735f,t))*(.907f+.142f*y);
            });
    }else mesh.loft(Nose,joint[Head],head.x*h,head.y*h,head.z*h,skull,detailed?20:8,
        [&](float t,float y,float z){
            V c=glm::mix(belly,throat,glm::smoothstep(-.71f,-.25f,y));
            if(bear)c=glm::mix(base,V(.323f,.17f,.075f),glm::smoothstep(.37f,.69f,t));
            if(canine && t>.51f)c=glm::mix(belly,c,glm::smoothstep(-.23f,.44f,y));
            if(feline && y<-.32f)c=belly;
            if(s==Raccoon || s==Badger){
                c=glm::mix(ivory,charcoal,glm::smoothstep(.05f,.18f,.53f-std::abs(y-.18f))
                    *glm::smoothstep(.39f,.77f,std::abs(z)));
            }else if(s==Horse && std::abs(z)<.21f && y>0)c=ivory;
            else if(s==Sheep)c=charcoal;
            return c;
        });
    const V nose=s==Boar?V(.288f,.151f,.115f):bunny?V(.352f,.194f,.149f):black;
    if(s==BlackBear)mesh.oval(Nose,mark(.948f,.071f,0),V(.11f,.104f,.182f)*h,black,detailed?12:6);
    else if(s!=Horse)mesh.oval(Nose,mark(.943f,.011f,0),V(jaw*.62f,jaw*.51f,jaw*.841f)*h,nose,detailed?10:5);
    for(float side:{-1.f,1.f}){
        const V eye=s==Horse?mark(.232f,.139f,side*.202f):
            s==BlackBear?mark(.331f,.141f,side*.368f):mark(.275f,.227f*cheek,side*cheek*.848f);
        if(s==Horse){
            mesh.oval(Nose,mark(.89f,.092f,side*.124f),V(.051f,.033f,.025f)*h,black,detailed?9:5);
            if(detailed)mesh.rod(Nose,mark(.793f,-.069f,side*.122f),
                mark(.975f,-.053f,side*.131f),.009f*h,.006f*h,black);
        }
        const float r=s==Horse?.047f:s==BlackBear?.052f:bunny?.113f:feline?.092f:bear?.047f:.065f;
        const V out=glm::normalize(head.x*(s==Horse?.17f:.47f)+head.z*side+head.y*.15f);
        if(includeEyes)mesh.oval(Nose,eye,V(1.38f,1.05f,.91f)*h*r,black,detailed?10:5);
        if(detailed && includeEyes){
            const V iris=feline?V(.359f,.321f,.103f):canine?V(.479f,.218f,.031f):V(.107f,.045f,.012f);
            mesh.oval(Nose,eye+out*(.48f*r*h),V(.82f,.77f,.68f)*r*h,iris);
            mesh.oval(Nose,eye+out*(.79f*r*h),V(.54f,.621f,.48f)*r*h,black);
            mesh.oval(Nose,eye+(out*1.226f+head.y*.236f)*r*h,V(.148f*r*h),V(.98f),5);
            mesh.rod(Nose,eye+head.y*(1.18f*r*h)-head.x*(1.61f*r*h),
                          eye+(head.y-head.x*.06f)*(1.34f*r*h)+head.x*(1.26f*r*h),
                          h*r*.475f,h*r*.185f,canine || s==Raccoon?belly:throat*.74f);
        }
        if(detailed){
            if(s!=Horse)mesh.rod(Nose,mark(.68f,-.119f,side*jaw*1.077f),mark(.947f,-.111f,side*jaw*.81f),.012f*h,.007f*h,black);
            if(s==Boar)mesh.rod(Nose,mark(.73f,-.214f,side*.217f),mark(.81f,.017f,side*.39f),.065f*h,.023f*h,ivory);
            if(canine || feline)for(int i=0;i<4;++i){
                mesh.rod(Nose,mark(.08f-i*.05f,(.037f-.13f*i)*cheek,side*.926f*cheek),
                    mark(-.265f-i*.024f,-.001f-i*.068f,side*cheek*(1.031f-.043f*i)),
                    h*.074f,h*.019f,glm::mix(base,belly,.17f*i));
            }
        }
        const bool round=bear || s==Cougar || s==Raccoon;
        const float ear=s==Horse?.317f:s==BlackBear?.526f:bunny?(s==Hare?1.82f:1.48f):round?.29f:s==Fox?.592f:canine?.467f:cervid?.446f:.34f;
        const V root=s==Horse?mark(-.119f,.211f,side*.129f):mark(-.126f,.596f*cheek,side*.61f*cheek);
        const float splay=s==BlackBear?.551f:cervid || s==Sheep || s==Bison?.89f:bunny?.29f:.39f;
        const V axis=glm::normalize(V(s==Horse?.113f:s==BlackBear?-.076f:-.29f,s==Sheep?.057f:1.f,splay*side));
        const V screen(1,0,side*(bunny?.638f:s==BlackBear?.611f:.38f));
        const V front=glm::normalize(screen-axis*glm::dot(axis,screen)),edge=glm::cross(axis,front);
        const float width=(s==Horse?.097f:s==BlackBear?.203f:round?.191f:bunny?.222f:s==Fox?.196f:.159f)*h;
        const Ring pinna[]={{-.28f,0,0},{0,.41f,.89f},{.25f,.47f,1.08f},
            {.49f,.386f,bunny?1.09f:round?.971f:.745f},{.78f,.306f,round?.81f:bunny?.867f:.399f},
            {.933f,.116f,round?.485f:.198f},{1,0,0}};
        mesh.loft(Nose,root,axis*(h*ear),front*width,edge*width,pinna,detailed?12:5,
            [&](float t,float f,float){
                V outer=s==Fox || s==Lynx?charcoal:back;
                if(t>.76f && (s==Hare || canine || s==Lynx))return charcoal;
                V inner=bunny?V(.613f,.315f,.219f):glm::mix(belly,base,.57f);
                return glm::mix(outer,inner,glm::smoothstep(.23f,.68f,f));
            });
        if(s==Lynx)mesh.rod(Nose,root+axis*(h*ear*.84f),root+axis*(h*ear*1.56f),h*.037f,h*.006f,black);
        // A main beam and individually tapered tines. Moose carry a palm
        // between the tines, ibex carry unbranched, recurved horns.
        if(cervid || goat || s==Bison){
            const auto firstHorn=mesh.vertices.size();
            const V basepoint=mark(-.012f,cheek*.78f,side*cheek*.52f);
            const auto beam=[&](float u){
                if(s==Ibex)return basepoint+V(-1.75f*u*u,1.62f*std::sin(u*2.15f),side*.441f*u)*h;
                if(s==MountainGoat)return basepoint+V(-.51f*u*u,.835f*u,side*.168f*u)*h;
                if(s==Bison)return basepoint+V(.28f*u,.51f*u*u,side*.724f*std::sin(2.21f*u))*h;
                const float height=s==Moose?.432f:s==Deer?1.26f:1.821f;
                return basepoint+V(-1.03f*u*u,height*u,side*(s==Moose?1.49f:.924f)*std::sin(1.93f*u))*h;
            };
            const V antler=goat || s==Bison?charcoal:V(.374f,.257f,.148f);
            const int count=detailed?9:4;
            for(int j=0;j<count;++j){
                const float t=float(j)/count;
                const float radius=h*(s==Ibex || s==Bison?.148f:s==Moose?.129f:.073f);
                mesh.rod(Nose,beam(t),beam((j+1.21f)/count),radius*(1.f-t*.82f),
                    radius*(1.f-t*.83f)*.762f,antler);
            }
            if(cervid){
                const int n=s==Moose?7:s==Deer?3:5;
                if(s==Moose)mesh.oval(Nose,beam(.68f),V(.486f,.152f,.409f)*h,antler,10);
                for(int i=0;i<n;++i){
                    const float t=.22f+.722f*i/n;
                    const V a=beam(t),b=a+V(.226f+(i==0?.293f:0.f),.39f+.18f*std::sin(t*3),side*.124f)*h;
                    mesh.rod(Nose,a,b,.052f*h,.012f*h,antler*1.22f);
                }
            }
            for(auto n=firstHorn;n<mesh.vertices.size();++n)mesh.vertices[n].horn=true;
        }
    }

    if(s==Horse)HorseTail(mesh,joint,w);
    else if(s==BlackBear){
        mesh.oval(Tail,joint[Hip]+V(-.464f,.06f,0)*w,V(.138f,.109f,.113f)*w,base,detailed?12:6);
    }else{
        const V start=joint[Hip],axis=joint[Tip]-start;
        const Frame f(axis);
        const float thickness=w*(s==Fox?.344f:bunny?.277f:canine?.281f:s==Raccoon?.252f:
            s==Horse?.178f:s==Cougar?.091f:s==Boar?.054f:s==Bison?.068f:.17f);
        const float root=thickness/glm::length(axis);
        const float arc=glm::dot(joint[Tail]-start,f.y)/thickness;
        const Ring shape[]={{-.44f*root,0,0},{0,.681f,.681f},{.114f,.743f,.743f,.397f*arc},
            {.242f,.819f,.819f,.731f*arc},{.393f,.931f,.931f,.953f*arc},
            {.444f,.961f,.961f,.987f*arc},{.56f,1,1,.987f*arc,Tip},{.691f,.974f,.974f,.856f*arc,Tip},
            {.81f,.856f,.856f,.617f*arc,Tip},{.925f,.687f,.687f,.274f*arc,Tip},
            {1,.531f,.531f,0,Tip},{1+.49f*root,.201f,.201f,-.05f*arc,Tip},{1+.60f*root,0,0,-.064f*arc,Tip}};
        mesh.loft(Tail,start,axis,f.y*thickness,f.z*thickness,shape,detailed?12:6,
            [&](float t,float y,float){
                if(bunny || (s==Fox && t>.76f))return ivory;
                if(s==Raccoon)return std::cos(t*26.f)>.1f?charcoal:belly;
                if(s==Horse || (t>.78f && (s==Cougar || s==Lynx || s==Coyote)))return charcoal;
                return glm::mix(back,base,.53f+.44f*y);
            });
    }
    // Each segment has its own buried end caps. Bending a knee or separating
    // the whole limb never drags vertices from a neighbouring bone.
    for(int i=0;i<4;++i){
        if(s==Horse){ HorseLeg(mesh,joint,i,w,base); continue; }
        if(s==BlackBear){ BlackBearLeg(mesh,joint,i,w,base); continue; }
        const bool hind=i>=2;
        for(int j=1;j<=3;++j){
            const unsigned bone=Leg(i,j);
            const V p=joint[bone-1],axis=joint[bone]-p;
            const Frame f(axis);
            const float calf=hoofed?.086f:thick?.129f:.112f;
            const float start=j==1?(hind?.335f:.268f):j==2?calf*1.57f:calf;
            const float end=j==1?calf*1.49f:j==2?calf:calf*.89f;
            const float d=w/glm::length(axis);
            const float bulge=j==1 && hind?(bunny?1.611f:1.23f):1.f;
            const Ring shape[]={
                {-start*d*1.26f,0,0},{-start*d*.68f,start*.79f,start*.59f},{0,start*bulge,start*.746f},
                {.288f,start*.98f*bulge,start*.78f},{.52f,start*.78f+end*.206f,start*.58f+end*.264f},
                {.776f,end*1.17f,end*.94f},{1,end,end*.912f},{1+.86f*end*d,0,0}};
            mesh.loft(bone,p,axis,f.y*w,f.z*w,shape,detailed?10:5,[&](float t,float y,float z){
                V c=base;
                if(j>1 && (s==Fox || s==Horse || s==Bison || s==Sheep || s==Raccoon || s==Badger))c=charcoal;
                if(j>1 && (s==Wolf || s==Deer || s==Moose || s==Coyote))c=glm::mix(base,belly,.63f);
                if(s==Lynx && std::sin(36*t+3*y)*std::sin(9*z+5*y)>.61f)c*=.31f;
                return c*(.867f+.132f*y+.078f*z*(i%2?1.f:-1.f));
            });
        }
        const unsigned bone=Leg(i,3);
        const V p=joint[bone];
        const float r=p.y,l=r*(bunny && hind?2.06f:bear?1.59f:1.237f);
        const V foot=hoofed || s==Fox || s==Raccoon || s==Badger?charcoal:
            canine || bunny?glm::mix(base,belly,.615f):base;
        mesh.oval(bone,p,V(l,r*.974f,r),foot,detailed?10:5);
        if(detailed && s!=Horse){
            const int toes=hoofed?2:bear?5:4;
            for(int k=0;k<toes;++k){
                const float u=float(k)/(toes-1)*2-1;
                const V digit=p+V(l*(.894f-.148f*std::abs(u)),r*-.31f,r*u*(hoofed?.33f:.695f));
                mesh.oval(bone,digit,V(.676f,.645f,hoofed?.512f:.336f)*r,foot*.913f,6);
                if(bear)mesh.rod(bone,digit+V(.47f,-.14f,0)*r,digit+V(.969f,-.47f,0)*r,r*.139f,r*.041f,charcoal);
            }
        }
    }
    return std::move(mesh.vertices);
}
} // namespace Mammal
