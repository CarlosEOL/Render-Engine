#pragma once
#include "RaceCircuits.h"
#include "Astronomy.h"
#include "Atmosphere.h"
#include "PlanetTerrain.h"
#include "EarthExcavation.h"
#include "GrassPressure.h"
#include "PlanetWeather.h"
#include "SurfaceMaterial.h"
#include "TreeGeometry.h"
#include "SurfaceCollision.h"
#include "glad/glad.h"
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/type_precision.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

unsigned int compileShaderProgram(const char*,const char*);

// Local, deterministic visual ecology. It does not claim observed extrasolar life.
class PlanetVegetation {
public:
    struct Profile {unsigned seed;double radiusMetres,temperature;float seaLevel;bool life;bool earthPoles=false;};
    struct Habitat {float elevation=0,grass=0,forest=0;int species=0;bool suitable=false;float moisture=0,water=0,treeLine=1;};
    static float Unit(unsigned value){value^=value>>16;value*=0x7feb352du;value^=value>>15;value*=0x846ca68bu;value^=value>>16;return (value&0xffffffu)/16777215.f;}
    static const char* ShaderFunctions(){return R"(
float vegetationMoisture(vec3 n,float seed){
 return .53+.22*sin(n.x*13.0+seed*.001)*cos(n.z*17.0-seed*.0007)
  +.12*sin(n.y*31.0+n.z*8.0)-.16*exp(-pow(abs(abs(n.y)-.43)/.12,2.0));
}
vec3 grasslandAlbedo(float wet){
 return mix(vec3(.23,.205,.105),vec3(.105,.161,.069),smoothstep(.30,.54,wet));
}
)";}
    static Habitat Sample(const Profile& p,const glm::dvec3& direction){
        Habitat h;if(!p.life || p.radiusMetres<1000)return h;
        if(p.earthPoles)if(const auto* pad=Racing::Nearby(direction);pad && pad->Edge(direction)<0)return h;
        const auto n=glm::normalize(glm::vec3(direction));
        // One detailed sample supplies both planting height and shoreline.
        const bool mapped=p.earthPoles && PlanetTerrain::HasEarthMap();
        const auto geography=mapped?PlanetTerrain::EarthGeography(n,true):glm::vec3(0);
        const float height=mapped?PlanetTerrain::EarthHeight(geography):
            PlanetTerrain::SurfaceElevation(n,p.seed,0,p.seaLevel,1,0,false,nullptr,p.earthPoles,0,!p.earthPoles);
        h.water=std::max(geography.y,geography.z);
        h.elevation=height*.003f;
        if(p.earthPoles && (n.y>.90f || n.y<-.84f))return h;
        const double altitude=(height-p.seaLevel)*.003*p.radiusMetres;
        const double temperature=p.temperature+8-28*n.y*n.y-std::max(altitude,0.)*.005;
        const float moisture=.53f+.22f*std::sin(n.x*13+p.seed*.001f)*std::cos(n.z*17-p.seed*.0007f)
            +.12f*std::sin(n.y*31+n.z*8)-.16f*std::exp(-std::pow((std::abs(n.y)-.43f)/.12f,2));
        h.moisture=moisture;
        const bool dryLand=mapped?h.water<.15f:height>p.seaLevel+.006f;
        h.suitable=dryLand && height<std::max(.18f,p.seaLevel+.11f)
            && altitude<2200 && temperature>265 && temperature<312 && moisture>.30f;
        if(!h.suitable)return h;
        if(mapped)h.treeLine=1.f-glm::smoothstep(1600.f,2200.f,float(altitude));
        h.species=(temperature<281 || (mapped && altitude>1250.))?1:temperature>294 && std::abs(n.y)<.45f?2:0;
        h.forest=glm::smoothstep(.42f,.68f,moisture)*.75f;
        h.grass=(1-glm::smoothstep(.65f,.82f,moisture))*glm::smoothstep(.30f,.42f,moisture);
        return h;
    }
    bool Initialize(){
        const char* vertex=R"(#version 330 core
layout(location=0) in vec3 position;layout(location=1) in vec3 color;
layout(location=2) in vec4 centreScale;layout(location=3) in vec4 variation;
layout(location=4) in vec2 uv;layout(location=5) in float card;
layout(location=6) in vec3 vertexNormal;
layout(location=7) in vec4 deformation; // tangent wind xy, contact zw
uniform mat4 viewProjection;uniform mat3 localFrame;uniform int species;
uniform vec4 plantWeather;
out vec3 material,relativeMetres,worldNormal;out vec2 spriteUv;out float mode,fade;
out float plantHeight,ambientVisibility;
void main(){
 vec3 p=position*centreScale.w;
 vec3 n=vertexNormal;
 float c=cos(variation.x),s=sin(variation.x);
 mat2 turn=mat2(c,-s,s,c);p.xz=turn*p.xz;n.xz=turn*n.xz;
 bool grass=card>.5 && card<1.5;
 float pressure=grass?min(1.,length(deformation.zw)):0.;
 vec2 windBend=deformation.xy*(1.-pressure);
 float height=grass?1.15:(species==1?15.6:13.3);
 float flex=max(position.y,0.0)/height;
 plantHeight=clamp(flex,0.0,1.0);
 // Occlusion is attached to the unbent crown and follows the gust.
 // Conifer tiers narrow toward the leader. Palm fronds shade their bases.
 float radius=species==1?max(.4,4.0*(1.-plantHeight)):4.6;
 float edge=smoothstep(.06,1.,length(position.xz)/radius);
 float top=smoothstep(.54,1.,plantHeight);
 ambientVisibility=.44+.56*mix(edge,1.,top);
 if(card>2.5)ambientVisibility*=mix(.62,1.,uv.y);
 if(card<.5)ambientVisibility*=mix(.57,1.,smoothstep(0.,.12,plantHeight));
 if(card>2.5){
  // Keep the petiole attached while gusts curl the tip. The phase is
  // anchored in the unbent canopy, independent of camera motion.
  float wave=sin(3.0*plantWeather.w+variation.y+dot(position,vec3(.83,.54,1.17)));
  float load=min(length(windBend),1.0);
  float tip=uv.y*uv.y;
  float curl=wave*load*(species==1?.047:.12);
  p.y+=tip*(curl-.065*plantWeather.y)*centreScale.w;
  p.xz+=vec2(-windBend.y,windBend.x)*(.05*wave*tip*centreScale.w);
  n.xz+=windBend*(curl*uv.y*n.y);
 }
 p.xz+=windBend*(flex*flex*centreScale.w);
 // Transform the smooth normal by the inverse transpose of the bend.
 n.y-=2.0*flex*dot(windBend,n.xz)/height;
 if(grass){
  // A loaded tip drops as the stem bows. Keep both the displacement
  // and its slope zero at the soil, including the crosswind flutter.
  float wave=sin(plantWeather.w+variation.y+2.6*uv.x);
  vec2 flutter=vec2(-windBend.y,windBend.x)*(.17*wave);
  float droop=.36*dot(windBend,windBend)+(.035*plantWeather.x+.074*plantWeather.y)*(1.-pressure);
  p.xz+=flutter*(flex*flex*flex*centreScale.w);
  p.y*=1.-droop*flex*flex;
  n.y=(n.y-3.*flex*flex*dot(flutter,n.xz)/height)/max(.28,1.-3.*droop*flex*flex);
  if(pressure>.0001){
   // Pivot above the buried 6 cm base. Keep a short stubble so the
   // flattened stem lies along the soil instead of vanishing beneath it.
   float stem=max(0.,p.y-(.06+.03*centreScale.w));
   float angle=1.53*pressure;
   vec2 lean=(deformation.zw/pressure)*sin(angle);
   float rise=cos(angle);
   p.xz+=lean*stem;
   p.y-=(1.-rise)*stem;
   if(stem>0.){
    n.y=(n.y-dot(lean,n.xz))/rise;
    // Both faces of a pressed blade receive sky light.
    n.y=mix(n.y,abs(n.y),smoothstep(.30,.85,pressure));
    n=normalize(n);
   }
  }
 }
 vec3 relative=centreScale.xyz+localFrame*p/149597870700.0;
 gl_Position=viewProjection*vec4(relative,1);relativeMetres=relative*149597870700.0;
 worldNormal=localFrame*n;material=color*variation.z;spriteUv=uv;mode=card;fade=variation.w;
})";
        const auto fragment=std::string("#version 330 core\n")+PlanetWeather::LightningShaderFunctions()
            +Atmosphere::SunlightShaderFunctions()+ShaderFunctions()+SurfaceMaterial::GLSL+R"(
in vec3 material,relativeMetres,worldNormal;in vec2 spriteUv;in float mode,fade;
in float plantHeight,ambientVisibility;
uniform vec4 plantWeather;
uniform vec3 sunlight,radial;uniform int species;out vec4 result;
uniform vec3 plantAir; // Planet radius (km), local height fraction, density
float hash(vec2 p){return fract(sin(dot(p,vec2(12.9898,78.233)))*43758.5453);}
float ellipse(vec2 p,vec2 radii){return 1.0-smoothstep(.87,1.08,length(p/radii));}
float spray(vec2 q,int kind){
 float x=abs(q.x);
 float stem=1.0-smoothstep(.015,.045,x);
 if(kind==1){
  float spread=.90*pow(max(0.0,1.0-q.y),.58)*smoothstep(0.0,.16,q.y);
  float rows=q.y*13.0-x*2.10+.11*sin(q.y*27.0+x*5.0);
  float teeth=1.0-smoothstep(.24,.44,abs(fract(rows)-.5));
  float envelope=1.0-smoothstep(spread-.03,spread+.02,x);
  return max(stem,envelope*mix(teeth,1.0,1.0-smoothstep(.04,spread+.08,x)));
 }
 float leaves=0.0;
 for(int leaf=0;leaf<7;++leaf){
  float t=float(leaf)/6.0;
  float span=(.67+.24*sin(float(leaf)*1.86))*(1.0-.52*t);
  float y=.10+.12*float(leaf)+.017*step(0.0,q.x);
  vec2 d=vec2(x-span*.48,q.y-y-x*.14);
  leaves=max(leaves,ellipse(d,vec2(span*.53,.076-.019*t)));
 }
 return max(stem,leaves);
}
void main(){
 float noise=hash(floor(gl_FragCoord.xy));
 if(fade>=0.0?noise>fade:noise<=-fade)discard;
 bool wood=mode<.5;
 vec3 shadingNormal=worldNormal;
 vec3 albedo=material;
 vec3 meadow=grasslandAlbedo(plantWeather.z);
 float visibility=ambientVisibility;
 if(mode>.5 && mode<3.5){
  vec2 q=spriteUv;float coverage=0;bool trunk=false;
  if(mode<1.5){
   // Ten blades per card. Each bows less than one cell, so only the
   // current blade and its immediate neighbours can cover this pixel.
   float cell=q.x*10.,aa=max(fwidth(cell),.002);
   float across=0.,along=0.,vigor=0.;
   for(int offset=-1;offset<=1;++offset){
    float blade=floor(cell)+float(offset);
    if(blade<0. || blade>=10.)continue;
    float seed=fract(blade*.618034+material.g*3.27);
    float y=q.y/(.49+.50*seed);
    float lean=fract(blade*.382+material.g*5.9)-.5;
    if(blade==0.)lean=abs(lean);
    if(blade==9.)lean=-abs(lean);
    float x=cell-blade-.5-lean*(.24+1.24*y*y);
    float width=(.16+.05*seed)*sqrt(max(0.,1.-y));
    float mask=(1.-smoothstep(width-aa,width+aa,abs(x)))*(1.-smoothstep(.96,1.,y));
    if(mask>coverage){
     coverage=mask;
     across=x/max(.02,width);along=y;vigor=seed;
    }
   }
   // A rolled blade has two differently lit flanks and a pale central vein.
   vec3 lateral=cross(radial,worldNormal);
   shadingNormal+=lateral*(.43*across+.17*(vigor-.5));
   float vein=(1.-smoothstep(.0,.23,abs(across)))*(1.-smoothstep(.01,.12,aa));
   float dryTip=smoothstep(.62,1.,along)*(1.-vigor)*(1.-plantWeather.x);
   visibility=mix(.28,1.,smoothstep(0.,.82,along))*(.91+.09*abs(across));
   albedo*=meadow*mix(vec3(.74,.78,.76),vec3(1.18,1.14,1.05),along);
   albedo*=mix(vec3(1.),vec3(1.29,.94,.82),dryTip)+.11*vein;
  }else if(mode<2.5){
   float x=q.x-.5,y=q.y;
   trunk=abs(x)<mix(.034,.010,y) && y<.78;
   if(species==1){
    float tiers=.70+.30*fract(y*10.0);
    coverage=(1.0-smoothstep(.0,.021,abs(x)-.56*(1.0-y)*tiers))*smoothstep(.13,.22,y);
   }
   else if(species==2){
    float span=abs(x);
    float fronds=abs(y-(.82+.54*span-1.52*span*span));
    coverage=(1.0-smoothstep(.026,.07,fronds))*(1.0-smoothstep(.39,.49,span));
    coverage=max(coverage,ellipse(vec2(x,y-.83),vec2(.25,.105)));
    trunk=abs(x-.07*y*y)<mix(.032,.010,y) && y<.86;
   }else{
    coverage=ellipse(vec2(x+.19,y-.61),vec2(.25,.23));
    coverage=max(coverage,ellipse(vec2(x-.18,y-.68),vec2(.27,.23)));
    coverage=max(coverage,ellipse(vec2(x+.034,y-.80),vec2(.29,.19)));
   }
   vec3 foliage=species==1?vec3(.068,.114,.065):vec3(.098,.164,.069);
   visibility=.54+.46*max(smoothstep(.44,.98,y),smoothstep(.07,.42,abs(x)));
   float mottling=.86+.10*sin(x*53.0+y*21.0)*sin(y*38.0-x*19.0);
   float openings=sin(x*58.0+y*27.0)*sin(y*75.0-x*34.0);
   coverage-=.58*smoothstep(.23,.80,openings)*(1.0-smoothstep(.16,.94,1.0-y));
   if(trunk && coverage<.5){wood=true;coverage=1.0;albedo*=vec3(.20,.12,.055);}
   else albedo*=foliage*mottling;
  }else{
   vec2 leafUv=vec2(q.x*2.0-1.0,q.y);
   coverage=spray(leafUv,species);
   albedo*=.88+.21*q.y+.10*sin(q.y*39.0+abs(leafUv.x)*3.0);
  }
  if(coverage<.5)discard;
 }
 if(mode<.5){
  // Bark UV wraps once per branch. Fade the relief as its grooves become
  // subpixel, especially on the small twigs of the middle LOD.
  float detail=1.0-smoothstep(.008,.037,fwidth(spriteUv.x));
  float phase=spriteUv.x*81.681+sin(spriteUv.y*1.7)*.68;
  float ribs=sin(phase);
  float grain=sin(spriteUv.x*150.796+spriteUv.y*.64);
  float ridges=.67+.24*smoothstep(-.62,.46,ribs)+.12*smoothstep(-.72,.55,grain);
  albedo*=mix(.91,ridges,detail);
  shadingNormal+=cross(radial,shadingNormal)*(.21*cos(phase)*detail);
  if(species==2){
   float rings=spriteUv.y*4.4+.12*sin(spriteUv.x*6.283+spriteUv.y*.73)+.15*sin(spriteUv.y*3.9);
   albedo*=mix(.95,mix(.66,1.0,smoothstep(.03,.28,fract(rings))),detail);
  }
 }
 if(mode>3.5){
  float u=abs(spriteUv.x*2.0-1.0);
  float rib=1.0-smoothstep(.025,.095+fwidth(spriteUv.x),u);
  albedo*=.84+.26*spriteUv.y+.09*rib;
 }
 vec3 up=normalize(radial);
 vec3 view=normalize(-relativeMetres);
 // Keep blade normals fixed in world space. Turning them toward the eye
 // before adding the up vector flips entire grass cards in a moving view.
 vec3 normal=normalize(shadingNormal);
 bool grass=mode>.5 && mode<1.5;
 bool distantTree=mode>1.5 && mode<2.5;
 if(!grass && !wood)albedo=mix(albedo,meadow*(species==1?.72:.94),.24);
 if(grass)normal=normalize(normal+up*.65);
 if(distantTree)normal=normalize(normal*.32+up);
 vec3 sun=normalize(sunlight);
 float sunHeight=dot(up,sun);
 // The ground blocks direct sunlight below the horizon. The sky still
 // contributes blue fill at twilight and a faint base level at night.
 float sky=smoothstep(-.17,.37,sunHeight);
 float storm=clamp(plantWeather.x+plantWeather.y,0.0,1.0);
 // Snow can collect on either face of a leaf.
 float slope=dot(normalize(worldNormal),up);
 float catchment=wood?max(slope,0.0):abs(slope);
 if(mode>1.5 && mode<2.5 && !wood)catchment=.72;
 if(grass)catchment=mix(.58,.14,spriteUv.y);
 float snow=smoothstep(.04,.9,plantWeather.y)*smoothstep(.05,.74,catchment);
 float water=clamp(plantWeather.x*(.55+.45*catchment),0.,1.)*(1.0-snow);
 albedo*=1.0-water*(wood?.39:.24);
 albedo=mix(albedo,vec3(.76,.82,.86),snow);
 // A water film smooths the wax cuticle, but cannot fully cover bark grooves.
 float dry=wood?.87:grass?.71:species==1?.67:.56;
 float roughness=mix(mix(dry,wood?.48:grass?.43:.34,water),.89,snow);
 float f0=mix(mix(.035,.020,water),.018,snow);
 float facing=dot(normal,view);
 vec3 face=(!wood && facing<0.)?-normal:normal;
 vec3 ambient=vec3(.009,.011,.014)+sky*vec3(.074,.095,.123);
 vec3 light=ambient*visibility*pbrAmbient(albedo,roughness,0.,f0,face,view);
 vec3 transmittance=surfaceSunlight(1,plantAir.x,plantAir.y,sunHeight);
 vec3 direct=pow(max(transmittance,vec3(0)),vec3(max(.01,plantAir.z)))*(1.-.71*storm);
 vec3 reflected=pbrDirect(albedo,roughness,0.,f0,face,view,sun);
 if(!wood){
  // Blend reflection and transmission continuously as the viewer crosses
  // the leaf plane. A grass tuft represents several differently tilted blades.
  float diffuse=dot(normal,sun);
  float incidence=mix(max(-diffuse,0.),max(diffuse,0.),smoothstep(-.28,.28,facing));
  reflected=mix(albedo*incidence,reflected,smoothstep(0.,.28,abs(facing)));
  float scatter=pow(max(dot(-sun,view),0.0),4.0);
  float transmitted=max(0.,abs(diffuse)-incidence)*(.68+.32*scatter)*(1.-snow);
  vec3 leaf=reflected+albedo*transmitted*vec3(.65,.88,.40)*(species==1?.78:1.);
  if(grass || distantTree)leaf=mix(leaf,albedo*max(sunHeight,0.),grass?.57:.74);
  light+=direct*leaf*mix(.67,1.,visibility);
 }else{
  light+=direct*reflected*mix(.78,1.,visibility);
 }
 if(weatherLightning.w>.008){
  vec3 delta=weatherLightning.xyz-relativeMetres;
  vec3 flashDir=delta*inversesqrt(max(dot(delta,delta),1.e-8));
  // Query the incident energy before applying the material cosine.
  vec3 flash=lightningIllumination(relativeMetres,flashDir);
  light+=flash*pbrDirect(albedo,roughness,0.,f0,face,view,flashDir);
  if(!wood)light+=flash*albedo*(.68*max(0.,-dot(face,flashDir))*(1.-snow));
 }
 result=vec4(light,0);
 gl_FragDepth=clamp(log2(1.0+length(relativeMetres)/149597870700.0*1e12)/log2(1.0+20000.0*1e12),0.0,.999998);
})";
        program=compileShaderProgram(vertex,fragment.c_str());int linked=0;glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked){Release();return false;}
        for(int species=0;species<3;++species){
            Upload(meshes[species],TreeGeometry::Make(species,true,&wood[species]));
            Upload(meshes[species+3],TreeGeometry::Make(species,false));
            Upload(meshes[species+6],Cards(false,species));
        }
        Upload(meshes[9],Cards(true,0));return true;
    }
    void Render(const Profile& p,const glm::dmat3& rotation,const glm::dvec3& centreRelativeAu,
        const glm::mat4& vp,const glm::vec3& worldFront,double seconds,const PlanetWeather::State& weather,
        const glm::vec4& surfaceFlash,float airDensity,const EarthExcavation::Field& field,
        const GrassPressure& pressure){
        ClearCounts();if(!program || !p.life)return;
        const auto cameraLocal=glm::transpose(rotation)*(-centreRelativeAu)*Astronomy::metresPerAu;
        const auto normal=glm::normalize(cameraLocal);
        // Sample rejects all Earth sites beyond these latitudes. Leave
        // more than twice the 900 m draw radius for roots near the edge.
        // Skip the entire planting grid, including detailed elevation tiles.
        if(p.earthPoles && p.radiusMetres>0){
            const double margin=2000./p.radiusMetres;
            if(normal.y>.90+margin || normal.y<-.84-margin){
                if(!trees.empty() || !grass.empty()){
                    trees.clear();grass.clear();cachedRadius=0;
                }
                return;
            }
        }
        const auto here=Sample(p,normal);
        const double altitude=glm::length(cameraLocal)-p.radiusMetres*(1+here.elevation);
        if(altitude>1800 || altitude<-20)return;
        const glm::i64vec3 key(glm::floor(cameraLocal/64.));
        if(cachedSeed!=p.seed || cachedRadius!=p.radiusMetres || key!=cachedKey || cachedEarth!=p.earthPoles){cachedEarth=p.earthPoles;Generate(p,normal);cachedKey=key;cachedSeed=p.seed;cachedRadius=p.radiusMetres;}
        const auto ref=std::abs(normal.y)<.999999?glm::dvec3(0,1,0):glm::dvec3(1,0,0);
        const auto east=glm::normalize(glm::cross(ref,normal)),north=glm::cross(normal,east);
        treeFrame=glm::dmat3(east,normal,north);
        const glm::mat3 frame(rotation*treeFrame);
        const auto surfaceWind=glm::dvec3(PlanetWeather::SurfaceWind(weather,glm::vec3(normal)));
        const glm::vec2 wind(glm::dot(surfaceWind,east),glm::dot(surfaceWind,north));
        const float speed=glm::length(wind);
        const float load=speed*speed/(speed*speed+144.f);
        const glm::vec2 downwind=wind/std::max(speed,1e-6f),crosswind(-downwind.y,downwind.x);
        // Anchor gusts in planet coordinates so they travel across stationary plants.
        const auto prevailing=glm::dvec3(weather.spectrum[0]);
        const double tau=glm::two_pi<double>();
        const double gustPhase=std::remainder(seconds*.58,tau);
        const double flutterPhase=std::remainder(seconds*2.23,tau);
        for(auto& batch:batches)batch.clear();
        const auto submit=[&](const Plant& plant,bool grass){
            const auto delta=plant.root-cameraLocal;
            const double limit=grass?85.:900.,d2=glm::dot(delta,delta);
            if(d2>limit*limit)return;
            const auto relative=rotation*delta;
            const double distance=std::sqrt(d2);
            // Keep the suit's neighbourhood independent of view direction. A
            // 20 m tree can touch the player even with a 9 m camera boom.
            const bool nearby=!grass && distance<36.;
            if(!nearby){
                if(glm::dot(relative,glm::dvec3(worldFront))<-(grass?2.:18.))return;
                const auto clip=vp*glm::vec4(glm::vec3(relative/Astronomy::metresPerAu),1);
                if(clip.w>0 && (std::abs(clip.x)>clip.w*1.18 || std::abs(clip.y)>clip.w*1.35))return;
            }
            if(grass?lastGrass>=6000:lastTrees>=2000)return;
            if(Unsupported(plant,field))return;
            glm::vec2 bend(0);
            if(load>0){
                const double space=glm::dot(plant.root,prevailing);
                const float gust=static_cast<float>(std::sin(std::remainder(space*2.60,tau)-gustPhase));
                const float flutter=static_cast<float>(std::sin(std::remainder(space*7.23,tau)-flutterPhase+plant.phase));
                const float flex=grass?.74f:plant.species==1?1.10f:plant.species==2?2.45f:1.65f;
                bend=(downwind*(.65f+.29f*gust+.10f*flutter)+crosswind*(.14f*flutter))*(load*flex);
            }
            const glm::vec2 contact=grass?pressure.Sample(plant.root,treeFrame,
                grassHeight*plant.scale,grassRadius*plant.scale):glm::vec2(0);
            const auto emit=[&](int batch,float fade){
                auto& visible=batches[batch];
                if(visible.size()>=static_cast<size_t>(grass?6000:1200))return false;
                visible.push_back({glm::vec4(glm::vec3(relative/Astronomy::metresPerAu),plant.scale),
                    {plant.angle,plant.phase,plant.tint,fade},glm::vec4(bend,contact)});
                return true;
            };
            const float metres=static_cast<float>(distance);
            if(grass){
                if(emit(9,1-glm::smoothstep(50.f,85.f,metres)))++lastGrass;
                return;
            }
            const float close=1-glm::smoothstep(75.f,105.f,metres);
            const float medium=1-glm::smoothstep(275.f,340.f,metres);
            bool submitted=false;
            // A negative threshold selects the other half of the same screen-space mask.
            if(close>0)submitted=emit(plant.species,close);
            if(close<1 && medium>0)submitted=emit(plant.species+3,close>0?-close:medium)||submitted;
            if(medium<1){
                const float fade=1-glm::smoothstep(650.f,900.f,metres);
                submitted=emit(plant.species+6,medium>0?-medium:fade)||submitted;
            }
            if(submitted){
                if(nearby)nearTrees.push_back({plant,bend});
                ++lastTrees;
            }
        };
        for(const auto& plant:trees)submit(plant,false);for(const auto& plant:grass)submit(plant,true);
        const bool culling=glIsEnabled(GL_CULL_FACE)==GL_TRUE;
        glUseProgram(program);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
        glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(vp));
        glUniformMatrix3fv(glGetUniformLocation(program,"localFrame"),1,GL_FALSE,glm::value_ptr(frame));
        const auto radial=glm::vec3(rotation*normal);
        // The host is at the system origin; caller supplies its planet-to-star vector.
        glUniform3fv(glGetUniformLocation(program,"radial"),1,glm::value_ptr(radial));
        glUniform3fv(glGetUniformLocation(program,"sunlight"),1,glm::value_ptr(lightDirection));
        const auto localWeather=PlanetWeather::ConditionsAtView(weather,-centreRelativeAu,
            p.radiusMetres/Astronomy::metresPerAu,rotation,seconds);
        // The planet owns the lightning event, including cloud visibility and
        // whether DXR has taken responsibility for the flash this frame.
        glUniform4fv(glGetUniformLocation(program,"weatherLightning"),1,glm::value_ptr(surfaceFlash));
        glUniform3f(glGetUniformLocation(program,"plantAir"),float(p.radiusMetres*.001),float(here.elevation),airDensity);
        glUniform4f(glGetUniformLocation(program,"plantWeather"),localWeather.rain,localWeather.snow,
            here.moisture,static_cast<float>(flutterPhase));
        for(int batch=0;batch<10;++batch){
            auto& visible=batches[batch];if(visible.empty())continue;
            auto& mesh=meshes[batch];
            glUniform1i(glGetUniformLocation(program,"species"),batch%3);
            glBindVertexArray(mesh.vao);glBindBuffer(GL_ARRAY_BUFFER,mesh.instances);
            glBufferData(GL_ARRAY_BUFFER,visible.size()*sizeof(Instance),visible.data(),GL_DYNAMIC_DRAW);
            glDrawArraysInstanced(GL_TRIANGLES,0,mesh.count,static_cast<int>(visible.size()));
        }
        glBindVertexArray(0);
        if(culling)glEnable(GL_CULL_FACE);
    }
    void TrunkContacts(SurfaceCollision& contacts,unsigned seed,double radius,const EarthExcavation::Field& field)const{
        if(cachedSeed!=seed || cachedRadius!=radius)return;
        if(contacts.IsSuit()){
            for(const auto& [tree,bend]:nearTrees){
                const auto root=tree.root-contacts.centre;
                const double reach=contacts.reach+16.*tree.scale+1.;
                if(glm::dot(root,root)>reach*reach || Unsupported(tree,field))continue;
                // Match the vertex shader's yaw and quadratic wind displacement.
                const float c=std::cos(tree.angle),s=std::sin(tree.angle);
                const auto point=[&](glm::vec3 p){
                    const float flex=std::max(p.y,0.f)/(tree.species==1?15.6f:13.3f);
                    const auto shift=bend*(flex*flex);
                    const glm::dvec3 local(c*p.x+s*p.z+shift.x,p.y,c*p.z-s*p.x+shift.y);
                    return root+treeFrame*(local*double(tree.scale));
                };
                for(const auto& part:wood[tree.species])
                    contacts.Capsule(point(part.a),point(part.b),part.radius*tree.scale);
            }
            return;
        }
        // Large vehicle hulls keep their trunk-only broad collision shape.
        for(const auto& tree:trees){
            const auto root=tree.root-contacts.centre;
            if(glm::dot(root,root)>625. || Unsupported(tree,field))continue;
            const double height=-glm::dot(root,contacts.up);
            if(height<-.9 || height>(tree.species==1?14.9:10.8)*tree.scale+.5)continue;
            const double trunkRadius=tree.species==1?.38:tree.species==2?.35:.52;
            contacts.Edge(root,root,trunkRadius*tree.scale);
        }
    }
    void SetSunlight(const glm::vec3& value){lightDirection=value;}
    size_t LastTrees()const{return lastTrees;}size_t LastGrass()const{return lastGrass;}
    void ClearCounts(){lastTrees=lastGrass=0;nearTrees.clear();}
    void Release(){for(auto& mesh:meshes){if(mesh.vao)glDeleteVertexArrays(1,&mesh.vao);if(mesh.vertices)glDeleteBuffers(1,&mesh.vertices);if(mesh.instances)glDeleteBuffers(1,&mesh.instances);mesh={};}if(program)glDeleteProgram(program);program=0;trees.clear();grass.clear();batches={};cachedSeed=~0u;}
private:
    using Vertex=TreeGeometry::Vertex;
    static constexpr float grassHeight=1.15f,grassRadius=.98f;
    struct Instance{glm::vec4 centreScale,variation,deformation;};
    struct Mesh{unsigned vao=0,vertices=0,instances=0;int count=0;};
    std::array<std::vector<Instance>,10> batches;
    bool cachedEarth=false;
    struct Plant{
        glm::dvec3 root;
        float scale,angle,phase,tint;
        int species;
        float inset=.25f;
        mutable unsigned revision=0;
        mutable bool checked=false,removed=false;
    };
    // Refresh visible roots lazily. A mining hit never regenerates a whole forest.
    bool Unsupported(const Plant& plant,const EarthExcavation::Field& field)const{
        if(field.Volumes().empty())return false;
        if(!plant.checked || plant.revision!=field.Version()){
            plant.removed=field.Contains(plant.root+glm::normalize(plant.root)*double(plant.inset));
            plant.revision=field.Version();plant.checked=true;
        }
        return plant.removed;
    }
    struct NearbyTree{Plant tree;glm::vec2 bend;};
    std::array<std::vector<TreeGeometry::WoodSegment>,3> wood;
    std::vector<NearbyTree> nearTrees;
    glm::dmat3 treeFrame{1};
    static glm::dvec3 Face(int face,double u,double v){
        if(u*u+v*v>=1)return glm::dvec3(0);const double a=std::sqrt(1-u*u-v*v)*(face%2?-1:1);
        switch(face/2){case 0:return {a,u,v};case 1:return {u,a,v};default:return {u,v,a};}
    }
    void Generate(const Profile& p,const glm::dvec3& normal){
        trees.clear();grass.clear();
        for(int face=0;face<6;++face){
            const int axis=face/2;const double component=normal[axis]*(face%2?-1:1);if(component<.5)continue;
            // Orthographic chart coordinates have at least the requested metre
            // footprint even at cube corners; ratio charts shrink it threefold.
            const glm::dvec2 uv=axis==0?glm::dvec2(normal.y,normal.z):axis==1?glm::dvec2(normal.x,normal.z):glm::dvec2(normal.x,normal.y);
            const auto generate=[&](double spacing,int extent,bool grassPatch){
                const glm::ivec2 centre(glm::floor(uv*p.radiusMetres/spacing));
                for(int dy=-extent;dy<=extent;++dy)for(int dx=-extent;dx<=extent;++dx){
                    const int ix=centre.x+dx,iy=centre.y+dy;
                    const unsigned hash=p.seed^static_cast<unsigned>(ix)*73856093u^static_cast<unsigned>(iy)*19349663u^face*83492791u;
                    const double u=(ix+(grassPatch?.5:.15+.7*Unit(hash+3)))*spacing/p.radiusMetres,v=(iy+(grassPatch?.5:.15+.7*Unit(hash+7)))*spacing/p.radiusMetres;
                    if(std::abs(u)>1 || std::abs(v)>1)continue;
                    const auto n=Face(face,u,v);if(glm::length(n)<.5 || std::abs(n[axis])+1e-12<std::max({std::abs(n.x),std::abs(n.y),std::abs(n.z)}))continue;
                    const auto h=Sample(p,n);if(!h.suitable)continue;
                    if(grassPatch?h.grass<=.05f:Unit(hash+23)>h.treeLine*std::min(1.f,(h.forest+.12f)/float(std::abs(n[axis]))))continue;
                    const auto reference=std::abs(n.y)<.999999?glm::dvec3(0,1,0):glm::dvec3(1,0,0);
                    const auto east=glm::normalize(glm::cross(reference,n)),north=glm::cross(n,east);
                    const auto e=Sample(p,glm::normalize(n+east*(8/p.radiusMetres))),t=Sample(p,glm::normalize(n+north*(8/p.radiusMetres)));
                    const double slopeE=(e.elevation-h.elevation)*p.radiusMetres/8,slopeN=(t.elevation-h.elevation)*p.radiusMetres/8;
                    if(std::hypot(slopeE,slopeN)>.55)continue;
                    if(!grassPatch){
                        trees.push_back({n*(p.radiusMetres*(1+h.elevation)-.25),.7f+.65f*Unit(hash+29),Unit(hash+31)*glm::two_pi<float>(),Unit(hash+37)*6.28f,.8f+.35f*Unit(hash+41),h.species});
                        // Smaller trees cluster near a mature tree in wetter stands.
                        if(Unit(hash+47)<h.forest){
                            const double angle=Unit(hash+49)*glm::two_pi<double>();
                            const auto q=glm::normalize(n+(east*std::cos(angle)+north*std::sin(angle))*
                                ((5.+6.*Unit(hash+51))/p.radiusMetres));
                            const auto sapling=Sample(p,q);
                            if(sapling.suitable && std::abs(sapling.elevation-h.elevation)*p.radiusMetres<3.)
                                trees.push_back({q*(p.radiusMetres*(1+sapling.elevation)-.15),.41f+.35f*Unit(hash+53),
                                    Unit(hash+57)*6.28f,Unit(hash+61)*6.28f,.83f+.24f*Unit(hash+65),sapling.species,.15f});
                        }
                    }else{
                        // Probe four sides of a grass cell once, not per blade.
                        const auto west=p.earthPoles?Sample(p,glm::normalize(n-east*(8/p.radiusMetres))):h;
                        const auto south=p.earthPoles?Sample(p,glm::normalize(n-north*(8/p.radiusMetres))):h;
                        // A shifted low-discrepancy sequence fills each patch
                        // evenly without rows lining up across patch boundaries.
                        const double shiftX=Unit(hash+11),shiftZ=Unit(hash+15);
                        for(unsigned i=0;i<176;++i){
                            const unsigned seed=hash+i*71;
                            if(Unit(seed+9)>std::min(1.f,h.grass/static_cast<float>(std::abs(n[axis]))))continue;
                            const double x=(glm::fract(shiftX+i*.754877666)-.5)*spacing;
                            const double z=(glm::fract(shiftZ+i*.569840291)-.5)*spacing;
                            const auto q=Face(face,u+x/p.radiusMetres,v+z/p.radiusMetres);
                            if(glm::length(q)<.5 || std::abs(q[axis])+1e-12<std::max({std::abs(q.x),std::abs(q.y),std::abs(q.z)}))continue;
                            const auto delta=(q-n)*p.radiusMetres;
                            const double dxMetres=glm::dot(delta,east),dzMetres=glm::dot(delta,north);
                            const auto& ew=dxMetres<0?west:e;
                            const auto& ns=dzMetres<0?south:t;
                            if(h.water+std::abs(dxMetres)/8*std::max(0.f,ew.water-h.water)
                                  +std::abs(dzMetres)/8*std::max(0.f,ns.water-h.water)>=.15)continue;
                            const double elevation=p.earthPoles?h.elevation+((ew.elevation-h.elevation)*std::abs(dxMetres)
                                +(ns.elevation-h.elevation)*std::abs(dzMetres))/8:
                                h.elevation+(slopeE*dxMetres+slopeN*dzMetres)/p.radiusMetres;
                            grass.push_back({q*(p.radiusMetres*(1+elevation)-.06),.46f+.56f*Unit(seed+59),Unit(seed+13)*6.28f,Unit(seed+61)*6.28f,.86f+.28f*Unit(seed+67),0,.06f});
                        }
                    }
                }
            };
            generate(40,28,false);generate(16,10,true);
        }
    }
    static std::vector<Vertex> Cards(bool grass,int species){
        const float width=grass?2*grassRadius:species==1?9.f:12.f;
        const float height=grass?grassHeight:species==1?15.6f:13.3f;
        const float mode=grass?1.f:2.f;
        std::vector<Vertex> result;
        for(int plane=0;plane<2;++plane){const float angle=plane*glm::half_pi<float>();const glm::vec3 right(std::cos(angle),0,std::sin(angle));
            const std::array<glm::vec2,6> uv={glm::vec2(0,0),{1,0},{1,1},{0,0},{1,1},{0,1}};
            const auto normal=glm::cross(right,glm::vec3(0,1,0));
            // Mid-stem vertices let the quadratic gust deform each card
            // without sliding its roots or tilting the entire clump.
            const int segments=grass?3:1;
            for(int row=0;row<segments;++row)for(auto q:uv){
                q.y=(row+q.y)/segments;
                result.push_back({right*((q.x-.5f)*width)+glm::vec3(0,q.y*height,0),
                    glm::vec3(1),q,mode,normal});
            }
        }
        return result;
    }
    static void Upload(Mesh& mesh,const std::vector<Vertex>& vertices){
        mesh.count=static_cast<int>(vertices.size());glGenVertexArrays(1,&mesh.vao);glGenBuffers(1,&mesh.vertices);glGenBuffers(1,&mesh.instances);
        glBindVertexArray(mesh.vao);glBindBuffer(GL_ARRAY_BUFFER,mesh.vertices);glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STATIC_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);glEnableVertexAttribArray(0);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,color)));glEnableVertexAttribArray(1);
        glVertexAttribPointer(4,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,uv)));glEnableVertexAttribArray(4);
        glVertexAttribPointer(5,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,card)));glEnableVertexAttribArray(5);
        glVertexAttribPointer(6,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,normal)));glEnableVertexAttribArray(6);
        glBindBuffer(GL_ARRAY_BUFFER,mesh.instances);for(unsigned i=0;i<2;++i){glVertexAttribPointer(2+i,4,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(i*sizeof(glm::vec4)));glEnableVertexAttribArray(2+i);glVertexAttribDivisor(2+i,1);}
        glVertexAttribPointer(7,4,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(offsetof(Instance,deformation)));
        glEnableVertexAttribArray(7);glVertexAttribDivisor(7,1);glBindVertexArray(0);
    }
    unsigned program=0;std::array<Mesh,10> meshes{};std::vector<Plant> trees,grass;
    unsigned cachedSeed=~0u;double cachedRadius=0;glm::i64vec3 cachedKey{std::numeric_limits<std::int64_t>::min()};
    size_t lastTrees=0,lastGrass=0;glm::vec3 lightDirection{0,1,0};
};
