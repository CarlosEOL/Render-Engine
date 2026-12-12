#include "VehicleInterior.h"
#include "SurfaceMaterial.h"
#include "glad/glad.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif
#include <cstddef>
#include <glm/gtc/type_ptr.hpp>
#include <string>
#include <vector>

unsigned int compileShaderProgram(const char *, const char *);

namespace {
constexpr float cabinHalfWidth(bool ranger) { return ranger ? .95f : EnduranceCabin::halfWidth; }
}

bool VehicleInterior::Initialize() {
  const char *vs = R"(#version 330 core
layout(location=0)in vec3 position;
layout(location=1)in vec3 normal;
layout(location=2)in vec4 material;
layout(location=3)in vec4 uvFinish;
uniform mat4 vp;uniform mat3 cabin;
uniform vec3 eyeOffset;
out vec3 cabinPosition,n,relativeMetres;out vec4 paint;out vec4 texFinish;
void main(){cabinPosition=position;n=normal;paint=material;texFinish=uvFinish;
    relativeMetres=cabin*(position-eyeOffset);
    gl_Position=vp*vec4(relativeMetres/149597870700.0,1);}
)";
  const std::string fs = std::string("#version 330 core\n")+SurfaceMaterial::GLSL+R"(
in vec3 cabinPosition,n,relativeMetres;in vec4 paint;in vec4 texFinish;
uniform float fuel,halfWidth;
uniform vec3 cabinLight,eyeOffset;
out vec4 color;
// Project a ray to the windshield and side windows in cabin metres.
float windowLight(vec3 p,vec3 l){
    vec2 front=p.xy+l.xy*max(p.z+1.5,0.0)/max(-l.z,.0001);
    float frame=min(halfWidth*.96-.028-abs(front.x),min(front.y+.192,1.145-front.y));
    float post=abs(abs(front.x)-(halfWidth<1.0?0.0:.70))-.02;
    float windshield=smoothstep(-.012,.012,min(frame,post))*smoothstep(0.0,.04,-l.z);
    vec2 side=p.yz+l.yz*max(halfWidth-sign(l.x)*p.x,0.0)/max(abs(l.x),.0001);
    float sideFrame=min(min(side.x+.30,1.145-side.x),min(side.y+1.46,-.50-side.y));
    return max(windshield,smoothstep(-.012,.012,sideFrame)*smoothstep(0.0,.04,abs(l.x)));
}
// Analytic contact occlusion from the cabin walls and instrument shelf.
float ambientVisibility(vec3 p,vec3 normal){
    vec3 gap=vec3(halfWidth-.05-abs(p.x),min(p.y+.99,1.175-p.y),2.175-p.z);
    vec3 nearWall=(1.0-smoothstep(vec3(0),vec3(.25),gap))*(1.0-abs(normal));
    nearWall.x*=smoothstep(-.65,-.50,p.z);
    vec2 shelf=max(vec2(p.y+.319,p.z+1.14),vec2(0));
    float contact=(1.0-smoothstep(0.0,.16,length(shelf)))*(1.0-abs(normal.y));
    return clamp(1.0-.36*dot(nearWall,vec3(1))-.40*contact,.32,1.0);
}
void main(){
    vec3 view=normalize(eyeOffset-cabinPosition);
    vec3 normal=normalize(n);
    if(dot(normal,view)<0.)normal=-normal;
    float ao=ambientVisibility(cabinPosition,normal);
    float direct=windowLight(cabinPosition,cabinLight);
    float sky=.32+.10*normal.y+.12*max(-cabinLight.z,0.0);
    float roughness=texFinish.z,metallic=texFinish.w;
    float f0=paint.a>.5?.012:.04; // Anti-reflective cover on the instruments.
    vec3 value=vec3(.89,.96,1.0)*sky*ao*pbrAmbient(paint.rgb,roughness,metallic,f0,normal,view)
              +vec3(1.0,.91,.78)*direct*pbrDirect(paint.rgb,roughness,metallic,f0,normal,view,cabinLight);
    if(paint.a>.5){
        vec2 tex=texFinish.xy;
        vec2 grid=fract(tex*vec2(14,7));
        float lines=step(.92,grid.x)+step(.93,grid.y);
        float bar=step(tex.x,fuel)*step(.72,tex.y)*step(tex.y,.84);
        float plot=exp(-abs(tex.y-(.40+.11*sin(tex.x*23.0)))*130.0)*step(tex.y,.7);
        value+=vec3(.006,.018,.022)+vec3(.012,.065,.07)*lines+vec3(.02,.35,.25)*bar+vec3(.04,.23,.30)*plot;
    }
    color=vec4(value,0); // Cabin surfaces and displays do not seed camera star flares.
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
}
)";
  program = compileShaderProgram(vs, fs.c_str());
  GLint linked = 0;
  glGetProgramiv(program, GL_LINK_STATUS, &linked);
  if (!linked) {
    Release();
    return false;
  }
  struct Vertex {
    glm::vec3 p, n;
    glm::vec4 material;
    glm::vec4 uvFinish;
  };
  struct Finish {
    glm::vec3 color;
    float roughness, metallic = 0;
  };
  for (int type = 0; type < 2; ++type) {
    std::vector<Vertex> vertices;
    const auto quad = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d,
                          Finish finish, bool screen = false) {
      const glm::vec3 corners[] = {a, b, c, d};
      const glm::vec2 uvs[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
      const auto normal = glm::normalize(glm::cross(b - a, c - a));
      for (int i : {0, 1, 2, 0, 2, 3})
        vertices.push_back({corners[i], normal, glm::vec4(finish.color, screen ? 1 : 0),
                            glm::vec4(uvs[i], finish.roughness, finish.metallic)});
    };
    const auto box = [&](glm::vec3 center, glm::vec3 size, Finish finish) {
      const glm::vec3 corners[] = {
          {-.5, -.5, -.5}, {.5, -.5, -.5}, {.5, .5, -.5}, {-.5, .5, -.5},
          {-.5, -.5, .5},  {.5, -.5, .5},  {.5, .5, .5},  {-.5, .5, .5}};
      const int faces[][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 4, 7, 3},
                              {1, 2, 6, 5}, {0, 1, 5, 4}, {3, 7, 6, 2}};
      const auto point = [&](int i) { return center + corners[i] * size; };
      for (const auto &f : faces)
        quad(point(f[0]), point(f[1]), point(f[2]), point(f[3]), finish);
    };
    const bool ranger = type == 1;
    const float half = cabinHalfWidth(ranger);
    const Finish wall{{.12,.14,.16},.72f}, trim{{.26,.29,.30},.40f,1.f},
        dark{{.035,.045,.05},.61f}, seal{{.009,.014,.017},.89f},
        cover{{.002,.004,.005},.31f}, upholstery{{.035,.045,.05},.88f},
        panel{ranger ? glm::vec3(.085,.108,.13) : glm::vec3(.18,.175,.16),.53f},
        accent{ranger ? glm::vec3(.72,.24,.055) : glm::vec3(.09,.38,.38),.38f};
    box({0, EnduranceCabin::floorY - .06f, .4f}, {half * 2, .12f, 4}, wall);
    box({0, 1.25f, .5f}, {half * 2, .15f, 3.8f}, wall);
    box({0, 0, 2.25f}, {half * 2, 2.6f, .15f}, wall);
    for (int side : {-1, 1}) {
      box({side * half, 0, .9f}, {.10f, 2.5f, 2.8f}, wall);
      box({side * (half - .04f), -.65f, -.45f}, {.24f, .6f, 1.1f}, trim);
      box({side * (half - .12f), -.31f, -.55f}, {.25f, .025f, .45f}, dark);
    }
    // Continuous coaming behind the instruments, up to the windshield seal.
    box({0, -.67f, -1.37f}, {half * 2, .66f, .40f}, dark);
    box({0, -.29f, -1.5f}, {half * 2, .14f, .11f}, panel);
    box({0, -.337f, -1.34f}, {half * 2, .036f, .40f}, seal);
    const float pitch = ranger ? .54f : .80f;
    for (int screen : {-1, 0, 1}) {
      // Tilt each instrument toward the seat. The front of each layer is
      // smaller than its footprint, leaving a light-catching chamfer.
      const glm::vec3 origin(screen * pitch, -.54f, -1.09f);
      const glm::vec3 up(0, .96f, -.28f), towardSeat(0, .28f, .96f);
      const auto plate = [&](float x, float y, float width, float height,
                             float depth, float rise, float bevel,
                             Finish paint, bool display = false) {
        const auto base = origin + glm::vec3(x, 0, 0) + up * y + towardSeat * depth;
        const auto corner = [&](int i, float inset, float offset) {
          const float dx = (width * .5f - inset) * (i == 0 || i == 3 ? -1 : 1);
          const float dy = (height * .5f - inset) * (i < 2 ? -1 : 1);
          return base + glm::vec3(dx, 0, 0) + up * dy + towardSeat * offset;
        };
        glm::vec3 front[4], back[4];
        for (int i = 0; i < 4; ++i) {
          front[i] = corner(i, bevel, rise);
          back[i] = corner(i, 0, 0);
        }
        quad(front[0], front[1], front[2], front[3], paint, display);
        for (int i = 0; i < 4; ++i) {
          const int j = (i + 1) % 4;
          quad(back[i], back[j], front[j], front[i], display ? seal : paint);
        }
      };
      plate(0, 0, pitch - .018f, .39f, -.15f, .15f, .013f, panel);
      plate(0, .03f, pitch - .065f, .273f, 0, .018f, .009f, seal);
      plate(0, .03f, pitch - .106f, .23f, .018f, .002f, 0, cover, true);
      plate(0, -.143f, pitch - .08f, .053f, 0, .006f, .004f, dark);
      for (int key = 0; key < 6; ++key) {
        const float spacing = (pitch - .11f) / 6;
        plate((key - 2.5f) * spacing, -.143f, spacing * .74f, .034f,
              .006f, .012f, .004f, key == 0 ? accent : trim);
      }
      for (int vent = -4; vent <= 4; ++vent)
        box({screen * pitch + vent * .034f, -.28f, -1.441f},
            {.019f, .046f, .012f}, seal);
    }
    // Narrow gasket, face strip and clamped ends stay clear of the sightline.
    const auto mullion = [&](float x, float width) {
      box({x, .48f, -1.51f}, {width, 1.4f, .075f}, seal);
      box({x, .48f, -1.464f}, {width * .62f, 1.39f, .022f}, panel);
      for (float y : {-.165f, 1.11f})
        box({x, y, -1.454f}, {width + .012f, .088f, .032f}, trim);
    };
    for (int side : {-1, 1})
      mullion(side * half * .96f, .055f);
    if (ranger)
      mullion(0, .04f);
    else
      for (int side : {-1, 1})
        mullion(side * .70f, .04f);
    box({0, 1.18f, -1.47f}, {half * 2, .07f, .18f}, dark);
    box({0, -.22f, -1.5f}, {half * 2, .055f, .12f}, dark);
    box({0, -.25f, .85f}, {.65f, 1.1f, .3f}, upholstery);
    box({0, -.75f, .45f}, {.65f, .16f, .65f}, upholstery);
    if (!ranger) {
      // Keep the headrest and pedestal inside the pilot seat footprint.
      box({0, -.89f, .51f}, {.44f, .21f, .49f}, trim);
      box({0, .31f, .83f}, {.42f, .24f, .25f}, seal);
      for (int side : {-1, 1}) {
        box({side * .29f, -.54f, .47f}, {.065f, .27f, .50f}, panel);
        box({side * .21f, -.19f, .696f}, {.058f, .86f, .016f}, trim);
        box({side * .72f, EnduranceCabin::floorY + .002f, .59f},
            {.032f, .005f, 2.84f}, accent);
      }

      // Chamfered pressure hatch. The rim tapers out to the rear bulkhead.
      const glm::vec2 profile[] = {{-.35f,-.84f}, {.35f,-.84f}, {.53f,-.66f}, {.53f,.66f},
                                  {.35f,.84f}, {-.35f,.84f}, {-.53f,.66f}, {-.53f,-.66f}};
      const auto edge = [&](int i, float scale, float z) {
        return glm::vec3(profile[i] * scale + glm::vec2(0, .04f), z);
      };
      for (int i = 0; i < 8; ++i) {
        const int j = (i + 1) % 8;
        quad(edge(i, 1.14f, 2.18f), edge(i, 1.09f, 2.04f),
             edge(j, 1.09f, 2.04f), edge(j, 1.14f, 2.18f), dark);
        quad(edge(i, 1.09f, 2.04f), edge(i, 1, 2.04f),
             edge(j, 1, 2.04f), edge(j, 1.09f, 2.04f), trim);
        quad(edge(i, 1, 2.04f), edge(i, 1, 2.10f),
             edge(j, 1, 2.10f), edge(j, 1, 2.04f), seal);
      }
      for (int i = 0; i < 3; ++i)
        quad(edge(i, 1, 2.10f), edge(7-i, 1, 2.10f),
             edge(6-i, 1, 2.10f), edge(i+1, 1, 2.10f), panel);
      for (float y : {-.47f, .61f})
        box({-.49f, y, 2.06f}, {.17f, .09f, .12f}, dark);
      box({0, .03f, 2.065f}, {.46f, .12f, .08f}, dark);
      box({0, .03f, 2.02f}, {.37f, .053f, .048f}, trim);
      const auto pad = EnduranceCabin::HatchPad();
      box(pad + glm::vec3(0, 0, .07f), {.20f, .27f, .10f}, seal);
      box(pad + glm::vec3(0, 0, .01f), {.13f, .14f, .02f}, accent);
      box(pad + glm::vec3(0, .10f, .01f), {.13f, .018f, .02f}, trim);
      box(EnduranceCabin::Controls() + glm::vec3(0, 0, -.013f),
          {.18f, .044f, .026f}, accent);
    }
    count[type] = static_cast<int>(vertices.size());
    glGenVertexArrays(1, &vao[type]);
    glGenBuffers(1, &buffer[type]);
    glBindVertexArray(vao[type]);
    glBindBuffer(GL_ARRAY_BUFFER, buffer[type]);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex),
                 vertices.data(), GL_STATIC_DRAW);
    const int sizes[] = {3, 3, 4, 4};
    const size_t offsets[] = {offsetof(Vertex, p), offsetof(Vertex, n),
                              offsetof(Vertex, material), offsetof(Vertex, uvFinish)};
    for (int i = 0; i < 4; ++i) {
      glVertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, sizeof(Vertex),
                            reinterpret_cast<void *>(offsets[i]));
      glEnableVertexAttribArray(i);
    }
  }
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  return true;
}
void VehicleInterior::Render(const glm::mat4 &vp, const glm::mat3 &frame,
                             bool ranger, float fuel, const glm::vec3 &worldLightDirection,
                             const glm::vec3 &eyeOffset) const {
  if (!program)
    return;
  GLint oldProgram, oldVao;
  GLboolean oldDepthMask;
  glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &oldVao);
  glGetBooleanv(GL_DEPTH_WRITEMASK, &oldDepthMask);
  const bool blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE),
             depth = glIsEnabled(GL_DEPTH_TEST);
  glUseProgram(program);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glUniformMatrix4fv(glGetUniformLocation(program, "vp"), 1, GL_FALSE,
                     glm::value_ptr(vp));
  glUniformMatrix3fv(glGetUniformLocation(program, "cabin"), 1, GL_FALSE,
                     glm::value_ptr(frame));
  glUniform3fv(glGetUniformLocation(program, "eyeOffset"), 1, glm::value_ptr(eyeOffset));
  glUniform1f(glGetUniformLocation(program, "fuel"), fuel);
  glUniform1f(glGetUniformLocation(program, "halfWidth"), cabinHalfWidth(ranger));
  const glm::vec3 cabinLight = glm::transpose(frame) * worldLightDirection;
  glUniform3fv(glGetUniformLocation(program, "cabinLight"), 1, glm::value_ptr(cabinLight));
  glBindVertexArray(vao[ranger ? 1 : 0]);
#ifdef RENDER_ENGINE_DX12
  NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid, NativeDX12::RaySpace::RelativeMetres,
                              {.14f, .16f, .18f}, .055f, true, false, 0, .63f, .09f});
#endif
  glDrawArrays(GL_TRIANGLES, 0, count[ranger ? 1 : 0]);
#ifdef RENDER_ENGINE_DX12
  NativeDX12::SetRayMaterial({});
#endif
  glBindVertexArray(oldVao);
  glUseProgram(oldProgram);
  glDepthMask(oldDepthMask);
  if (blend)
    glEnable(GL_BLEND);
  if (cull)
    glEnable(GL_CULL_FACE);
  if (!depth)
    glDisable(GL_DEPTH_TEST);
}
void VehicleInterior::Release() {
  for (auto &value : vao) {
    if (value)
      glDeleteVertexArrays(1, &value);
    value = 0;
  }
  for (auto &value : buffer) {
    if (value)
      glDeleteBuffers(1, &value);
    value = 0;
  }
  if (program)
    glDeleteProgram(program);
  program = 0;
}
