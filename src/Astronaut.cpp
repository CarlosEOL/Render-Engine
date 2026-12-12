#include "Astronaut.h"
#include "AstronautMesh.h"
#include "ExplorerMesh.h"
#include "Astronomy.h"
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>

unsigned int compileShaderProgram(const char*,const char*);

namespace {
glm::vec3 Tangent(glm::vec3 v,glm::vec3 up){
    v-=up*glm::dot(v,up);
    if(glm::dot(v,v)<1e-8f)v=glm::cross(up,std::abs(up.y)<.95f?glm::vec3(0,1,0):glm::vec3(1,0,0));
    return glm::normalize(v);
}
float Swimming(double water){return glm::smoothstep(.82f,1.48f,float(water));}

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
    if(!program && !Upload())return false;
    const auto z=Tangent(front,up);
    basis={glm::cross(up,z),up,z};
    physics=SuitPhysics{};
    datumAu=radiusAu;
    phase=effort=sprint=vertical=0;
    swim=Swimming(water);
    depth=glm::clamp(initialDepth,0.0,std::max(0.0,water-1.15));
    active=true;
    return true;
}

glm::vec3 Astronaut::Step(glm::vec3 input,bool hurry,float seconds,glm::vec3 front,
                         glm::vec3 up,double water,float gravity,const std::function<float(glm::vec3)>& floor){
    const float dt=glm::clamp(seconds,0.f,.1f);
    const bool wasSwimming=swim>=.99f;
    swim=Swimming(water);
    if(water<1.48)input.y=0;
    input/=std::max(1.f,glm::length(input));
    const auto z=Tangent(basis[2],up);
    basis={glm::cross(up,z),up,z};
    const auto view=glm::transpose(basis)*Tangent(front,up);
    auto local=[&](glm::vec2 p){return basis*glm::vec3(p.x,0,p.y);};
    auto delta=physics.Advance(dt,{input.x,input.z},{view.x,view.z},hurry,gravity,swim,
        [&](glm::vec2 p){return floor(local(p));});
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

float Astronaut::Speed() const {return std::hypot(glm::length(physics.Velocity()),vertical);}
const char* Astronaut::Activity() const {
    if(swim>.5f)return depth>.1?"Diving":"Swimming";
    if(physics.Airborne())return physics.VerticalSpeed()>0?"Jumping":"Falling";
    return Speed()<.05f?"Standing":sprint>.5f?"Running":"Walking";
}

glm::dvec3 Astronaut::Follow(glm::vec3& front,glm::vec3 up,const glm::mat3& frame,
                             double water,double descent,double anchorRadiusAu){
    upAxis=up;
    float elevation=float((anchorRadiusAu-datumAu)*Astronomy::metresPerAu+descent-Astronomy::observerLengthMetres*.5);
    float targetHeight=glm::mix(cameraHeight-elevation+.11f,.055f-float(depth),swim);
    float bob=glm::mix(physics.Height()-cameraHeight-.11f,.045f*std::sin(phase),swim);
    float divePitch=glm::smoothstep(.1f,1.2f,float(depth))*.29f+.24f*vertical;
    pose=physics.Bones(swim,phase,effort,divePitch);
    const auto axes=glm::mat4(frame*basis);
    glm::vec3 offset;
    if(firstPerson){
        // Use the rig's eye point even when the torso pitches into a swim.
        // Retain the player's aim instead of inheriting the head's roll.
        offset=up*bob+glm::vec3(axes*pose[AstronautMesh::Head]*glm::vec4(0,1.75f,.1f,1));
    }else{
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
        front=-glm::normalize(offset);
    }
    root=glm::translate(glm::mat4(1),-offset+up*bob)*axes;
    return glm::dvec3(offset)+glm::dvec3(up)*(targetHeight+descent-Astronomy::observerLengthMetres*.5);
}

bool Astronaut::Upload(){
    program=compileShaderProgram(R"(#version 330 core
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
})",R"(#version 330 core
in vec3 relativeMetres,N,tint,restPosition;
flat in float finish;
uniform vec3 light,radial;
uniform float enginePower;
uniform mat4 bone;
uniform sampler2D wovenNormal;
out vec4 color;

// Project in bind space so the cloth pattern stays attached to the
// individual limbs. Blend surface gradients instead of three unit normals.
vec3 fabricNormal(vec3 n,out float visibility){
    vec3 p=restPosition*5.0;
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
    return normalize(n+1.1*(g-n*dot(n,g)));
}
void main(){
    vec3 v=normalize(-relativeMetres),localNormal=normalize(N);
    if(dot(mat3(bone)*localNormal,v)<0.0)localNormal=-localNormal;
    float visibility=1.;
    if(finish>3.5 && finish<4.5)localNormal=fabricNormal(localNormal,visibility);
    vec3 n=normalize(mat3(bone)*localNormal);
    float sun=smoothstep(-.10,.13,dot(radial,light));
    float sky=.5+.5*dot(n,radial);
    float diffuse=max(0.,dot(n,light))*sun;
    float rim=pow(1.-clamp(dot(n,v),0.,1.),4.);
    float gloss=max(dot(reflect(-light,n),v),0.);
    vec3 c=tint*(vec3(.024,.034,.049)*(.6+sky)+sun*mix(vec3(.095,.074,.059),vec3(.3,.38,.5),sky)
        +vec3(1.02,.94,.83)*diffuse);
    c+=vec3(.48,.65,.86)*rim*(.046+.16*sun);
    if(finish>.5 && finish<1.5){
        vec3 ray=reflect(-v,n);
        // A directional sky/ground approximation for the curved visor.
        // The horizon and the tight solar reflection follow the viewer.
        float elevation=clamp(dot(ray,radial),-1.,1.);
        float haze=exp(-abs(elevation)*6.);
        vec3 ground=vec3(.12,.095,.077)+vec3(.23,.19,.13)*haze;
        vec3 skyLight=mix(vec3(1.35,1.24,1.12),vec3(.23,.42,.78),sqrt(max(0.,elevation)));
        vec3 environment=mix(ground,skyLight,smoothstep(-.034,.04,elevation));
        vec3 coating=mix(tint*1.65,vec3(.94,.95,1.),rim);
        c=coating*(vec3(.024,.029,.04)+sun*environment);
        c+=sun*vec3(1.,.85,.59)*(.32*pow(gloss,14.)+3.*pow(gloss,180.));
        c+=vec3(.15,.18,.23)*rim*(.08+sun);
    }else if(finish>5.5){
        float strip=exp(-3.*abs(restPosition.y-1.21))+.46*exp(-4.*abs(restPosition.y+.94));
        float bay=pow(.5+.5*cos((restPosition.z+4.13)*4.833),2.);
        c=tint*(vec3(.22,.31,.42)+.24*sky+diffuse*.18+(.38+.6*bay)*strip);
        c+=vec3(.24,.66,.96)*(.067*rim+strip*(.019+.057*bay));
    }else if(finish>4.5){
        float radius=length(vec2(abs(restPosition.x)-2.52,restPosition.y-.03));
        c=tint*(.08+enginePower*1.55)+vec3(.74,.94,1.)*enginePower*exp(-radius*radius*11.)*5.;
    }else if(finish>3.5){
        float sheen=pow(1.-clamp(dot(n,v),0.,1.),3.);
        c=(c+tint*sun*(.065*sheen+.026*pow(gloss,9.)))*visibility;
    }else if(finish>2.5)c=2.0*tint;
    else c+=sun*pow(gloss,finish>1.5?66.:22.)*(finish>1.5?.57:.055);
    color=vec4(c,0);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
})");
    int linked=0;
    if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked){Release();return false;}
    weaveMap=CreateWeaveMap();
    const auto mesh=AstronautMesh::Build();
    using Vertex=AstronautMesh::Vertex;
    // The DX12 scene bridge draws array ranges. Expand once, never per frame.
    std::vector<Vertex> batch;
    batch.reserve(mesh.indices.size());
    for(int j=0;j<AstronautMesh::JointCount;++j){
        for(unsigned i:mesh.indices)if(int(mesh.vertices[i].joint)==j)batch.push_back(mesh.vertices[i]);
        starts[j+1]=static_cast<int>(batch.size());
    }
    if(batch.empty() || batch.size()!=mesh.indices.size()){Release();return false;}
    ExplorerMesh::Append(batch,doors,ramp);
    shipEnd=int(batch.size());
    glGenVertexArrays(1,&vao);glBindVertexArray(vao);
    glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBufferData(GL_ARRAY_BUFFER,batch.size()*sizeof(Vertex),batch.data(),GL_STATIC_DRAW);
    const size_t offsets[]={offsetof(Vertex,position),offsetof(Vertex,normal),offsetof(Vertex,color),offsetof(Vertex,material)};
    for(unsigned i=0;i<4;++i){
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,i==3?1:3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsets[i]));
    }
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
    target.mode=Multiplayer::Pose::Suit;
}

void Astronaut::AddVisitor(const Multiplayer::Pose& visitor,glm::vec3 relative,bool self){
    if(visitor.mode!=Multiplayer::Pose::Suit && visitor.mode!=Multiplayer::Pose::Ship)return;
    if(!program && !Upload())return;
    auto transform=glm::translate(glm::mat4(1),relative)*glm::mat4(visitor.axes);
    if(visitor.mode==Multiplayer::Pose::Ship){
        ships.push_back({transform,visitor.radial,visitor.throttle,visitor.hatch,visitor.rampFoot});
        if(!self && visitor.walking)visitors.push_back({glm::translate(transform,visitor.crew),visitor.bones});
    }
    else visitors.push_back({transform,visitor.bones});
}

bool Astronaut::ShipFootprint(glm::vec3 delta,float radius)const{
    for(const auto& ship:ships){
        auto p=glm::transpose(glm::mat3(ship.transform))*(delta-glm::vec3(ship.transform[3]));
        if(std::abs(p.y)<3+radius && std::abs(p.x)<1.65f+radius &&
           p.z>ExplorerCabin::edge-radius && p.z<3+radius)return true;
    }
    return false;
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
    const auto draw=[&](int j,const glm::mat4& pose){
        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(pose));
        glDrawArrays(GL_TRIANGLES,starts[j],starts[j+1]-starts[j]);
    };
    if(active)for(int j=0;j<AstronautMesh::JointCount;++j){
        if(firstPerson && j==AstronautMesh::Head)continue;
        draw(j,root*pose[j]);
    }
    for(const auto& guest:visitors){
        glUniform3fv(glGetUniformLocation(program,"radial"),1,glm::value_ptr(guest.transform[1]));
        for(int j=0;j<AstronautMesh::JointCount;++j)draw(j,guest.transform*guest.joints[j]);
    }
    for(const auto& ship:ships){
        glUniform3fv(glGetUniformLocation(program,"radial"),1,glm::value_ptr(ship.radial));
        glUniform1f(glGetUniformLocation(program,"enginePower"),ship.throttle);
        auto part=[&](const glm::mat4& m,int start,int end){
            glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(m));
            glDrawArrays(GL_TRIANGLES,start,end-start);
        };
        part(ship.transform,starts.back(),doors);
        int mid=(doors+ramp)/2;
        float gap=.99f*ship.hatch;
        part(glm::translate(ship.transform,{-gap,0,0}),doors,mid);
        part(glm::translate(ship.transform,{gap,0,0}),mid,ramp);
        if(ship.hatch>.001f){
            auto slope=glm::mat4(1);
            slope[2][1]=(ExplorerCabin::deck-ship.rampFoot)*ship.hatch/6.f;
            slope[2][2]=ship.hatch;
            part(glm::translate(ship.transform,{0,ExplorerCabin::deck,ExplorerCabin::sill})*slope,ramp,shipEnd);
        }
    }
    glBindTexture(GL_TEXTURE_2D,previous);
    glActiveTexture(unit);
    glBindVertexArray(0);
    if(blend)glEnable(GL_BLEND);
    if(cull)glEnable(GL_CULL_FACE);
    if(!test)glDisable(GL_DEPTH_TEST);
}

void Astronaut::Release(){
    if(weaveMap)glDeleteTextures(1,&weaveMap);
    if(vao)glDeleteVertexArrays(1,&vao);
    if(vbo)glDeleteBuffers(1,&vbo);
    if(program)glDeleteProgram(program);
    vao=vbo=program=weaveMap=0;active=false;
}
