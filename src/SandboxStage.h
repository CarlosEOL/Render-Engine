#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>

unsigned int compileShaderProgram(const char*,const char*);

struct SandboxStage {
    // Draw first into the cleared HDR target. The VP has a rotation-only
    // view in AU, while the eye, floor and contact points are world metres.
    void Draw(const glm::mat4& vp,glm::vec3 eye,glm::vec3 light,float scale,
              float floorY,float distanceTravelled,int count,const glm::vec3* feet){
        if(!program)Initialize();
        scale=std::max(.01f,scale);
        count=feet?std::clamp(count,0,4):0;
        const float metreStep=std::pow(10.f,std::floor(std::log10(std::max(1.f,scale))));
        const glm::mat4 inverseVP(glm::inverse(glm::dmat4(vp)));
        glUseProgram(program);
        glUniformMatrix4fv(uniforms.inverseVP,1,GL_FALSE,glm::value_ptr(inverseVP));
        glUniform3fv(uniforms.eye,1,glm::value_ptr(eye));
        glUniform3fv(uniforms.light,1,glm::value_ptr(light));
        glUniform4f(uniforms.stage,scale,floorY,metreStep,std::fmod(distanceTravelled,5.f*metreStep));
        glUniform1i(uniforms.count,count);
        if(count)glUniform3fv(uniforms.feet,count,glm::value_ptr(feet[0]));

        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LEQUAL); // The backdrop is exactly at the clear depth.
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES,0,3);
        glBindVertexArray(0);
        glDepthFunc(GL_LESS);
    }

    void Release(){
        if(vao)glDeleteVertexArrays(1,&vao);
        if(program)glDeleteProgram(program);
        vao=program=0;
    }

private:
    unsigned program=0,vao=0;
    struct Locations {int inverseVP,eye,light,stage,count,feet;} uniforms{};

    void Initialize(){
        const char* vertex=R"(#version 330 core
uniform mat4 inverseViewProjection;
out vec2 screenPosition;
out vec3 viewRay;
void main(){
    vec2 corner=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
    screenPosition=corner*2.0-1.0;
    viewRay=(inverseViewProjection*vec4(screenPosition,0.0,1.0)).xyz;
    gl_Position=vec4(screenPosition,0.0,1.0);
})";
        const char* fragment=R"(#version 330 core
in vec2 screenPosition;
in vec3 viewRay;
uniform vec3 eye,light;
uniform vec4 stage; // Subject scale, floor Y, grid spacing and belt displacement.
uniform int contactCount;
uniform vec3 contacts[4];
out vec4 result;

float gridLines(vec2 cells,vec2 footprint){
    vec2 edge=abs(fract(cells+.5)-.5)/max(footprint,vec2(.00001));
    vec2 lines=(1.0-smoothstep(vec2(.08),vec2(1.04),edge))*
               (1.0-smoothstep(vec2(.14),vec2(.48),footprint));
    return max(lines.x,lines.y);
}

void main(){
    vec2 uv=screenPosition;
    float vignette=1.0-.32*smoothstep(.2,2.0,dot(uv,uv));
    vec2 halo=(uv-vec2(-.08,-.08))*vec2(1.35,1.05);
    vec3 wall=mix(vec3(.046,.071,.102),vec3(.010,.017,.029),smoothstep(-.5,1.0,uv.y));
    wall+=vec3(.037,.058,.078)*exp(-1.65*dot(halo,halo));

    vec3 ray=normalize(viewRay);
    float height=eye.y-stage.y;
    float travel=max(0.0,height)/max(-ray.y,.00001);
    vec2 position=eye.xz+ray.xz*travel;
    vec2 cells=(position+vec2(0.0,stage.w))/stage.z;
    vec2 footprint=fwidth(cells);
    gl_FragDepth=1.0;
    if(height>0.0 && ray.y<-.00001){
        vec2 p=position/stage.x;
        float radius=length(p);
        float grid=gridLines(cells,footprint)+.65*gridLines(.2*cells,.2*footprint);
        float daylight=clamp(light.y,0.0,1.0);
        vec2 spot=p-.48*light.xz;
        vec3 slate=vec3(.027,.041,.059)+vec3(.054,.068,.082)*
                   (.48+.52*daylight)*exp(-.32*dot(spot,spot));
        slate+=vec3(.017,.026,.035)*grid*(1.0-smoothstep(1.5,6.0,radius));

        // A broad penumbra opposite the key and tighter contacts that
        // soften and recede as each foot lifts off the stage.
        vec2 shade=(p+.31*light.xz)*vec2(1.85,1.45);
        float visibility=1.0-(.22+.19*daylight)*exp(-dot(shade,shade));
        for(int i=0;i<contactCount;++i){
            float lift=max(0.0,contacts[i].y-stage.y)/stage.x;
            vec2 delta=(position-contacts[i].xz)/stage.x+.5*lift*light.xz;
            vec2 d=delta/(vec2(.115,.188)+.55*lift);
            visibility*=1.0-.73*exp(-dot(d,d)-5.0*lift);
        }
        wall=mix(slate*visibility,wall,smoothstep(2.4,8.0,radius));
        // Match the logarithmic radial depth written by Astronaut::Draw.
        gl_FragDepth=log2(1.0+travel*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
    }
    result=vec4(wall*vignette,0.0);
})";
        program=compileShaderProgram(vertex,fragment);
        GLint linked=0;
        if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked){
            Release();
            throw std::runtime_error("Sandbox stage shader failed to link");
        }
        const auto location=[&](const char* name){return glGetUniformLocation(program,name);};
        uniforms={location("inverseViewProjection"),location("eye"),location("light"),
                  location("stage"),location("contactCount"),location("contacts")};
        glGenVertexArrays(1,&vao);
    }
};
