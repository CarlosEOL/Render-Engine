#include "StellarActivity.h"
#include "AssetManager.h"
#include "OrbitalMechanics.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#include "glad/glad.h"
#include <cmath>
#include <filesystem>
#include <glm/gtc/type_ptr.hpp>
#include <vector>

unsigned int compileShaderProgram(const char *, const char *);

std::string StellarActivity::ShaderFunctions() {
  return R"(
uniform bool stellarEnabled;
uniform bool stellarWarmColor;
uniform float stellarTime;
uniform float stellarSeed;
uniform float stellarPulse;
float stellarHash(float n) { return fract(sin(n*127.1+stellarSeed*31.7)*43758.5453); }
vec3 stellarAnchor(float n) {
    // One limb-facing arcade makes the activity legible on the initial solar approach.
    if(n<.5) return normalize(vec3(.92,.12,.35));
    float z=stellarHash(n*3.0)*1.8-.9;
    float a=stellarHash(n*3.0+1.0)*6.2831853;
    return vec3(sqrt(1.0-z*z)*cos(a),z,sqrt(1.0-z*z)*sin(a));
}
float stellarEnvelope(float n) {
    float phase=fract(stellarTime/3600.0+stellarHash(n+17.0));
    float cycle=pow(max(sin(phase*3.14159265),0.0),3.0);
    return max(cycle,n<.5?stellarPulse:0.0);
}
float stellarCellHash(vec3 p) {
    uvec3 cell=uvec3(ivec3(p));
    uint h=cell.x*1597334677u ^ cell.y*3812015801u ^ cell.z*2798796415u ^ uint(stellarSeed)*1013904223u;
    h^=h>>16u;h*=2246822519u;h^=h>>13u;h*=3266489917u;h^=h>>16u;
    return float(h&16777215u)/16777215.0;
}
float stellarNoise(vec3 p) {
    vec3 cell=floor(p),f=fract(p);
    f=f*f*(3.0-2.0*f);
    return mix(mix(mix(stellarCellHash(cell),stellarCellHash(cell+vec3(1,0,0)),f.x),
                   mix(stellarCellHash(cell+vec3(0,1,0)),stellarCellHash(cell+vec3(1,1,0)),f.x),f.y),
               mix(mix(stellarCellHash(cell+vec3(0,0,1)),stellarCellHash(cell+vec3(1,0,1)),f.x),
                   mix(stellarCellHash(cell+vec3(0,1,1)),stellarCellHash(cell+vec3(1,1,1)),f.x),f.y),f.z);
}
vec3 stellarSurface(vec3 radial, vec3 tint, float mu, float temperature) {
    // Optional artistic display grade; the physical temperature stays unchanged.
    float warmth=smoothstep(3800.0,5000.0,temperature)*(1.0-smoothstep(6500.0,8500.0,temperature));
    if(stellarWarmColor){
        // Artistic display calibration: cool stellar photospheres remain visibly
        // emissive instead of resembling dim, lit planetary rock at default EV.
        tint*=max(1.0,2.0/max(max(tint.r,tint.g),max(tint.b,.0001)));
        tint=mix(tint,max(tint.r,max(tint.g,tint.b))*vec3(1.0,.70,.40),warmth*.18);
    }
    // Scene-linear emitter/display separation: catalogue points have a visibility
    // grade, while a resolved photosphere must dominate automatic metering.
    tint/=max(max(tint.r,tint.g),max(tint.b,.0001));
    tint*=8000.0*clamp(pow(temperature/5772.0,4.0),.25,3.0);
    if(!stellarEnabled) return tint;
    float phase=stellarTime*6.2831853/3600.0;
    vec3 drift=vec3(sin(phase),cos(phase),sin(phase*2.0));
    float grain=stellarNoise(radial*140.0+drift*2.0);
    float cells=stellarNoise(radial*35.0+drift*.5);
    vec3 result=tint*(.78+.18*grain+.04*cells)*(.3+.7*sqrt(max(mu,0.0)));
    for(int i=0;i<6;++i) {
        float d=1.0-dot(radial,stellarAnchor(float(i)));
        float event=stellarEnvelope(float(i));
        result*=1.0-.9*exp(-d*900.0)*event;
        result+=tint*.8*exp(-pow((d-.003)*500.0,2.0))*event;
    }
    return result;
}
)";
}

bool StellarActivity::Initialize(unsigned int surfaceProgram) {
  const auto vertex =
      std::string("#version 330 core\n") + ShaderFunctions() + R"(
layout(location=0) in vec2 parameter;
uniform mat4 model;
uniform mat4 viewProjection;
uniform float temperature;
out vec3 relativePosition;
out float brightness;
out float strand;
out vec2 particleUv;
vec3 curve(float u, vec3 anchor, vec3 tangent, float height, float span) {
    return normalize(anchor+tangent*((u*2.0-1.0)*span))
         *(1.002+height*sin(3.14159265*u)*(1.0+.025*sin(u*37.0)));
}
void main() {
    float instance=float(gl_InstanceID);
    float n=floor(instance/512.0);
    float filament=floor(mod(instance,512.0)/64.0)-3.5;
    float node=mod(instance,64.0);
    vec3 anchor=stellarAnchor(n);
    vec3 reference=abs(anchor.y)<.9?vec3(0,1,0):vec3(1,0,0);
    vec3 tangent=normalize(cross(reference,anchor));
    vec3 binormal=cross(anchor,tangent);
    float angle=stellarHash(n+41.0)*6.2831853;
    tangent=tangent*cos(angle)+binormal*sin(angle);
    binormal=normalize(cross(anchor,tangent));
    float event=stellarEnvelope(n);
    float activity=mix(1.35,.65,smoothstep(3500.0,12000.0,temperature));
    float height=(.045+.16*stellarHash(n+8.0))*activity*(.45+event)
                +(n<.5?stellarPulse*.14:0.0)+filament*.004;
    float span=.06+.14*stellarHash(n+9.0)+filament*.003;
    // GPU advected particles follow seeded magnetic arches. No dynamic CPU
    // mesh or emitter integration is needed; pausing simulation freezes flow.
    float u=fract((node+.5)/64.0+stellarTime*(.001+.0005*stellarHash(n+filament+72.0)));
    vec3 center=curve(u,anchor,tangent,height,span);
    vec3 along=normalize(curve(min(u+.001,1.001),anchor,tangent,height,span)
                       -curve(max(u-.001,-.001),anchor,tangent,height,span));
    center+=binormal*filament*.003*sin(u*3.14159265)
        +binormal*.0015*sin(u*31.0+stellarTime*.02+filament);
    vec3 position=(model*vec4(center,1)).xyz;
    vec3 trail=normalize(mat3(model)*along);
    vec3 side=cross(trail,normalize(-position));
    if(dot(side,side)<.0001)side=vec3(viewProjection[0][0],viewProjection[1][0],viewProjection[2][0]);
    side=normalize(side);
    float radius=length(model[0].xyz);
    float width=radius*(.00045+.00065*stellarHash(n+filament+5.0))*(.6+event);
    relativePosition=position+trail*parameter.x*radius*.014+side*parameter.y*width;
    brightness=(.10+event*1.4)*activity*(.35+.65*stellarHash(node+filament*67.0+n*127.0));
    strand=u;
    particleUv=parameter;
    gl_Position=viewProjection*vec4(relativePosition,1);
}
)";
  const auto fragment = std::string("#version 330 core\n") + R"(
in vec3 relativePosition;
in float brightness;
in float strand;
in vec2 particleUv;
uniform float temperature;
uniform float stellarTime;
out vec4 color;
void main() {
    gl_FragDepth=log2(1.0+length(relativePosition)*1e12)/log2(1.0+20000.0*1e12);
    float profile=exp(-particleUv.y*particleUv.y*5.0)*pow(max(0.0,1.0-particleUv.x*particleUv.x),2.0);
    if(profile<.02)discard;
    float footpoint=exp(-strand*24.0)+exp(-(1.0-strand)*24.0);
    float hot=clamp(footpoint+profile*.35,0.0,1.0);
    // Multi-temperature illustration: warm-white hot strands/footpoints and
    // weaker hydrogen-like red edges, rather than uniformly orange wires.
    vec3 tint=mix(vec3(1.0,.38,.28),vec3(1.0,.94,.84),hot);
    tint=mix(tint,vec3(.62,.78,1.0),smoothstep(7500.0,18000.0,temperature));
    color=vec4(tint*brightness*(1.0+footpoint*2.0)*3.0,profile*.38);
}
)";
  program = compileShaderProgram(vertex.c_str(), fragment.c_str());
  int linked = 0;
  glGetProgramiv(program, GL_LINK_STATUS, &linked);
  if (!linked) {
    Release();
    return false;
  }
  const std::vector<glm::vec2> mesh{{-1,-1},{1,-1},{1,1},{-1,-1},{1,1},{-1,1}};
  vertices = static_cast<int>(mesh.size());
  glGenVertexArrays(1, &vao);
  glGenBuffers(1, &buffer);
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, buffer);
  glBufferData(GL_ARRAY_BUFFER, mesh.size() * sizeof(glm::vec2), mesh.data(),
               GL_STATIC_DRAW);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(glm::vec2), nullptr);
  glEnableVertexAttribArray(0);
  glBindVertexArray(0);
  const char* coronaVertex=R"(#version 330 core
uniform mat4 viewProjection;
uniform vec3 center;
uniform float radius;
out vec2 uv;
out vec3 relativePosition;
void main(){
 vec2 corners[6]=vec2[6](vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,-1),vec2(1,1),vec2(-1,1));
 vec2 p=corners[gl_VertexID];uv=p*.5+.5;
 // Put the plane normal to the sightline, including off-axis stars. The
 // projected tangent radius is d*tan(asin(R/d)), not the physical radius.
 vec3 axis=normalize(center);
 vec3 up=vec3(viewProjection[0][1],viewProjection[1][1],viewProjection[2][1]);
 vec3 right=normalize(cross(axis,up));
 up=cross(right,axis);
 float apparent=radius*inversesqrt(max(.0001,1.-radius*radius/dot(center,center)));
 relativePosition=center+(right*p.x+up*p.y)*apparent*5.12;
 gl_Position=viewProjection*vec4(relativePosition,1);
})";
  const auto coronaFragment=std::string("#version 330 core\nconst float horizonRadius=0.0; const vec3 observerBeta=vec3(0);\n")
      +OrbitalMechanics::RelativityShaderFunctions()+R"(
in vec2 uv;in vec3 relativePosition;out vec4 color;
uniform sampler2D stellarCorona;
uniform float temperature,seed;uniform bool warmColor;
void main(){
 vec2 p=uv*2.0-1.0;
 float angle=seed*2.39996323,c=cos(angle),s=sin(angle);
 vec2 q=mat2(c,-s,s,c)*p;
 float r=length(p)*5.12;
 if(r<.96 || r>4.9)discard;
 // Anchor the same inner emission to the limb. Compress cool, patchy
 // streamers and stretch the hotter, more polar plumes independently.
 float cool=1.-smoothstep(3200.,5400.,temperature);
 float hot=smoothstep(6500.,14000.,temperature);
 vec2 dir=q/length(q);
 float sector=dir.x*dir.x-dir.y*dir.y;
 float scale=1.+cool*(.42+.22*sector)+hot*(.36*sector-.08);
 float texRadius=1.065+max(0.,r-1.)*scale;
 vec4 image=texture(stellarCorona,dir*(min(4.99,texRadius)/10.24)+.5);
 float emission=dot(image.rgb,vec3(.2126,.7152,.0722))*image.a;
 float lobes=sector*sector*2.-1.;
 emission*=1.+cool*(.24*lobes-.12)-hot*.20*sector;
 emission=max(emission,.65*exp(-9.*max(0.,r-1.)));
 emission*=1.-smoothstep(3.8,4.9,max(r,texRadius));
 if(emission<.0005)discard;
 vec3 tint=blackbody(temperature);tint/=max(max(tint.r,tint.g),max(tint.b,.0001));
 if(warmColor)tint=mix(tint,vec3(1.0,.78,.46),smoothstep(3800.0,5000.0,temperature)*(1.0-smoothstep(6500.0,8500.0,temperature)));
 // Coronal emission is decorative radiance, never a second lens-flare source.
 color=vec4(tint*emission*.32,0);
 gl_FragDepth=log2(1.0+length(relativePosition)*1e12)/log2(1.0+20000.0*1e12);
})";
  coronaProgram=compileShaderProgram(coronaVertex,coronaFragment.c_str());
  glGetProgramiv(coronaProgram,GL_LINK_STATUS,&linked);
  std::filesystem::path path="assets/stellar/corona.png";
#ifdef _WIN32
  wchar_t executable[32768];const auto length=GetModuleFileNameW(nullptr,executable,32768);
  if(length && length<32768)path=std::filesystem::path(executable).parent_path()/path;
#endif
  coronaTexture=AssetManager::LoadTexture(path.string().c_str(),true);
  if(!linked || !coronaTexture){Release();return false;}
  const auto times=[](unsigned id){
    return TimeLocations{glGetUniformLocation(id,"stellarEnabled"),glGetUniformLocation(id,"stellarWarmColor"),
                         glGetUniformLocation(id,"stellarSeed"),glGetUniformLocation(id,"stellarTime"),
                         glGetUniformLocation(id,"stellarPulse")};
  };
  surfaceTime=times(surfaceProgram);
  plasmaTime=times(program);
  surfaceCorona=glGetUniformLocation(surfaceProgram,"stellarCorona");
  plasma={glGetUniformLocation(program,"viewProjection"),glGetUniformLocation(program,"model"),
          glGetUniformLocation(program,"temperature")};
  const auto loc=[this](const char* name){return glGetUniformLocation(coronaProgram,name);};
  corona={loc("viewProjection"),loc("center"),loc("radius"),loc("temperature"),loc("warmColor"),
          loc("seed"),loc("stellarCorona")};
  glBindTexture(GL_TEXTURE_2D,coronaTexture);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
  glGenVertexArrays(1,&coronaVao);
  return true;
}

void StellarActivity::BindCorona(int unit) const{
  glActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,coronaTexture);
  glUniform1i(surfaceCorona,unit);
}

void StellarActivity::RenderCorona(const glm::mat4& vp,const glm::mat4& model,float temperature,int seed) const{
  if(!coronaEnabled || !coronaProgram || !coronaTexture || !Resolved(vp,model) ||
      glm::length(glm::vec3(model[3]))<=glm::length(glm::vec3(model[0])))return;
  GLint oldProgram,oldVao,active,texture,src,dst,srcA,dstA;GLboolean mask;
  glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&oldVao);
  glGetIntegerv(GL_ACTIVE_TEXTURE,&active);glActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
  glGetIntegerv(GL_BLEND_SRC_RGB,&src);glGetIntegerv(GL_BLEND_DST_RGB,&dst);
  glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcA);glGetIntegerv(GL_BLEND_DST_ALPHA,&dstA);
  glGetBooleanv(GL_DEPTH_WRITEMASK,&mask);
  const bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE);
  glUseProgram(coronaProgram);
  glBindTexture(GL_TEXTURE_2D,coronaTexture);
  glUniform1i(corona.sampler,0);
  glUniformMatrix4fv(corona.vp,1,GL_FALSE,glm::value_ptr(vp));
  glUniform3fv(corona.center,1,glm::value_ptr(glm::vec3(model[3])));
  glUniform1f(corona.radius,glm::length(glm::vec3(model[0])));
  glUniform1f(corona.temperature,temperature);
  glUniform1i(corona.warm,warmColor);
  glUniform1f(corona.seed,static_cast<float>(seed%10000));
  glEnable(GL_BLEND);glBlendFuncSeparate(GL_ONE,GL_ONE,GL_ONE,GL_ONE);glDepthMask(GL_FALSE);glDisable(GL_CULL_FACE);
  glBindVertexArray(coronaVao);glDrawArrays(GL_TRIANGLES,0,6);
  glDepthMask(mask);glBlendFuncSeparate(src,dst,srcA,dstA);if(!blend)glDisable(GL_BLEND);if(cull)glEnable(GL_CULL_FACE);
  glBindTexture(GL_TEXTURE_2D,texture);glActiveTexture(active);glBindVertexArray(oldVao);glUseProgram(oldProgram);
}

void StellarActivity::BindTime(const TimeLocations& loc, int seed,
                               double seconds) const {
  glUniform1i(loc.enabled, enabled);
  glUniform1i(loc.warm, warmColor);
  glUniform1f(loc.seed,
              static_cast<float>(seed % 10000));
  glUniform1f(loc.time,
              static_cast<float>(seconds - std::floor(seconds / 3600) * 3600));
  const double age = seconds - eruptionStart;
  glUniform1f(loc.pulse,
              age >= 0 ? static_cast<float>(std::exp(-age / 240)) : 0);
}

void StellarActivity::BindSurface(int seed, double seconds) const {
  BindTime(surfaceTime, seed, seconds);
}

bool StellarActivity::Resolved(const glm::mat4 &vp,const glm::mat4 &model) const {
  const float radius = glm::length(glm::vec3(model[0]));
  const auto center = glm::vec3(model[3]);
  GLint viewport[4];
  glGetIntegerv(GL_VIEWPORT, viewport);
  const float projectionScale =
      glm::length(glm::vec3(vp[0][1], vp[1][1], vp[2][1]));
  if (radius * projectionScale * viewport[3] /
          glm::max(glm::length(center), radius) <
      8)
    return false;
  const auto clip = vp * glm::vec4(center, 1);
  return clip.w >= -radius * 1.7f;
}

void StellarActivity::Render(const glm::mat4 &vp, const glm::mat4 &model,
                             float temperature, int seed,
                             double seconds) const {
  if(!enabled || !program || !Resolved(vp,model))return;
  GLint oldProgram, oldVao, srcRgb, dstRgb, srcAlpha, dstAlpha;
  GLboolean depthMask;
  const bool blend = glIsEnabled(GL_BLEND) != 0,
             cull = glIsEnabled(GL_CULL_FACE) != 0;
  glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &oldVao);
  glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
  glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
  glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
  glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
  glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
  glUseProgram(program);
  BindTime(plasmaTime, seed, seconds);
  glUniformMatrix4fv(plasma.vp, 1,
                     GL_FALSE, glm::value_ptr(vp));
  glUniformMatrix4fv(plasma.model, 1, GL_FALSE,
                     glm::value_ptr(model));
  glUniform1f(plasma.temperature, temperature);
  glEnable(GL_BLEND);
  // Alpha is optical-source eligibility in the HDR scene. Plasma adds visible
  // radiance but clears eligibility so bright strands cannot spawn lens flares.
  glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ZERO, GL_ZERO);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glBindVertexArray(vao);
  glDrawArraysInstanced(GL_TRIANGLES, 0, vertices, 12*8*64);
  glDepthMask(depthMask);
  glBlendFuncSeparate(srcRgb, dstRgb, srcAlpha, dstAlpha);
  if (!blend)
    glDisable(GL_BLEND);
  if (cull)
    glEnable(GL_CULL_FACE);
  glBindVertexArray(oldVao);
  glUseProgram(oldProgram);
}

void StellarActivity::Release() {
  glDeleteProgram(coronaProgram);glDeleteVertexArrays(1,&coronaVao);glDeleteTextures(1,&coronaTexture);
  coronaProgram=coronaVao=coronaTexture=0;
  glDeleteBuffers(1, &buffer);
  glDeleteVertexArrays(1, &vao);
  glDeleteProgram(program);
  buffer = vao = program = 0;
  vertices = 0;
}
