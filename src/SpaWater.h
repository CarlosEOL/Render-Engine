#pragma once
#include "GrandDeck.h"
#include "PromenadePoolLayout.h"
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
    int projection=-1,frame=-1,basin=-1,shape=-1,treads=-1;
    static constexpr int cells=40;

    bool Prepare(){
        if(program)return true;
        const std::string common=std::string("#version 330 core\n")+PlanetWeather::ShaderFunctions()+R"(
uniform mat4 poolFrame;
uniform vec4 pool; // half-width, grid resolution, shower, night finish
uniform vec4 plan; // half-length, longitudinal cells, corner radius, water depth
uniform vec4 stair; // distance between rails / 2, tread run, tread drop, freeboard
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
    p=(2.*p/vec2(pool.y,plan.y)-1.)*vec2(pool.x,plan.x);
    position=vec3(p.x,0.,p.y);
    // Stay within one periodic ocean tile even as the yacht moves.
    position.y=weatherWaveHeight(position+vec3(4.,0.,8.),vec3(0.,1.,0.));
    relativeMetres=(poolFrame*vec4(position,1.)).xyz;
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1.);
})";
        const auto fragment=common+PlanetWeather::SurfaceShaderFunctions()+SurfaceMaterial::GLSL+R"(
in vec3 relativeMetres,position;
layout(location=0) out vec4 color;
// Two intersecting refracted wave fields focus light on the basin floor.
// The position is the underwater sightline, so the pattern stays behind
// the surface as the eye moves across the bath.
float focusedLight(vec2 x){
    vec2 q=x*9.2;
    vec2 drift=weatherPhases.xy;
    vec2 lens=q+1.12*sin(q.yx*1.27+drift)+.56*sin(q.xy*2.1+weatherPhases.zw);
    vec2 bands=abs(sin(lens+.83*cos(lens.yx+drift.yx)));
    float grid=min(bands.x,bands.y);
    return exp(-32.*grid*grid)+.65*exp(-13.*dot(bands,bands));
}
void main(){
    vec3 up=vec3(0.,1.,0.);
    vec2 p=position.xz;
    vec3 slope=weatherWaveGradient(vec3(p.x+4.,0.,p.y+8.),up,true);
    bool promenade=plan.z>0.;
    vec2 edgeXY=abs(p)-vec2(pool.x,plan.x)+plan.z;
    float rim=plan.z-length(max(edgeXY,vec2(0.)))-min(0.,max(edgeXY.x,edgeXY.y));
    float rain=pool.z*(1.-smoothstep(1.,1.15,max(abs(p.x),abs(p.y))));
    float footprint=max(length(dFdx(p)),length(dFdy(p)));
    float closeView=1.-smoothstep(.006,.038,footprint);
    // Fine capillary ripples stay separate from the displaced gravity waves.
    vec2 capillary=sin(p*vec2(38.,46.)+weatherRipplePhases.xy+
                       1.4*cos(p.yx*24.+weatherRipplePhases.zw));
    slope.xz+=closeView*(.009+.024*rain)*capillary;
    float splash=0.;
    if(rain>0.){
        vec3 drops=puddleNormal(position,up,rain,length(relativeMetres),splash);
        slope+=.89*(up-drops);
    }
    slope*=.36+.64*smoothstep(.0,.14,rim);
    vec3 eye=normalize(transpose(mat3(poolFrame))*(-relativeMetres));
    vec3 n=normalize(up-slope);
    if(eye.y<0.)n=-n;
    vec3 ray=reflect(-eye,n);
    float fresnel=pbrFresnel(vec3(.0204),clamp(dot(n,eye),0.,1.)).x;
    // Project the ceiling plate and its warm light strip in hull space.
    // The grazing view sees the dark panoramic glazing and gold lintels.
    vec2 ceiling=abs(p+ray.xz*((promenade?1.98:2.42)/max(.01,ray.y)));
    float edge=max(ceiling.x,ceiling.y);
    vec3 light=mix(vec3(1.,.74,.46),vec3(.70,.53,1.),pool.w);
    vec3 room=mix(vec3(.018,.038,.068),light*.34,smoothstep(.32,.74,ray.y));
    room=mix(vec3(.24,.34,.43),room,smoothstep(1.19,1.26,edge));
    room+=light*(4.1*(1.-smoothstep(.015,.08,abs(edge-1.18)))+
                     1.8*(1.-smoothstep(.021,.095,abs(edge-1.36)))+
                     .72*(1.-smoothstep(.012,.05,abs(ray.y-.47))));
    if(promenade){
        float oval=length(ceiling/vec2(1.94,4.22));
        room=mix(vec3(.025,.061,.085),light*.28,smoothstep(.14,.69,ray.y));
        room+=light*3.75*(1.-smoothstep(.012,.047,abs(oval-1.)));
        room+=vec3(.09,.28,.44)*smoothstep(3.1,4.4,-ray.x*8.);
    }
    // The depth-tested scene behind this layer supplies the real steps,
    // bathers and bench. Shorter paths above the bench transmit more light.
    vec3 inside=refract(-eye,n,.7502);
    float bench=smoothstep(.91,1.0,-p.y)*(1.-smoothstep(1.2,1.3,abs(p.x)));
    float depth=mix(.51,.074,bench);
    if(p.x<-.81 && abs(p.y)<.88)
        depth=min(depth,.53-.165*clamp(ceil((-.81-p.x)/.31),0.,3.));
    if(promenade){
        depth=plan.w;
        if(abs(p.x)<stair.x)
            depth=min(depth,max(.05,(1.+floor((p.y+plan.x-.035)/stair.y))*stair.z-stair.w));
    }
    float path=depth/max(.31,abs(inside.y));
    vec2 bottom=p+inside.xz*path;
    float scatter=1.-exp(-(promenade?.63:1.35)*path);
    vec3 tint=mix(vec3(.009,.26,.293),vec3(.014,.103,.206),pool.w);
    vec3 underwater=mix(vec3(.19,.83,.83),vec3(.25,.58,1.04),pool.w);
    float caustics=focusedLight(bottom)*closeView;
    float glow=exp(-6.*max(0.,rim))*(.64+.36*cos(14.22*p.x));
    tint+=underwater*(.23*caustics+.28*glow);
    vec3 view=mix(scatter*tint,room,fresnel);
    view+=.28*light*min(vec3(1.),pbrSpecular(.25,vec3(.0204),n,eye,normalize(vec3(-.3,1.,.55))));
    view+=splash*vec3(.41,.62,.66);
    view+=rain*closeView*underwater*(.018+.38*pow(abs(capillary.x*capillary.y),10.));
    float opacity=mix(scatter,1.,fresnel);
    if(rim<0.)discard;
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
        shape=glGetUniformLocation(program,"plan");
        treads=glGetUniformLocation(program,"stair");
        atmosphere.Resolve(program);
        return true;
    }

    void Draw(const glm::mat4& vp,const glm::mat4& hull,double seconds,bool shower,bool night){
        using namespace GrandDeck;
        namespace P=Wayfarer::Pool;
        const auto bath=glm::translate(hull,V(spaX,GrandDeck::floor+waterHeight,origin+spaZ));
        const auto lap=glm::translate(hull,V(P::x,P::deck+P::water,P::z));
        const bool spaVisible=glm::length(glm::vec3(bath[3]))<=50.f;
        const bool poolVisible=glm::length(glm::vec3(lap[3]))<=50.f;
        if((!spaVisible && !poolVisible) || !Prepare())return;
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
        glUniform4f(treads,P::rail,P::run,P::drop,P::rim-P::water);
        if(spaVisible){
            glUniformMatrix4fv(frame,1,GL_FALSE,glm::value_ptr(bath));
            glUniform4f(basin,tubHalf-rimHalf+.035f,float(cells),float(shower),float(night));
            glUniform4f(shape,tubHalf-rimHalf+.035f,float(cells),0,waterHeight);
            glDrawArrays(GL_TRIANGLES,0,6*cells*cells);
        }
        if(poolVisible){
            constexpr int rows=96;
            glUniformMatrix4fv(frame,1,GL_FALSE,glm::value_ptr(lap));
            glUniform4f(basin,P::halfX+.035f,float(cells),0,float(night));
            glUniform4f(shape,P::halfZ+.035f,float(rows),P::corner,P::water-P::tile);
            glDrawArrays(GL_TRIANGLES,0,6*cells*rows);
        }
    }
    void Release(){if(program)glDeleteProgram(program);program=0;}
};
