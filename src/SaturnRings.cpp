#include "SaturnRings.h"
#include "SurfaceMaterial.h"
#include "AssetManager.h"
#include "Astronomy.h"
#include "glad/glad.h"
#include <cmath>
#include <filesystem>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <string>
#include <vector>
#ifdef _WIN32
#include <Windows.h>
#endif

unsigned int compileShaderProgram(const char *, const char *);

namespace {
unsigned LoadSaturnMap(const char* name, bool wraps) {
  auto path = std::filesystem::path("assets/saturn") / name;
#ifdef _WIN32
  wchar_t executable[32768];
  const auto length = GetModuleFileNameW(nullptr, executable, 32768);
  if (length > 0 && length < 32768)
    path = std::filesystem::path(executable).parent_path() / path;
#endif
  const unsigned texture = AssetManager::LoadTexture(path.string().c_str());
  if (texture) {
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wraps ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
  }
  return texture;
}
}

glm::dmat3 SaturnRings::Orientation(double seconds) {
  // IAU J2000 pole, converted from Earth's equator to the engine's ecliptic axes.
  constexpr double ra = glm::radians(40.589), dec = glm::radians(83.537);
  constexpr double obliquity = glm::radians(23.4392911);
  const glm::dvec3 equatorial(std::cos(ra)*std::cos(dec), std::sin(ra)*std::cos(dec), std::sin(dec));
  const glm::dvec3 celestialNorth(0, std::cos(obliquity), -std::sin(obliquity));
  const glm::dvec3 pole(equatorial.x,
      equatorial.z*std::cos(obliquity)-equatorial.y*std::sin(obliquity),
      -equatorial.y*std::cos(obliquity)-equatorial.z*std::sin(obliquity));
  const auto meridian = glm::normalize(glm::cross(celestialNorth,pole));
  const glm::dmat4 frame(glm::dmat3(meridian,pole,glm::cross(meridian,pole)));
  const double angle = glm::radians(std::remainder(38.90+810.7939024*seconds/Astronomy::secondsPerDay,360.0));
  return glm::dmat3(glm::rotate(frame,angle,glm::dvec3(0,1,0)));
}

const char *SaturnRings::ShaderFunctions() {
  return R"(
uniform sampler2D saturnRingProfile;
uniform vec2 saturnRadiiKm;
uniform bool saturnRingProfileLoaded;

float saturnRingDepth(float km,float footprint){
    if(km<66000.0 || km>141000.0)return 0.0;
    // The profile stores normal opacity (1 - transmittance), filtered over
    // the radial pixel footprint before converting back to optical depth.
    float tau;
    if(saturnRingProfileLoaded){
        float u=(km-66000.0)/75000.0;
        float lod=max(0.0,log2(max(footprint,.01)*8192.0/75000.0));
        float opacity=textureLod(saturnRingProfile,vec2(u,.5),lod).r;
        tau=-log(max(.008,1.0-opacity));
    }else{
        tau=km<74658.0 || km>=136780.0?0.0:
            km<92000.0?.12:km<117507.0?1.6:km<122340.0?.035:.65;
    }
    float dRing=.0025*smoothstep(66900.0,70000.0,km)*(1.0-smoothstep(74000.0,74658.0,km));
    float width=max(32.0,footprint*.5);
    float fRing=.12*exp(-pow((km-140220.0)/width,2.0))*32.0/width;
    return tau+dRing+fRing;
}
)";
}

void SaturnRings::BindSurface(unsigned int surfaceProgram) const {
  glUniform2f(glGetUniformLocation(surfaceProgram,"saturnRadiiKm"),equatorialRadiusKm,polarRadiusKm);
  glUniform1i(glGetUniformLocation(surfaceProgram,"saturnRingProfileLoaded"),ringProfile!=0);
  glUniform1i(glGetUniformLocation(surfaceProgram,"saturnRingProfile"),8);
  glActiveTexture(GL_TEXTURE8);
  glBindTexture(GL_TEXTURE_2D,ringProfile);
  glUniform1i(glGetUniformLocation(surfaceProgram,"saturnCloudMapLoaded"),cloudMap!=0);
  glUniform1i(glGetUniformLocation(surfaceProgram,"saturnCloudMap"),9);
  glActiveTexture(GL_TEXTURE9);
  glBindTexture(GL_TEXTURE_2D,cloudMap);
  glActiveTexture(GL_TEXTURE0);
}

bool SaturnRings::Initialize() {
  const char *vertex = R"(#version 330 core
layout(location=0)in vec3 vertex;
uniform mat4 vp;
uniform mat3 orientation;
uniform vec3 center,particleOrigin,cellAnchor;
uniform bool particles;
out vec3 localKm,relativePosition,rockNormal;
out float variation;
float hash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
void main(){
    if(particles){
        vec2 grid=cellAnchor.xz/32.0+vec2(gl_InstanceID%32-16,gl_InstanceID/32-16);
        float h=hash(grid);
        vec3 offset=vec3(float(gl_InstanceID%32-16)*32.0+(h-.5)*24.0,(hash(grid+3.7)-.5)*8.0,
            float(gl_InstanceID/32-16)*32.0+(hash(grid+7.1)-.5)*24.0);
        float size=mix(.15,3.0,pow(hash(grid+13.1),4.0));
        relativePosition=particleOrigin+orientation*((offset+vertex*size)/149597870700.0);
        localKm=(cellAnchor+offset)/1000.0;
        rockNormal=orientation*normalize(vertex);variation=h;
    }else{
        localKm=vertex;relativePosition=center+orientation*(vertex*1000.0/149597870700.0);
        rockNormal=orientation*vec3(0,1,0);variation=.5;
    }
    gl_Position=vp*vec4(relativePosition,1);
}
)";
  const std::string fragment =
      std::string("#version 330 core\n") + ShaderFunctions() + SurfaceMaterial::GLSL + R"(
in vec3 localKm,relativePosition,rockNormal;
in float variation;
uniform mat3 orientation;
uniform vec3 sunlight;
uniform float sunAngularRadius;
uniform bool particles;
out vec4 color;
void main(){
    float km=length(localKm.xz);
    float tau=saturnRingDepth(km,particles?0.0:fwidth(km));
    vec3 light=normalize(transpose(orientation)*sunlight);
    vec3 inverseRadii=1.0/saturnRadiiKm.xyx;
    vec3 origin=localKm*inverseRadii, scaledLight=light*inverseRadii;
    float closest=max(0.0,-dot(origin,scaledLight)/dot(scaledLight,scaledLight));
    float distanceToAxis=length(origin+closest*scaledLight);
    float penumbra=max(.00005,closest*sunAngularRadius/saturnRadiiKm.x+.5*fwidth(distanceToAxis));
    float shadow=smoothstep(1.0-penumbra,1.0+penumbra,distanceToAxis);
    if(tau<.0001)discard;
    vec3 tint=mix(vec3(.60,.49,.36),vec3(.85,.79,.67),smoothstep(82900.0,98500.0,km));
    tint=mix(tint,vec3(.76,.74,.68),smoothstep(120000.0,128000.0,km));
    vec3 view=normalize(-relativePosition);
    if(particles){
        if(length(relativePosition)*149597870700.0>650.0 || variation>min(1.0,tau))discard;
        vec3 n=normalize(rockNormal);
        vec3 ice=tint*(.7+.5*variation);
        float rough=mix(.54,.87,variation);
        color=vec4(pbrDirect(ice,rough,0.,.018,n,view,sunlight)*shadow
            +.015*pbrAmbient(ice,rough,0.,.018,n,view),1);
    }else{
        float emissionAngle=dot(rockNormal,view);
        float mu=max(.008,abs(emissionAngle)),muSun=max(.001,abs(light.y));
        float passing=exp(-tau/mu),opacity=1.0-passing;
        float phase=dot(view,sunlight);
        float reflected=(muSun/(mu+muSun))*(1.0-exp(-tau*(1.0/mu+1.0/muSun)));
        float transmitted=abs(muSun-mu)>.003
            ?muSun*(exp(-tau/muSun)-passing)/(muSun-mu)
            :tau*passing/mu;
        float densityVariation=mix(.91,1.06,smoothstep(.75,4.4,tau));
        float front=reflected*densityVariation*(1.27+.24*pow(max(0.0,phase),16.0));
        float back=transmitted*(.53+2.0*pow(max(0.0,-phase),10.0));
        float lit=mix(back,front,smoothstep(-.001,.001,sign(emissionAngle)*light.y));
        // Multiple scattering gives the dense rings a weak glow on the unlit side.
        lit+=opacity*.084*sqrt(muSun);
        color=vec4(tint*(lit*shadow+.003*opacity),opacity);
    }
    gl_FragDepth=log2(1.0+length(relativePosition)*1e12)/log2(1.0+20000.0*1e12);
}
)";
  program = compileShaderProgram(vertex, fragment.c_str());
  GLint linked = 0;
  glGetProgramiv(program, GL_LINK_STATUS, &linked);
  if (!linked) {
    Release();
    return false;
  }
  ringProfile = LoadSaturnMap("ring-opacity.png",false);
  cloudMap = LoadSaturnMap("cassini-clouds.png",true);
  const auto upload = [](unsigned int &vao, unsigned int &buffer,
                         const std::vector<glm::vec3> &vertices) {
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &buffer);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec3),
                 vertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
    glEnableVertexAttribArray(0);
  };
  std::vector<glm::vec3> vertices;
  const auto point = [](int i, float radius) {
    double a = glm::two_pi<double>() * i / 1024;
    return glm::vec3(radius * std::cos(a), 0, radius * std::sin(a));
  };
  for (int i = 0; i < 1024; ++i) {
    auto a = point(i, 66900), b = point(i, outerRadiusKm), c = point(i + 1, outerRadiusKm),
         d = point(i + 1, 66900);
    vertices.insert(vertices.end(), {a, b, c, a, c, d});
  }
  count = static_cast<int>(vertices.size());
  upload(vao, buffer, vertices);
  vertices.clear();
  for (int y : {-1, 1})
    for (int i = 0; i < 4; ++i) {
      const auto a = point(i * 256, 1), b = point((i + 1) * 256, 1);
      vertices.insert(vertices.end(), {glm::vec3(0, y, 0), a, b});
    }
  rockCount = static_cast<int>(vertices.size());
  upload(rockVao, rockBuffer, vertices);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  return true;
}

void SaturnRings::Render(const glm::mat4 &vp, const glm::dvec3 &center,
                         const glm::dmat3 &frame, const glm::dvec3 &sunlight,
                         double gravity, double seconds) const {
  if (!program)
    return;
  const auto clip = vp * glm::vec4(glm::vec3(center), 1);
  if (clip.w <= 0 && glm::length(center) > outerRadiusKm*1000 / Astronomy::metresPerAu)
    return;
  GLint oldProgram, oldVao, src, dst, srcAlpha, dstAlpha;
  GLboolean depthMask;
  glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &oldVao);
  glGetIntegerv(GL_BLEND_SRC_RGB, &src);
  glGetIntegerv(GL_BLEND_DST_RGB, &dst);
  glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
  glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
  glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
  const bool blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE);
  glUseProgram(program);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFuncSeparate(GL_ONE,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE_MINUS_SRC_ALPHA);
  BindSurface(program);
  glUniformMatrix4fv(glGetUniformLocation(program, "vp"), 1, GL_FALSE,
                     glm::value_ptr(vp));
  auto orientation = glm::mat3(frame);
  glUniformMatrix3fv(glGetUniformLocation(program, "orientation"), 1, GL_FALSE,
                     glm::value_ptr(orientation));
  glUniform3fv(glGetUniformLocation(program, "center"), 1,
               glm::value_ptr(glm::vec3(center)));
  glUniform3fv(glGetUniformLocation(program, "sunlight"), 1,
               glm::value_ptr(glm::vec3(glm::normalize(sunlight))));
  glUniform1f(glGetUniformLocation(program, "sunAngularRadius"),
              static_cast<float>(Astronomy::solarRadiusAu/glm::length(sunlight)));
  glUniform1i(glGetUniformLocation(program, "particles"), false);
  glDepthMask(GL_FALSE);
  glBindVertexArray(vao);
  glDrawArrays(GL_TRIANGLES, 0, count);
  const auto localCamera =
      glm::transpose(frame) * (-center) * Astronomy::metresPerAu;
  const double r = glm::length(glm::dvec2(localCamera.x, localCamera.z));
  if (std::abs(localCamera.y) < 650 && r > 66900000 && r < outerRadiusKm*1000) {
    // A bounded co-moving visual patch; all 1024 ice pieces are placed on GPU.
    const double phase = std::remainder(
        std::sqrt(gravity / std::pow(r / Astronomy::metresPerAu, 3)) * seconds,
        glm::two_pi<double>());
    const auto moving = frame * glm::dmat3(glm::rotate(glm::dmat4(1), phase,
                                                       glm::dvec3(0, 1, 0)));
    const auto cameraLocal =
        glm::transpose(moving) * (-center) * Astronomy::metresPerAu;
    const glm::dvec3 anchor(std::floor(cameraLocal.x / 32) * 32, 0,
                            std::floor(cameraLocal.z / 32) * 32);
    const auto origin =
        glm::vec3(center + moving * (anchor / Astronomy::metresPerAu));
    orientation = glm::mat3(moving);
    glUniformMatrix3fv(glGetUniformLocation(program, "orientation"), 1,
                       GL_FALSE, glm::value_ptr(orientation));
    glUniform3fv(glGetUniformLocation(program, "particleOrigin"), 1,
                 glm::value_ptr(origin));
    glUniform3fv(glGetUniformLocation(program, "cellAnchor"), 1,
                 glm::value_ptr(glm::vec3(anchor)));
    glUniform1i(glGetUniformLocation(program, "particles"), true);
    glDepthMask(GL_TRUE);
    glBindVertexArray(rockVao);
    glDrawArraysInstanced(GL_TRIANGLES, 0, rockCount, 1024);
  }
  glDepthMask(depthMask);
  glBlendFuncSeparate(src,dst,srcAlpha,dstAlpha);
  if (!blend)
    glDisable(GL_BLEND);
  if (cull)
    glEnable(GL_CULL_FACE);
  glBindVertexArray(oldVao);
  glUseProgram(oldProgram);
}
void SaturnRings::Release() {
  for (auto value : {ringProfile, cloudMap})
    if (value)
      glDeleteTextures(1, &value);
  ringProfile = cloudMap = 0;
  for (auto value : {vao, rockVao})
    if (value)
      glDeleteVertexArrays(1, &value);
  for (auto value : {buffer, rockBuffer})
    if (value)
      glDeleteBuffers(1, &value);
  if (program)
    glDeleteProgram(program);
  program = vao = buffer = rockVao = rockBuffer = 0;
  count = rockCount = 0;
}
