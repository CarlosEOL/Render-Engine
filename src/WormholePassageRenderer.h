#pragma once
#include "WormholePhysics.h"
#include "FtlSky.h"
#include "glad/glad.h"
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <string>

unsigned int compileShaderProgram(const char*,const char*);

// Interior sky only. The camera and the ship stay in the entrance frame
// until the exit, so the far sky needs the same turn as the ship.
class WormholePassageRenderer {
public:
    bool Initialize(){
        const char* vertex=R"(#version 330 core
out vec2 uv;
void main(){
    uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position=vec4(uv*2.0-1.0,0,1);
}
)";
        const auto fragment=std::string(R"(#version 330 core
in vec2 uv;
out vec4 color;
uniform mat4 inverseViewProjection;
uniform mat3 destinationRotation;
uniform vec3 axis,entryInward;
uniform float progress,arcRadius;
uniform samplerCube sourceSky,destinationSky;
)")+WormholePhysics::ApertureShader()+R"(

// A narrow optical neck in a half-turn of the embedding. Approximate the
// ray by a helix, integrating its winding rate 1 + 4 sin²(bend) analytically.
// One evaluation per end, independent of path length and frame rate.
float winding(float bend){
    return 3.0*bend-sin(2.0*bend);
}

// Smooth, direction-locked dust with sharp folds. Working in Cartesian
// coordinates avoids a polar seam when the pilot rolls or looks behind.
float dust(vec3 p){
    float field=0.0;
    float amplitude=.55;
    for(int j=0;j<5;++j){
        field+=amplitude*dot(sin(p),cos(p.yzx));
        p=p.zxy*2.03+vec3(4.5,1.7,7.3)+.42*sin(p.yzx);
        amplitude*=.49;
    }
    return field;
}

void main(){
    const float pi=3.14159265;
    vec3 ray=normalize((inverseViewProjection*vec4(uv*2.0-1.0,1,1)).xyz);
    float mu=clamp(dot(ray,axis),-1.0,1.0);
    vec3 transverse=ray-mu*axis;
    float aperture=length(transverse);
    vec3 spoke=transverse/max(1e-6,aperture);
    float bend=progress*pi;
    // w / throat radius. A grazing chord never goes as deep into the
    // fold as a central one, even at the midpoint of the crossing.
    float depth=arcRadius*sin(bend);
    float inside=smoothstep(0.0,.59,depth);
    // The chord's two contact normals differ for a grazing traversal.
    // Match the exterior at both ends. Deep inside, both skies contribute
    // across the whole view, even when the pilot is looking sideways.
    vec3 exitInward=reflect(entryInward,axis);
    float through=mix(whAperture(ray,entryInward),1.0-whAperture(ray,exitInward),
                      smoothstep(0.0,1.0,progress));
    float across=mix(through,.5+.15*mu,inside);
    // A finite aperture bounds winding for grazing rays. Rays directly
    // along the flight axis always see the corresponding sky straight on.
    float slope=aperture*inversesqrt(.07+.93*mu*mu);
    // Use the full angle so both rays reduce to the unreflected camera
    // ray at the endpoints, including rays behind the flight direction.
    float angle=atan(aperture,mu);
    float nearAngle=pi-angle+inside*winding(bend)*slope;
    float farAngle=angle+inside*winding(pi-bend)*slope;
    float twist=.45*depth*aperture;
    spoke=spoke*cos(twist)+cross(axis,spoke)*sin(twist);
    vec3 nearRay=-axis*cos(nearAngle)+spoke*sin(nearAngle);
    vec3 farRay=axis*cos(farAngle)+spoke*sin(farAngle);
    vec3 sky=mix(texture(sourceSky,nearRay).rgb,
                 texture(destinationSky,destinationRotation*farRay).rgb,across);

    // Light winds around the neck several times. Resolve the folds as
    // wisps of cold starlight and warm dust, softened at subpixel widths.
    float phase=mix(nearAngle,farAngle,across);
    vec3 sheet=spoke*2.8+axis*(.72*phase-2.3*bend);
    float haze=dust(sheet);
    float ribbon=dust(sheet*1.7+vec3(haze*.6));
    float fold=abs(sin(phase+.16*haze+.05*ribbon));
    float width=.04+min(.4,fwidth(fold));
    float caustic=width/(width*width+fold*fold);
    float veils=.02/(.055+abs(haze))+.012/(.04+abs(ribbon));
    float light=inside*smoothstep(.015,.22,aperture);
    vec3 tint=mix(vec3(.36,.64,1.0),vec3(1.0,.68,.39),smoothstep(-.85,.85,ribbon));
    // Limit very bright, repeatedly imaged suns only inside the passage.
    sky/=1.0+.16*inside*max(sky.r,max(sky.g,sky.b));
    float innerFold=abs(sin(phase*2.2+.12*haze+.07*ribbon-.35*bend));
    float filaments=.0012/(.012+innerFold+fwidth(innerFold));
    vec3 scatter=tint*(.009+.1*veils+(.007*caustic+filaments)*(.35+veils));
    color=vec4(sky+scatter*light,0);
}
)";
        program=compileShaderProgram(vertex,fragment.c_str());
        GLint linked=0;
        glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked){Release();return false;}
        transit=compileShaderProgram(FtlSky::vertex,FtlSky::fragment);
        glGetProgramiv(transit,GL_LINK_STATUS,&linked);
        if(!linked){Release();return false;}
        glGenVertexArrays(1,&vao);
        return true;
    }

    void Render(const glm::mat4& vp,const glm::vec3& forward,const glm::vec3& entryInward,const glm::mat3& turn,
                unsigned sourceCube,unsigned destinationCube,float progress,float arcRadius) const {
        if(!program || (!sourceCube && !destinationCube))return;
        GLint active,previousProgram,previousVao,cubes[2];
        glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
        glGetIntegerv(GL_CURRENT_PROGRAM,&previousProgram);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&previousVao);
        for(int unit=0;unit<2;++unit){
            glActiveTexture(GL_TEXTURE0+unit);
            glGetIntegerv(GL_TEXTURE_BINDING_CUBE_MAP,&cubes[unit]);
            const unsigned texture=unit?destinationCube:sourceCube;
            glBindTexture(GL_TEXTURE_CUBE_MAP,texture?texture:(sourceCube?sourceCube:destinationCube));
        }
        const auto inverse=glm::inverse(vp);
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program,"sourceSky"),0);
        glUniform1i(glGetUniformLocation(program,"destinationSky"),1);
        glUniformMatrix4fv(glGetUniformLocation(program,"inverseViewProjection"),1,GL_FALSE,glm::value_ptr(inverse));
        glUniformMatrix3fv(glGetUniformLocation(program,"destinationRotation"),1,GL_FALSE,glm::value_ptr(turn));
        glUniform3fv(glGetUniformLocation(program,"axis"),1,glm::value_ptr(forward));
        glUniform3fv(glGetUniformLocation(program,"entryInward"),1,glm::value_ptr(entryInward));
        glUniform1f(glGetUniformLocation(program,"progress"),glm::clamp(progress,0.f,1.f));
        glUniform1f(glGetUniformLocation(program,"arcRadius"),glm::clamp(arcRadius,0.f,1.f));
        const bool blending=glIsEnabled(GL_BLEND),depth=glIsEnabled(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES,0,3);
        if(depth)glEnable(GL_DEPTH_TEST);
        if(blending)glEnable(GL_BLEND);
        glBindVertexArray(previousVao);
        glUseProgram(previousProgram);
        for(int unit=0;unit<2;++unit){
            glActiveTexture(GL_TEXTURE0+unit);
            glBindTexture(GL_TEXTURE_CUBE_MAP,cubes[unit]);
        }
        glActiveTexture(active);
    }

    void RenderFTL(const glm::mat4& skyVP,const glm::mat3& shipAxes,float time,float strength) const {
        if(transit)FtlSky::Draw(transit,vao,glm::mat4(glm::transpose(shipAxes))*glm::inverse(skyVP),time,strength);
    }

    void Release(){
        if(program)glDeleteProgram(program);
        if(transit)glDeleteProgram(transit);
        if(vao)glDeleteVertexArrays(1,&vao);
        program=transit=vao=0;
    }
private:
    unsigned program=0,transit=0,vao=0;
};
