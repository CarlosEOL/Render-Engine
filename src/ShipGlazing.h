#pragma once
#include "SurfaceMaterial.h"
#include "ShipProbe.h"
#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <string>
#include <vector>

unsigned int compileShaderProgram(const char*,const char*);

// One optically thin, two-sided pressure window per pane. Draw after the
// opaque scene, so glazing never hides crew or writes into the depth buffer.
struct ShipGlazing {
    struct Pane {
        glm::mat4 transform;
        glm::vec3 up;
        int first,count;
        glm::vec3 center,extent;
        ShipProbe::Site site{};
        glm::vec3 Centre()const{return glm::vec3(transform*glm::vec4(center,1));}
        bool NeedsRefraction(glm::vec4 water)const{
            const auto p=Centre();
            const auto normal=glm::transpose(glm::mat3(transform))*glm::vec3(water);
            return glm::dot(p,p)<150.f*150.f &&
                   glm::dot(p,glm::vec3(water))-glm::dot(glm::abs(normal),extent)<water.w;
        }
    };
    std::vector<Pane> panes;
    ShipProbe::Receiver probe;
    unsigned program=0,background[2]{};
    int width=0,height=0;
    struct Uniforms {int projection,frame,up,light,water,colour,depth,captured;} u{};

    // Optical indices are for visible light. Cabin gas is the reference
    // medium even when the exterior face is beneath the waterline.
    bool Prepare(){
        if(program)return true;
        const char* vertex=R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 albedo;
uniform mat4 viewProjection,frame;
out vec3 pointMetres,outward,tint;
void main(){
    pointMetres=(frame*vec4(position,1.)).xyz;
    outward=mat3(frame)*normal;
    tint=albedo;
    gl_Position=viewProjection*vec4(pointMetres/149597870700.,1.);
})";
        const auto fragment=std::string("#version 330 core\n")+SurfaceMaterial::GLSL+ShipProbe::glsl+R"(
in vec3 pointMetres,outward,tint;
uniform mat4 viewProjection;
uniform vec3 up,light;
uniform vec4 water; // camera-relative water plane, xyz unit up, w signed eye depth in m
uniform sampler2D sceneColour,sceneDepth;
uniform bool captured;
layout(location=0) out vec4 color;
const float logRange=log2(1.+20000.*1e12);
const float depthScale=1e12/149597870700.;

// Unpolarised dielectric Fresnel. The cosines come from Snell's law
// on the incident and transmitted sides of each interface.
float reflection(float a,float b,float ci,float ct){
    vec2 x=vec2(a,b)*ci,y=vec2(b,a)*ct;
    vec2 r=(x-y)/max(x+y,vec2(1e-6));
    return .5*dot(r,r);
}
vec2 projectPoint(vec3 p){
    vec4 clip=viewProjection*vec4(p,0.);
    return .5+.5*clip.xy/max(clip.w,.001);
}
float depthMetres(vec2 uv){
    return (exp2(textureLod(sceneDepth,uv,0.).r*logRange)-1.)/depthScale;
}
void main(){
    float d=length(pointMetres);
    gl_FragDepth=log2(1.+d*depthScale)/logRange;
    vec3 v=-pointMetres/max(.001,d),n=normalize(outward);
    bool inside=dot(n,v)<0.;
    if(inside)n=-n;
    float ci=clamp(dot(n,v),0.,1.);
    bool wet=dot(water.xyz,pointMetres)<water.w;
    // N-BK7 at the d line. The cabin side stays dry under immersion.
    const float glass=1.5168;
    float exterior=wet?1.333:1.;
    float incidentIOR=inside?1.:exterior,exitIOR=inside?exterior:1.;
    vec3 slab=refract(-v,n,incidentIOR/glass);
    vec3 transmitted=refract(slab,n,glass/exitIOR);
    float cg=clamp(-dot(n,slab),0.,1.);
    float ct=clamp(-dot(n,transmitted),0.,1.);
    float first=reflection(incidentIOR,glass,ci,cg);
    float last=reflection(glass,exitIOR,cg,ct);
    // Sum repeated internal reflections in a parallel plate. A zero
    // transmitted direction represents total internal reflection.
    float transmission=(1.-first)*(1.-last)/max(1e-6,1.-first*last);
    float path=.024/max(cg,.001);
    float attenuation=exp(-path*1.25);
    float throughput=transmission*attenuation;
    float f0=(glass-incidentIOR)/(glass+incidentIOR);
    vec3 ray=reflect(-v,n);
    float sun=smoothstep(-.10,.13,dot(up,light));
    vec3 environment=vec3(.023,.037,.052);
    if(!inside){
        environment=localReflection(pointMetres,ray,up,light,.085);
        if(wet)environment=mix(vec3(.002,.022,.041),vec3(.09,.27,.33),max(0.,dot(ray,up)))*sun;
    }
    vec3 radiance=(1.-transmission)*environment+transmission*(1.-attenuation)*tint;
    if(!inside)radiance+=sun*vec3(1.02,.94,.83)*pbrSpecular(.18,vec3(f0*f0),n,v,light);

    // Parallel faces restore the incident direction in air. Only wet
    // windows need a screen-space lookup. Reject foreground mullions and
    // off-screen samples, falling back to the undistorted scene there.
    if(wet && captured && throughput>.001){
        float travel=max(0.,depthMetres(projectPoint(pointMetres))-d);
        vec3 exitPoint=pointMetres+slab*path;
        vec2 uv=projectPoint(exitPoint+transmitted*min(travel,2000.));
        vec2 edge=min(uv,1.-uv);
        float weight=smoothstep(.002,.035,min(edge.x,edge.y));
        if(weight>0.){
            weight*=smoothstep(.02,.15,depthMetres(uv)-d);
            radiance+=weight*throughput*textureLod(sceneColour,uv,0.).rgb;
            throughput*=1.-weight;
        }
    }
    color=vec4(radiance,1.-throughput); // premultiplied, preserve destination flare mask
})";
        program=compileShaderProgram(vertex,fragment.c_str());
        int linked=0;
        if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked)return false;
        probe.Resolve(program);
        const auto loc=[&](const char* name){return glGetUniformLocation(program,name);};
        u={loc("viewProjection"),loc("frame"),loc("up"),loc("light"),loc("water"),
           loc("sceneColour"),loc("sceneDepth"),loc("captured")};
        return true;
    }

    // Only the local immersed view needs an HDR colour/depth copy. Check
    // the attachment size before a whole-subresource depth copy on DX12.
    bool Capture(int w,int h){
        int target=0,type=0,depth=0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING,&target);
        if(!target || w<=0 || h<=0)return false;
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,&type);
        if(type!=GL_TEXTURE)return false;
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,&depth);
        glBindTexture(GL_TEXTURE_2D,depth);
        int dw=0,dh=0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&dw);
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&dh);
        if(dw!=w || dh!=h)return false;
        if(!background[0])glGenTextures(2,background);
        for(int i=0;i<2;++i){
            glActiveTexture(GL_TEXTURE0+i);
            glBindTexture(GL_TEXTURE_2D,background[i]);
            if(width!=w || height!=h){
                glTexImage2D(GL_TEXTURE_2D,0,i?GL_DEPTH_COMPONENT24:GL_RGBA16F,w,h,0,
                             i?GL_DEPTH_COMPONENT:GL_RGBA,i?GL_UNSIGNED_INT:GL_FLOAT,nullptr);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,i?GL_NEAREST:GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,i?GL_NEAREST:GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            }
            glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,w,h);
        }
        width=w;height=h;
        return true;
    }

    void Draw(const glm::mat4& vp,glm::vec3 light,glm::vec4 water,const int* viewport){
        if(panes.empty())return;
        const auto distance2=[](const Pane& p){const auto x=p.Centre();return glm::dot(x,x);};
        std::sort(panes.begin(),panes.end(),[&](const Pane& a,const Pane& b){return distance2(a)>distance2(b);});
        const bool sample=!viewport[0] && !viewport[1] && glm::dot(glm::vec3(water),glm::vec3(water))>.5f &&
            std::any_of(panes.begin(),panes.end(),[&](const Pane& pane){return pane.NeedsRefraction(water);});
        int saved[2]{};
        if(sample)for(int i=0;i<2;++i){
            glActiveTexture(GL_TEXTURE0+i);
            glGetIntegerv(GL_TEXTURE_BINDING_2D,&saved[i]);
        }
        const bool captured=sample && Capture(viewport[2],viewport[3]);
        glUseProgram(program);
        glUniform1i(probe.map,2);
        glUniform1i(u.colour,0);glUniform1i(u.depth,captured?1:0);
        glUniform1i(u.captured,captured);
        glUniformMatrix4fv(u.projection,1,GL_FALSE,glm::value_ptr(vp));
        glUniform3fv(u.light,1,glm::value_ptr(light));
        glUniform4fv(u.water,1,glm::value_ptr(water));
        glBlendFuncSeparate(GL_ONE,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
        for(const auto& pane:panes){
            probe.Apply(pane.site);
            glUniform3fv(u.up,1,glm::value_ptr(pane.up));
            glUniformMatrix4fv(u.frame,1,GL_FALSE,glm::value_ptr(pane.transform));
            glDrawArrays(GL_TRIANGLES,pane.first,pane.count);
        }
        if(sample)for(int i=1;i>=0;--i){
            glActiveTexture(GL_TEXTURE0+i);
            glBindTexture(GL_TEXTURE_2D,saved[i]);
        }
    }
    void Release(){
        if(background[0])glDeleteTextures(2,background);
        if(program)glDeleteProgram(program);
        *this={};
    }
};
