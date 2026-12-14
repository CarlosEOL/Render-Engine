#include "VehicleInterior.h"
#include "PublicShipReader.h"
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
constexpr float instrumentPitch(bool ranger) { return ranger ? .54f : .80f; }
glm::vec3 railTint(bool ranger) {
  return ranger ? glm::vec3(.81,.92,1.) : glm::vec3(1.,.88,.70);
}
glm::vec3 hatchTint(bool ranger) {
  return ranger ? glm::vec3(1.,.35,.065) : glm::vec3(.12,.76,.83);
}
constexpr float railEmission = 2.4f, hatchEmission = 1.25f;

#ifdef RENDER_ENGINE_DX12
void submitCabinLights(const glm::mat3 &frame, glm::vec3 eye, bool ranger, float fuel) {
  // Match the vertex shader's camera-relative metre frame. Keep each light
  // just ahead of its diffuser so the panel does not occlude its own rays.
  const auto emit = [&](glm::vec3 centre, glm::vec3 normal, glm::vec3 radiance,
                        float area, float radius, float range) {
    const glm::vec3 position = frame * (centre + normal*.035f - eye);
    NativeDX12::AddRayAreaLight({glm::vec4(position,-radius),
                                glm::vec4(frame*normal,range),glm::vec4(radiance,area)});
  };
  // Two samples per ceiling rail share the emitting area of three lenses.
  for (float side : {-1.f,1.f})
    for (float z : {-.07f,1.25f})
      emit({side*cabinHalfWidth(ranger)*.71f,1.151f,z},{0,-1,0},railTint(ranger)*railEmission,
           1.5f*.073f*.84f,.29f,3.3f);
  const float pitch = instrumentPitch(ranger);
  const glm::vec3 display(.013f,.046f+.042f*glm::clamp(fuel,0.f,1.f),.064f);
  for (float x : {-pitch,0.f,pitch})
    emit({x,-.5056f,-1.0792f},{0,.28f,.96f},display,(pitch-.106f)*.23f,.18f,1.15f);
  emit({0,.75f,2.087f},{0,0,-1},hatchTint(ranger)*hatchEmission,.42f*.033f,.11f,1.08f);
}
#endif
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
uniform float fuel,halfWidth,fixtureWeight;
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
// Approximate each diffuser by the closest point on its luminous strip.
// A finite source radius limits near-field intensity and broadens the
// specular lobe on close metal trim and anti-reflective display glass.
vec3 stripLight(vec3 source,vec3 axis,vec3 radiant,float radius,float reach,
                vec3 normal,vec3 view,float f0){
    vec3 delta=source-cabinPosition;
    float d2=dot(delta,delta);
    if(d2>=reach*reach || dot(normal,delta)<=0.0)return vec3(0);
    vec3 l=delta*inversesqrt(max(d2,1e-8));
    float cosine=max(dot(axis,-l),0.0);
    float falloff=(1.0-smoothstep(.48,1.0,d2/(reach*reach)))/(d2+radius*radius);
    float rough=max(texFinish.z,.28+.29*radius*inversesqrt(d2+radius*radius));
    return radiant*(cosine*falloff)*pbrDirect(paint.rgb,rough,texFinish.w,f0,normal,view,l);
}
vec3 cabinFixtures(vec3 p,vec3 normal,vec3 view,float f0){
    bool compact=halfWidth<1.0;
    vec3 white=compact?vec3(.81,.92,1.):vec3(1.,.88,.70);
    vec3 marker=compact?vec3(1.,.35,.065):vec3(.12,.76,.83);
    vec3 spill=vec3(0);
    for(int i=0;i<2;++i){
        float x=(i==0?-1.:1.)*halfWidth*.71;
        vec3 rail=vec3(x,1.151,clamp(p.z,-.71,1.89));
        spill+=stripLight(rail,vec3(0,-1,0),white*.27,.40,3.3,normal,view,f0);
    }
    if(p.z<.1){
        // Group the three displays into one flight-deck light. Its output
        // follows the changing fuel bar without dimming the separate lamps.
        float span=(compact?.54:.8)*1.5-.053;
        vec3 display=vec3(clamp(p.x,-span,span),-.506,-1.077);
        spill+=stripLight(display,vec3(0,.28,.96),vec3(.005,.048+.018*fuel,.061),
                          .24,1.15,normal,view,f0);
    }else if(p.z>1.){
        vec3 band=vec3(clamp(p.x,-.2,.2),.75,2.087);
        spill+=stripLight(band,vec3(0,0,-1),marker*.027,.15,1.08,normal,view,f0);
    }
    return spill;
}
void main(){
    vec3 view=normalize(eyeOffset-cabinPosition);
    vec3 normal=normalize(n);
    if(dot(normal,view)<0.)normal=-normal;
    float ao=ambientVisibility(cabinPosition,normal);
    float sunPower=clamp(length(cabinLight),0.0,1.0);
    vec3 sun=cabinLight/max(sunPower,1.e-6);
    float direct=sunPower*windowLight(cabinPosition,sun);
    float sky=.085+sunPower*(.11+.045*normal.y+.12*max(-sun.z,0.0));
    float roughness=texFinish.z,metallic=texFinish.w;
    float f0=paint.a>.5?.012:.04; // Anti-reflective cover on the instruments.
    vec3 value=vec3(.89,.96,1.0)*sky*ao*pbrAmbient(paint.rgb,roughness,metallic,f0,normal,view)
              +vec3(1.0,.91,.78)*direct*pbrDirect(paint.rgb,roughness,metallic,f0,normal,view,sun)
              +ao*fixtureWeight*cabinFixtures(cabinPosition,normal,view,f0);
    if(paint.a<0.){
        value+=paint.rgb*(-paint.a);
    }else if(paint.a>.5){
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
    float roughness, metallic = 0, emission = 0;
  };
  for (int type = 0; type < 2; ++type) {
    std::vector<Vertex> vertices;
    const auto quad = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d,
                          Finish finish, bool screen = false) {
      const glm::vec3 corners[] = {a, b, c, d};
      const glm::vec2 uvs[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
      const auto normal = glm::normalize(glm::cross(b - a, c - a));
      for (int i : {0, 1, 2, 0, 2, 3})
        vertices.push_back({corners[i], normal, glm::vec4(finish.color, screen ? 1.f : -finish.emission),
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
    const glm::vec3 X(1,0,0), Y(0,1,0), Z(0,0,1);
    const Finish seal{{.009,.014,.017},.89f};
    // A raised face on a local panel. Its unseen back stays embedded in the
    // substrate, so even small switch caps only need five faces.
    const auto relief = [&](glm::vec3 base, glm::vec3 right, glm::vec3 up,
                            float width, float height, float rise, float bevel,
                            Finish paint, bool display = false) {
      const auto outward = glm::cross(right, up);
      const auto corner = [&](int i, float inset, float offset) {
        const float dx = (width * .5f - inset) * (i == 0 || i == 3 ? -1 : 1);
        const float dy = (height * .5f - inset) * (i < 2 ? -1 : 1);
        return base + right * dx + up * dy + outward * offset;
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
    const bool ranger = type == 1;
    const float half = cabinHalfWidth(ranger);
    const Finish wall{{.12,.14,.16},.72f}, trim{{.26,.29,.30},.40f,1.f},
        dark{{.035,.045,.05},.61f}, ceramic{{.57,.59,.56},.44f},
        cover{{.002,.004,.005},.31f}, upholstery{{.035,.045,.05},.88f},
        panel{ranger ? glm::vec3(.085,.108,.13) : glm::vec3(.18,.175,.16),.53f},
        accent{ranger ? glm::vec3(.72,.24,.055) : glm::vec3(.09,.38,.38),.38f};
    const Finish diffuser{railTint(ranger),.45f,0,railEmission},
        marker{hatchTint(ranger),.38f,0,hatchEmission},
        legend{{.60,.80,.93},.50f,0,.64f};
    box({0, EnduranceCabin::floorY - .06f, .4f}, {half * 2, .12f, 4}, wall);
    box({0, 1.25f, .5f}, {half * 2, .15f, 3.8f}, wall);
    box({0, 0, 2.25f}, {half * 2, 2.6f, .15f}, wall);
    for (int side : {-1, 1}) {
      // Quilt the pressure liner back into the wall. Its face still ends
      // exactly at the existing cabin collision plane.
      const float s = static_cast<float>(side);
      // Low-profile light rails run fore to aft inside the ceiling fascia.
      const float rail = s*half*.71f;
      relief({rail,1.175f,.59f}, X,Z,.146f,2.76f,.018f,.012f,trim);
      relief({rail,1.157f,.59f}, X,Z,.107f,2.68f,.003f,.002f,seal);
      for (int segment = -1; segment <= 1; ++segment)
        relief({rail,1.154f,.59f+.88f*segment}, X,Z,.073f,.84f,.003f,.002f,diffuser);
      const float liner = s * (half - .012f);
      box({s * (half + .019f), 0, .9f}, {.062f, 2.5f, 2.8f}, dark);
      for (int bay = 0; bay < 4; ++bay) {
        const float z = -.15f + .65f * bay;
        for (float y : {-.54f,.38f})
          relief({liner,y,z}, Z*s, Y, .635f, y < 0 ? .82f : .97f, .038f, .042f,
                 y < 0 ? panel : upholstery);
        relief({liner,1.004f,z}, Z*s, Y, .635f, .24f, .038f, .026f, panel);
        relief({s*(half-.05f),1.004f,z}, Z*s, Y, .31f, .024f, .002f, .002f,
               bay == 0 ? accent : trim);
      }
      // Seal the lower quarter-light and support the switch shelf.
      box({s*(half-.045f),-.643f,-.99f}, {.085f,.686f,.98f}, panel);
      box({s*(half-.048f),.42f,-.50f}, {.10f,1.5f,.052f}, seal);
      box({side * (half - .04f), -.65f, -.45f}, {.24f, .6f, 1.1f}, trim);
      box({s*(half-.11f),-.335f,-.55f}, {.21f,.034f,.49f}, panel);
      box({side * (half - .12f), -.31f, -.55f}, {.25f, .025f, .45f}, dark);
      for (int key = 0; key < 4; ++key) {
        const glm::vec3 pad(s*(half-.14f),-.2975f,-.70f+.096f*key);
        relief(pad, X, -Z, .125f, .074f, .009f, .005f, seal);
        relief(pad+Y*.009f, X, -Z, .085f, .049f, .019f, .006f,
               key == 0 ? accent : ceramic);
      }
    }
    // Continuous coaming behind the instruments, up to the windshield seal.
    box({0, -.67f, -1.37f}, {half * 2, .66f, .40f}, dark);
    box({0, -.29f, -1.5f}, {half * 2, .14f, .11f}, panel);
    box({0, -.337f, -1.34f}, {half * 2, .036f, .40f}, seal);
    const float pitch = instrumentPitch(ranger);
    for (int screen : {-1, 0, 1}) {
      // Tilt each instrument toward the seat. The front of each layer is
      // smaller than its footprint, leaving a light-catching chamfer.
      const glm::vec3 origin(screen * pitch, -.54f, -1.09f);
      const glm::vec3 up(0, .96f, -.28f), towardSeat(0, .28f, .96f);
      const auto plate = [&](float x, float y, float width, float height,
                             float depth, float rise, float bevel,
                             Finish paint, bool display = false) {
        relief(origin + X*x + up*y + towardSeat*depth, X, up, width, height,
               rise, bevel, paint, display);
      };
      plate(0, 0, pitch - .018f, .39f, -.15f, .15f, .013f, panel);
      plate(0, .03f, pitch - .065f, .273f, 0, .018f, .009f, seal);
      plate(0, .03f, pitch - .106f, .23f, .018f, .002f, 0, cover, true);
      plate(0, -.143f, pitch - .08f, .053f, 0, .006f, .004f, dark);
      // Narrow brow and marker tabs leave the whole display exposed.
      plate(0, .174f, pitch-.056f, .014f, 0, .041f, .004f, dark);
      for (float s : {-1.f,1.f}) {
        const float edge = s*(pitch*.5f-.047f);
        plate(edge, .03f, .009f, .17f, .018f, .004f, .001f, trim);
        plate(edge, .10f, .007f, .025f, .022f, .003f, .001f, marker);
      }
      for (int key = 0; key < 6; ++key) {
        const float spacing = (pitch - .11f) / 6;
        plate((key - 2.5f) * spacing, -.143f, spacing * .74f, .034f,
              .006f, .012f, .004f, key == 0 ? accent : trim);
        plate((key - 2.5f) * spacing, -.143f, .022f, .006f,
              .018f, .001f, .0005f, key == 0 ? marker : legend);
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
    // Two angled switch banks sit above the top edge of the windshield,
    // forward of the zero-g movement envelope.
    const glm::vec3 slope(0,.60f,.80f), down = glm::cross(X,slope);
    for (float s : {-1.f,1.f}) {
      const glm::vec3 origin(s*.317f,1.107f,-1.115f);
      box(origin+Y*.045f, {.614f,.115f,.264f}, dark);
      const auto face = origin+down*.066f;
      relief(origin-down*.066f, X, slope, .612f, .264f, .132f, .022f, panel);
      relief(face, X, slope, .505f, .154f, .009f, .007f, seal);
      for (int i = 0; i < 6; ++i) {
        const auto mount = face + X*((i-2.5f)*.078f) + down*.009f;
        relief(mount, X, slope, .059f, .112f, .010f, .004f, trim);
        const auto rocker = mount + slope*(i == 0 ? -.015f : .015f) + down*.010f;
        relief(rocker, X, slope, .045f, .068f, .026f, .005f, i == 0 ? accent : dark);
        relief(rocker+down*.026f, X, slope, .027f, .008f, .002f, .001f, i == 0 ? marker : legend);
      }
    }
    box({0, -.25f, .85f}, {.65f, 1.1f, .3f}, upholstery);
    box({0, -.75f, .45f}, {.65f, .16f, .65f}, upholstery);
    {
      // Keep the headrest and pedestal inside the pilot seat footprint.
      box({0, -.89f, .51f}, {.44f, .21f, .49f}, trim);
      box({0, .31f, .83f}, {.42f, .24f, .25f}, seal);
      relief({0,.31f,.705f}, -X,Y,.41f,.235f,.056f,.039f,upholstery);
      relief({0,.31f,.955f}, X,Y,.34f,.17f,.031f,.026f,panel);
      for (int row = 0; row < 5; ++row)
        relief({0,-.557f+.16f*row,.70f}, -X,Y,.35f,.154f,.039f,.018f,upholstery);
      for (int side : {-1, 1}) {
        box({side * .29f, -.54f, .47f}, {.065f, .27f, .50f}, panel);
        box({side * .21f, -.19f, .696f}, {.058f, .86f, .016f}, trim);
        relief({side*.21f,.093f,.688f}, -X,Y,.055f,.13f,.012f,.005f,accent);
        relief({side*.29f,-.405f,.47f}, X,-Z,.065f,.49f,.022f,.011f,upholstery);
        box({side * (ranger?.53f:.72f), EnduranceCabin::floorY + .002f, .59f},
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
      // Recessed identification band and two locking dogs. The compact
      // Ranger hatch has no boarding control.
      relief({0,.75f,2.10f}, -X,Y,.57f,.084f,.009f,.007f,dark);
      relief({0,.75f,2.091f}, -X,Y,.42f,.033f,.004f,.003f,marker);
      for (float y : {-.47f,.61f})
        relief({.457f,y,2.10f}, -X,Y,.123f,.11f,.068f,.016f,trim);
    }
    const auto fixture = [&](glm::vec3 p, glm::vec3 n, glm::vec3 tint, PublicShipReader::Finish finish) {
      vertices.push_back({p, n, glm::vec4(tint, -finish.emission),
                          {0, 0, finish.roughness, finish.metallic}});
    };
    if (!ranger) {
      // Inset the back into the hatch skin and clear the upper locking dog.
      const auto pad = ShipReaders::Aft(EnduranceCabin::HatchPad() + glm::vec3(-.08f, 0, .06f));
      PublicShipReader::AppendHatch(pad, true, HatchDisplay::State::Exit, fixture);
      box(EnduranceCabin::Controls() + glm::vec3(0, 0, -.013f),
          {.18f, .044f, .026f}, accent);
    }
    const auto reader = ranger ? ShipReaders::RangerInterior() : ShipReaders::EnduranceInterior();
    PublicShipReader::Append(reader, true, fixture);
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
  // Normalizing a zero vector upstream can also produce NaNs in eclipse.
  const float lightSquared = glm::dot(worldLightDirection, worldLightDirection);
  const glm::vec3 cabinLight = lightSquared > 1e-12f && lightSquared < 1e30f
      ? glm::transpose(frame) * (worldLightDirection / glm::max(1.f, glm::sqrt(lightSquared)))
      : glm::vec3(0);
  glUniform3fv(glGetUniformLocation(program, "cabinLight"), 1, glm::value_ptr(cabinLight));
  glBindVertexArray(vao[ranger ? 1 : 0]);
  float fixtureWeight = 1.f;
#ifdef RENDER_ENGINE_DX12
  if (NativeDX12::CapturingRayScene()) {
    submitCabinLights(frame, eyeOffset, ranger, fuel);
    // Leave room for traced light without dimming the actual emitting faces.
    fixtureWeight = .65f;
  }
  NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid, NativeDX12::RaySpace::RelativeMetres,
                              {.14f, .16f, .18f}, .055f, true, false, 0, .63f, .09f});
#endif
  glUniform1f(glGetUniformLocation(program, "fixtureWeight"), fixtureWeight);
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
