#pragma once
#include "ExplorerNozzles.h"
#include "FlightWake.h"
#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <array>
#include <cmath>

unsigned int compileShaderProgram(const char*,const char*);

// A train of overlapping emissive parcels samples the jet volume. Smaller
// parcels break away into the shear layer. The GPU advances both streams,
// with separate phases per engine and no per-frame particle buffer uploads.
class ExplorerExhaust {
    unsigned program=0,vao=0,buffer=0;
    mutable FlightWake wake;
    static constexpr int slices=40,eddies=48;
public:
    // Both contributions must use the same near plane, parcel ages and LOD.
    struct View {
        glm::mat4 viewProjection;
        float focalPixels=0;
        double time=0;
    };
    enum class Pass { Complete, BeforeAir, AfterAir };

    bool Prepare(){
        if(!wake.Prepare())return false;
        program=compileShaderProgram(R"(#version 330 core
layout(location=0) in vec4 parcel;
uniform mat4 viewProjection;
uniform vec3 nozzle,axis;
uniform vec4 flow; // exit radius, visible length, power, ambient pressure
uniform vec4 timing; // elapsed time, stream seed, axial sample count, eddy count
uniform vec4 ground; // surface normal and height of exit above local tangent plane
out vec3 relativeMetres,emission;
out vec2 uv;
out float clearance;
void main(){
    float pressure=flow.w, radius=flow.x, seed=timing.y;
    bool wisp=parcel.w>0.;
    float count=wisp?timing.w:timing.z;
    float angle=parcel.z*2.399963+seed;
    float velocity=wisp?1.65+.36*sin(angle*6.):3.0;
    float age=fract((parcel.z+.5)/count+timing.x*velocity+seed);
    float distanceM=flow.y*age;
    float z=distanceM/radius;
    // Lower ambient pressure lets the jet expand freely. Inside dense
    // atmosphere the compressions stay anchored while the gas flows past.
    float spread=mix(.226,.072,pressure);
    float wave=cos(2.12*z+.018*z*z);
    float cells=pressure*exp(-.105*z);
    float width=radius*(.95+spread*z-.25*cells*wave);
    float swirl=seed+z*1.9-timing.x*36.;
    vec3 u=normalize(cross(axis,abs(axis.y)<.91?vec3(0,1,0):vec3(1,0,0)));
    vec3 v=cross(axis,u);
    vec3 lateral=(u*sin(swirl)+v*cos(swirl*.83+seed))*(.064+.056*pressure)*age;
    if(wisp)lateral+=(u*cos(angle)+v*sin(angle))*(.62+.16*sin(3.*angle)+.14*age);
    vec3 centre=nozzle+axis*distanceM+lateral*width;
    vec3 sight=centre/max(length(centre),.0001);
    vec3 across=cross(axis,sight);
    float projected=length(across);
    across=projected<.001?u:across/projected;
    vec3 along=cross(sight,across);
    float size=wisp?width*(.19+.22*age):width*1.24;
    float stretch=wisp?1.+2.2*projected:1.;
    uv=parcel.xy;
    relativeMetres=centre+size*(across*uv.x+along*uv.y*stretch);
    clearance=ground.w+dot(relativeMetres-nozzle,ground.xyz);
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1.);

    float dilution=radius/max(width,.01);
    float envelope=(1.-smoothstep(.38,1.,age))*exp(-1.78*age);
    float pulses=.93+.07*sin(27.*age-32.*timing.x+seed);
    float heat=clamp(exp(-.28*z)+cells*.38*max(wave,0.),0.,1.);
    vec3 cold=mix(vec3(.22,.35,1.),vec3(.42,.39,1.),pressure);
    vec3 tint=mix(cold,vec3(.53,.88,1.),exp(-.135*z));
    tint=mix(tint,vec3(1.,.977,.91),heat*heat);
    float strength=flow.z*envelope*pulses*dilution*dilution;
    if(wisp){
        strength*=.36*smoothstep(0.,.17,age)*(.72+.28*sin(angle*8.));
        tint=mix(cold,vec3(.82,.54,.31),pressure*.45);
    }else{
        strength*=1.+.54*cells*wave;
    }
    // Scale by the integration interval so lower powers shorten the
    // column without stacking the same energy into a smaller volume.
    emission=tint*(strength*flow.y/(radius*count));
})",R"(#version 330 core
in vec3 relativeMetres,emission;
in vec2 uv;
in float clearance;
layout(location=0) out vec4 color;
void main(){
    float r2=dot(uv,uv);
    if(r2>=1. || clearance<=0.)discard;
    float column=exp(-4.6*r2)*(1.-smoothstep(.68,1.,r2));
    color=vec4(emission*(column*smoothstep(0.,.085,clearance)),0.);
    gl_FragDepth=log2(1.+length(relativeMetres)*(1e12/149597870700.0))/log2(1.+20000.*1e12);
})");
        int linked=0;
        if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked){Release();return false;}
        std::array<glm::vec4,(slices+eddies)*6> vertices;
        const glm::vec2 quad[]={{-1,-1},{1,-1},{1,1},{1,1},{-1,1},{-1,-1}};
        for(int i=0;i<slices+eddies;++i)
            for(int j=0;j<6;++j)
                vertices[6*i+j]={quad[j],float(i<slices?i:i-slices),float(i>=slices)};
        glGenVertexArrays(1,&vao);glBindVertexArray(vao);
        glGenBuffers(1,&buffer);glBindBuffer(GL_ARRAY_BUFFER,buffer);
        glBufferData(GL_ARRAY_BUFFER,sizeof(vertices),vertices.data(),GL_STATIC_DRAW);
        glVertexAttribPointer(0,4,GL_FLOAT,GL_FALSE,sizeof(glm::vec4),nullptr);
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
        return true;
    }
    template<class Ships>
    void Draw(const Ships& ships,const View& view,Pass pass)const{
        if(!program || view.focalPixels<=0)return;
        // Transparent jets leave the opaque depth behind them untouched. Near
        // the camera that depth can belong to a planet thousands of km away.
        // Keep local jets in front of its air. Ease distant jets back into the
        // weather pass over 200-800 m in dense air, farther in thin air.
        const auto contribution=[pass](const auto& ship){
            if(pass==Pass::Complete)return 1.f;
            const glm::vec3 offset(ship.transform[3]);
            const float range=std::sqrt(glm::dot(offset,offset)*glm::clamp(ship.density,0.f,1.f));
            const float distant=glm::smoothstep(200.f,800.f,range);
            return pass==Pass::BeforeAir?distant:1.f-distant;
        };
        const bool trails=wake.Queue(ships,view,contribution);
        const auto first=std::find_if(ships.begin(),ships.end(),[&](const auto& ship){
            return ship.throttle>.001f && contribution(ship)>0;
        });
        if(first==ships.end() && !trails)return;
        const bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE),test=glIsEnabled(GL_DEPTH_TEST);
        GLint src,dst,srcA,dstA,previousProgram,previousVao,previousBuffer=0;
        if(trails)glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&previousBuffer);
        GLboolean depth;
        glGetIntegerv(GL_CURRENT_PROGRAM,&previousProgram);glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&previousVao);
        glGetIntegerv(GL_BLEND_SRC_RGB,&src);glGetIntegerv(GL_BLEND_DST_RGB,&dst);
        glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcA);glGetIntegerv(GL_BLEND_DST_ALPHA,&dstA);
        glGetBooleanv(GL_DEPTH_WRITEMASK,&depth);
        glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);glEnable(GL_BLEND);glBlendFuncSeparate(GL_ONE,GL_ONE,GL_ZERO,GL_ONE);
        glUseProgram(program);glBindVertexArray(vao);
        const float particleTime=float(std::fmod(view.time,2048.));
        const auto uniform=[&](const char* name){return glGetUniformLocation(program,name);};
        glUniformMatrix4fv(uniform("viewProjection"),1,GL_FALSE,glm::value_ptr(view.viewProjection));
        const auto nozzle=uniform("nozzle"),axis=uniform("axis"),flow=uniform("flow"),
                   timing=uniform("timing"),ground=uniform("ground");
        for(auto it=first;it!=ships.end();++it){
            const auto& ship=*it;
            if(ship.throttle<=.001f)continue;
            const float weight=contribution(ship);
            if(weight<=0)continue;
            const glm::vec3 origin(ship.transform[3]);
            const glm::mat3 frame(ship.transform);
            const float pressure=std::sqrt(glm::clamp(ship.density,0.f,1.f));
            auto jets=[&](const auto& bank){
                for(const auto& jet:bank){
                    const float power=glm::clamp(-glm::dot(ship.thrust,jet.direction)*ship.throttle,0.f,1.f);
                    if(power<.001f)continue;
                    const auto outlet=ExplorerNozzles::ShipOutlet(jet,ship.variant);
                    const auto exit=frame*outlet,centre=origin+exit,direction=frame*jet.direction;
                    // The bridge and the near engine can be over 60 m apart.
                    // Select detail at the exit plane, even from inside a bay.
                    const float pixels=view.focalPixels/std::max(.1f,glm::length(centre));
                    if(jet.radius*pixels<.35f)continue;
                    const float height=ship.groundDistance+glm::dot(exit,ship.radial);
                    const float length=jet.radius*(4.f+15.f*std::sqrt(power));
                    const float seed=glm::dot(jet.outlet,glm::vec3(.473f,.721f,.151f));
                    glUniform3fv(nozzle,1,glm::value_ptr(centre));
                    glUniform3fv(axis,1,glm::value_ptr(direction));
                    glUniform4f(ground,ship.radial.x,ship.radial.y,ship.radial.z,height);
                    // Split only radiance, never jet length or particle motion.
                    const bool slot=ship.variant==Multiplayer::MeridianHull && jet.direction==ExplorerNozzles::direction;
                    glUniform4f(flow,jet.radius,length,(slot?2.15f:1.f)*power*weight,pressure);
                    glUniform4f(timing,particleTime,seed,slices,eddies);
                    glDrawArrays(GL_TRIANGLES,0,6*(slices+(jet.radius*pixels>4.f?eddies:0)));
                }
            };
            if(ship.carrier){
                if(ship.variant==Multiplayer::MeridianHull)jets(ExplorerNozzles::meridianJets);
                else jets(ExplorerNozzles::carrierJets);
                if(ship.variant==Multiplayer::HalcyonHull)jets(ExplorerNozzles::halcyonJets);
                if(ship.variant==Multiplayer::SolsticeHull)jets(ExplorerNozzles::solsticeJets);
                continue;
            }
            jets(ExplorerNozzles::mainJets);jets(ExplorerNozzles::liftJets);
            if(ship.variant==Multiplayer::KiteHull)jets(ExplorerNozzles::kiteLift);
            if(ship.variant==Multiplayer::IbexHull)jets(ExplorerNozzles::ibexLift);
            if(ship.variant==Multiplayer::VigilHull)jets(ExplorerNozzles::vigilDrives);
            jets(ExplorerNozzles::brakeJets);jets(ExplorerNozzles::topJets);
            jets(ship.variant==Multiplayer::ShrikeHull?ExplorerNozzles::shrikeSideJets:
                 ship.variant==Multiplayer::KiteHull?ExplorerNozzles::kiteSideJets:
                 ship.variant==Multiplayer::IbexHull?ExplorerNozzles::ibexSideJets:
                 ship.variant==Multiplayer::VigilHull?ExplorerNozzles::vigilSideJets:
                 ship.variant==Multiplayer::KingfisherHull?ExplorerNozzles::kingfisherSideJets:
                 ship.variant==Multiplayer::NacreHull?ExplorerNozzles::nacreSideJets:ExplorerNozzles::sideJets);
        }
        if(trails){
            wake.Draw(view.viewProjection);
            glBindBuffer(GL_ARRAY_BUFFER,previousBuffer);
        }
        glBindVertexArray(previousVao);glUseProgram(previousProgram);
        glDepthMask(depth);glBlendFuncSeparate(src,dst,srcA,dstA);
        if(!blend)glDisable(GL_BLEND);
        if(cull)glEnable(GL_CULL_FACE);
        if(!test)glDisable(GL_DEPTH_TEST);
    }
    void Release(){
        wake.Release();
        if(vao)glDeleteVertexArrays(1,&vao);
        if(buffer)glDeleteBuffers(1,&buffer);
        if(program)glDeleteProgram(program);
        program=vao=buffer=0;
    }
};
