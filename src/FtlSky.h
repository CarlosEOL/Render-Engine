#pragma once
#include "glad/glad.h"
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

// Camera rays in the ship's frame. The same shader feeds GL and the DX12
// scene translator. No astronomical positions reach the float shader.
namespace FtlSky {
inline constexpr char vertex[]=R"(#version 330 core
out vec2 uv;
void main(){
    uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position=vec4(uv*2.0-1.0,0,1);
}
)";
inline constexpr char fragment[]=R"(#version 330 core
in vec2 uv;
out vec4 color;
uniform mat4 clipToShip;
uniform float seconds, strength;

float hash(vec2 p){
    vec3 v=fract(p.xyx*vec3(.1031,.1030,.0973));
    v+=dot(v,v.yzx+33.33);
    return fract((v.x+v.y)*v.z);
}

// Gradient-free, periodic value noise on the unwrapped tunnel. Wrap cell
// indices rather than interpolated values to keep the seam invisible.
float clouds(vec2 p,float period){
    vec2 cell=floor(p),f=fract(p);
    f=f*f*(3.0-2.0*f);
    vec2 a=vec2(mod(cell.x,period),cell.y);
    vec2 b=vec2(mod(cell.x+1.0,period),cell.y);
    return mix(mix(hash(a),hash(b),f.x),mix(hash(a+vec2(0,1)),hash(b+vec2(0,1)),f.x),f.y);
}

// Each star streak is anchored to a shell. As it travels past the ship
// it crosses the side windows and converges behind the aft deck.
float streaks(float turns,float z,float lanes,float width,float dz){
    vec2 p=vec2(turns*lanes,z);
    p.y+=hash(vec2(mod(floor(p.x),lanes),.713));
    vec2 cell=floor(p);cell.x=mod(cell.x,lanes);
    float seed=hash(cell),head=.58+.21*hash(cell+5.0);
    float x=fract(p.x)-.2-.6*seed,y=1.0-head-fract(p.y);
    float feather=max(.011,width*lanes);
    float filament=.032/(feather+.019)*exp(-abs(x)/feather);
    float tail=smoothstep(-.43,0.0,y)*(1.0-smoothstep(.0,.026+dz,y));
    return filament*tail*smoothstep(.3,.96,seed)*(1.0-smoothstep(.11,.42,dz));
}

void main(){
    vec3 ray=normalize((clipToShip*vec4(uv*2.0-1.0,1,1)).xyz);
    // Intersect concentric cylindrical shells at t = radius / |ray.xy|.
    // A finite horizon regularises both vanishing points.
    float radial=length(ray.xy);
    float slope=ray.z*inversesqrt(dot(ray.xy,ray.xy)+.0004);
    float turns=atan(ray.y,ray.x+1.e-7)*.159154943;
    float pixel=max(length(dFdx(ray)),length(dFdy(ray)));
    float angular=.16*pixel/max(.001,radial);
    float dz=fwidth(slope);
    float time=seconds;
    float gate=smoothstep(.035,.16,radial);
    vec3 result=vec3(.0015,.004,.014);
    float longitudinal=asinh(slope);
    float pulse=longitudinal+time*.66;
    float bend=.081*longitudinal+.018*sin(pulse*2.2);
    float angle=turns+bend;
    float cloud=clouds(vec2(angle*7.0,pulse*1.23),7.0);
    float fold=clouds(vec2(angle*17.0+.87*cloud,pulse*2.4),17.0);
    float plumes=clouds(vec2(angle*48.0+1.7*fold,pulse*3.7),48.0);
    float fibres=clouds(vec2(angle*137.0+3.2*fold,pulse*4.8),137.0);
    float density=.51*cloud+.28*fold+.14*plumes+.07*fibres;
    float seam=abs(density-.61);
    vec3 mist=mix(vec3(.24,.08,.82),vec3(.016,.68,1.0),smoothstep(.32,.81,cloud));
    float wisp=.0025/(.006+seam+fwidth(density));
    result+=mist*(1.37*pow(density,5.0)+wisp)*(.13+.94*plumes);
    float threads=sin(angle*201.06193+.69*fold+1.7*cloud+2.4*plumes);
    result+=vec3(.38,.65,1.0)*smoothstep(.58,.85,density)*.044/(.058+abs(threads)+fwidth(threads));
    // Bright curved fronts meet slower sheets of dust. Thin the fronts
    // under minification so they dissolve at the vanishing points.
    float band=sin(7.1*pulse+2.51*cloud+1.28*fold+.41*plumes);
    float ridge=.004/(.025+abs(band)+fwidth(band));
    result+=vec3(.16,.54,1.0)*ridge*(.08+1.6*fold)*gate;
    float lanes=streaks(turns+.035*longitudinal,.45*slope+2.9*time,127.0,angular,.45*dz);
    float flecks=streaks(turns-.009*longitudinal,.82*slope+1.6*time,257.0,angular,.82*dz);
    result+=gate*(vec3(.63,1.54,2.5)*lanes+vec3(1.25,.78,1.2)*flecks);
    float radius=.084+.014*sin(time*3.0);
    float rim=.0041/(.004+abs(radius-radial)+pixel);
    vec3 portal=mix(vec3(.72,.19,.96),vec3(.085,.76,1.0),smoothstep(-.35,.35,ray.z));
    result=mix(vec3(.001,.003,.011),result,smoothstep(radius*.66,radius*1.58,radial));
    result+=portal*(rim+.55*exp(-9.0*radial)*gate+.013*strength);
    color=vec4(result,strength);
}
)";

// Called between the background and the local hull/crew pass. The transit
// sky contributes no material mask or depth of its own.
inline void Draw(unsigned program,unsigned vao,const glm::mat4& clipToShip,float seconds,float strength){
    GLint previousProgram,previousVao,s,d,sa,da;
    glGetIntegerv(GL_CURRENT_PROGRAM,&previousProgram);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&previousVao);
    const bool blending=glIsEnabled(GL_BLEND),depth=glIsEnabled(GL_DEPTH_TEST);
    glGetIntegerv(GL_BLEND_SRC_RGB,&s);glGetIntegerv(GL_BLEND_DST_RGB,&d);
    glGetIntegerv(GL_BLEND_SRC_ALPHA,&sa);glGetIntegerv(GL_BLEND_DST_ALPHA,&da);
    glUseProgram(program);glBindVertexArray(vao);
    glUniformMatrix4fv(glGetUniformLocation(program,"clipToShip"),1,GL_FALSE,glm::value_ptr(clipToShip));
    glUniform1f(glGetUniformLocation(program,"seconds"),seconds);
    glUniform1f(glGetUniformLocation(program,"strength"),strength);
    glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLES,0,3);
    glBlendFuncSeparate(s,d,sa,da);
    if(depth)glEnable(GL_DEPTH_TEST);
    if(!blending)glDisable(GL_BLEND);
    glBindVertexArray(previousVao);glUseProgram(previousProgram);
}
}
