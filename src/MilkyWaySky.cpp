#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#include "MilkyWaySky.h"
#include "AssetManager.h"
#include "MilkyWayModel.h"
#include "CelestialPhenomena.h"
#include "Astronomy.h"
#include "glad/glad.h"
#include <GLFW/glfw3.h>
#include <glm/gtc/type_ptr.hpp>
#include <string>
#include <algorithm>
#include <cmath>
#include <filesystem>

unsigned int compileShaderProgram(const char*,const char*);
namespace {
constexpr int cacheWidth=2048,cacheHeight=1024;
constexpr double cacheFadeSeconds=.32;
constexpr double settleSeconds=.25,movingFadeSeconds=.10;
double RefreshDistance(const glm::dvec3& camera){
    double distance=.01*MilkyWayModel::auPerKpc;
    for(const auto& nebula:CelestialPhenomena::Nebulae())if(glm::length(camera-nebula.positionAu)<nebula.radiusLy*Astronomy::auPerLightYear*5)
        distance=std::min(distance,nebula.radiusLy*Astronomy::auPerLightYear*.015);
    return distance;
}
constexpr const char* vertex=R"(#version 330 core
out vec2 screenPosition;
void main(){vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));screenPosition=p*2.0-1.0;gl_Position=vec4(screenPosition,0,1);}
)";
bool Linked(unsigned program){GLint linked=0;glGetProgramiv(program,GL_LINK_STATUS,&linked);return linked!=0;}
// The same world-aligned artwork is sampled by the volume and its distant LOD.
// It describes unresolved stellar light, never optical-source eligibility.
constexpr const char* appearance=R"(
uniform sampler2D galacticIllustration;
uniform bool hasIllustration;
uniform float exteriorWeight;
vec3 illustratedLight(vec3 p,float lod){
 // Rotate the illustrated bar onto the existing model's 30-degree axis.
 vec2 planar=mat2(.965925826,.258819045,-.258819045,.965925826)*p.xz;
 vec2 uv=planar/36.0+.5;
 if(any(lessThan(uv,vec2(0))) || any(greaterThan(uv,vec2(1))))return vec3(0);
 vec3 image=lod<0.0?texture(galacticIllustration,uv).rgb:textureLod(galacticIllustration,uv,lod).rgb;
 // Convert the display-referred illustration to a linear artistic light field.
 float edge=smoothstep(0.0,.02,min(min(uv.x,uv.y),min(1.0-uv.x,1.0-uv.y)));
 return pow(max(image,vec3(0)),vec3(2.2))*edge;
}
)";
}
bool MilkyWaySky::Initialize(unsigned starProgram){
    const std::string bake=std::string(R"(#version 330 core
in vec2 screenPosition;out vec4 color;
uniform vec3 cameraKpc;
uniform int marchSteps,nebulaSteps;
uniform vec4 nebula0,nebula1,nebula2,nebula3;
uniform vec3 helixAxis;
float hash3(vec3 p){p=fract(p*.1031);p+=dot(p,p.yzx+33.33);return fract((p.x+p.y)*p.z);}
float cloudNoise(vec3 p){vec3 b=floor(p),f=fract(p);f=f*f*(3.0-2.0*f);
 return mix(mix(mix(hash3(b),hash3(b+vec3(1,0,0)),f.x),mix(hash3(b+vec3(0,1,0)),hash3(b+vec3(1,1,0)),f.x),f.y),
 mix(mix(hash3(b+vec3(0,0,1)),hash3(b+vec3(1,0,1)),f.x),mix(hash3(b+vec3(0,1,1)),hash3(b+vec3(1,1,1)),f.x),f.y),f.z);}
float clouds(vec3 p){return .58*cloudNoise(p*3.7)+.28*cloudNoise(p*11.3+7.0)+.14*cloudNoise(p*32.0+19.0);}
vec3 nebulaLight(vec3 direction,vec4 field,int style){
 vec3 origin=field.xyz;if(length(origin)>5000.0)return vec3(0);float along=dot(origin,direction);
 float discriminant=along*along-dot(origin,origin)+1.0;
 if(discriminant<=0.0)return vec3(0);
 float root=sqrt(discriminant),start=max(0.0,-along-root),finish=-along+root;
 if(finish<=start)return vec3(0);
 float step=(finish-start)/float(nebulaSteps),passing=1.0;vec3 emission=vec3(0);
 for(int i=0;i<40;++i){
  if(i>=nebulaSteps)break;
  vec3 p=origin+direction*(start+(float(i)+.5)*step);
  float radius=length(p),noise=clouds(p*5.0+float(style)*31.0);
  float shell=exp(-pow((radius-.76)/.075,2.0));
  float density=pow(max(noise-.32,0.0),1.7)*8.0*(1.0-smoothstep(.7,1.0,radius));
  vec3 color=mix(vec3(.20,.48,.9),vec3(1.0,.13,.35),smoothstep(.2,.8,noise));
  if(style==1){float z=dot(p,helixAxis),ringRadius=sqrt(max(0.0,dot(p,p)-z*z));float torus=exp(-pow((ringRadius-.66)/.12,2.0)-pow(z/.18,2.0));density=torus*(.5+noise)*3.0+shell*.025;color=mix(vec3(.15,.85,1.0),vec3(1.0,.22,.12),smoothstep(.6,.84,ringRadius));}
  if(style==2){float threads=pow(1.0-abs(sin((p.x+p.z)*31.0+noise*14.0)),3.0);density=(shell*threads*3.0+.15*density);color=mix(vec3(.12,.45,.8),vec3(1.0,.48,.12),shell);}
  if(style==3){float threads=pow(1.0-abs(sin(p.y*51.0+noise*27.0)),4.0);density=shell*threads*4.0;color=mix(vec3(.15,.9,1.0),vec3(1.0,.15,.23),noise);}
  float extinction=density*(style==0?1.2:.4),transmission=exp(-extinction*step);
  emission+=passing*color*density*step*.4;passing*=transmission;
  if(passing<.01)break;
 }
 return emission;
}
)")+MilkyWayModel::ShaderFunctions()+appearance+R"(
void main(){
 vec2 uv=screenPosition*.5+.5;
 float longitude=(uv.x-.5)*6.28318530718,latitude=(uv.y-.5)*3.14159265359;
 vec3 direction=vec3(cos(latitude)*cos(longitude),sin(latitude),cos(latitude)*sin(longitude));
 // The thin stellar/dust region is bounded before marching. A face-on view
 // therefore resolves its vertical scale instead of skipping a thin slab
 // while traversing the entire halo at kiloparsec intervals.
 const vec3 bounds=vec3(18.0,6.0,18.0);
 vec3 inverse=1.0/(sign(direction)*max(abs(direction),vec3(1e-7))+vec3(1e-12));
 vec3 near=(-bounds-cameraKpc)*inverse,far=(bounds-cameraKpc)*inverse;
 vec3 low=min(near,far),high=max(near,far);
 float begin=max(0.0,max(low.x,max(low.y,low.z))),end=min(high.x,min(high.y,high.z));
 vec3 light=vec3(0),transmission=vec3(1);
 float foregroundDust=0.0;
 float grazing=1.0-smoothstep(.12,.46,abs(direction.y));
 if(end>begin){
  float step=(end-begin)/float(marchSteps);
  for(int i=0;i<192;++i){
   if(i>=marchSteps)break;
   float distance=begin+(float(i)+.5)*step;
   vec3 p=cameraKpc+direction*distance;
   // Fade the halo within the volume so no luminous layer ends at the
   // horizontal faces of the integration box.
   float haloFade=1.0-smoothstep(3.0,bounds.y,abs(p.y));
   vec4 density=mwDensities(p);
   float noise=clouds(p),clumping=mix(.12,4.0,smoothstep(.28,.76,noise));
   float dust=density.w*clumping;
   vec3 gasLight=vec3(0);
   float radius=0.0,height=0.0,inner=0.0;
   if(grazing>0.0 || exteriorWeight>0.0){
    radius=length(p.xz);
    height=p.y-mwWarp(p);
    inner=1.0-smoothstep(.5,9.0,radius);
   }
   if(grazing>0.0){
    // Follow a broken dust layer across the galactic plane. Its height and
    // opacity vary in world space, so foreground clouds naturally cross
    // the brighter stellar bulge during a flyby.
    float folds=cloudNoise(vec3(p.x*2.7,9.4,p.z*2.7));
    float laneHeight=height-(folds-.5)*.42;
    float dustWidth=mix(.065,.20,noise);
    float layer=exp(-abs(laneHeight)/dustWidth)*exp(-radius/5.2);
    float filaments=smoothstep(.36,.66,.64*noise+.36*folds);
    dust+=grazing*layer*filaments*(1.35+2.6*inner)*(1.0-smoothstep(13.0,16.0,radius));

    // A ragged chain of cold molecular clouds on the near side of the disk
    // breaks up the bright band, with gas glowing at the edges of some knots.
    vec3 cloudPoint=vec3(p.x*9.0,height*25.0,p.z*9.0);
    float knots=cloudNoise(cloudPoint+vec3(8.2,17.6,3.1));
    float cloudShape=mix(noise,knots,.54);
    float rift=exp(-abs(radius-6.8)/2.2)*exp(-abs(laneHeight)/.17);
    float denseCloud=smoothstep(.40,.70,cloudShape);
    dust+=grazing*rift*denseCloud*denseCloud*4.2;
    float cloudEdges=smoothstep(.31,.51,cloudShape)*(1.0-smoothstep(.55,.73,cloudShape));
    float ionized=smoothstep(.55,.84,folds);
    gasLight=grazing*density.y*cloudEdges*mix(vec3(.27,.47,1.0)*.28,
        vec3(1.0,.21,.36)*1.50,ionized);
   }
   vec3 opticalDepth=dust*haloFade*step*vec3(1.6,2.15,3.1);
   foregroundDust+=opticalDepth.g*(1.0-smoothstep(1.8,3.0,distance));
   vec3 passing=exp(-opticalDepth);
   vec3 emission=(density.x*vec3(.96,.84,.69)+density.y*vec3(.53,.70,1.0)*(.45+noise)
        +density.z*vec3(1.0,.69,.43))*.055;
   if(hasIllustration){
    vec3 art=illustratedLight(p,1.5);
    float structure=.65+.7*smoothstep(.25,.8,noise);
    vec3 coarse=illustratedLight(p,4.0);
    float detail=clamp(dot(art,vec3(.2126,.7152,.0722))/max(.004,dot(coarse,vec3(.2126,.7152,.0722))),.25,2.5);
    // A face-on illustration already integrates the whole stellar column.
    // Inside the disk, use local 3D emissivity, avoiding an all-sky blue fog.
    vec3 interior=(density.x*vec3(.96,.85,.72)*.10
        +density.y*vec3(.55,.73,1.0)*.40+density.z*vec3(1.0,.76,.46)*.003)*structure*detail;
    if(grazing>0.0){
     float cloudsOfStars=smoothstep(.29,.67,noise);
     interior+=grazing*(density.x*vec3(1.0,.79,.69)*(.065+.36*inner)
         +density.z*vec3(1.0,.72,.59)*.16)*mix(.18,1.85,cloudsOfStars);
    }
    // The exterior is one continuous 3D light field, not parallel image
    // sheets. Footprint filtering suppresses repeated texture detail along
    // long grazing paths; a single midplane residual resolves distant arms.
    emission=interior;
    if(exteriorWeight>0.0){
     float planarStep=step*length(direction.xz);
     float lod=max(3.5,log2(max(1.0,planarStep*float(textureSize(galacticIllustration,0).x)/36.0)));
     vec3 column=illustratedLight(p,lod);
     float scale=mix(.18,.63,exp(-radius*radius/8.0));
     vec3 exterior=column*exp(-abs(height)/scale)/(2.0*scale)*.8;
     if(grazing>0.0){
      // Keep the cool outer disk and bring out pearl and copper tones where
      // warm stellar light crosses the dusty inner galaxy.
      float stellarLight=dot(exterior,vec3(.2126,.7152,.0722));
      vec3 pearl=stellarLight*mix(vec3(.95,.98,1.09),vec3(1.30,1.02,.80),inner);
      float textureContrast=mix(.58,1.42,smoothstep(.24,.76,noise));
      exterior=mix(exterior,mix(exterior,pearl,.67)*textureContrast,grazing);
      float thickScale=scale*1.85;
      vec3 thickDisk=column*vec3(1.12,.92,.70)*exp(-abs(height)/thickScale)/(2.0*thickScale)*.8;
      exterior=mix(exterior,thickDisk,grazing*(.14+.18*inner));
     }
     emission=mix(interior,exterior,exteriorWeight);
    }
   }
   emission=(emission+gasLight)*haloFade*step;
   vec3 integral=(vec3(1)-passing)/max(opticalDepth,vec3(.0001));
   // For vanishing extinction, lim((1-exp(-tau))/tau)=1.
   integral=mix(integral,vec3(1),lessThan(opticalDepth,vec3(.0001)));
   light+=transmission*emission*integral;
   transmission*=passing;
   if(max(transmission.r,max(transmission.g,transmission.b))<.001)break;
  }
 }
 light+=nebulaLight(direction,nebula0,0)+nebulaLight(direction,nebula1,1)
     +nebulaLight(direction,nebula2,2)+nebulaLight(direction,nebula3,3);
 color=vec4(clamp(light,vec3(0),vec3(200)),min(foregroundDust,12.0));
}
)";
    const std::string display=std::string(R"(#version 330 core
in vec2 screenPosition;out vec4 color;
uniform mat4 inverseViewProjection;
uniform mat3 worldToGalactic;
uniform sampler2D milkyWay;
uniform sampler2D previousMilkyWay;
uniform float cacheBlend;
uniform float diffuseGain;
uniform bool currentPreview,previousPreview;
uniform vec3 cameraKpc;
)")+MilkyWayModel::ShaderFunctions()+appearance+R"(
vec3 cachedLight(sampler2D field,vec2 uv,bool preview){
 vec3 light=texture(field,uv).rgb;
 if(preview){
  // Prefilter the low-resolution preview rather than showing high-frequency
  // aliasing from a deliberately coarse ray march. Resolved stars are in a
  // separate pass and retain their normal sharpness.
  vec2 texel=1.0/vec2(textureSize(field,0));
  light=light*.25+.1875*(texture(field,uv+vec2(texel.x,0)).rgb+texture(field,uv-vec2(texel.x,0)).rgb
      +texture(field,uv+vec2(0,texel.y)).rgb+texture(field,uv-vec2(0,texel.y)).rgb);
 }
 return light;
}
void main(){
 vec4 q=inverseViewProjection*vec4(screenPosition,1,1);
 vec3 ray=normalize(worldToGalactic*normalize(q.xyz));
 vec2 uv=vec2(atan(ray.z,ray.x)/6.28318530718+.5,asin(clamp(ray.y,-1.0,1.0))/3.14159265359+.5);
 vec3 light=mix(cachedLight(previousMilkyWay,uv,previousPreview),cachedLight(milkyWay,uv,currentPreview),cacheBlend);
 float weight=hasIllustration?exteriorWeight*smoothstep(.12,.40,abs(ray.y)):0.0;
 if(weight>0.0){
  // Only one forward intersection can contribute resolved texture detail.
  // In particular, never project the galaxy behind the observer onto the
  // opposite hemisphere or evaluate unbounded warp far outside the disk.
  float along=-cameraKpc.y/ray.y;
  vec3 mid=cameraKpc+ray*along;
  for(int k=0;k<4;++k){
   if(length(mid.xz)>18.0)break;
   along=(mwWarp(mid)-cameraKpc.y)/ray.y;
   mid=cameraKpc+ray*along;
  }
  if(along>0.0 && length(mid.xz)<18.0 && abs(mid.y-mwWarp(mid))<.05){
   // Blend only the high-frequency residual. The broad disk/bulge and its
   // finite thickness come from the same cached volume at every view angle.
   vec3 fine=illustratedLight(mid,-1.0)-illustratedLight(mid,3.5);
   light+=fine*.8*weight/max(abs(ray.y),.12);
  }
 }
 color=vec4(max(light,vec3(0))*mix(diffuseGain,1.0,exteriorWeight),0);
}
)";
    bakeProgram=compileShaderProgram(vertex,bake.c_str());
    displayProgram=compileShaderProgram(vertex,display.c_str());
    if(!Linked(bakeProgram)||!Linked(displayProgram)){Release();return false;}
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(bakeProgram,name);};
        bakeUniform={
            .cameraKpc=loc("cameraKpc"), .marchSteps=loc("marchSteps"), .nebulaSteps=loc("nebulaSteps"),
            .exteriorWeight=loc("exteriorWeight"), .hasIllustration=loc("hasIllustration"),
            .galacticIllustration=loc("galacticIllustration"), .helixAxis=loc("helixAxis"),
        };
    }
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(displayProgram,name);};
        displayUniform={
            .inverseViewProjection=loc("inverseViewProjection"), .worldToGalactic=loc("worldToGalactic"),
            .milkyWay=loc("milkyWay"), .previousMilkyWay=loc("previousMilkyWay"),
            .cacheBlend=loc("cacheBlend"), .diffuseGain=loc("diffuseGain"),
            .currentPreview=loc("currentPreview"), .previousPreview=loc("previousPreview"),
            .cameraKpc=loc("cameraKpc"), .exteriorWeight=loc("exteriorWeight"),
            .hasIllustration=loc("hasIllustration"), .galacticIllustration=loc("galacticIllustration"),
        };
    }
    if(starProgram){
        const auto loc=[starProgram](const char* name){return glGetUniformLocation(starProgram,name);};
        dustUniform={
            .galacticDustEnabled=loc("galacticDustEnabled"), .galacticDust=loc("galacticDust"),
            .previousGalacticDust=loc("previousGalacticDust"), .worldToGalactic=loc("worldToGalactic"),
            .galacticDustBlend=loc("galacticDustBlend"),
        };
    }
    static_assert(std::extent_v<decltype(nebulaLocations)> ==
        std::tuple_size_v<std::remove_cvref_t<decltype(CelestialPhenomena::Nebulae())>>);
    for(size_t i=0;i<CelestialPhenomena::Nebulae().size();++i)
        nebulaLocations[i]=glGetUniformLocation(bakeProgram,("nebula"+std::to_string(i)).c_str());
    std::filesystem::path artPath="assets/galactic/milky-way-nasa.jpg";
#ifdef _WIN32
    wchar_t executable[32768];const auto length=GetModuleFileNameW(nullptr,executable,32768);
    if(length>0 && length<32768)artPath=std::filesystem::path(executable).parent_path()/artPath;
#endif
    illustration=AssetManager::LoadTexture(artPath.string().c_str(),false);
    if(illustration){glBindTexture(GL_TEXTURE_2D,illustration);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);}
    glGenVertexArrays(1,&vao);glGenTextures(1,&texture);glGenTextures(1,&previousTexture);
    for(auto id:{texture,previousTexture}){
    glBindTexture(GL_TEXTURE_2D,id);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,cacheWidth,cacheHeight,0,GL_RGBA,GL_FLOAT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
    glGenFramebuffers(1,&framebuffer);glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
    const bool complete=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER,0);glBindTexture(GL_TEXTURE_2D,0);
    if(!complete){Release();return false;}
    return true;
}
void MilkyWaySky::Bake(const glm::dvec3& camera,bool moving) const {
    GLint target,viewport[4];glGetIntegerv(GL_FRAMEBUFFER_BINDING,&target);glGetIntegerv(GL_VIEWPORT,viewport);
    if(valid){std::swap(texture,previousTexture);std::swap(textureWidth,previousWidth);previousMoving=bakedMoving;}
    blending=valid;
    const int width=moving?1024:cacheWidth;
    if(textureWidth!=width){
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,width,width/2,0,GL_RGBA,GL_FLOAT,nullptr);
        textureWidth=width;
    }
    glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
    glViewport(0,0,width,width/2);
    glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glUseProgram(bakeProgram);
    const auto local=glm::vec3(MilkyWayModel::ToModelKpc(camera));
    glUniform3fv(bakeUniform.cameraKpc,1,glm::value_ptr(local));
    glUniform1i(bakeUniform.marchSteps,moving?48:192);
    glUniform1i(bakeUniform.nebulaSteps,moving?20:40);
    glUniform1f(bakeUniform.exteriorWeight,illustration?static_cast<float>(MilkyWayModel::ExteriorWeight(glm::dvec3(local))):0.f);
    glUniform1i(bakeUniform.hasIllustration,illustration?1:0);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,illustration);
    glUniform1i(bakeUniform.galacticIllustration,0);
    const auto frame=glm::transpose(MilkyWayModel::Orientation());
    const auto helixAxis=glm::vec3(glm::normalize(frame*CelestialPhenomena::Nebulae()[1].positionAu));
    glUniform3fv(bakeUniform.helixAxis,1,glm::value_ptr(helixAxis));
    for(size_t i=0;i<CelestialPhenomena::Nebulae().size();++i){
        const auto& nebula=CelestialPhenomena::Nebulae()[i];
        const auto origin=glm::vec3(frame*(camera-nebula.positionAu)/(nebula.radiusLy*Astronomy::auPerLightYear));
        glUniform4f(nebulaLocations[i],origin.x,origin.y,origin.z,1);
    }
    glBindVertexArray(vao);glDrawArrays(GL_TRIANGLES,0,3);
    glBindFramebuffer(GL_FRAMEBUFFER,target);glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    bakedCamera=camera;lastBake=glfwGetTime();valid=true;bakedMoving=moving;
    fadeSeconds=moving?movingFadeSeconds:cacheFadeSeconds;++builds;
}
bool MilkyWaySky::MovingQuality() const {return adaptive && glfwGetTime()-lastMotion<settleSeconds;}
void MilkyWaySky::ObserveCamera(const glm::dvec3& camera,double seconds,float fieldOfView,int height) const {
    if(!adaptive)return;
    if(!motionSampleValid){sampledCamera=camera;motionSampleValid=true;return;}
    const double displacement=glm::length(camera-sampledCamera);sampledCamera=camera;
    if(!std::isfinite(displacement) || !std::isfinite(seconds) || seconds<=0)return;
    const auto p=MilkyWayModel::ToModelKpc(camera);
    double distance=std::max(.1,glm::length(p)-18.0)*MilkyWayModel::auPerKpc;
    for(const auto& nebula:CelestialPhenomena::Nebulae()){
        const double radius=nebula.radiusLy*Astronomy::auPerLightYear;
        distance=std::min(distance,std::max(radius*.1,glm::length(camera-nebula.positionAu)-radius));
    }
    const double pixelsPerRadian=std::max(1,height)/(2*std::tan(glm::radians(glm::clamp(static_cast<double>(fieldOfView),1.0,150.0))*.5));
    const double pixelsPerSecond=displacement/seconds/distance*pixelsPerRadian;
    // Hysteresis avoids alternating quality near a speed boundary. Use actual
    // translation and projected parallax, never the selected flight-speed dial.
    if(pixelsPerSecond>(MovingQuality()?15.0:30.0))lastMotion=glfwGetTime();
}
bool MilkyWaySky::NeedsFrame(const glm::dvec3& camera) const {
    // Draw the terminal blend=1 frame before paused-frame reuse resumes.
    // Elapsed time alone would leave the last intermediate image frozen.
    return !valid || (blending && lastDrawBlend<1.f) || MovingQuality()!=bakedMoving
        || glm::length(camera-bakedCamera)>RefreshDistance(camera);
}
float MilkyWaySky::BlendFraction() const {
    const float t=blending?glm::clamp(static_cast<float>((glfwGetTime()-lastBake)/fadeSeconds),0.f,1.f):1.f;
    return t*t*t*(t*(6*t-15)+10);
}
void MilkyWaySky::Render(const glm::mat4& vp,const glm::dvec3& camera,float diffuseGain) const {
    if(!displayProgram)return;
    const bool depth=glIsEnabled(GL_DEPTH_TEST)==GL_TRUE,blend=glIsEnabled(GL_BLEND)==GL_TRUE;
    GLboolean depthMask;glGetBooleanv(GL_DEPTH_WRITEMASK,&depthMask);
    GLint srcRgb,dstRgb,srcAlpha,dstAlpha;glGetIntegerv(GL_BLEND_SRC_RGB,&srcRgb);glGetIntegerv(GL_BLEND_DST_RGB,&dstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcAlpha);glGetIntegerv(GL_BLEND_DST_ALPHA,&dstAlpha);
    // Finish the visible fade before replacing either texture, even if travel
    // continues past the next translation threshold during a slow frame.
    const bool moving=MovingQuality();
    const bool translated=glm::length(camera-bakedCamera)>RefreshDistance(camera);
    if(!valid || ((moving!=bakedMoving || (translated && glfwGetTime()-lastBake>=(moving?movingFadeSeconds:cacheFadeSeconds)))
        && (!blending || lastDrawBlend>=1.f)))Bake(camera,moving);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
    glUseProgram(displayProgram);const auto inverse=glm::inverse(vp);
    const auto orientation=glm::mat3(glm::transpose(MilkyWayModel::Orientation()));
    glUniformMatrix4fv(displayUniform.inverseViewProjection,1,GL_FALSE,glm::value_ptr(inverse));
    glUniformMatrix3fv(displayUniform.worldToGalactic,1,GL_FALSE,glm::value_ptr(orientation));
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
    glUniform1i(displayUniform.milkyWay,0);
    glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,blending?previousTexture:texture);
    glUniform1i(displayUniform.previousMilkyWay,2);
    lastDrawBlend=BlendFraction();
    glUniform1f(displayUniform.cacheBlend,lastDrawBlend);
    glUniform1f(displayUniform.diffuseGain,diffuseGain);
    glUniform1i(displayUniform.currentPreview,bakedMoving);
    glUniform1i(displayUniform.previousPreview,blending?previousMoving:bakedMoving);
    const auto local=glm::vec3(MilkyWayModel::ToModelKpc(camera));
    glUniform3fv(displayUniform.cameraKpc,1,glm::value_ptr(local));
    glUniform1f(displayUniform.exteriorWeight,illustration?static_cast<float>(MilkyWayModel::ExteriorWeight(glm::dvec3(local))):0.f);
    glUniform1i(displayUniform.hasIllustration,illustration?1:0);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,illustration);
    glUniform1i(displayUniform.galacticIllustration,1);
    glBindVertexArray(vao);glDrawArrays(GL_TRIANGLES,0,3);glBindVertexArray(0);
    glBlendFuncSeparate(srcRgb,dstRgb,srcAlpha,dstAlpha);glDepthMask(depthMask);
    glActiveTexture(GL_TEXTURE0);
    if(!blend)glDisable(GL_BLEND);if(depth)glEnable(GL_DEPTH_TEST);
}
void MilkyWaySky::BindForegroundDust(bool enabled) const {
    const bool useDust=valid && enabled;
    glUniform1i(dustUniform.galacticDustEnabled,useDust);
    glUniform1i(dustUniform.galacticDust,4);
    glUniform1i(dustUniform.previousGalacticDust,5);
    if(!useDust)return;
    const auto orientation=glm::mat3(glm::transpose(MilkyWayModel::Orientation()));
    glUniformMatrix3fv(dustUniform.worldToGalactic,1,GL_FALSE,glm::value_ptr(orientation));
    glUniform1f(dustUniform.galacticDustBlend,lastDrawBlend);
    glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,texture);
    glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,blending?previousTexture:texture);
    glActiveTexture(GL_TEXTURE0);
}
void MilkyWaySky::Release(){
    if(bakeProgram)glDeleteProgram(bakeProgram);if(displayProgram)glDeleteProgram(displayProgram);
    if(vao)glDeleteVertexArrays(1,&vao);if(texture)glDeleteTextures(1,&texture);if(previousTexture)glDeleteTextures(1,&previousTexture);if(framebuffer)glDeleteFramebuffers(1,&framebuffer);
    if(illustration)glDeleteTextures(1,&illustration);illustration=0;
    bakeProgram=displayProgram=vao=texture=previousTexture=framebuffer=0;valid=false;blending=false;builds=0;
    textureWidth=previousWidth=cacheWidth;motionSampleValid=false;lastMotion=-1e30;bakedMoving=previousMoving=false;
}
