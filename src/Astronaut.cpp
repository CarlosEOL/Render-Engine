#include "Astronaut.h"
#include "AstronautMesh.h"
#include "ExplorerMesh.h"
#include "FighterMesh.h"
#include "CargoMesh.h"
#include "FlightSticks.h"
#include "LuxuryMesh.h"
#include "SolenneFinish.h"
#include "MiningMesh.h"
#include "MineField.h"
#include "SurfaceFleet.h"
#include "SurfaceMaterial.h"
#include "ShipLighting.h"
#include "Astronomy.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#include "dx12/ShipEmitters.h"
#endif
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

unsigned int compileShaderProgram(const char*,const char*);

namespace {
glm::vec3 Tangent(glm::vec3 v,glm::vec3 up){
    v-=up*glm::dot(v,up);
    if(glm::dot(v,v)<1e-8f)v=glm::cross(up,std::abs(up.y)<.95f?glm::vec3(0,1,0):glm::vec3(1,0,0));
    return glm::normalize(v);
}
float Swimming(double water){return glm::smoothstep(.82f,1.48f,float(water));}

// Solve in torso space so carried objects follow breathing and gait.
void Reach(SuitPhysics::Pose& pose,int i,glm::vec3 grip){
    using namespace AstronautMesh;
    const float side=i?-1.f:1.f;
    const glm::vec3 shoulder(.29f*side,1.48f,0),elbow(.34f*side,1.16f,0),palm(.355f*side,.85f,.016f);
    const float upper=glm::distance(shoulder,elbow),lower=glm::distance(elbow,palm);
    const float distance=glm::distance(shoulder,grip);
    const auto axis=(grip-shoulder)/distance;
    const glm::vec3 pole(side,-1,.6f);
    const float along=(upper*upper+distance*distance-lower*lower)/(2*distance);
    const auto bend=shoulder+axis*along+glm::normalize(pole-axis*glm::dot(axis,pole))*
        std::sqrt(std::max(0.f,upper*upper-along*along));
    const auto align=[&](glm::vec3 start,glm::vec3 end,glm::vec3 bind,glm::vec3 tip){
        const glm::quat rotation(glm::normalize(tip-bind),glm::normalize(end-start));
        return glm::translate(glm::translate(pose[Body],start)*glm::mat4_cast(rotation),-bind);
    };
    pose[ArmX+2*i]=align(shoulder,bend,shoulder,elbow);
    pose[ForearmX+2*i]=align(bend,grip,elbow,palm);
}
void SupportPassenger(SuitPhysics::Pose& pose,bool shoulderCarry){
    for(int i=0;i<2;++i){
        const float side=i?-1.f:1.f;
        Reach(pose,i,shoulderCarry?glm::vec3(.53f*side,1.36f,-.22f):glm::vec3(.42f*side,.94f,-.24f));
    }
}

// Periodic basket weave. The two yarns trade height at every crossing.
// Normal RGB is linear data. Alpha stores visibility between the yarns.
unsigned CreateWeaveMap(){
    constexpr int threads=16,samples=16,size=threads*samples;
    constexpr float pi=3.14159265f;
    std::vector<float> surface(size*size);
    auto height=[&](int x,int y)->float&{
        return surface[((y+size)%size)*size+(x+size)%size];
    };
    for(int y=0;y<size;++y)for(int x=0;x<size;++x){
        float u=(x+.5f)/samples,v=(y+.5f)/samples;
        u+=.032f*std::sin(pi*v*.5f)+.018f*std::sin(pi*v*.875f);
        v+=.027f*std::sin(pi*u*.375f);
        float cross=std::cos(pi*u)*std::cos(pi*v);
        auto yarn=[&](float t,float along,float over){
            float round=std::pow(std::abs(std::cos(pi*t)),.65f);
            float fibres=.009f*std::cos(8*pi*t+.55f*std::sin(2*pi*along));
            return round*(.142f+.078f*over+fibres);
        };
        height(x,y)=std::max(yarn(u,v,cross),yarn(v,u,-cross));
    }
    std::vector<glm::u8vec4> pixels(size*size);
    for(int y=0;y<size;++y)for(int x=0;x<size;++x){
        glm::vec3 n=glm::normalize(glm::vec3(height(x-1,y)-height(x+1,y),
            height(x,y-1)-height(x,y+1),2.f/samples));
        float visibility=.66f+.34f*glm::smoothstep(.025f,.18f,height(x,y));
        pixels[y*size+x]=glm::u8vec4(glm::vec4(n*.5f+.5f,visibility)*255.f+.5f);
    }
    int previous=0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
    unsigned texture=0;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,size,size,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,previous);
    return texture;
}
}

bool Astronaut::Begin(glm::vec3 front,glm::vec3 up,double water,double initialDepth,double radiusAu){
    if(!Prepare())return false;
    const auto z=Tangent(front,up);
    basis={glm::cross(up,z),up,z};
    physics=SuitPhysics{};
    if(limp)firstPerson=priorFirstPerson;
    limp=recovering=false;
    carried=carrying=0;
    datumAu=radiusAu;
    phase=effort=sprint=vertical=0;
    boomFraction=1;
    swim=Swimming(water);
    depth=glm::clamp(initialDepth,0.0,std::max(0.0,water-1.15));
    active=true;
    return true;
}

void Astronaut::SetRagdoll(bool enabled){
    if(enabled==limp)return;
    if(enabled){
        if(!active || SwimmingFully())return;
        if(!recovering){
            const auto speed=physics.Velocity();
            auto initial=physics.Bones(swim,phase,effort,0);
            if(carrying)SupportPassenger(initial,carrying==2);
            ragdoll.Begin(initial,physics.Height(),{speed.x,physics.VerticalSpeed(),speed.y});
        }
        priorFirstPerson=firstPerson;
        firstPerson=false;
        carrying=0;
        sprint=effort=0;
    }else{
        Detach();
        firstPerson=priorFirstPerson;
    }
    limp=enabled;
    recovering=!enabled;
}

void Astronaut::CarryPose(Multiplayer::Pose& passenger,const Multiplayer::Pose& carrier,unsigned style){
    if(style!=1 && style!=2)return;
    // Network interpolation blends bone matrices. Recover a rigid frame
    // before using the chest as a socket so its scale never shrinks a suit.
    const auto& chest=carrier.bones[AstronautMesh::Body];
    glm::mat3 socket(1);
    glm::vec3 up(chest[1]),forward(chest[2]);
    const auto side=glm::cross(up,forward);
    if(glm::dot(side,side)>1e-8f){
        socket[0]=glm::normalize(side);
        socket[1]=glm::normalize(up);
        socket[2]=glm::cross(socket[0],socket[1]);
    }
    passenger.mode=Multiplayer::Pose::Suit;
    passenger.system=carrier.system;
    passenger.body=carrier.body;
    passenger.axes=carrier.axes*socket;
    const auto offset=passenger.axes*SuitRagdoll::CarryOffset(style==2);
    passenger.position=carrier.position+glm::dvec3(offset)/Astronomy::metresPerAu;
    passenger.bones=SuitRagdoll::Carried(style==2);
}

void Astronaut::Attach(unsigned style,glm::mat3 axes,float height,glm::vec3 velocity,glm::vec3 up){
    if(style!=1 && style!=2){Detach();return;}
    if(!limp)SetRagdoll(true);
    if(!limp)return;
    carried=style;
    carryAxes=axes;
    carryVelocity=velocity;
    carryHeight=cameraHeight=height;
    if(glm::length(up)>.5f){
        up=glm::normalize(up);
        const auto z=Tangent(axes[2],up);
        basis={glm::cross(up,z),up,z};
    }
}

void Astronaut::Detach(){
    if(!Carried())return;
    auto dropped=SuitRagdoll::Carried(carried==2);
    const glm::mat4 rotation(glm::transpose(basis)*carryAxes);
    for(auto& bone:dropped)bone=rotation*bone;
    ragdoll.Begin(dropped,carryHeight,glm::transpose(basis)*carryVelocity,false);
    carried=0;
}

glm::vec3 Astronaut::Step(glm::vec3 input,bool hurry,float seconds,glm::vec3 front,
                         glm::vec3 up,double water,float gravity,const std::function<float(glm::vec3)>& floor){
    if(Carried())return {};
    const float dt=glm::clamp(seconds,0.f,.1f);
    const bool wasSwimming=swim>=.99f;
    swim=Swimming(water);
    if(water<1.48)input.y=0;
    input/=std::max(1.f,glm::length(input));
    const auto z=Tangent(basis[2],up);
    basis={glm::cross(up,z),up,z};
    const auto view=glm::transpose(basis)*Tangent(front,up);
    auto local=[&](glm::vec2 p){return basis*glm::vec3(p.x,0,p.y);};
    const SuitPhysics::Floor surface=[&](glm::vec2 p){return floor(local(p));};
    if(limp && SwimmingFully())SetRagdoll(false);
    if(limp){
        swim=0;
        const auto travel=ragdoll.Advance(dt,gravity,surface);
        cameraHeight=glm::mix(cameraHeight,ragdoll.Height(),1-std::exp(-dt*15.f));
        return local(travel);
    }
    if(recovering){
        // Replant at the landing site. Keep release velocity if the player
        // regains control in free fall rather than snapping to the ground.
        physics=SuitPhysics{};
        physics.Advance(0,{},{view.x,view.z},false,gravity,swim,surface);
        if(!SwimmingFully() && ragdoll.Height()>physics.Height()+.01f)
            physics.SetAirborneMotion(ragdoll.Height(),ragdoll.Velocity());
        recovering=false;
    }
    auto delta=physics.Advance(dt,{input.x,input.z},{view.x,view.z},hurry,gravity,swim,
        surface,firstPerson,std::asin(glm::clamp(glm::dot(front,up),-1.f,1.f)));
    // Filter the chase camera separately from the pelvis and foot contacts.
    if(dt==0 || swim>=.99f || wasSwimming)cameraHeight=physics.Height();
    cameraHeight=glm::mix(cameraHeight,physics.Height(),1-std::exp(-dt*(physics.Airborne()?24.f:10.f)));
    const float speed=hurry?2.15f:1.15f;
    const float response=1-std::exp(-dt*4.4f);
    vertical=glm::mix(vertical,input.y*speed,response);
    depth=glm::clamp(depth+dt*vertical,0.0,std::max(0.0,water-1.15));
    if((depth==0 && vertical<0) || (depth>=water-1.15 && vertical>0))vertical=0;
    const float gravityScale=glm::clamp(std::sqrt(gravity/9.81f),.53f,1.16f);
    sprint=glm::mix(sprint,glm::smoothstep(1.7f,3.8f,Speed()/gravityScale),response);
    effort=glm::mix(effort,glm::smoothstep(0.f,1.1f,Speed()),response);
    phase=std::fmod(phase+6.2831853f*dt*(.21f+.39f*Speed()),6.2831853f);
    return local(delta);
}

float Astronaut::Speed() const {
    if(Carried())return glm::length(carryVelocity);
    if(limp)return glm::length(ragdoll.Velocity());
    return std::hypot(glm::length(physics.Velocity()),vertical);
}
const char* Astronaut::Activity() const {
    if(Carried())return "Being carried";
    if(limp)return "Ragdoll";
    if(carrying)return carrying==2?"Shoulder carry":"Back carry";
    if(swim>.5f)return depth>.1?"Diving":"Swimming";
    if(physics.Airborne())return physics.VerticalSpeed()>0?"Jumping":"Falling";
    return Speed()<.05f?"Standing":sprint>.5f?"Running":"Walking";
}

glm::dvec3 Astronaut::Follow(glm::vec3& front,glm::vec3 up,const glm::mat3& frame,
                             double water,double descent,double anchorRadiusAu,float dt,const CameraSweep& sweep){
    upAxis=up;
    float elevation=float((anchorRadiusAu-datumAu)*Astronomy::metresPerAu+descent-Astronomy::observerLengthMetres*.5);
    const float focus=limp?.38f:.11f;
    float targetHeight=glm::mix(cameraHeight-elevation+focus,.055f-float(depth),swim);
    float bob=glm::mix(Height()-cameraHeight-focus,.045f*std::sin(phase),swim);
    float divePitch=glm::smoothstep(.1f,1.2f,float(depth))*.29f+.24f*vertical;
    if(Carried())pose=SuitRagdoll::Carried(carried==2);
    else if(limp || recovering)pose=ragdoll.Bones();
    else{
        pose=physics.Bones(swim,phase,effort,divePitch);
        if(carrying)SupportPassenger(pose,carrying==2);
    }
    const auto axes=glm::mat4(frame*(Carried()?carryAxes:basis));
    const auto pivot=glm::dvec3(up)*(targetHeight+descent-Astronomy::observerLengthMetres*.5);
    glm::vec3 offset{};
    helmetView=firstPerson;
    if(firstPerson)boomFraction=1;
    else{
        // Ease the boom back during a sprint. Keep it clear of the surface
        // and seabed without changing where the player is standing.
        const float boom=range*(1.f+.14f*sprint*(1.f-swim));
        const auto horizontal=Tangent(front,up);
        float rise=glm::clamp(-glm::dot(front,up)*boom,-.95f*boom,.95f*boom);
        if(swim>.9f){
            float surfaceView=std::max(rise,1.10f);
            float submerged=std::min(rise,float(-.45-targetHeight));
            rise=glm::mix(surfaceView,submerged,glm::smoothstep(.45f,1.2f,float(depth)));
        }
        rise=std::max(rise,.32f-float(water)-targetHeight);
        offset=up*rise-horizontal*std::sqrt(std::max(.02f,boom*boom-rise*rise));
        // Retract immediately. Only smooth the return to the user's zoom.
        const float limit=float(sweep(pivot,offset));
        boomFraction=std::min(limit,glm::mix(boomFraction,limit,1.f-std::exp(-10.f*std::max(0.f,dt))));
        offset*=boomFraction;
        helmetView=!limp && glm::length(offset)<.85f;
        if(!helmetView && glm::length(offset)>.001f)front=-glm::normalize(offset);
    }
    if(helmetView){
        // When backed against a wall use the visor instead of filming
        // through the backpack. Preserve the selected view and aim.
        SuitPhysics::AimHead(pose,glm::transpose(glm::mat3(axes))*front);
        offset=up*bob+glm::vec3(axes*pose[AstronautMesh::Head]*glm::vec4(0,1.75f,.1f,1));
        offset*=float(sweep(pivot,offset));
    }
    root=glm::translate(glm::mat4(1),-offset+up*bob)*axes;
    return glm::dvec3(offset)+pivot;
}

static void BindMeshAttributes(){
    using Vertex=AstronautMesh::Vertex;
    const size_t offsets[]={offsetof(Vertex,position),offsetof(Vertex,normal),offsetof(Vertex,color),offsetof(Vertex,material)};
    for(unsigned i=0;i<4;++i){
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,i==3?1:3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsets[i]));
    }
}

Astronaut::Bounds Astronaut::Bounds::Fit(std::span<const AstronautMesh::Vertex> vertices){
    if(vertices.empty())return {};
    auto low=vertices.front().position,high=low;
    for(const auto& v:vertices){
        low=glm::min(low,v.position);
        high=glm::max(high,v.position);
    }
    return {(low+high)*.5f,(high-low)*.5f+glm::vec3(.001f)};
}

glm::vec3 Astronaut::HoldAnimal(){
    // The ragdoll constrains its grabbed joint to the glove, not the view.
    const glm::vec3 palm(-.39f,1.20f,.535f);
    Reach(pose,1,palm);
    return glm::vec3(root*pose[AstronautMesh::Body]*glm::vec4(palm,1));
}

void Astronaut::StrikePose(float phase,bool heavy){
    using namespace AstronautMesh;
    if(phase<=0 || phase>=1)return;
    // Wind up, extend, then blend back to the moving hand from the walk pose.
    const auto wrist=glm::inverse(pose[Body])*pose[ForearmX]*glm::vec4(.355f,.85f,.016f,1);
    const glm::vec3 guard=heavy?glm::vec3(.40f,1.65f,.25f):glm::vec3(.32f,1.33f,.31f);
    const float peak=heavy?.44f:.30f;
    const auto target=glm::mix(guard,glm::vec3(.22f,1.32f,.60f),glm::smoothstep(.13f,peak,phase));
    const float weight=glm::smoothstep(0.f,.14f,phase)*(1.f-glm::smoothstep(peak,1.f,phase));
    Reach(pose,0,glm::mix(glm::vec3(wrist),target,weight));
}

glm::mat4 Astronaut::HoldPickup(int model){
    const auto kind=PickupMesh::Kind(model-PickupMesh::first);
    const auto binding=PickupMesh::mount(kind);
    const bool card=kind<=PickupMesh::Kind::Command;
    const glm::vec3 palm(-.22f,binding.onSide?1.35f:1.45f,.52f);
    Reach(pose,1,palm);
    const auto offset=binding.onSide || kind==PickupMesh::Kind::Sheath?glm::vec3(.044f,.01f,.01f):
        card?glm::vec3(.046f,.068f,.005f):glm::vec3(.026f,.115f,.015f);
    auto grip=glm::translate(root*pose[AstronautMesh::Body],palm+offset);
    if(card)grip=glm::rotate(grip,-.72f,glm::vec3(1,0,0));
    return glm::translate(grip*glm::mat4(glm::transpose(binding.rest())),-binding.origin);
}

void Astronaut::AddWorn(const SuitInventory& items,const glm::mat4& transform,const SuitPhysics::Pose& bones,bool helmet){
    using V=glm::vec3;
    using namespace AstronautMesh;
    const V x(1,0,0),y(0,1,0),z(0,0,1);
    for(int slot=helmet?2:0;slot<SuitInventory::count;++slot){
        const int model=items.Item(slot);
        if(model<0)continue;
        const float side=(slot&1)?-1.f:1.f;
        const V half=Fleet::models[model].halfSize;
        const int joint=slot<4?Body:slot==4?ThighX:ThighNegX;
        auto mount=transform*bones[joint];
        if(slot<2){
            // Lie flat against the telemetry panel or life-support pack.
            mount=glm::translate(mount,V(0,slot?1.29f:1.26f,slot?-.432f:.237f));
            mount=glm::rotate(mount,slot?-.96f:.32f,z);
            mount*=glm::mat4(glm::mat3(-y,side*z,-side*x));
        }else if(slot<4){
            // Seat each sample on the belt clip, in front of the wrist's arc.
            mount=glm::translate(mount,V(.213f*side,.928f,.190f));
            mount=glm::rotate(mount,.56f*side,y);
        }else{
            // The thigh pouch moves independently of the torso when kneeling.
            mount=glm::translate(mount,V(.316f*side,.667f,.063f));
            if(model==PickupMesh::first+int(PickupMesh::Kind::Sheath)){
                mount*=glm::mat4(glm::mat3(-side*z,y,side*x));
                mount=glm::translate(mount,V(0,-half.y,half.z));
            }else mount*=glm::mat4(glm::mat3(-side*z,side*x,-y));
        }
        AddVehicle(model,mount);
    }
}

void Astronaut::AddVehicle(int index,const glm::mat4& cameraRelativeMetres,float wear,float health){
    if(index<0 || index>=int(Fleet::models.size()) || parkedCount>=MaxParked || !Prepare())return;
    // All players deploying the same model share one immutable pair of LODs.
    if(vehicleMeshes.empty())vehicleMeshes.resize(Fleet::models.size());
    auto& mesh=vehicleMeshes[index];
    if(!mesh.vao){
        std::vector<AstronautMesh::Vertex> batch;
        Fleet::Builder builder{batch,true};
        Fleet::models[index].generate(builder);
        mesh.nearCount=int(batch.size());
        builder.detail=false;
        Fleet::models[index].generate(builder);
        mesh.farCount=int(batch.size())-mesh.nearCount;
        mesh.bounds=Bounds::Fit(batch);
        glGenVertexArrays(1,&mesh.vao);
        glGenBuffers(1,&mesh.vbo);
        glBindVertexArray(mesh.vao);
        glBindBuffer(GL_ARRAY_BUFFER,mesh.vbo);
        glBufferData(GL_ARRAY_BUFFER,batch.size()*sizeof(batch.front()),batch.data(),GL_STATIC_DRAW);
        BindMeshAttributes();
        glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    }
    mesh.instances[mesh.count++]={cameraRelativeMetres,glm::clamp(wear,0.f,1.f),glm::clamp(1.f-health,0.f,1.f)};
    ++parkedCount;
}

void Astronaut::UpdateSuitResidue(float elapsedRealSeconds,bool full,float immersion,float splatter,float rain){
    if(!full){
        suitBlood=suitWater=glm::vec4(0);
        return;
    }
    const float dt=std::max(0.f,elapsedRealSeconds);
    immersion=glm::clamp(immersion,0.f,1.f);
    rain=glm::clamp(rain,0.f,1.f);
    // A single spatter remains for 2–4 real minutes. An immersed region
    // washes clean in 12 seconds without washing the dry upper suit.
    const float deposit=splatter>0?.25f+.75f*std::sqrt(std::min(1.f,splatter)):0.f;
    for(int i=0;i<4;++i){
        const float submerged=glm::smoothstep(.25f*i,.25f*(i+1),immersion);
        const float wash=dt*(1.f/240.f+submerged/12.f+rain/50.f);
        suitBlood[i]=std::min(1.f,std::max(0.f,suitBlood[i]-wash)+deposit);
        // Wet fabric dries over three minutes. Light rain reaches a lower
        // equilibrium than a downpour and does not erase previous soaking.
        float& water=suitWater[i];
        water=std::max(submerged,water-dt/180.f);
        water+=std::max(0.f,rain-water)*(1.f-std::exp(-dt*.32f));
    }
}

bool Astronaut::Prepare(){
    if(program)return true;
    const char* vertex=R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 albedo;
layout(location=3) in float surface;
uniform mat4 viewProjection;
uniform mat4 bone;
out vec3 relativeMetres,N,tint,restPosition;
flat out float finish;
void main(){
    relativeMetres=(bone*vec4(position,1)).xyz;
    restPosition=position;
    N=normal;
    tint=albedo;
    finish=surface;
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1);
})";
    const std::string fragment=std::string("#version 330 core\n")+SurfaceMaterial::GLSL+
        ShipLighting::lamp+ShipLighting::fleet+LuxuryMesh::finishes+R"(
in vec3 relativeMetres,N,tint,restPosition;
flat in float finish;
uniform vec3 light,radial;
uniform float enginePower,liftPower,projectionSide;
uniform bool headlamp;
uniform bool shipModel;
uniform bool wayfarer;
uniform vec3 vehicleSize;
uniform vec2 vehicleWearDamage;
uniform vec4 suitBlood,suitWater;
uniform vec4 visorLight;
uniform mat4 bone;
uniform sampler2D wovenNormal;
layout(location=0) out vec4 color;
layout(location=1) out vec4 rayNormal;

// Project in bind space so the cloth pattern stays attached to the
// individual limbs. Blend surface gradients instead of three unit normals.
vec3 fabricNormal(vec3 n,out float visibility){
    // 16 yarns per repeat, about 3 mm apart. Mips integrate the weave at distance.
    vec3 p=restPosition*21.0;
    vec3 w=n*n;
    w=w*w*w;
    w/=dot(w,vec3(1));
    vec4 a=texture(wovenNormal,p.zy);
    vec4 b=texture(wovenNormal,p.xz);
    vec4 c=texture(wovenNormal,p.xy);
    visibility=dot(w,vec3(a.a,b.a,c.a));
    vec2 dx=(2.*a.xy-1.)/max(.35,2.*a.z-1.);
    vec2 dy=(2.*b.xy-1.)/max(.35,2.*b.z-1.);
    vec2 dz=(2.*c.xy-1.)/max(.35,2.*c.z-1.);
    vec3 g=w.x*vec3(0,dx.y,dx.x)+w.y*vec3(dy.x,0,dy.y)+w.z*vec3(dz,0);
    return normalize(n+.62*(g-n*dot(n,g)));
}
// Interpolate the four immersion bands in bind space. The stain follows
// the limb through an IK reach and never slides with the world or camera.
float exposureAt(vec4 levels,float height){
    float a=mix(levels.x,levels.y,smoothstep(.22,.72,height));
    a=mix(a,levels.z,smoothstep(.72,1.20,height));
    return mix(a,levels.w,smoothstep(1.20,1.72,height));
}
float suitDrops(vec2 uv,float density){
    vec3 h=fract(floor(uv).xyx*vec3(.1031,.1030,.0973));
    h+=dot(h,h.yzx+33.33);
    h=fract((h.xxy+h.yzz)*h.zyx);
    vec2 d=fract(uv)-.5-(h.xy-.5)*.32;
    d.x+=.22*d.y*(h.z-.5);
    float radius=.06+.26*h.z*h.z;
    float aa=max(.014,.48*length(fwidth(uv)));
    return (1.-smoothstep(radius-aa,radius+aa,length(d)))*
        smoothstep(1.-density-.12,1.-density,h.z)*(1.-smoothstep(.15,.58,aa));
}
void coatSuit(inout vec3 base,inout float roughness,inout float metallic,inout float f0,
              inout vec3 ambient,vec3 n,vec3 v,float sun){
    vec3 p=restPosition;
    float wet=exposureAt(suitWater,p.y);
    float stain=exposureAt(suitBlood,p.y);
    vec2 uv=vec2(p.x+.63*p.z,p.y-.32*p.z+.12*p.x);
    if(wet>0.){
        float beads=suitDrops(uv*vec2(98.,67.),.43);
        float coat=wet*(.80+.20*beads);
        base*=1.-coat*(finish>3.5?.43:.20);
        roughness=mix(roughness,.23-.10*beads,coat);
        float horizon=smoothstep(-.18,.37,dot(reflect(-v,n),radial));
        ambient+=sun*coat*horizon*vec3(.10,.17,.27);
    }
    if(stain>0.){
        // Larger daubs on gloves and chest, finer mist at the margins.
        float cuffs=smoothstep(.21,.32,abs(p.x))*(1.-smoothstep(1.,1.35,p.y));
        float front=smoothstep(-.21,.12,p.z);
        float amount=stain*max(.28+.72*front,cuffs);
        vec2 splash=uv+vec2(.009*sin(64.*uv.y),.006*sin(80.*uv.x));
        float paint=suitDrops(splash*vec2(9.,6.),.62*amount);
        float mist=suitDrops(uv*vec2(34.,27.)+9.3,.44*amount);
        float film=clamp((paint+.81*mist)*amount*1.38,0.,1.);
        vec3 red=mix(vec3(.18,.008,.012),vec3(.56,.019,.024),.7*stain+.3*mist);
        base=mix(base,red,film);
        metallic*=1.-film;
        f0=mix(f0,.028,film);
        roughness=mix(roughness,.68-.34*max(stain,wet),film);
    }
}
// Project a nearby round volume onto the visible hemisphere. The closest
// point on each bind-space axis gives a soft capsule approximation.
float blocked(vec3 delta,float radius,vec3 normal){
    float inv=inversesqrt(max(dot(delta,delta),.00001));
    float reach=min(1.,radius*inv);
    return reach*reach*clamp(dot(delta,normal)*inv+.22*reach,0.,1.);
}
float ambientVisibility(vec3 p,vec3 n){
    if(p.x<0.){p.x=-p.x;n.x=-n.x;}
    float shade;
    if(vehicleSize.y>0.){
        vec3 body=vec3(0.,.9*vehicleSize.y,clamp(p.z,-.61*vehicleSize.z,.61*vehicleSize.z));
        shade=blocked(body-p,.71*min(vehicleSize.x,vehicleSize.y),n)
              +(1.-smoothstep(.0,.5*vehicleSize.y,p.y))*(.64-.34*n.y);
    }else if(shipModel){
        // Cabin corners, the fuselage and the nacelle nearest this side.
        float z=clamp(p.z,-4.4,2.45);
        shade=blocked(vec3(0.,.08,z)-p,1.22,n)
             +blocked(vec3(2.52,.03,clamp(p.z,-4.65,1.68))-p,1.,n);
        if(finish>5.5 && finish<6.5){
            vec2 edge=abs(vec2(p.x-1.50,abs(p.y-.275)-1.30));
            shade+=.55*(1.-smoothstep(.04,.41,length(edge)));
        }
    }else{
        float y=clamp(p.y,.99,1.40);
        shade=blocked(vec3(0.,y,0.)-p,.21,n)
             +blocked(vec3(0.,1.755,0.)-p,.175,n)
             +blocked(vec3(.30,clamp(p.y,1.13,1.48),0.)-p,.105,n)
             +blocked(vec3(0.,clamp(p.y,1.13,1.46),-.26)-p,.16,n)
             +blocked(vec3(-.145,clamp(p.y,.13,.91),0.)-p,.108,n);
    }
    return 1.-min(.66,.49*shade);
}
)"+R"(
// The mesh has a solid pressure shell directly behind the glass. Trace
// the transmitted ray in helmet space instead of blending in that shell.
vec3 helmetInterior(vec3 v,vec3 n){
    vec3 p=restPosition-vec3(0.,1.755,0.);
    vec3 incident=normalize(transpose(mat3(bone))*(-v));
    vec3 ray=refract(incident,n,1./1.47);
    // Thin laminate, then air between the visor and the padded hood.
    p+=.006*ray;
    vec3 radii=vec3(.105,.139,.111);
    vec3 o=(p-vec3(0.,-.018,.009))/radii;
    vec3 d=incident/radii;
    float a=dot(d,d),b=dot(o,d);
    float disc=b*b-a*(dot(o,o)-1.);
    vec3 liner=vec3(.011,.019,.026);
    if(disc>0. && b<0.){
        vec3 q=o+d*((-b-sqrt(disc))/a);
        vec3 normal=normalize(q/radii);
        float edge=1.-max(0.,dot(normal,-incident));
        // Cold instrument light from the chin and the two side pads.
        float fill=max(0.,-normal.y+.24*normal.z);
        liner+=vec3(.032,.078,.105)*(fill+.85*edge);
        float seam=abs(length((q.xy-vec2(0.,.04))*vec2(1.12,1.28))-1.);
        liner+=vec3(.028,.048,.057)*(1.-smoothstep(.012,.065,seam));
    }
    // The seal is closer to the glass, so it moves against the hood
    // as the camera passes the helmet.
    vec3 seal=p+.026*incident;
    vec2 uv=abs((seal.xy+vec2(0.,.008))/vec2(.132,.104));
    float r=pow(dot(uv*uv,uv*uv),.25);
    float gasket=1.-smoothstep(.012,.042,abs(r-.94));
    float pads=smoothstep(.72,.93,uv.x)*(1.-smoothstep(.42,.69,uv.y));
    return liner*(1.-.68*smoothstep(.84,1.02,r))+
           vec3(.026,.047,.063)*gasket+vec3(.052,.11,.14)*pads;
}
// Panel gaskets and staggered silica tiles in metres. Fade each seam at
// subpixel widths to avoid a moving moire pattern on the chase camera.
vec3 hullFinish(vec3 p,vec3 n,vec3 base,out float roughness){
    bool shield=finish>9.5;
    vec3 axis=abs(n);
    vec2 uv=axis.y>max(axis.x,axis.z)?p.xz:(axis.x>axis.z?p.yz:p.xy);
    uv/=shield?vec2(.19,.146):vec2(.66,1.30);
    vec2 span=max(fwidth(uv),vec2(.0001));
    uv+=vec2(.012,.68);
    if(shield)uv.x+=mod(floor(uv.y),2.)*.5;
    vec2 edge=.5-abs(fract(uv)-.5);
    vec2 grout=1.-smoothstep(vec2(0.),(shield?.029:.007)+span,edge);
    grout*=1.-smoothstep(vec2(.012),vec2(.115),span);
    float seam=max(grout.x,grout.y);
    float variation=fract(52.982*fract(dot(floor(uv),vec2(.06711,.00584))));
    float scale=(shield?.15:.036)*(1.-smoothstep(.18,.85,max(span.x,span.y)));
    roughness=mix((shield?.88:.36)+scale*(variation-.5),.87,seam);
    return base*(1.+scale*(variation-.5))*(1.-.58*seam);
}
void main(){
    vec3 v=normalize(-relativeMetres),localNormal=normalize(N);
    rayNormal=vec4(0.);
    if(dot(mat3(bone)*localNormal,v)<0.0)localNormal=-localNormal;
    // Only the projected grips use the emitter. Thin gaps in the scan
    // lines reveal the moving console behind the luminous silhouette.
    if(abs(projectionSide)>.5){
        float band=fract(restPosition.y*185.);
        float edge=pow(1.-clamp(dot(normalize(mat3(bone)*localNormal),v),0.,1.),2.);
        if(band<.25 && edge<.38 && finish!=3.)discard;
        vec3 hue=projectionSide>0.?vec3(1.,.36,.034):vec3(.036,.7,1.);
        float led=finish==3.?1.4:0.;
        color=vec4(hue*(.21+edge*2.2+.26*smoothstep(.55,.85,band)+led)+tint*.18,0.);
        gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
        return;
    }
    float ao=ambientVisibility(restPosition,localNormal);
    float visibility=1.;
    if(finish>3.5 && finish<4.5)localNormal=fabricNormal(localNormal,visibility);
    vec3 n=normalize(mat3(bone)*localNormal);
    float sun=smoothstep(-.10,.13,dot(radial,light));
    float sky=.5+.5*dot(n,radial);
    float rim=pow(1.-clamp(dot(n,v),0.,1.),5.);
    vec3 ambient=vec3(.024,.034,.049)*(.6+sky)+sun*mix(vec3(.095,.074,.059),vec3(.3,.38,.5),sky);
    vec3 direct=vec3(1.02,.94,.83)*sun;
    vec3 c;
    if((finish>.5 && finish<1.5) || abs(finish-11.)<.5 || (finish>13.5 && (finish<14.5 || solenne<.5))){
        // The anti-reflective inside of the sloped windscreen leaves an
        // unobstructed pilot view. Its exterior carries the sky reflection.
        if(abs(finish-11.)<.5 && dot(mat3(bone)*N,v)<=0.)discard;
        vec3 ray=reflect(-v,n);
        // A directional sky/ground approximation for the curved visor.
        // The horizon and the tight solar reflection follow the viewer.
        float elevation=clamp(dot(ray,radial),-1.,1.);
        float haze=exp(-abs(elevation)*6.);
        vec3 ground=vec3(.12,.095,.077)+vec3(.23,.19,.13)*haze;
        vec3 skyLight=mix(vec3(1.35,1.24,1.12),vec3(.23,.42,.78),sqrt(max(0.,elevation)));
        vec3 environment=mix(ground,skyLight,smoothstep(-.034,.04,elevation));
        // The outer glass has IOR 1.47. The helmet's variable coating
        // progressively replaces the clear laminate with a gold reflector.
        float daylight=sun*(.34+.66*max(0.,dot(light,normalize(mat3(bone)[2]))));
        float lamp=shipModel?0.:visorLight.w/(visorLight.w+35.);
        float silver=shipModel?0.:smoothstep(.04,.66,daylight+lamp);
        vec3 reflectance=mix(vec3(.0362),tint*1.65,silver);
        if(finish>13.5){
            reflectance=vec3(.065,.085,.11);
            // Blue-tinted heat rejection film with a soft horizon band.
            environment*=.48+.52*smoothstep(-.32,.23,elevation);
            environment+=vec3(.22,.43,.66)*exp(-12.*abs(elevation-.12));
        }
        vec3 fresnel=pbrFresnel(reflectance,dot(n,v));
        float roughness=shipModel?.22:.19;
        // Use a specular-only lobe here. Transmission takes the diffuse
        // term's place, so no light should scatter off an opaque substrate.
        c=fresnel*(vec3(.024,.029,.04)+sun*environment)*ao;
        c+=direct*pbrSpecular(roughness,reflectance,n,v,light);
        c+=ao*fleetLighting(relativeMetres,n,v,reflectance,vec3(roughness,1.,.04));
        if(shipModel)c+=(1.-fresnel)*tint*(.16+.68*sun)*ao;
        if(!shipModel){
            // Negative alpha distinguishes the visor from the water normals
            // sharing this target. Use the interpolated normal on both LODs.
            rayNormal=vec4(n,-mix(.025,.82,max(silver,rim)));
            if(silver<1.)c+=.84*(1.-silver)*(1.-fresnel)*helmetInterior(v,localNormal);
            if(lamp>0.)c+=lamp*(fresnel*environment*.65*ao+
                vec3(1.,.96,.86)*pbrSpecular(.26,reflectance,n,v,visorLight.xyz));
        }
    }else{
        // Matte polymer is the default. Work on the material parameters
        // before lighting so sun, ambient and emission stay independent.
        vec3 base=tint,emission=vec3(0);
        float roughness=.68,metallic=0.,f0=.04;
        if(solenne>.5 && (finish>14.5 || abs(finish-6.)<.5)){
            vec3 cabinEye=normalize(transpose(mat3(bone))*v);
            base=salonSurface(tint,restPosition+vec3(0,1.05,0),localNormal,cabinEye,finish,sun,
                              roughness,metallic,ao,direct,ambient);
        }else if(finish>12.5){
            roughness=.91;f0=.028;
        }else if(finish>11.5){
            roughness=.33;f0=.047;
            // Top-lit clear coat and dust accumulation along the sills.
            float dust=1.-smoothstep(.06,.38,restPosition.y/vehicleSize.y);
            float facingSky=smoothstep(-.16,.55,dot(reflect(-v,n),radial));
            roughness+=.18*dust;
            base=mix(base,vec3(.25,.19,.13),.09*dust);
            ambient+=sun*vec3(.12,.16,.21)*facingSky*(1.-dust);
        }else if(finish>8.5){
            base=hullFinish(restPosition,localNormal,base,roughness);
        }else if(finish>7.5){
            base*=.06;roughness=.59;
            emission=(tint*2.8+vec3(.72,.89,1.))*liftPower;
        }else if(finish>6.5){
            base*=.09;roughness=.23;
            if(headlamp)emission=vec3(1.,.967,.905)*(4.+12.*max(0.,dot(v,mat3(bone)[2])));
        }else if(finish>5.5){
            ambient=vec3(.104,.121,.148)+sun*vec3(.08,.1,.13);
            direct*=.12;roughness=.53;
        }else if(finish>4.5){
            float radius=length(vec2(abs(restPosition.x)-2.52,restPosition.y-.03));
            base*=.08;roughness=.59;
            emission=(tint*1.55+vec3(.74,.94,1.)*exp(-radius*radius*11.)*5.)*enginePower;
        }else if(finish>3.5){
            roughness=.88;f0=.025;
        }else if(finish>2.5){
            base*=.04;roughness=.28;emission=2.*tint;
        }else if(finish>1.5){
            roughness=.41;metallic=1.;
            float reflectedSky=.5+.5*dot(reflect(-v,n),radial);
            ambient=vec3(.024,.034,.049)+sun*mix(vec3(.14,.097,.068),vec3(.57,.74,.96),reflectedSky);
        }
        if(wayfarer && restPosition.y>8.17 && restPosition.y<11.7 && abs(restPosition.x)<8.05 &&
           restPosition.z>=-18. && restPosition.z<=6.){
            // Contact darkening under furniture and against the cabin lining.
            vec3 p=vec3(abs(restPosition.x),restPosition.y-8.2,restPosition.z);
            float edge=min(8.-p.x,min(p.z+18.,6.-p.z));
            float toe=1.-smoothstep(.0,.36,p.y);
            float baseboard=1.-smoothstep(.0,.65,edge);
            vec2 foot=abs(p.xz-vec2(4.42,-3.65))-vec2(2.21,.55);
            foot=min(max(foot,vec2(0.)),max(abs(p.xz-vec2(4.86,-16.35))-vec2(1.06,1.35),vec2(0.)));
            float contact=1.-smoothstep(.0,.34,length(foot));
            ao*=1.-toe*min(.54,.43*baseboard+.34*contact);
            ambient=vec3(.19,.16,.13)
                  +vec3(.22,.36,.47)*sun*smoothstep(-6.,5.,p.z);
            direct*=.34;
        }
        if(vehicleSize.y>0. && max(vehicleWearDamage.x,vehicleWearDamage.y)>0.){
            // Paint chips stay fixed in model space as instances move and
            // change LOD. Fade narrow scratches before they alias.
            float damage=vehicleWearDamage.y,wear=max(vehicleWearDamage.x,damage);
            vec3 p=restPosition;
            vec2 uv=vec2(p.x+.67*p.z-.24*p.y,p.y+.23*p.x-.31*p.z);
            vec2 streaks=uv*vec2(7.,107.);
            float grain=fract(52.982*fract(dot(floor(streaks),vec2(.06711,.00584))));
            float chip=smoothstep(1.-max(.0001,.24*wear),1.,grain)*(1.-smoothstep(.32,1.3,fwidth(streaks.y)));
            float blotch=.5+.25*sin(13.*uv.x+sin(19.*uv.y))+.25*sin(24.*uv.y-3.*uv.x);
            float scorch=damage*smoothstep(.8-.66*damage,1.-.49*damage,blotch);
            base=mix(base,vec3(.38,.39,.37),chip);
            base=mix(base,vec3(.024,.016,.011),scorch)*(1.-.21*wear-.24*damage);
            roughness=mix(roughness,.87,clamp(.39*wear+scorch,0.,1.));
            metallic=mix(metallic,.72,chip)*(1.-scorch);
            emission*=1.-damage;
        }
        if(dot(suitBlood+suitWater,vec4(1))>0. && (finish<2.5 || abs(finish-4.)<.5))
            coatSuit(base,roughness,metallic,f0,ambient,n,v,sun);
        vec3 spill=fleetLighting(relativeMetres,n,v,base,vec3(roughness,metallic,f0));
        // DXR shares this target with water (>0) and visor coatings (-1..0).
        // Preserve the visible finish even when a whole deck is one draw.
        if(shipModel)rayNormal=vec4(base,dot(emission,emission)>.001?-6.:
                                      (metallic>.5?-4.:-2.)-roughness);
        c=emission+(ao*visibility)*(spill+ambient*pbrAmbient(base,roughness,metallic,f0,n,v))
                  +direct*pbrDirect(base,roughness,metallic,f0,n,v,light);
    }
    color=vec4(c,0);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
})";
    program=compileShaderProgram(vertex,fragment.c_str());
    int linked=0;
    if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked || !exhaust.Prepare() || !pulses.Prepare()){Release();return false;}
    weaveMap=CreateWeaveMap();
    using Vertex=AstronautMesh::Vertex;
    std::vector<Vertex> batch;
    // The two suit and fleet detail levels together use about 1.35M vertices.
    batch.reserve(1'400'000);
    std::vector<unsigned> indices;
    // Both tiers share one vertex/index allocation. Sort each suit by joint
    // once so a change of detail only selects different draw ranges.
    for(auto* model:{&closeModel,&farModel}){
        const bool detailed=model==&closeModel;
        auto mesh=AstronautMesh::Build(detailed);
        auto& starts=model->joints;
        starts.fill(0);
        starts.front()=int(indices.size());
        if(mesh.indices.empty()){Release();return false;}
        std::array<glm::vec3,AstronautMesh::JointCount> low{},high{};
        for(unsigned i:mesh.indices){
            const auto& vertex=mesh.vertices[i];
            const int joint=int(vertex.joint);
            if(joint<0 || joint>=AstronautMesh::JointCount){Release();return false;}
            if(!starts[joint+1])low[joint]=high[joint]=vertex.position;
            low[joint]=glm::min(low[joint],vertex.position);
            high[joint]=glm::max(high[joint],vertex.position);
            ++starts[joint+1];
        }
        for(int j=0;j<AstronautMesh::JointCount;++j){
            model->bounds[j]={(high[j]+low[j])*.5f,(high[j]-low[j])*.5f+glm::vec3(.001f)};
            starts[j+1]+=starts[j];
        }
        auto cursor=starts;
        indices.resize(starts.back());
        const unsigned base=static_cast<unsigned>(batch.size());
        for(unsigned i:mesh.indices)indices[cursor[int(mesh.vertices[i].joint)]++]=base+i;
        batch.insert(batch.end(),mesh.vertices.begin(),mesh.vertices.end());
        const auto fitHull=[&](ModelRanges::Hull& hull){
            // Include closed doors. Moving parts get their own transforms.
            hull.fixedBounds=Bounds::Fit({batch.data()+hull.shipStart,size_t(hull.ramp-hull.shipStart)});
        };
        auto append=[&](ModelRanges::Hull& hull,auto generate){
            hull.shipStart=int(batch.size());
            generate(batch,hull.doors,hull.ramp,detailed);
            hull.shipEnd=int(batch.size());
            fitHull(hull);
        };
        append(model->explorer,[](auto& v,int& d,int& r,bool high){ExplorerMesh::Append(v,d,r,high);});
        append(model->fighter,[](auto& v,int& d,int& r,bool high){FighterMesh::Append(v,d,r,high);});
        auto& carrier=model->carrier;
        carrier.shipStart=int(batch.size());
        CargoMesh::Append(batch,carrier.doors,carrier.ramp,carrier.shipEnd,detailed);
        carrier.cargoEnd=int(batch.size());
        fitHull(carrier);
        Fleet::Builder fixtures{batch,detailed};
        model->platform=int(batch.size());
        Wayfarer::Platform(fixtures);
        model->console=int(batch.size());
        if(detailed){
            FlightSticks::Base(fixtures);
            model->leftGrip=int(batch.size());
            FlightSticks::Handle(fixtures,1.f);
            model->rightGrip=int(batch.size());
            FlightSticks::Handle(fixtures,-1.f);
            model->gripEnd=int(batch.size());
        }
        for(unsigned i=0;i<model->variants.size();++i){
            append(model->variants[i],[i](auto& v,int& d,int& r,bool high){
                if(i<2)LuxuryMesh::Append(v,d,r,high,i==1);
                else MiningMesh::Append(v,d,r,high,i==3);
            });
        }
        for(int i=0;i<3;++i){
            auto& ore=model->deposits[i];
            ore.start=int(batch.size());
            MineField::Append(batch,i,detailed);
            ore.count=int(batch.size())-ore.start;
            ore.bounds=Bounds::Fit({batch.data()+ore.start,size_t(ore.count)});
        }
    }
    glGenVertexArrays(1,&vao);glBindVertexArray(vao);
    glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBufferData(GL_ARRAY_BUFFER,batch.size()*sizeof(Vertex),batch.data(),GL_STATIC_DRAW);
    glGenBuffers(1,&ebo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size()*sizeof(unsigned),indices.data(),GL_STATIC_DRAW);
    BindMeshAttributes();
#ifdef RENDER_ENGINE_DX12
    NativeDX12::PrepareOpaqueMesh(program);
#endif
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    return true;
}

std::array<glm::vec3,2> Astronaut::Soles() const {
    return {glm::vec3(root*pose[AstronautMesh::BootX]*glm::vec4(.145f,0,0,1)),
            glm::vec3(root*pose[AstronautMesh::BootNegX]*glm::vec4(-.145f,0,0,1))};
}

void Astronaut::BindShadows(unsigned shader,const Astronaut* player){
    const auto soles=player && player->active && player->swim<.5f?player->Soles():std::array<glm::vec3,2>{};
    glUniform3fv(glGetUniformLocation(shader,"explorerBootA"),1,glm::value_ptr(soles[0]));
    glUniform3fv(glGetUniformLocation(shader,"explorerBootB"),1,glm::value_ptr(soles[1]));
}

void Astronaut::Export(Multiplayer::Pose& target)const {
    target.axes=glm::mat3(root);
    target.position+=glm::dvec3(root[3])/Astronomy::metresPerAu;
    target.bones=pose;
    target.inventory=inventory;
    target.mode=Multiplayer::Pose::Suit;
}

void Astronaut::AddVisitor(const Multiplayer::Pose& visitor,glm::vec3 relative,bool self,
                           glm::vec3 thrust,float density,float groundDistance,float cargoRamp,
                           glm::vec4 sticks,bool holographic,float platformOffset){
    if(visitor.mode!=Multiplayer::Pose::Suit && visitor.mode!=Multiplayer::Pose::Ship)return;
    if(!Prepare())return;
    auto transform=glm::translate(glm::mat4(1),relative)*glm::mat4(visitor.axes);
    if(visitor.mode==Multiplayer::Pose::Ship){
        ships.push_back({transform,visitor.radial,visitor.throttle,visitor.hatch,visitor.rampFoot,
                         thrust,density,groundDistance,visitor.fighter!=0,visitor.carrier!=0,cargoRamp,visitor.variant,sticks,holographic,platformOffset});
        if(!self && visitor.walking){
            const auto occupant=glm::translate(transform,visitor.crew);
            visitors.push_back({occupant,visitor.bones});
            AddWorn(visitor.inventory,occupant,visitor.bones);
        }
    }
    else{
        visitors.push_back({transform,visitor.bones,visitor.candela>0});
        AddWorn(visitor.inventory,transform,visitor.bones);
    }
}

void Astronaut::AddRock(int material,glm::vec3 relative,glm::mat3 axes,float radius){
    if(material<0 || material>=3 || radius<=0 || !Prepare())return;
    rocks.push_back({glm::translate(glm::mat4(1),relative)*glm::mat4(axes*radius),material,radius});
}

void Astronaut::ExtractBeam(glm::vec3 origin,glm::mat3 axes,glm::vec3 end,bool industrial,float age){
    if(Prepare())pulses.Add(origin+axes*MiningMesh::Collector(-1,industrial),
                            origin+axes*MiningMesh::Collector(1,industrial),end,age,true);
}

void Astronaut::AddPulse(glm::vec3 origin,glm::mat3 axes,glm::vec3 endpoint,float age,bool hit){
    if(Prepare())pulses.Add(origin+axes*FighterMesh::Glow(-1),origin+axes*FighterMesh::Glow(1),endpoint,age,hit);
}

bool Astronaut::ShipFootprint(glm::vec3 delta,float radius)const{
    for(const auto& ship:ships){
        auto p=glm::transpose(glm::mat3(ship.transform))*(delta-glm::vec3(ship.transform[3]));
        if(std::abs(p.y)<3+radius && std::abs(p.x)<1.65f+radius &&
           p.z>ExplorerCabin::edge-radius && p.z<3+radius)return true;
    }
    return false;
}

void Astronaut::LightVisors(const glm::mat3& view,std::span<const CameraOptics::Flashlight> lights){
    // Sample the incident beams once per helmet. Add their illuminance
    // and use the brightest source for the small specular highlight.
    const auto sample=[&](const glm::mat4& head){
        const glm::vec3 lens=view*glm::vec3(head*glm::vec4(0,1.745f,.197f,1));
        const auto forward=view*glm::vec3(head[2]);
        float total=0,strongest=0;
        glm::vec3 direction(0);
        for(const auto& beam:lights){
            const bool camera=glm::dot(beam.axis,beam.axis)<.5f;
            const auto axis=camera?glm::vec3(-.0613f,-.1736f,-.9829f):beam.axis;
            const auto delta=(camera?glm::vec3(.48f,.22f,-.10f):beam.mount)-lens;
            const float d2=glm::dot(delta,delta);
            if(d2<.01f)continue; // The wearer's own lights point away from the glass.
            const auto incoming=delta/std::sqrt(d2);
            const float facing=glm::max(0.f,glm::dot(forward,incoming));
            const float cosine=glm::dot(-incoming,axis);
            const float cone=beam.adaptive?.34f*glm::smoothstep(.91355f,.99619f,cosine)
                +.66f*glm::smoothstep(.74314f,.97437f,cosine):glm::smoothstep(.78801f,.96126f,cosine);
            const float lux=beam.candela*cone*facing/glm::max(.09f,d2);
            total+=lux;
            if(lux>strongest){strongest=lux;direction=incoming;}
        }
        return glm::vec4(glm::transpose(view)*direction,total);
    };
    if(active)visorLight=sample(root*pose[AstronautMesh::Head]);
    for(auto& guest:visitors)guest.visorLight=sample(guest.transform*guest.joints[AstronautMesh::Head]);
}

void Astronaut::Draw(const glm::mat4& vp,glm::vec3 light) const {
    if(!HasModels() || !program)return;
    const bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE),test=glIsEnabled(GL_DEPTH_TEST);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);
    glUseProgram(program);glBindVertexArray(vao);
    int unit=0,previous=0;
    glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
    glBindTexture(GL_TEXTURE_2D,weaveMap);
    glUniform1i(glGetUniformLocation(program,"wovenNormal"),0);
    glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(vp));
    glUniform3fv(glGetUniformLocation(program,"light"),1,glm::value_ptr(light));
    glUniform3fv(glGetUniformLocation(program,"radial"),1,glm::value_ptr(upAxis));
    const auto location=glGetUniformLocation(program,"bone");
    const auto solenne=glGetUniformLocation(program,"solenne");
    glUniform1f(solenne,0.f);
    const auto wayfarer=glGetUniformLocation(program,"wayfarer");
    glUniform1i(wayfarer,0);
    const auto projectionSide=glGetUniformLocation(program,"projectionSide");
    glUniform1f(projectionSide,0);
    int viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    const auto rows=glm::transpose(vp);
    const float focalPixels=.5f*viewport[3]*glm::length(glm::vec3(rows[1]));
    const auto detail=[&](const glm::mat4& transform,float size,float threshold)->const ModelRanges&{
        const float metres=std::abs(glm::dot(glm::vec3(rows[3]),glm::vec3(transform[3])));
        return metres<=size || metres*threshold<=size*focalPixels ? closeModel : farModel;
    };
#ifdef RENDER_ENGINE_DX12
    const NativeDX12::RayMaterial suit{NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,
        {.69f,.71f,.7f},.085f,true,false,0,.78f,.04f};
    NativeDX12::SetRayMaterial(suit);
    const bool captureRays=NativeDX12::CapturingRayScene();
#else
    constexpr bool captureRays=false;
#endif
    // Test the posed joint boxes against the side planes in metres. The
    // helmet view often sees only the hands. Offscreen limbs still cast
    // shadows and appear in reflections during a ray geometry capture.
    const glm::vec4 planes[]={rows[3]+rows[0],rows[3]-rows[0],rows[3]+rows[1],rows[3]-rows[1]};
    const auto outsideView=[&](const Bounds& box,const glm::mat4& pose){
        if(captureRays)return false;
        const auto center=glm::vec3(pose*glm::vec4(box.center,1));
        const auto transpose=glm::transpose(glm::mat3(pose));
        for(const auto& plane:planes){
            const glm::vec3 n(plane);
            const float distance=glm::dot(n,center)+plane.w*float(Astronomy::metresPerAu);
            if(distance<0 && distance+glm::dot(glm::abs(transpose*n),box.extent)<0)return true;
        }
        return false;
    };
    const auto draw=[&](const ModelRanges& model,int j,const glm::mat4& pose){
        const auto& starts=model.joints;
        if(outsideView(model.bounds[j],pose))return;
#ifdef RENDER_ENGINE_DX12
        if(j==AstronautMesh::Head && captureRays){
            auto helmet=suit;
            helmet.roughness=.47f;
            helmet.metallic=.15f;
            // Include the shell radius. The shader clips individual pixels.
            const glm::vec3 center=glm::vec3(pose*glm::vec4(0,1.755f,0,1));
            constexpr float limit=NativeDX12::visorRangeMetres+.25f;
            if(glm::dot(center,center)<limit*limit)helmet.kind=NativeDX12::RayKind::Helmet;
            else helmet.reflectivity=0;
            NativeDX12::SetRayMaterial(helmet);
        }
#endif
        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(pose));
        glDrawElements(GL_TRIANGLES,starts[j+1]-starts[j],GL_UNSIGNED_INT,
            reinterpret_cast<void*>(size_t(starts[j])*sizeof(unsigned)));
#ifdef RENDER_ENGINE_DX12
        if(j==AstronautMesh::Head)NativeDX12::SetRayMaterial(suit);
#endif
    };
    const auto lamp=glGetUniformLocation(program,"headlamp");
    const auto visor=glGetUniformLocation(program,"visorLight");
    const auto shipModel=glGetUniformLocation(program,"shipModel");
    const auto vehicleSize=glGetUniformLocation(program,"vehicleSize");
    const auto fixtureType=glGetUniformLocation(program,"fixtureType");
    const auto fixtureFrame=glGetUniformLocation(program,"fixtureFrame");
    const auto fixtureThrust=glGetUniformLocation(program,"fixtureThrust");
    glUniform1f(glGetUniformLocation(program,"fixtureGain"),captureRays?.65f:1.f);
    const auto bindLights=[&](const Ship* ship){
        if(!ship){glUniform1i(fixtureType,0);return;}
        const int rig=ship->carrier?2:ship->fighter?5:ship->variant==1?3:ship->variant==2?4:1;
        glUniform1i(fixtureType,rig);
        glUniformMatrix4fv(fixtureFrame,1,GL_FALSE,glm::value_ptr(ship->transform));
        glUniform2f(fixtureThrust,ship->throttle*std::max(0.f,ship->thrust.z),
                    ship->throttle*std::max(0.f,ship->thrust.y));
    };
    const auto lightOccupant=[&](const glm::mat4& object){
        const Ship* nearest=nullptr;
        float best=1e9f;
        for(const auto& ship:ships){
            const auto p=glm::transpose(glm::mat3(ship.transform))*glm::vec3(object[3]-ship.transform[3]);
            const auto delta=ship.carrier?p-glm::clamp(p,glm::vec3(-20,-2,-59),glm::vec3(20,11,6)):p;
            float distance2=glm::dot(delta,delta);
            if(distance2<100.f && distance2<best){nearest=&ship;best=distance2;}
        }
        bindLights(nearest);
    };
    glUniform3f(vehicleSize,0,0,0);
    glUniform1i(shipModel,0);
    glUniform1i(lamp,headlamp);
    glUniform4fv(visor,1,glm::value_ptr(visorLight));
    const auto& local=detail(root,1.94f,150.f);
    if(active){
        lightOccupant(root);
        const auto blood=glGetUniformLocation(program,"suitBlood");
        const auto water=glGetUniformLocation(program,"suitWater");
        glUniform4fv(blood,1,glm::value_ptr(suitBlood));
        glUniform4fv(water,1,glm::value_ptr(suitWater));
        for(int j=0;j<AstronautMesh::JointCount;++j){
            if(helmetView && j==AstronautMesh::Head)continue;
            draw(local,j,root*pose[j]);
        }
        // Subsequent draws share this program with the local suit.
        glUniform4f(blood,0,0,0,0);
        glUniform4f(water,0,0,0,0);
    }
    for(const auto& guest:visitors){
        lightOccupant(guest.transform);
        glUniform1i(lamp,guest.headlamp);
        glUniform4fv(visor,1,glm::value_ptr(guest.visorLight));
        glUniform3fv(glGetUniformLocation(program,"radial"),1,glm::value_ptr(guest.transform[1]));
        const auto& model=detail(guest.transform,1.94f,150.f);
        for(int j=0;j<AstronautMesh::JointCount;++j)draw(model,j,guest.transform*guest.joints[j]);
    }
#ifdef RENDER_ENGINE_DX12
    NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,
        {.45f,.53f,.62f},.17f,true,false,0,.49f,.32f,true});
#endif
    glUniform1i(shipModel,1);
    if(parkedCount){
        const auto radial=glGetUniformLocation(program,"radial");
        const auto condition=glGetUniformLocation(program,"vehicleWearDamage");
        for(size_t index=0;index<vehicleMeshes.size();++index){
            const auto& mesh=vehicleMeshes[index];
            if(!mesh.count)continue;
            const auto size=Fleet::models[index].halfSize;
            glUniform3fv(vehicleSize,1,glm::value_ptr(size));
            glBindVertexArray(mesh.vao);
            for(unsigned i=0;i<mesh.count;++i){
                const auto& instance=mesh.instances[i];
                const auto& pose=instance.transform;
                if(outsideView(mesh.bounds,pose))continue;
                lightOccupant(pose);
                const bool nearView=&detail(pose,2.f*std::max(size.x,size.z),165.f)==&closeModel;
                glUniform2f(condition,instance.wear,instance.damage);
                glUniform3fv(radial,1,glm::value_ptr(pose[1]));
                glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(pose));
                glDrawArrays(GL_TRIANGLES,nearView?0:mesh.nearCount,nearView?mesh.nearCount:mesh.farCount);
            }
        }
        glBindVertexArray(vao);
        glUniform3f(vehicleSize,0,0,0);
    }
    bindLights(nullptr);
    for(const auto& rock:rocks){
        const auto& range=detail(rock.transform,rock.radius*2,175.f).deposits[rock.material];
        if(outsideView(range.bounds,rock.transform))continue;
        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(rock.transform));
        glDrawArrays(GL_TRIANGLES,range.start,range.count);
    }
    for(const auto& ship:ships){
        bindLights(&ship);
#ifdef RENDER_ENGINE_DX12
        const auto origin=glm::vec3(ship.transform[3]);
        if(captureRays && glm::dot(origin,origin)<800.f*800.f)
            NativeDX12::ShipEmitters{origin,glm::mat3(ship.transform)}.fleet(ship.carrier,ship.fighter,
                ship.variant,ship.throttle*ship.thrust.z,ship.throttle*ship.thrust.y);
#endif
        const auto& lod=detail(ship.transform,ship.carrier?70.f:ship.fighter?16.4f:13.4f,220.f);
        const auto& model=ship.carrier?lod.carrier:ship.fighter?lod.fighter:
            ship.variant && ship.variant<=lod.variants.size()?lod.variants[ship.variant-1]:lod.explorer;
        const int doors=model.doors,ramp=model.ramp;
        glUniform3fv(glGetUniformLocation(program,"radial"),1,glm::value_ptr(ship.radial));
        glUniform1f(glGetUniformLocation(program,"enginePower"),ship.throttle*std::max(0.f,ship.thrust.z));
        glUniform1f(glGetUniformLocation(program,"liftPower"),ship.throttle*std::max(0.f,ship.thrust.y));
        auto part=[&](const glm::mat4& m,int start,int end){
            glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(m));
            glDrawArrays(GL_TRIANGLES,start,end-start);
        };
        glUniform1f(solenne,ship.variant<=2?float(ship.variant):0.f);
        glUniform1i(wayfarer,ship.carrier);
        // Shut leaves are adjacent to the hull with exactly the same transform.
        // Preserve the individual stream ranges during ray scene capture.
        const bool batchDoors=ship.hatch==0.f && !captureRays;
        if(!outsideView(model.fixedBounds,ship.transform))
            part(ship.transform,model.shipStart,batchDoors?ramp:doors);
        // Share a single pair of articulated controls across every hull.
        // Only submit them for observers close enough to see the console.
        const auto helm=glm::vec3(ship.transform*glm::vec4(0,.2f,2.3f,1));
        if(glm::dot(helm,helm)<144.f){
            part(ship.transform,closeModel.console,closeModel.leftGrip);
            for(float side:{1.f,-1.f}){
                const auto pivot=FlightSticks::Pivot(side);
                const auto axis=glm::clamp(side>0?glm::vec2(ship.sticks):glm::vec2(ship.sticks.z,ship.sticks.w),-1.f,1.f);
                auto grip=glm::translate(ship.transform,pivot);
                grip=glm::rotate(grip,.257f*axis.y,glm::vec3(1,0,0));
                grip=glm::rotate(grip,-.257f*axis.x,glm::vec3(0,0,1));
                glUniform1f(projectionSide,ship.holographic?side:0);
                part(glm::translate(grip,-pivot),side>0?closeModel.leftGrip:closeModel.rightGrip,
                     side>0?closeModel.rightGrip:closeModel.gripEnd);
            }
            glUniform1f(projectionSide,0);
        }
        if(ship.carrier){
            part(glm::translate(ship.transform,{0,ship.platformOffset,0}),lod.platform,lod.console);
            auto hinge=glm::translate(ship.transform,{0,CargoDeck::floor,CargoDeck::rear});
            float angle=glm::mix(1.57079633f,-.0499584f,ship.cargoRamp);
            part(glm::rotate(hinge,angle,glm::vec3(1,0,0)),model.shipEnd,model.cargoEnd);
        }
        const int leafSize=(ramp-doors)/ExplorerCabin::leafCount;
        if(!batchDoors)for(int leaf=0;leaf<ExplorerCabin::leafCount;++leaf){
            const int start=doors+leaf*leafSize;
            const float x=ExplorerCabin::LeafOffset(leaf,ship.hatch);
            part(glm::translate(ship.transform,{x,0,0}),start,start+leafSize);
        }
        if(ship.hatch>.001f){
            auto slope=glm::mat4(1);
            slope[2][1]=(ExplorerCabin::deck-ship.rampFoot)*ship.hatch/6.f;
            slope[2][2]=ship.hatch;
            part(glm::translate(ship.transform,{0,ExplorerCabin::deck,ExplorerCabin::sill})*slope,ramp,model.shipEnd);
        }
    }
#ifdef RENDER_ENGINE_DX12
    NativeDX12::SetRayMaterial({});
#endif
    // Transparent, depth-tested emissions never enter the opaque ray scene.
    if(!ships.empty()){
        exhaust.Draw(ships,vp,focalPixels,glfwGetTime());
        glUseProgram(program);
    }
    if(!pulses.Empty())pulses.Draw(vp,focalPixels);
    glBindTexture(GL_TEXTURE_2D,previous);
    glActiveTexture(unit);
    glBindVertexArray(0);
    if(blend)glEnable(GL_BLEND);
    if(cull)glEnable(GL_CULL_FACE);
    if(!test)glDisable(GL_DEPTH_TEST);
}

void Astronaut::Release(){
    for(auto& mesh:vehicleMeshes){
        if(mesh.vao)glDeleteVertexArrays(1,&mesh.vao);
        if(mesh.vbo)glDeleteBuffers(1,&mesh.vbo);
    }
    vehicleMeshes.clear();
    suitBlood=suitWater=glm::vec4(0);
    parkedCount=0;
    exhaust.Release();
    pulses.Release();
    if(weaveMap)glDeleteTextures(1,&weaveMap);
    if(vao)glDeleteVertexArrays(1,&vao);
    if(ebo)glDeleteBuffers(1,&ebo);
    if(vbo)glDeleteBuffers(1,&vbo);
    if(program)glDeleteProgram(program);
    vao=vbo=ebo=program=weaveMap=0;active=false;
}
