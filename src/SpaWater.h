#pragma once
#include "GrandDeck.h"
#include "PlanetWeather.h"
#include "SurfaceMaterial.h"
#include <glm/gtc/matrix_transform.hpp>
#include <string>

unsigned int compileShaderProgram(const char*,const char*);

// The basin lives in the yacht's frame. Use the ocean displacement and
// filtered normal shaders with short wavelengths and millimetre amplitudes.
struct SpaWater {
    unsigned program=0;
    PlanetWeather::Uniforms atmosphere{};
    int projection=-1,frame=-1,basin=-1;
    static constexpr int cells=40;

    bool Prepare(){
        if(program)return true;
        const std::string common=std::string("#version 330 core\n")+PlanetWeather::ShaderFunctions()+R"(
uniform mat4 poolFrame;
uniform vec4 pool; // half-width, grid resolution, shower, night finish
)";
        const auto vertex=common+R"(
uniform mat4 viewProjection;
out vec3 relativeMetres,position;
void main(){
    int cell=gl_VertexID/6,corner=gl_VertexID%6;
    int count=int(pool.y);
    vec2 p=vec2(cell%count,cell/count);
    if(corner==1 || corner==2 || corner==4)p.x+=1.;
    if(corner==2 || corner==4 || corner==5)p.y+=1.;
    p=(2.*p/pool.y-1.)*pool.x;
    position=vec3(p.x,0.,p.y);
    // Stay within one periodic ocean tile even as the yacht moves.
    position.y=weatherWaveHeight(position+vec3(2.,0.,2.),vec3(0.,1.,0.));
    relativeMetres=(poolFrame*vec4(position,1.)).xyz;
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1.);
})";
        const auto fragment=common+PlanetWeather::SurfaceShaderFunctions()+SurfaceMaterial::GLSL+R"(
in vec3 relativeMetres,position;
layout(location=0) out vec4 color;
void main(){
    vec3 up=vec3(0.,1.,0.);
    vec2 p=position.xz;
    vec3 slope=weatherWaveGradient(vec3(p.x+2.,0.,p.y+2.),up,true);
    float rain=pool.z*(1.-smoothstep(1.,1.13,max(abs(p.x),abs(p.y))));
    float splash=0.;
    if(rain>0.){
        vec3 drops=puddleNormal(position,up,rain,length(relativeMetres),splash);
        slope+=.65*(up-drops);
    }
    vec3 eye=normalize(transpose(mat3(poolFrame))*(-relativeMetres));
    vec3 n=normalize(up-slope);
    if(eye.y<0.)n=-n;
    vec3 ray=reflect(-eye,n);
    float fresnel=pbrFresnel(vec3(.0204),dot(n,eye)).x;
    // Project the ceiling plate and its warm light strip in hull space.
    // The grazing view sees the dark panoramic glazing and gold lintels.
    vec2 ceiling=abs(p+ray.xz*(2.43/max(.01,ray.y)));
    float edge=max(ceiling.x,ceiling.y);
    vec3 light=mix(vec3(1.,.74,.46),vec3(.70,.53,1.),pool.w);
    vec3 room=mix(vec3(.018,.038,.068),light*.34,smoothstep(.32,.74,ray.y));
    room=mix(vec3(.24,.34,.43),room,smoothstep(1.19,1.26,edge));
    room+=light*(2.3*(1.-smoothstep(.02,.09,abs(edge-1.23)))+
                     .72*(1.-smoothstep(.012,.05,abs(ray.y-.47))));
    // The depth-tested scene behind this layer supplies the real steps,
    // bathers and bench. Shorter paths above the bench transmit more light.
    float bench=smoothstep(.91,1.0,-p.y)*(1.-smoothstep(1.2,1.3,abs(p.x)));
    float path=mix(.51,.09,bench)/max(.36,abs(eye.y));
    float scatter=1.-exp(-1.15*path);
    vec3 tint=mix(vec3(.016,.30,.33),vec3(.018,.12,.23),pool.w);
    vec3 view=mix(scatter*tint,room,fresnel);
    view+=.28*light*min(vec3(1.),pbrSpecular(.25,vec3(.0204),n,eye,normalize(vec3(-.3,1.,.55))));
    view+=splash*vec3(.21,.35,.40);
    float opacity=mix(scatter,1.,fresnel);
    color=vec4(view/opacity,opacity);
    gl_FragDepth=log2(1.+length(relativeMetres)*(1e12/149597870700.0))/log2(1.+20000.*1e12);
})";
        program=compileShaderProgram(vertex.c_str(),fragment.c_str());
        int linked=0;
        if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked){Release();return false;}
        projection=glGetUniformLocation(program,"viewProjection");
        frame=glGetUniformLocation(program,"poolFrame");
        basin=glGetUniformLocation(program,"pool");
        atmosphere.Resolve(program);
        return true;
    }

    void Draw(const glm::mat4& vp,const glm::mat4& hull,double seconds,bool shower,bool night){
        using namespace GrandDeck;
        const auto transform=glm::translate(hull,V(spaX,GrandDeck::floor+.53f,origin+spaZ));
        if(glm::length(glm::vec3(transform[3]))>50.f || !Prepare())return;
        PlanetWeather::State water{};
        water.parameters.x=6.8f;
        water.rainPhase=float(glm::mod(seconds*2.4,256.));
        PlanetWeather::SetWave(water,0,{3.8f,0,1.7f},.008f,seconds);
        PlanetWeather::SetWave(water,1,{-2.3f,0,8.7f},.004f,seconds);
        PlanetWeather::SetWave(water,2,{13.7f,0,-9.2f},.0022f,seconds);
        PlanetWeather::SetWave(water,3,{-20.6f,0,-21.1f},.001f,seconds);
        glUseProgram(program);
        atmosphere.Upload(water);
        glUniformMatrix4fv(projection,1,GL_FALSE,glm::value_ptr(vp));
        glUniformMatrix4fv(frame,1,GL_FALSE,glm::value_ptr(transform));
        glUniform4f(basin,tubHalf-rimHalf+.035f,float(cells),float(shower),float(night));
        glDrawArrays(GL_TRIANGLES,0,6*cells*cells);
    }
    void Release(){if(program)glDeleteProgram(program);program=0;}
};
