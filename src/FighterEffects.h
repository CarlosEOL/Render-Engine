#pragma once
#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>
#include <array>
#include <cmath>
#include <vector>

unsigned int compileShaderProgram(const char*,const char*);

// Camera-relative effects in the same metre frame as the flight meshes.
// All quads for an event share one draw and one immutable vertex buffer.
class FighterEffects {
    struct Flash {
        glm::vec3 left,right,end;
        float age;
        bool hit;
    };
    std::vector<Flash> flashes;
    struct Explosion {
        glm::vec3 centre;
        float age,hullRadius;
    };
    std::vector<Explosion> explosions;
    unsigned program=0,vao=0,buffer=0;
    static constexpr int sparks=14;
    static constexpr int gas=12,embers=58,shards=24;
    static constexpr int pulseQuads=5+sparks,burstQuads=1+gas+embers+shards;
    static constexpr float lifetime=.14f;
public:
    static constexpr float explosionLifetime=2.8f;
    void Clear(){flashes.clear();explosions.clear();}
    bool Empty()const{return flashes.empty() && explosions.empty();}
    void AddExplosion(glm::vec3 centre,float ageSeconds,float hullRadius){
        if(ageSeconds>=0 && ageSeconds<explosionLifetime && hullRadius>0)
            explosions.push_back({centre,ageSeconds,hullRadius});
    }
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
uniform float hullRadius;
out vec3 relativeMetres;
out vec2 uv;
out float radius;
flat out float effect;
flat out vec2 variation; // particle phase and illuminated face
void main(){
    vec3 origin=corner.w<.5?originA:originB;
    vec3 rightAxis=normalize(vec3(viewProjection[0][0],viewProjection[1][0],viewProjection[2][0]));
    vec3 upAxis=normalize(vec3(viewProjection[0][1],viewProjection[1][1],viewProjection[2][1]));
    float age=animation.x;
    effect=corner.z;
    uv=corner.xy;
    variation=vec2(0.);
    if(effect>3.5){
        // Stable hull-centred trajectories independent of the observer.
        // Only the hot gas and the width of the trails face the camera.
        float id=corner.w;
        float seed=fract(id*.75487767+.23);
        float angle=id*2.399963;
        float y=2.*fract(id*.56984029+.17)-1.;
        float span=sqrt(max(0.,1.-y*y));
        vec3 axis=vec3(span*cos(angle),y,span*sin(angle));
        vec3 centre=contactPoint;
        float pixel=length(centre)*animation.y;
        variation.x=seed;
        radius=hullRadius;
        if(effect<4.5){
            radius=hullRadius*(1.35+age*6.)+pixel*8.;
            relativeMetres=centre+(rightAxis*uv.x+upAxis*uv.y)*radius;
        }else if(effect<5.5){
            float t=max(0.,age-.08*seed);
            centre+=axis*hullRadius*(.20+2.8*t)*(.55+.7*seed);
            radius=hullRadius*(.31+.26*seed+t*.96)+pixel*1.4;
            relativeMetres=centre+(rightAxis*uv.x+upAxis*uv.y)*radius;
        }else if(effect<6.5){
            centre+=axis*hullRadius*(.18+age*(2.2+5.6*seed));
            vec3 across=cross(axis,centre);
            across=length(across)<.001?rightAxis:normalize(across);
            float halfLength=hullRadius*(.043+.25*seed)*(1.-.8*age);
            relativeMetres=centre+axis*uv.y*halfLength+across*uv.x*(.009*hullRadius+pixel);
        }else{
            // Tumble hull panels around two axes as they coast outward.
            centre+=axis*hullRadius*(.32+age*(1.6+2.3*seed));
            vec3 side=normalize(cross(axis,vec3(0,1,0)));
            float spin=angle+age*(13.+23.*seed);
            vec3 a=cos(spin)*side+sin(spin)*cross(axis,side);
            float tilt=seed*31.+age*(9.+7.*seed);
            vec3 b=sin(tilt)*axis+cos(tilt)*cross(a,axis);
            variation.y=abs(cos(tilt));
            radius=hullRadius*(.027+.06*seed)+.6*pixel;
            relativeMetres=centre+(a*uv.x+b*uv.y*(.32+.37*seed))*radius;
        }
    }else if(effect<.5){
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
flat in vec2 variation;
uniform vec2 animation;
layout(location=0) out vec4 color;
void main(){
    float age=animation.x;
    vec3 glow;
    float opacity=0.;
    if(effect>3.5){
        float seed=variation.x;
        float r2=dot(uv,uv);
        if(effect<6.5 && r2>=1.)discard;
        if(effect<4.5){
            float wave=length(uv)-(.26+.64*(1.-exp(-8.*age)));
            float ring=exp(-1300.*wave*wave)*(1.-smoothstep(.02,.31,age));
            float flare=exp(-860.*uv.y*uv.y-6.*uv.x*uv.x-24.*age);
            glow=vec3(14.,10.,5.)*exp(-15.*r2-16.*age)
                +vec3(3.,1.1,.15)*exp(-5.4*r2-10.*age)
                +vec3(.36,1.,1.9)*(ring+3.2*flare);
            glow*=1.-smoothstep(.23,.42,age);
        }else if(effect<5.5){
            // Rippling, overlapping knots of luminous gas cool to deep red.
            vec2 p=uv*6.+seed*21.;
            p+=sin(p.yx*1.8+age*8.);
            float noise=sin(p.x+age*11.)*cos(p.y-age*7.)+.42*sin(dot(p,vec2(2.8,3.7)));
            float t=age-.08*seed;
            float heat=clamp(1.-r2+noise*.18-1.3*t,0.,1.);
            float density=smoothstep(.0,.05,t)*(1.-smoothstep(.08,.56,t))*(1.-smoothstep(.53,1.,r2));
            glow=vec3(2.3,.15,.012)*heat+vec3(2.,1.3,.21)*heat*heat*heat;
            glow*=density*(.62+seed);
        }else if(effect<6.5){
            float fade=(1.-smoothstep(.28+.38*seed,1.,age))*exp(-4.3*r2);
            glow=mix(vec3(6.2,2.1,.28),vec3(1.,.065,.01),age)*fade;
        }else{
            if(uv.x+.39*uv.y>.79 || uv.y-.32*uv.x>.91)discard;
            float edge=smoothstep(.75,1.,max(abs(uv.x),abs(uv.y)));
            float hot=variation.y*exp(-5.*age)+.34*edge*exp(-3.*age);
            opacity=smoothstep(.02,.11,age)*(1.-smoothstep(.52+.23*seed,1.,age));
            glow=(vec3(.021,.027,.038)+vec3(2.8,.65,.09)*hot)*opacity;
        }
    }else if(effect<.5){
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
    color=vec4(glow,opacity);
    gl_FragDepth=log2(1.+length(relativeMetres)*(1e12/149597870700.0))/log2(1.+20000.*1e12);
})");
        int linked=0;
        if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked){Release();return false;}
        std::array<glm::vec4,(pulseQuads+burstQuads)*6> vertices;
        const glm::vec2 quad[]={{-1,-1},{1,-1},{1,1},{1,1},{-1,1},{-1,-1}};
        for(int i=0;i<pulseQuads;++i){
            // Two ribbons, two wing glints, one contact flash and its fan.
            const int type=i<4?i/2:i==4?2:3;
            const int index=i<4?i%2:i==4?0:i-5;
            for(int j=0;j<6;++j)vertices[6*i+j]={quad[j],float(type),float(index)};
        }
        for(int i=0;i<burstQuads;++i){
            const int type=i==0?4:i<=gas?5:i<=gas+embers?6:7;
            for(int j=0;j<6;++j)vertices[6*(pulseQuads+i)+j]={quad[j],float(type),float(i)};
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
            glDrawArrays(GL_TRIANGLES,0,6*(pulse.hit?pulseQuads:4));
        }
        if(!explosions.empty()){
            // Emissive layers have zero opacity. Only fragments obscure
            // the scene, leaving its depth and material alpha intact.
            glBlendFuncSeparate(GL_ONE,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
            const auto size=uniform("hullRadius");
            for(const auto& burst:explosions){
                const float t=burst.age/explosionLifetime;
                const int skip=t>=.64f?1+gas:t>=.42f?1:0;
                glUniform3fv(end,1,glm::value_ptr(burst.centre));
                glUniform1f(size,burst.hullRadius);
                glUniform2f(time,t,1.f/focalPixels);
                glDrawArrays(GL_TRIANGLES,6*(pulseQuads+skip),6*(burstQuads-skip));
            }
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
