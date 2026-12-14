#include "PlanetMammals.h"
#include "MammalGait.h"
#include "MammalMesh.h"
#include "MammalSkin.h"
#include "Astronomy.h"
#include "PlanetTerrain.h"
#include "SurfaceMaterial.h"
#include "Wildlife.h"
#include "glad/glad.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>

unsigned int compileShaderProgram(const char*,const char*);

namespace {
using namespace Mammal;
constexpr double pitch=38.,range=139.;
constexpr float remainsLifetime=180.f;
constexpr double feedingReach=1.5;
float Health(Species s){return 20+9*std::sqrt(Info(s).mass);}
V Heading(float a){return V(std::cos(a),0,std::sin(a));}
glm::mat3 Axes(float a){const V x=Heading(a);return glm::mat3(x,V(0,1,0),V(-x.z,0,x.x));}
Species Choose(unsigned key,double kelvin,float height){
    constexpr Species ridge[]={Ibex,MountainGoat,Hare,Wolf,Elk,Sheep,Cougar};
    constexpr Species cold[]={Wolf,Moose,Elk,Lynx,BrownBear,Fox,Hare,Deer};
    constexpr Species mild[]={Wolf,Deer,BrownBear,Fox,Rabbit,Moose,Elk,Bison,Boar,Horse,MountainGoat,Coyote,
        Lynx,BlackBear,Hare,Raccoon,Badger,Sheep,Ibex,Cougar,Deer,Rabbit,Fox};
    constexpr Species warm[]={Boar,Coyote,Hare,Cougar,Horse,Rabbit,Fox,Deer,Badger,Raccoon};
    if(height>1550)return ridge[key%std::size(ridge)];
    if(kelvin<275)return cold[key%std::size(cold)];
    if(kelvin>302)return warm[key%std::size(warm)];
    return mild[key%std::size(mild)];
}
bool Social(Species s){
    return s==Wolf || s==Deer || s==Elk || s==Bison || s==Horse || s==Sheep ||
           s==Rabbit || s==Ibex || s==MountainGoat;
}
}

void PlanetMammals::Reset(){
    animals.clear();drops.clear();ClearContacts();batch.clear();
    lastTime=-1;streamed=false;hasObserver=false;splatter=0;
}
float PlanetMammals::Height(D up)const{
    return float(habitat.radius*PlanetTerrain::SurfaceElevation(V(up),habitat.seed,0,habitat.sea,.003f,0,
        false,nullptr,habitat.earth,0,habitat.layered));
}
bool PlanetMammals::Dry(D up)const{
    return PlanetTerrain::WaterDepthMetres(V(up),habitat.seed,habitat.sea,habitat.radius,
        habitat.earth,0,habitat.layered)<=.01f;
}
float PlanetMammals::Ground(const Animal& a,float x,float z)const{
    const D p=a.World({x,0,z});
    const double r=glm::length(p);
    return float(habitat.radius+Height(p/r)-r);
}

void PlanetMammals::Populate(D camera){
    const D surface=glm::normalize(camera)*habitat.radius;
    const glm::ivec3 current(glm::floor(surface/pitch));
    if(streamed && current==cameraCell)return;
    streamed=true;cameraCell=current;
    std::erase_if(animals,[&](const Animal& a){
        if(a.held)return false;
        const D base=glm::normalize(a.origin)*habitat.radius;
        return glm::distance(surface,base)>range+76 && glm::distance(camera,a.World(a.Joints()[Chest]))>range+50;
    });
    // Sample a thin shell of fixed cells. Process inward rings first so
    // travel across cell boundaries doesn't reshuffle nearby groups.
    for(int ring=0;ring<=5;++ring)
    for(int x=-ring;x<=ring;++x)for(int y=-ring;y<=ring;++y)for(int z=-ring;z<=ring;++z){
        if(std::max({std::abs(x),std::abs(y),std::abs(z)})!=ring)continue;
        if(animals.size()>=96)return;
        const auto cell=current+glm::ivec3(x,y,z);
        const unsigned key=Wildlife::Hash(habitat.seed,cell);
        if(Wildlife::Unit(key)>.69f)continue;
        const auto centre=(D(cell)+D(.5))*pitch;
        if(std::abs(glm::length(centre)-habitat.radius)>.49*pitch || glm::distance(centre,surface)>range+27)continue;
        const auto up=glm::normalize(centre);
        const float h=Height(up);
        const double temp=habitat.temperature+10.-38.*up.y*up.y-.005*std::max(0.f,h);
        if(h>4400 || temp<244 || temp>324 || !Dry(up))continue;
        const auto species=Choose(unsigned(Wildlife::Unit(key+1)*16777216),temp,h);
        const bool family=Wildlife::Unit(key+16)<.57f;
        const int count=Social(species)?2+int(Wildlife::Unit(key+2)*2):family?2:1;
        const D east=glm::normalize(glm::cross(std::abs(up.y)>.95?D(1,0,0):D(0,1,0),up));
        for(int member=0;member<count;++member){
            if(std::any_of(animals.begin(),animals.end(),[&](const Animal& a){return a.cell==cell && a.member==unsigned(member);}))continue;
            Animal a;
            a.cell=cell;a.member=member;a.species=species;a.seed=key+member*1531u;
            a.frame={east,up,glm::cross(east,up)};a.origin=up*(habitat.radius+h);
            a.heading=Wildlife::Unit(key+3)*glm::two_pi<float>();
            a.phase=Wildlife::Unit(a.seed+28);a.age=Wildlife::Unit(a.seed+72)*100;
            if(family && member==1){
                a.born=epoch-Wildlife::Unit(key+99)*.084*GrowDays(species)*86400.;
                a.maturity=glm::clamp(float((lastTime-a.born)/(86400.*GrowDays(species))),0.f,1.f);
            }else a.born=epoch-1.e10;
            a.health=Health(species)*Growth(species,a.maturity).body;
            a.centre=Heading(a.heading+member*2.2f)*(2+member*2.6f);
            a.centre.y=Ground(a,a.centre.x,a.centre.z);
            if(std::abs(a.centre.y)>3 || !Dry(glm::normalize(a.World(a.centre))))continue;
            Move(a,0);
            animals.push_back(a);
        }
    }
}

void PlanetMammals::Move(Animal& a,float dt){
    const auto& b=Info(a.species);
    a.cooldown=std::max(0.f,a.cooldown-dt);
    if(a.health<=0){
        if(!a.held)a.deadTime+=dt;
        if(a.deadTime>remainsLifetime)return;
        if(a.body.sleeping && !a.held)return;
        // A local plane per island avoids resampling planetary terrain at
        // every solver iteration. Detached limbs may be far from the torso.
        struct Plane {float x,z,h,dx,dz;};
        std::array<Plane,5> planes{};
        unsigned n=0;
        for(int i=-1;i<4;++i){
            if(i>=0 && !(a.body.detached&(1u<<i)))continue;
            const V c=a.body.pose[i<0?unsigned(Chest):Leg(i,1)];
            const float h=Ground(a,c.x,c.z);
            planes[n++]={c.x,c.z,h,glm::clamp(Ground(a,c.x+1,c.z)-h,-.75f,.75f),
                glm::clamp(Ground(a,c.x,c.z+1)-h,-.75f,.75f)};
        }
        const auto floor=[&](float x,float z){
            float best=1e20f,y=0;
            for(unsigned k=0;k<n;++k){
                const auto& p=planes[k];
                const float u=x-p.x,v=z-p.z,d=u*u+v*v;
                if(d<best){best=d;y=p.h+p.dx*u+p.dz*v;}
            }
            return y;
        };
        const V hand=a.Local(grip);
        if(a.held && glm::distance(hand,a.body.pose[Chest])>5)a.held=false;
        a.body.Step(dt,habitat.gravity,floor,a.held?&hand:nullptr);
        a.centre=a.body.pose[Chest];
        // Keep a ground target under the moving body using its contact plane.
        a.centre.y=floor(a.centre.x,a.centre.z);
        return;
    }
    const auto previous=Growth(a.species,a.maturity);
    a.maturity=glm::clamp(float((lastTime-a.born)/(86400.*GrowDays(a.species))),0.f,1.f);
    const Growth size(a.species,a.maturity);
    a.health+=Health(a.species)*(size.body-previous.body);
    a.age+=dt;
    a.flee=std::max(0.f,a.flee-dt);
    a.avoid=std::max(0.f,a.avoid-dt);
    const V away=hasObserver?a.centre-a.Local(observer):V(500);
    const float distance=glm::length(away);
    const float fear=glm::clamp(1.f-(distance-3.f)/9.f,0.f,1.f);
    a.alert+=glm::clamp(std::max(fear,a.flee>0?1.f:0.f)-a.alert,-dt*1.5f,dt*3.f);
    if(distance<4.6f && a.alert>.83f)a.flee=std::max(a.flee,1.7f);
    const bool running=a.flee>0;
    const V home(-a.centre.x,0,-a.centre.z);
    float goal=Wildlife::Unit(Wildlife::Hash(habitat.seed,a.cell)+3)*glm::two_pi<float>()
              +.72f*std::sin(a.age*.42f)+.47f*std::sin(a.age*.97f);
    if(glm::length(home)>15)goal=std::atan2(home.z,home.x);
    if(running && hasObserver)goal=std::atan2(away.z,away.x);
    if(a.avoid>0)goal=std::atan2(home.z,home.x)+.51f;
    const bool grazing=std::sin(a.age*.34f)<-.24f || (a.alert>.5f && !running);
    float speed=running?b.speed*.77f:grazing?0.f:.48f+1.08f*b.height;
    if(a.maturity<.65f && !running && a.avoid<=0){
        for(const auto& parent:animals)if(parent.cell==a.cell && parent.member==0 && parent.health>0){
            const V delta=parent.centre-a.centre;
            const float gap=glm::length(delta);
            if(gap>b.length*1.5f+1.6f){
                goal=std::atan2(delta.z,delta.x);
                speed=std::min(.55f*b.speed,glm::length(parent.motion)+.83f);
            }else if(gap<b.length+.8f)speed=0;
            break;
        }
    }
    const float turn=std::remainder(goal-a.heading,glm::two_pi<float>());
    const float angular=(running?5.5f:2.f)*dt;
    a.heading+=glm::clamp(turn,-angular,angular);
    if(std::abs(turn)>1.12f)speed*=.16f;
    const float prior=glm::length(a.motion);
    speed=prior+glm::clamp(speed-prior,-dt*9.f,dt*(running?7.f:2.f));
    const auto axes=Axes(a.heading);
    a.motion=axes[0]*speed;
    V next=a.centre+a.motion*dt;
    next.y=Ground(a,next.x,next.z);
    if(speed>0 && (!Dry(glm::normalize(a.World(next))) || std::abs(next.y-a.centre.y)>.14f+speed*dt*.55f)){
        a.avoid=2.1f;a.motion={};speed=0;
    }else a.centre=next;
    a.phase=glm::fract(a.phase+dt*Cadence(a.species,speed/std::sqrt(size.legs))/std::sqrt(size.legs));
    std::array<float,4> ground{};
    const Pose rest=Rest(a.species);
    for(int i=0;i<4;++i){
        V foot=a.centre+axes*rest[Leg(i,3)]*size.body;
        ground[i]=glm::clamp((Ground(a,foot.x,foot.z)-a.centre.y)/size.legs,-b.height*.32f,b.height*.32f);
    }
    a.live=Animate(a.species,a.phase,a.age,speed/std::sqrt(size.legs),ground,a.alert);
    size.Apply(a.live);
    for(auto& p:a.live)p=a.centre+axes*p;
}

bool PlanetMammals::Holding()const{
    return std::any_of(animals.begin(),animals.end(),[](const auto& a){return a.held;});
}
void PlanetMammals::Drop(){for(auto& a:animals)a.held=false;}
void PlanetMammals::SetGore(int value){
    value=glm::clamp(value,0,2);
    if(value==gore)return;
    gore=value;
    if(gore<2){
        splatter=0;drops.clear();
        for(auto& a:animals)if(a.health<=0 && a.body.detached)a.body.Reattach();
    }
}

void PlanetMammals::Animal::Hurt(float amount,float scale){
    if(health<=0)return;
    health=std::max(0.f,health-amount);
    alert=1;flee=3.6f;
    if(health<=0)body.Begin(species,live,motion,scale);
}

void PlanetMammals::Apply(Animal& a,unsigned joint,float damage,V direction,bool close){
    const auto& b=Info(a.species);
    const float size=Growth(a.species,a.maturity).body;
    const float severity=damage/(Health(a.species)*size);
    a.Hurt(damage,size);
    if(a.health<=0){
        const float speed=std::min(11.f,damage/(6.f+std::sqrt(b.mass)));
        a.body.Hit(int(joint),direction*speed+V(0,.81f,0),gore==2?severity:0);
    }
    if(!gore)return;
    if(gore==2 && close)splatter=std::min(1.f,splatter+.32f+.41f*severity);
    const int count=gore==1?4:glm::clamp(int(12+severity*9),12,36);
    const D p=a.World(a.Joints()[joint]);
    for(int i=0;i<count && drops.size()<176;++i){
        const unsigned k=a.seed+unsigned(a.age*710)+i*43;
        const V scatter=Heading(Wildlife::Unit(k)*glm::two_pi<float>())*(.28f+Wildlife::Unit(k+5)*2.1f);
        const V v=scatter+V(0,1+Wildlife::Unit(k+1)*2.8f,0)-direction*.48f;
        drops.push_back({p,V(a.frame*D(v)),(.013f+.038f*Wildlife::Unit(k+2))*size,gore==1?.19f:.42f});
    }
}

PlanetMammals::Hit PlanetMammals::Pick(D origin,D direction,float reach,bool carry)const{
    Hit picked{animals.size(),Chest,{}};
    const double length=glm::length(direction);
    if(!(reach>0 && std::isfinite(reach) && length>.01 && std::isfinite(length) &&
         std::isfinite(glm::dot(origin,origin))))return picked;
    direction/=length;
    for(std::size_t i=0;i<animals.size();++i){
        const auto& a=animals[i];
        if(a.held || a.deadTime>remainsLifetime || (carry && a.health>0))continue;
        const V eye=a.Local(origin),ray=V(glm::transpose(a.frame)*direction);
        const auto& pose=a.Joints();
        const float scale=Growth(a.species,a.maturity).body;
        for(unsigned j=0;j<JointCount;++j){
            // Each link is sampled with overlapping spheres. A loose limb
            // never creates a long invisible hit region leading to its socket.
            const bool socket=j>=Leg0 && j<Withers && (j-Leg0)%4==0;
            const unsigned parent=socket?j:Parent(j);
            if(carry && j>=Leg0 && j<Withers && (a.body.detached&(1u<<((j-Leg0)/4))))continue;
            for(int k=0;k<(parent==j?1:4);++k){
                const float t=.25f*k;
                const V d=glm::mix(pose[j],pose[parent],t)-eye;
                const float r=scale*glm::mix(Radius(a.species,j),Radius(a.species,parent),t)+.046f;
                const float along=glm::dot(d,ray);
                const float disc=r*r-glm::dot(d,d)+along*along;
                if(!(disc>=0 && along>=0))continue;
                const float hit=std::max(0.f,along-std::sqrt(disc));
                if(hit<reach){picked={i,j,ray};reach=hit;}
            }
        }
    }
    return picked;
}

std::optional<unsigned> PlanetMammals::Sample(D origin,D direction,float reach)const{
    if(!visible)return {};
    const auto hit=Pick(origin,direction,reach,false);
    if(hit.index==animals.size())return {};
    // Check the nearest animal first so a youngster or carcass blocks the ray.
    const auto& a=animals[hit.index];
    return a.health>0 && a.maturity>=1.f?1u+unsigned(a.species):0u;
}

std::size_t PlanetMammals::NearestMeal(D from,bool hunt,double reach)const{
    std::size_t best=animals.size();
    if(!visible || !(reach>0 && std::isfinite(reach)))return best;
    double nearest=reach*reach;
    for(std::size_t i=0;i<animals.size();++i){
        const auto& a=animals[i];
        if(a.held || a.deadTime>remainsLifetime || a.maturity<1.f || (a.health>0)!=hunt)continue;
        const D delta=a.World(a.centre)-from;
        const double distance2=glm::dot(delta,delta);
        if(distance2<=nearest){best=i;nearest=distance2;}
    }
    return best;
}

std::optional<glm::dvec3> PlanetMammals::CompanionTarget(D from,bool hunt,double reach)const{
    const auto i=NearestMeal(from,hunt,reach);
    if(i==animals.size())return std::nullopt;
    return animals[i].World(animals[i].centre);
}

bool PlanetMammals::CompanionFeed(D from,bool hunt){
    // Recheck proximity at contact. A pursued animal may have moved or been picked up.
    const auto i=NearestMeal(from,hunt,feedingReach);
    if(i==animals.size())return false;
    auto& a=animals[i];
    if(hunt){
        a.Hurt(a.health,1.f);
    }else{
        if(glm::distance(from,a.World(a.body.pose[Chest]))>feedingReach)return false;
        // Expire in place so streaming the next cell cannot respawn the same animal.
        a.deadTime=remainsLifetime+1.f;
    }
    return true;
}

std::string PlanetMammals::Action(D origin,D direction,float damage,float reach){
    if(!damage && Holding()){Drop();return "Released animal";}
    const auto hit=Pick(origin,direction,reach,!damage);
    if(hit.index==animals.size())return {};
    auto& a=animals[hit.index];
    std::string name=(a.maturity<.65f?"Young ":"")+std::string(Info(a.species).name);
    if(!damage){
        a.held=true;grip=a.World(a.body.pose[Chest]);
        if(gore==2)splatter=std::min(1.f,splatter+.2f);
        return "Carrying "+name;
    }
    Apply(a,hit.joint,damage,hit.ray,true);
    return name+(a.health<=0?"   Down":"   "+std::to_string(int(std::ceil(a.health)))+" HP");
}

void PlanetMammals::Impact(D centre,D velocity,float radius){
    const float speed=float(glm::length(velocity));
    if(!(speed>=3))return;
    for(auto& a:animals){
        if(a.held || a.deadTime>remainsLifetime || a.cooldown>0)continue;
        const V p=a.Local(centre);
        const auto& pose=a.Joints();
        float nearest=radius;
        int hit=-1;
        const float size=Growth(a.species,a.maturity).body;
        for(unsigned j=0;j<JointCount;++j){
            float d=glm::distance(p,pose[j])-Radius(a.species,j)*size;
            if(d<nearest){nearest=d;hit=int(j);}
        }
        if(hit<0)continue;
        a.cooldown=.85f;
        Apply(a,unsigned(hit),std::min(660.f,2.1f*speed*speed),V(glm::transpose(a.frame)*glm::normalize(velocity)),false);
    }
}

bool PlanetMammals::Initialize(){
    const char* vs=R"(#version 330 core
layout(location=0) in vec3 point;
layout(location=1) in vec3 pointNormal;
layout(location=2) in vec3 coat;
layout(location=3) in float ao;
uniform mat4 vp;
out vec3 relativeMetres,n,tint;
out float shade;
void main(){
    relativeMetres=point;n=pointNormal;tint=coat;shade=ao;
    gl_Position=vp*vec4(point/149597870700.,1);
})";
    const auto fs=std::string("#version 330 core\n")+SurfaceMaterial::GLSL+R"(
in vec3 relativeMetres,n,tint;
in float shade;
uniform vec3 light,up;
out vec4 color;
void main(){
    vec3 v=normalize(-relativeMetres),normal=normalize(n);
    if(dot(normal,v)<0.)normal=-normal;
    float elevation=dot(light,up);
    float day=smoothstep(-.16,.18,elevation);
    vec3 sunlight=mix(vec3(1.,.59,.34),vec3(1.,.98,.93),smoothstep(.0,.39,elevation));
    vec3 sky=mix(vec3(.19,.155,.117),vec3(.28,.32,.38),dot(normal,up)*.5+.5);
    float rough=shade<0.?.36:.86;
    vec3 base=pbrAmbient(tint,rough,0.,.035,normal,v)*abs(shade)*(.024+sky*day);
    base+=pbrDirect(tint,rough,0.,.035,normal,v,light)*sunlight*.82*smoothstep(-.025,.095,elevation);
    base+=tint*day*.11*pow(max(0.,1.-dot(normal,v)),3.);
    color=vec4(base,0);
    gl_FragDepth=log2(1.+length(relativeMetres)*(1e12/149597870700.))/log2(1.+20000.*1e12);
})";
    program=compileShaderProgram(vs,fs.c_str());
    int linked=0;glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked){Release();return false;}
    glGenVertexArrays(1,&vao);glBindVertexArray(vao);
    glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
    const size_t offsets[]={offsetof(DrawVertex,position),offsetof(DrawVertex,normal),
                            offsetof(DrawVertex,color),offsetof(DrawVertex,shade)};
    for(unsigned i=0;i<4;++i){
        glVertexAttribPointer(i,i==3?1:3,GL_FLOAT,GL_FALSE,sizeof(DrawVertex),reinterpret_cast<void*>(offsets[i]));
        glEnableVertexAttribArray(i);
    }
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);return true;
}
void PlanetMammals::Release(){
    Reset();
    if(vao)glDeleteVertexArrays(1,&vao);
    if(vbo)glDeleteBuffers(1,&vbo);
    if(program)glDeleteProgram(program);
    program=vao=vbo=0;
}

void PlanetMammals::Draw(const Animal& a,V relative,const glm::mat3& frame,bool detailed){
    static std::array<std::vector<Vertex>,Count*2> meshes;
    auto& mesh=meshes[unsigned(a.species)+(detailed?Count:0)];
    if(mesh.empty())mesh=Build(a.species,detailed);
    const auto& pose=a.Joints();
    const Growth size(a.species,a.maturity);
    const Skin skin(a.species,pose,size);
    const auto& b=Info(a.species);
    const auto rest=Rest(a.species);
    const float variation=.88f+.22f*Wildlife::Unit(a.seed+102);
    // Transform once per joint, keeping CPU-skinned triangles usable as
    // actual DXR geometry in camera-relative metres.
    std::array<glm::mat3,JointCount> basis;
    Pose offsets;
    for(unsigned j=0;j<JointCount;++j){
        basis[j]=frame*skin.basis[j];
        offsets[j]=relative+frame*skin.offset[j];
    }
    for(const auto& v:mesh){
        if(v.horn && size.horns<.01f)continue;
        V p=v.position;
        if(v.horn && size.horns<1)p=glm::mix(rest[Head],p,size.horns);
        const float ao=.71f+.29f*glm::smoothstep(0.f,.65f*b.height,p.y);
        const unsigned j=v.bone;
        V paint=v.color*variation;
        if(a.body.detached && j>=Leg0 && j<Withers && (a.body.detached&(1u<<((j-Leg0)/4))) &&
           glm::distance(p,rest[Leg((j-Leg0)/4)])<.21f*b.width)
            paint=V(.57f,.041f,.039f);
        if(skin.horse && j>=Leg0 && j<Withers){
            const auto [first,last,t]=skin.LegWeights(p.y,j);
            const V point=glm::mix(offsets[first]+basis[first]*p,offsets[last]+basis[last]*p,t);
            const V normal=glm::mix(basis[first]*v.normal,basis[last]*v.normal,t);
            batch.push_back({point,normal,paint,ao});
        }else batch.push_back({offsets[j]+basis[j]*p,basis[j]*v.normal,paint,ao});
    }
}

void PlanetMammals::Render(unsigned seed,double radius,double temperature,float sea,float gravity,bool earth,bool layered,
    const glm::dmat3& rotation,D cameraAu,const glm::mat4& vp,V light,double seconds){
    habitat={seed,radius,temperature,sea,glm::clamp(gravity,.2f,60.f),earth,layered};
    const D camera=glm::transpose(rotation)*cameraAu*Astronomy::metresPerAu;
    const double distance=glm::length(camera);
    if(distance<=0 || std::abs(distance-radius)>radius*.01 ||
        std::abs(distance-radius-Height(camera/distance))>range+35){
        Drop();hasObserver=false;return;
    }
    visible=true;
    if(lastTime<0)epoch=seconds;
    // Do not integrate years of movement per frame under time warp. Growth
    // alone reads the uncapped simulation date. Pause freezes both systems.
    const float dt=lastTime<0?0:float(glm::clamp(seconds-lastTime,0.,.10));
    lastTime=seconds;
    Populate(camera);
    batch.clear();
    const float focal=glm::length(V(vp[0][1],vp[1][1],vp[2][1]));
#ifdef RENDER_ENGINE_DX12
    const bool ray=NativeDX12::CapturingRayScene();
#else
    constexpr bool ray=false;
#endif
    for(auto& a:animals){
        if(a.deadTime>remainsLifetime && !a.held)continue;
        Move(a,dt);
        const auto& pose=a.Joints();
        const V relative=V(rotation*(a.origin-camera));
        const glm::mat3 frame(rotation*a.frame);
        const V centre=relative+frame*pose[Chest];
        const float d=glm::length(centre);
        const Growth size(a.species,a.maturity);
        if(d<20 && !a.held){
            for(unsigned j=1;j<JointCount;++j){
                if(j>=Leg0 && j<Withers && (j-Leg0)%4==0)continue;
                const unsigned k=Parent(j);
                contacts.Add(a.World(pose[k]),a.World(pose[j]),size.body*std::min(Radius(a.species,j),Radius(a.species,k)));
            }
        }
        if(d>range || (d>35 && Info(a.species).length*size.body*focal<d*.006f))continue;
        const auto clip=vp*glm::vec4(centre/float(Astronomy::metresPerAu),1);
        const float pad=4*focal/float(Astronomy::metresPerAu);
        if(!a.body.detached && !ray && (clip.w< -pad || std::abs(clip.x)>clip.w+pad || std::abs(clip.y)>clip.w+pad))continue;
        Draw(a,relative,frame,d<glm::clamp(Info(a.species).length*size.body*focal*21.f,9.f,48.f));
    }
    hasObserver=false;
    // Short faceted droplets with a hard particle budget. They use the same
    // logarithmic depth as fur so nearby terrain occludes the splash.
    for(auto& drop:drops){
        drop.life-=dt;
        if(drop.life<=0)continue;
        const D up=glm::normalize(drop.p);
        drop.velocity-=V(up)*habitat.gravity*dt;
        drop.p+=D(drop.velocity)*double(dt);
        const V p=V(rotation*(drop.p-camera));
        const float r=drop.radius*glm::smoothstep(0.f,.14f,drop.life);
        for(float x:{-1.f,1.f})for(float y:{-1.f,1.f})for(float z:{-1.f,1.f}){
            const V n=glm::normalize(V(x,y,z));
            for(V v:{V(x,0,0),V(0,y,0),V(0,0,z)})
                batch.push_back({p+v*r,n,V(.74f,.017f,.029f),-1.f});
        }
    }
    std::erase_if(drops,[](const Particle& p){return p.life<=0;});
    if(batch.empty())return;
    const bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    glUseProgram(program);
    const V up=V(rotation*(camera/distance));
    glUniformMatrix4fv(glGetUniformLocation(program,"vp"),1,GL_FALSE,glm::value_ptr(vp));
    glUniform3fv(glGetUniformLocation(program,"light"),1,glm::value_ptr(light));
    glUniform3fv(glGetUniformLocation(program,"up"),1,glm::value_ptr(up));
    glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBufferData(GL_ARRAY_BUFFER,batch.size()*sizeof(DrawVertex),batch.data(),GL_STREAM_DRAW);
#ifdef RENDER_ENGINE_DX12
    if(ray)NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,
        {.24f,.15f,.09f},.026f,true,false,0.f,.82f,0.f});
#endif
    glDrawArrays(GL_TRIANGLES,0,int(batch.size()));
#ifdef RENDER_ENGINE_DX12
    if(ray)NativeDX12::SetRayMaterial({});
#endif
    glBindVertexArray(0);
    if(blend)glEnable(GL_BLEND);
    if(cull)glEnable(GL_CULL_FACE);
}
