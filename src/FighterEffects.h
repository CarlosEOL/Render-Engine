#pragma once
#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>
#include <array>
#include <cmath>
#include <vector>

unsigned int compileShaderProgram(const char*,const char*);

// Camera-relative effects in the same metre frame as the flight meshes.
// All quads for a pulse share one draw and one immutable vertex buffer.
class FighterEffects {
    struct Flash {
        glm::vec3 left,right,end;
        float age;
        bool hit;
    };
    std::vector<Flash> flashes;
    unsigned program=0,vao=0,buffer=0;
    static constexpr int sparks=14;
    static constexpr float lifetime=.14f;
public:
    void Clear(){flashes.clear();}
    bool Empty()const{return flashes.empty();}
    void Add(glm::vec3 left,glm::vec3 right,glm::vec3 end,float age,bool hit){
        if(age>=0 && age<lifetime && glm::length(end-left)>.01f && glm::length(end-right)>.01f)
            flashes.push_back({left,right,end,age,hit});
    }
    bool Prepare(){
        if(program)return true;
        program=compileShaderProgram(R"(#version 330 core
layout(location=0) in vec4 corner; // local xy, effect type, index
uniform mat4 viewProjection;
uniform vec3 originA,originB,contactPoint;
uniform vec2 animation; // fraction of lifetime, inverse focal length in pixels
out vec3 relativeMetres;
out vec2 uv;
out float radius;
flat out float effect;
void main(){
    vec3 origin=corner.w<.5?originA:originB;
    vec3 rightAxis=normalize(vec3(viewProjection[0][0],viewProjection[1][0],viewProjection[2][0]));
    vec3 upAxis=normalize(vec3(viewProjection[0][1],viewProjection[1][1],viewProjection[2][1]));
    float age=animation.x;
    effect=corner.z;
    uv=corner.xy;
    if(effect<.5){
        vec3 along=normalize(contactPoint-origin);
        vec3 side=cross(along,origin);
        float sideLength=length(side);
        side=sideLength<.001?rightAxis:side/sideLength;
        float t=.5+.5*uv.y;
        vec3 centre=mix(origin,contactPoint,t);
        // Interpolate offset and radius in metres before dividing in the
        // fragment stage. This keeps a distant glint visible even end-on.
        float pixel=length(centre)*animation.y;
        radius=mix(.32,.13,t)*(1.-.45*age)+6.*pixel;
        uv=vec2(uv.x*radius,t);
        relativeMetres=centre+side*uv.x;
    }else{
        bool hit=effect>1.5;
        vec3 centre=hit?contactPoint:origin;
        float pixel=length(centre)*animation.y;
        radius=hit?1.15+1.3*age+10.*pixel:.78-.33*age+5.*pixel;
        vec2 offset=uv*radius;
        if(effect>2.5){
            // Golden-angle fan of little streaks with staggered travel.
            float angle=corner.w*2.399963;
            vec2 direction=vec2(cos(angle),sin(angle));
            float stride=.43+.57*fract(corner.w*.618034+.17);
            float travel=(.07+age*(2.-age))*stride;
            float streak=.035+.12*stride*(1.-age);
            offset=direction*(travel+uv.y*streak)*(2.8+14.*pixel)
                  +vec2(direction.y,-direction.x)*uv.x*(.034+1.8*pixel);
        }
        // Lift the glint just clear of the co-located surface.
        centre-=centre*(.048/max(.1,length(centre)));
        relativeMetres=centre+rightAxis*offset.x+upAxis*offset.y;
    }
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1.);
})",R"(#version 330 core
in vec3 relativeMetres;
in vec2 uv;
in float radius;
flat in float effect;
uniform vec2 animation;
layout(location=0) out vec4 color;
void main(){
    float age=animation.x;
    vec3 glow;
    if(effect<.5){
        float x=uv.x/max(radius,.001);
        float r2=x*x;
        float crest=uv.y-(1.28*age-.06);
        float surge=exp(-225.*crest*crest);
        vec3 inner=vec3(2.4,6.2,7.5)*exp(-136.*r2);
        vec3 outer=vec3(.018,.54,1.9)*exp(-7.*r2);
        glow=(inner+outer)*(.84+1.6*surge)*(1.-smoothstep(.26,.94,age));
    }else{
        float r2=dot(uv,uv);
        if(r2>=1.)discard;
        if(effect>2.5){
            glow=vec3(5.8,2.2,.34)*exp(-4.*r2)*smoothstep(.0,.12,age);
        }else{
            bool hit=effect>1.5;
            vec3 tint=hit?vec3(1.,.29,.046):vec3(.035,.54,1.);
            float flare=exp(-1100.*uv.y*uv.y-4.8*uv.x*uv.x);
            float rim=length(uv)-(.12+.67*age);
            float ring=hit?.52*exp(-320.*rim*rim):0.;
            glow=tint*(2.3*exp(-6.5*r2)+2.*flare+ring)+vec3(7.)*exp(-56.*r2);
        }
        glow*=1.-smoothstep(.08,1.,age);
    }
    color=vec4(glow,0.);
    gl_FragDepth=log2(1.+length(relativeMetres)*(1e12/149597870700.0))/log2(1.+20000.*1e12);
})");
        int linked=0;
        if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked){Release();return false;}
        std::array<glm::vec4,(5+sparks)*6> vertices;
        const glm::vec2 quad[]={{-1,-1},{1,-1},{1,1},{1,1},{-1,1},{-1,-1}};
        for(int i=0;i<5+sparks;++i){
            // Two ribbons, two wing glints, one contact flash and its fan.
            const int type=i<4?i/2:i==4?2:3;
            const int index=i<4?i%2:i==4?0:i-5;
            for(int j=0;j<6;++j)vertices[6*i+j]={quad[j],float(type),float(index)};
        }
        glGenVertexArrays(1,&vao);glBindVertexArray(vao);
        glGenBuffers(1,&buffer);glBindBuffer(GL_ARRAY_BUFFER,buffer);
        glBufferData(GL_ARRAY_BUFFER,sizeof(vertices),vertices.data(),GL_STATIC_DRAW);
        glVertexAttribPointer(0,4,GL_FLOAT,GL_FALSE,sizeof(glm::vec4),nullptr);
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
        return true;
    }
    void Draw(const glm::mat4& vp,float focalPixels)const{
        if(!program || Empty() || !(focalPixels>0))return;
        GLint src,dst,srcA,dstA,prevProgram,prevVao;
        GLboolean write;
        const bool blend=glIsEnabled(GL_BLEND),test=glIsEnabled(GL_DEPTH_TEST),cull=glIsEnabled(GL_CULL_FACE);
        glGetIntegerv(GL_CURRENT_PROGRAM,&prevProgram);glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&prevVao);
        glGetIntegerv(GL_BLEND_SRC_RGB,&src);glGetIntegerv(GL_BLEND_DST_RGB,&dst);
        glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcA);glGetIntegerv(GL_BLEND_DST_ALPHA,&dstA);
        glGetBooleanv(GL_DEPTH_WRITEMASK,&write);
        glEnable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);glBlendFuncSeparate(GL_ONE,GL_ONE,GL_ZERO,GL_ONE);
        glUseProgram(program);glBindVertexArray(vao);
        const auto uniform=[&](const char* name){return glGetUniformLocation(program,name);};
        glUniformMatrix4fv(uniform("viewProjection"),1,GL_FALSE,glm::value_ptr(vp));
        const auto left=uniform("originA"),right=uniform("originB"),end=uniform("contactPoint"),time=uniform("animation");
        for(const auto& pulse:flashes){
            glUniform3fv(left,1,glm::value_ptr(pulse.left));
            glUniform3fv(right,1,glm::value_ptr(pulse.right));
            glUniform3fv(end,1,glm::value_ptr(pulse.end));
            glUniform2f(time,pulse.age/lifetime,1.f/focalPixels);
            glDrawArrays(GL_TRIANGLES,0,6*(pulse.hit?5+sparks:4));
        }
        glBindVertexArray(prevVao);glUseProgram(prevProgram);
        glBlendFuncSeparate(src,dst,srcA,dstA);glDepthMask(write);
        if(!blend)glDisable(GL_BLEND);
        if(!test)glDisable(GL_DEPTH_TEST);
        if(cull)glEnable(GL_CULL_FACE);
    }
    void Release(){
        Clear();
        if(vao)glDeleteVertexArrays(1,&vao);
        if(buffer)glDeleteBuffers(1,&buffer);
        if(program)glDeleteProgram(program);
        program=vao=buffer=0;
    }
};
