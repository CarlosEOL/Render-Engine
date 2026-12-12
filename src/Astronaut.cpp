#include "Astronaut.h"
#include "AstronautMesh.h"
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
    // Keep the view above solid ground and clear of the surface during a dive.
    const auto horizontal=Tangent(front,up);
    float rise=glm::clamp(-glm::dot(front,up)*range,-.95f*range,.95f*range);
    if(swim>.9f){
        float surfaceView=std::max(rise,1.10f);
        float submerged=std::min(rise,float(-.45-targetHeight));
        rise=glm::mix(surfaceView,submerged,glm::smoothstep(.45f,1.2f,float(depth)));
    }
    rise=std::max(rise,.32f-float(water)-targetHeight);
    const glm::vec3 offset=up*rise-horizontal*std::sqrt(std::max(.02f,range*range-rise*rise));
    front=-glm::normalize(offset);
    float bob=glm::mix(physics.Height()-cameraHeight-.11f,.045f*std::sin(phase),swim);
    root=glm::translate(glm::mat4(1),-offset+up*bob)*glm::mat4(frame*basis);
    float divePitch=glm::smoothstep(.1f,1.2f,float(depth))*.29f+.24f*vertical;
    pose=physics.Bones(swim,phase,effort,divePitch);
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
out vec3 relativeMetres,N,tint;
flat out float finish;
void main(){
    relativeMetres=(bone*vec4(position,1)).xyz;
    N=mat3(bone)*normal;
    tint=albedo;
    finish=surface;
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1);
})",R"(#version 330 core
in vec3 relativeMetres,N,tint;
flat in float finish;
uniform vec3 light,radial;
out vec4 color;
void main(){
    vec3 v=normalize(-relativeMetres),n=normalize(N);
    if(dot(n,v)<0.0)n=-n;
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
        float horizon=smoothstep(-.09,.08,dot(ray,radial));
        c=tint*(.05+sun*(.21+.56*horizon))+vec3(1,.84,.53)*(rim*.42+sun*pow(gloss,180.)*3.);
    }else if(finish>2.5)c=2.0*tint;
    else c+=sun*pow(gloss,finish>1.5?66.:22.)*(finish>1.5?.57:.055);
    color=vec4(c,0);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
})");
    int linked=0;
    if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked){Release();return false;}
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
    const auto soles=player && player->swim<.5f?player->Soles():std::array<glm::vec3,2>{};
    glUniform3fv(glGetUniformLocation(shader,"explorerBootA"),1,glm::value_ptr(soles[0]));
    glUniform3fv(glGetUniformLocation(shader,"explorerBootB"),1,glm::value_ptr(soles[1]));
}

void Astronaut::Draw(const glm::mat4& vp,glm::vec3 light) const {
    if(!active || !program)return;
    const bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE),test=glIsEnabled(GL_DEPTH_TEST);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);
    glUseProgram(program);glBindVertexArray(vao);
    glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(vp));
    glUniform3fv(glGetUniformLocation(program,"light"),1,glm::value_ptr(light));
    glUniform3fv(glGetUniformLocation(program,"radial"),1,glm::value_ptr(upAxis));
    const auto location=glGetUniformLocation(program,"bone");
    const auto draw=[&](int j,const glm::mat4& pose){
        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(pose));
        glDrawArrays(GL_TRIANGLES,starts[j],starts[j+1]-starts[j]);
    };
    for(int j=0;j<AstronautMesh::JointCount;++j)draw(j,root*pose[j]);
    glBindVertexArray(0);
    if(blend)glEnable(GL_BLEND);
    if(cull)glEnable(GL_CULL_FACE);
    if(!test)glDisable(GL_DEPTH_TEST);
}

void Astronaut::Release(){
    if(vao)glDeleteVertexArrays(1,&vao);
    if(vbo)glDeleteBuffers(1,&vbo);
    if(program)glDeleteProgram(program);
    vao=vbo=program=0;active=false;
}
