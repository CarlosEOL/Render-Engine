#include "KerrWormhole.h"
#include "WormholePhysics.h"
#include "glad/glad.h"
#include "ScreenPass.h"
#include <glm/gtc/type_ptr.hpp>
#include <string>
#include <algorithm>
#include <cmath>

unsigned int compileShaderProgram(const char*,const char*);

bool KerrWormhole::Initialize() {
    const char* vertex=R"(#version 330 core
out vec2 uv;
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);uv=p;gl_Position=vec4(p*2.0-1.0,0,1);}
)";
    const auto fragment=std::string(R"(#version 330 core
in vec2 uv;out vec4 color;
uniform sampler2D scene,sceneDepth;
uniform samplerCube sky,localSky;
uniform mat4 inverseViewProjection,viewProjection;
uniform mat3 destinationRotation;
uniform vec3 mouth;
uniform float radius;
uniform bool diagnostic;
)" )+WormholePhysics::ApertureShader()+WormholePhysics::RayShaderFunctions()+R"(
bool foreground(vec2 coord,float along){
    float depth=texture(sceneDepth,coord).r;
    if(depth>=.9999999)return false;
    float distance=(exp2(depth*log2(1.0+20000.0*1e12))-1.0)/1e12;
    // The weak-field patch can envelop the observer. Preserve the local
    // hulls and optical images drawn within the 100 km approach volume.
    return distance<max(radius*.1,along-radius*2.5);
}
vec4 localRay(vec3 escaped,float along){
    vec4 projected=viewProjection*vec4(escaped,0);
    vec4 environment=vec4(texture(localSky,escaped).rgb,0);
    if(projected.w<=0.0)return environment;
    vec2 coord=projected.xy/projected.w*.5+.5;
    vec2 edge=min(coord,1.0-coord);
    float margin=min(edge.x,edge.y);
    if(margin<=0.0 || foreground(coord,along))return environment;
    return mix(environment,texture(scene,coord),smoothstep(0.0,.045,margin));
}
void main(){
    vec4 original=texture(scene,uv);color=original;
    vec4 unprojected=inverseViewProjection*vec4(uv*2.0-1.0,1,1);
    // Camera-relative perspective: w can be zero at the far plane when the
    // near/far ratio rounds to an infinite projection. xyz still gives the ray.
    vec3 ray=normalize(unprojected.xyz);
    float along=dot(mouth,ray),impact=length(mouth-ray*along)/radius;
    if(impact>5.0)return;
    float distanceToMouth=length(mouth);
    if(distanceToMouth<radius*1e-6)return;
    vec3 inward=mouth/distanceToMouth;
    float exterior=smoothstep(1.002,1.18,distanceToMouth/radius);
    if(along<=0.0 && (exterior>=1.0 || diagnostic))return;
    if(foreground(uv,along))return;
    // Ease into the same sky used at the passage endpoint. The tangent
    // plane can run across the middle of the view during a grazing exit.
    vec4 opening=original;
    if(exterior<1.0 && !diagnostic){
        opening=mix(original,vec4(texture(sky,destinationRotation*ray).rgb,0),whAperture(ray,inward));
        if(exterior<=0.0 || along<=0.0){color=mix(opening,original,exterior);return;}
    }
    // Ecliptic +Y is the metric's spin axis (+Z).
    vec3 camera=-mouth/radius,dir=ray;
    camera=camera.xzy;dir=dir.xzy;
    vec3 escaped;int side=whTrace(camera,dir,escaped);escaped=escaped.xzy;
    if(diagnostic){color=vec4(side<0?vec3(0,1,0):side>0?vec3(0,0,1):vec3(1,0,1),0);return;}
    vec4 result=vec4(0);
    if(side<0){
        // Shared with camera transport; the return mouth uses its inverse.
        escaped=destinationRotation*escaped;
        result=vec4(texture(sky,escaped).rgb,0);
    }else if(side>0)result=localRay(escaped,along);
    // Compact local metric patch: smoothly match to the host scene, not a
    // hard circular edge. The throat is nonemissive and adds no camera flare.
    float lens=smoothstep(0.0,.5,along/radius)*(1.0-smoothstep(3.5,5.0,impact));
    color=mix(opening,mix(original,result,lens),exterior);
}
)";
    program=compileShaderProgram(vertex,fragment.c_str());
    int linked=0;glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked){Release();return false;}
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(program,name);};
        portalUniform={
            .inverseViewProjection=loc("inverseViewProjection"), .viewProjection=loc("viewProjection"),
            .destinationRotation=loc("destinationRotation"), .mouth=loc("mouth"), .radius=loc("radius"),
            .metricParameters=loc("metricParameters"), .diagnostic=loc("diagnostic"), .scene=loc("scene"),
            .sceneDepth=loc("sceneDepth"), .sky=loc("sky"), .localSky=loc("localSky"),
        };
    }
    glGenVertexArrays(1,&vao);glGenTextures(1,&color);glGenTextures(1,&depth);
    return true;
}

bool KerrWormhole::InView(const glm::mat4& vp,const glm::dvec3& center,double radiusAu,int height) {
    if(radiusAu<=0 || height<=0)return false;
    const auto clip=vp*glm::vec4(glm::vec3(center),1);
    const float verticalScale=glm::length(glm::vec3(vp[0][1],vp[1][1],vp[2][1]));
    const float horizontalScale=glm::length(glm::vec3(vp[0][0],vp[1][0],vp[2][0]));
    if(radiusAu/std::max(radiusAu,glm::length(center))*verticalScale*height<.75)return false;
    // Test the full lens sphere against each side plane. Its center can
    // already be behind the eye while a substantial part remains visible.
    const float reach=static_cast<float>(radiusAu)*5;
    return clip.w>=-reach && std::abs(clip.x)<=clip.w+reach*std::sqrt(1+horizontalScale*horizontalScale)
        && std::abs(clip.y)<=clip.w+reach*std::sqrt(1+verticalScale*verticalScale);
}

void KerrWormhole::Render(const glm::mat4& vp,const glm::dvec3& center,double radiusAu,
                          unsigned int destinationSky,unsigned int localSky,bool reverse) const {
    if(!enabled || !program || !destinationSky || !localSky)return;
    int viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    if(!InView(vp,center,radiusAu,viewport[3]))return;
    // The ray shader leaves every pixel beyond five throat radii unchanged.
    const auto region=ScreenPass::SphereBounds(vp,center,5.*radiusAu,viewport);
    if(region.z<=0 || region.w<=0)return;
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,color);
    if(width!=viewport[2] || height!=viewport[3]){
        width=viewport[2];height=viewport[3];
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,width,height,0,GL_RGBA,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D,depth);
        glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,width,height,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D,color);glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,depth);glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
    glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_CUBE_MAP,destinationSky);
    glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_CUBE_MAP,localSky);
    glUseProgram(program);
    const auto inverse=glm::inverse(vp);const auto mouth=glm::vec3(center);
    glUniformMatrix4fv(portalUniform.inverseViewProjection,1,GL_FALSE,glm::value_ptr(inverse));
    glUniformMatrix4fv(portalUniform.viewProjection,1,GL_FALSE,glm::value_ptr(vp));
    const glm::mat3 rotation(reverse?glm::transpose(WormholePhysics::SaturnToGargantuaRotation()):WormholePhysics::SaturnToGargantuaRotation());
    glUniformMatrix3fv(portalUniform.destinationRotation,1,GL_FALSE,glm::value_ptr(rotation));
    glUniform3fv(portalUniform.mouth,1,glm::value_ptr(mouth));
    glUniform1f(portalUniform.radius,static_cast<float>(radiusAu));
    glUniform2f(portalUniform.metricParameters,static_cast<float>(WormholePhysics::MassLength()),static_cast<float>(WormholePhysics::SpinLength()));
    glUniform1i(portalUniform.diagnostic,diagnostic);
    glUniform1i(portalUniform.scene,0);glUniform1i(portalUniform.sceneDepth,1);glUniform1i(portalUniform.sky,2);
    glUniform1i(portalUniform.localSky,3);
    const bool blending=glIsEnabled(GL_BLEND),testing=glIsEnabled(GL_DEPTH_TEST);
    glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glBindVertexArray(vao);
    ScreenPass::Draw(viewport,region);
    glBindVertexArray(0);if(blending)glEnable(GL_BLEND);if(testing)glEnable(GL_DEPTH_TEST);glActiveTexture(GL_TEXTURE0);
}

void KerrWormhole::Release(){
    if(program)glDeleteProgram(program);if(vao)glDeleteVertexArrays(1,&vao);
    for(auto texture:{color,depth})if(texture)glDeleteTextures(1,&texture);
    program=vao=color=depth=0;width=height=0;
}
