#include "glad/glad.h"
#include "Atmosphere.h"
#include "AuroraPhysics.h"
#include "ScreenPass.h"
#include "GiantAtmosphere.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <glm/gtc/type_ptr.hpp>

unsigned int compileShaderProgram(const char*, const char*);

namespace {
constexpr int sunlightWidth=256,sunlightHeight=128;

// Pack two adjacent slices of the 3D value-noise lattice into each texel.
// The next slice is a shifted copy, so the upper corners of one cell are
// exactly the lower corners of the next, including across the wrap seam.
constexpr int latticeSize=1024, sliceX=37, sliceY=239;
unsigned UploadCloudLattice(){
    const auto value=[](int x,int y){
        std::uint32_t key=(x%latticeSize)*73856093u+(y%latticeSize)*19349663u;
        key^=key>>16;key*=0x7feb352du;
        key^=key>>15;key*=0x846ca68bu;
        return key^(key>>16);
    };
    std::vector<glm::u8vec4> pixels(latticeSize*latticeSize);
    for(int y=0;y<latticeSize;++y)for(int x=0;x<latticeSize;++x){
        const auto a=value(x,y), b=value(x+sliceX,y+sliceY);
        pixels[y*latticeSize+x]=glm::u8vec4(a>>24,b>>24,(a>>16)&255u,(b>>16)&255u);
    }
    unsigned texture;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,latticeSize,latticeSize,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    return texture;
}

unsigned UploadEarthSunColumns(){
    // Reuse the atmosphere shader's 4- and 8-sample sunlight integrals.
    // Store the three density columns in planet-radius units.
    std::vector<glm::vec4> columns(sunlightWidth*sunlightHeight*2);
    for(int row=0;row<sunlightHeight;++row){
        const double v=static_cast<double>(row)/(sunlightHeight-1);
        const double radius=1+.025*v*v;
        for(int column=0;column<sunlightWidth;++column){
            const double u=2.0*column/(sunlightWidth-1)-1;
            const double along=radius*std::copysign(u*u,u);
            const double length=std::max(0.0,std::sqrt(along*along+1.025*1.025-radius*radius)-along);
            for(int quality=0;quality<2;++quality){
                glm::dvec3 density(0);
                const int samples=quality==0?4:8;
                for(int i=0;i<samples;++i){
                    const double t=(i+.5)/samples;
                    const double distance=length*t*t;
                    const double height=std::max(0.0,std::sqrt(radius*radius+distance*(2*along+distance))-1);
                    density+=glm::dvec3(std::exp(-height/.00125),std::exp(-height/.000188),
                        std::max(0.0,1-std::abs(height-.00392)/.00235))*(length*2*t/samples);
                }
                columns[((quality*sunlightHeight+row)*sunlightWidth)+column]=glm::vec4(glm::vec3(density),0);
            }
        }
    }
    unsigned texture;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,sunlightWidth,sunlightHeight*2,0,GL_RGBA,GL_FLOAT,columns.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return texture;
}

unsigned UploadAuroraProfile(){
    const auto pixels=AuroraPhysics::BuildProfile();
    unsigned texture;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,AuroraPhysics::heights,AuroraPhysics::energies,0,
                 GL_RGBA,GL_FLOAT,pixels.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return texture;
}
}

const char* Atmosphere::SunlightShaderFunctions() {
    return R"(
const float ozonePeakRadius=.00392;
const float ozoneHalfWidth=.00235;
const float aerosolExtinction=1.1;

// Coefficients are optical depth per planet radius. Scale heights are
// fractions of that same radius so both terrain and sky use the same air.
void sunlightExtinction(float radiusKm,bool mars,out vec3 rayleigh,out vec3 aerosol,
                        out vec3 ozone,out vec2 scaleHeight){
    rayleigh=vec3(37.0,86.0,210.0);
    aerosol=vec3(22.0);
    ozone=vec3(4.1,12.0,.55);
    scaleHeight=vec2(.00125,.000188);
    if(mars){
        rayleigh=vec3(.00024,.00049,.00115)*radiusKm;
        aerosol=vec3(.027,.020,.014)*radiusKm;
        ozone=vec3(0);
        scaleHeight=vec2(10.8,9.5)/radiusKm;
    }
}

vec2 surfaceAirColumn(float mu,float height,vec2 scaleHeight){
    // Curved exponential atmosphere. Approach 1/mu for a high Sun and
    // the finite tangent column sqrt(pi*R/(2*H)) at the horizon.
    vec2 airMass=2.0/(vec2(mu)+sqrt(mu*mu+2.54647909*scaleHeight*(1.0-mu*mu)/(1.0+height)));
    return scaleHeight*exp(-height/scaleHeight)*airMass;
}

vec3 surfaceSunlight(int airModel,float radiusKm,float height,float solarElevation){
    if(airModel==0)return vec3(1);
    if(airModel==3)return vec3(1.0,.72,.46)*(.38*smoothstep(-.14,.78,solarElevation));
    height=max(height,0.0);
    float horizon=-sqrt(height*(2.0+height))/(1.0+height);
    float visible=smoothstep(horizon-.00465,horizon+.00465,solarElevation);
    float mu=clamp(solarElevation,0.0,1.0);
    vec3 rayleigh,aerosol,ozone;
    vec2 scaleHeight;
    sunlightExtinction(radiusKm,airModel==2,rayleigh,aerosol,ozone,scaleHeight);
    vec2 column=surfaceAirColumn(mu,height,scaleHeight);
    float ozoneHeight=clamp((height-ozonePeakRadius)/ozoneHalfWidth,-1.0,1.0);
    float fraction=ozoneHeight<0.0?1.0-.5*(1.0+ozoneHeight)*(1.0+ozoneHeight):
                                  .5*(1.0-ozoneHeight)*(1.0-ozoneHeight);
    float ozoneMu=sqrt(mu*mu+max(.0006,2.0*(ozonePeakRadius-height))*(1.0-mu*mu));
    vec3 opticalDepth=rayleigh*column.x+aerosol*(aerosolExtinction*column.y)
        +ozone*(ozoneHalfWidth*fraction/ozoneMu);
    return exp(-opticalDepth)*visible;
}
)";
}

bool Atmosphere::Initialize() {
    const char* vertex = R"(
#version 330 core
out vec2 screenPosition;
void main() {
    vec2 corner = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    screenPosition = corner * 2.0 - 1.0;
    gl_Position = vec4(screenPosition, 0.0, 1.0);
}
)";
    const std::string fragment=std::string("#version 330 core\n")+
#if defined(RENDER_SANDBOX) && defined(RENDER_ENGINE_DX12)
        // The preview cameras stay in orbit. Specialize out surface-only
        // branches so WARP can execute the atmosphere shader at this scale.
        (NativeDX12::UsingSoftwareRasterizer()?"#define ORBIT_PREVIEW\n":"")+
#endif
        PlanetWeather::ShaderFunctions()+
        PlanetWeather::SurfaceShaderFunctions()+SunlightShaderFunctions()+R"(
in vec2 screenPosition;
out vec4 fragColor;
uniform sampler2D scene;
uniform sampler2D sceneDepth;
uniform sampler2D previousDiskForeground;
uniform int diskForegroundPass;
uniform bool logarithmicDepth;
uniform mat4 inverseViewProjection;
uniform mat4 viewProjection;
uniform vec3 cameraPosition;
uniform vec3 planetCenter;
uniform vec3 lightPosition;
uniform float planetRadius;
uniform float auroraFlattening;
uniform float giantVolumeWeight;
uniform vec3 giantWindPhase;
uniform bool saturnAurora;
uniform bool martianAtmosphere;
uniform bool venusAtmosphere;
uniform bool ruggedGround;
uniform float airDensity,venusWindPhase;
uniform int surfaceSunModel;
uniform float giantDepthScale;
uniform vec3 giantGas,giantHaze,giantUpperDeck,giantMiddleDeck,giantLowerDeck;
uniform bool earthAtmosphere;
uniform bool detailedScattering;
uniform sampler2D earthSunColumns;
uniform sampler2D auroraProfile;
uniform vec4 auroraResponse; // inverse Alfven speed (s/km), layer depth, green and red lifetimes
uniform sampler2D shaftGrid;
uniform float shaftGridWeight;
uniform sampler2D cloudRays;
uniform int cloudPass;
uniform int cloudShadowLevel;
uniform float cloudStepBudget;
uniform sampler2D weatherMap;
uniform sampler2D cloudLattice;
uniform mat3 weatherMapFrame;
uniform int weatherMapMode;
uniform bool earthClouds;
uniform bool thinPolarClouds;
uniform float orbitalCloudHeightKm;
uniform vec3 cloudClimate; // mean K, seasonal cosine, ocean world
uniform vec4 lowerAir; // moisture extinction/km, airborne dust, ground km, dust drift angle
uniform mat3 cloudFrame;
uniform bool oceanReflections;
uniform bool reflectionOnly;
uniform bool deferWaterAtmosphere;
uniform float waveTime,waterSpecularScale;
uniform vec3 waterOriginMetres,waterParticleDrift;
uniform vec2 marineHazeLight; // radius and radiance of the extended source
uniform float depthBelowWater;
uniform vec3 localPrecipitation; // rain, snow, lightning flash
uniform vec3 precipitationCloud; // amount, base km, humid boundary-layer coverage
uniform vec4 forecastArea; // radial direction, signed radius in metres (negative clears)
uniform vec3 lightningOffset;

#ifdef ORBIT_PREVIEW
const bool orbitalPreview=true;
#else
const bool orbitalPreview=false;
#endif

const float auToKm=149597870.7;
const float cloudBottom=.70;
const float cloudTop=13.8;
const float weatherMapKm=512.0;

const uint cellX=73856093u,cellY=19349663u,cellZ=83492791u;
uint cloudKey(ivec3 cell){
    uvec3 key=uvec3(cell);
    return key.x*cellX+key.y*cellY+key.z*cellZ;
}
float cloudHash(uint value){
    value^=value>>16u;value*=0x7feb352du;
    value^=value>>15u;value*=0x846ca68bu;
    value^=value>>16u;
    return float(value & 0xffffffu)/16777215.0;
}
float cloudCellHash(ivec3 cell){return cloudHash(cloudKey(cell));}
float gaussian(float offset){return exp(-offset*offset);}
float cloudNoise(vec3 p){
 vec3 base=floor(p),f=p-base;f=f*f*(3.0-2.0*f);
 // The key is linear modulo 2^32. Share the base across all eight corners.
 uint k=cloudKey(ivec3(base));
 return mix(mix(mix(cloudHash(k),cloudHash(k+cellX),f.x),
                mix(cloudHash(k+cellY),cloudHash(k+(cellX+cellY)),f.x),f.y),
            mix(mix(cloudHash(k+cellZ),cloudHash(k+(cellX+cellZ)),f.x),
                mix(cloudHash(k+(cellY+cellZ)),cloudHash(k+(cellX+cellY+cellZ)),f.x),f.y),f.z);
}
vec3 cloudCoordinates(vec3 n){
 float latitude=abs(n.y);
 float a=weatherAdvection.x,b=weatherAdvection.y,c=weatherAdvection.z;
 if(latitude>=.9){
  vec2 drift=mat2(cos(c),-sin(c),sin(c),cos(c))*n.xz;
  return vec3(drift.x,n.y,drift.y);
 }
 vec2 trades=mat2(cos(a),-sin(a),sin(a),cos(a))*n.xz;
 vec2 westerlies=mat2(cos(b),-sin(b),sin(b),cos(b))*n.xz;
 vec2 polar=mat2(cos(c),-sin(c),sin(c),cos(c))*n.xz;
 vec2 drift=mix(trades,westerlies,smoothstep(.28,.55,latitude));
 drift=mix(drift,polar,smoothstep(.72,.9,latitude));
 return vec3(drift.x,n.y,drift.y);
}
float weather(vec3 p){
 vec3 radial=normalize(cloudFrame*p),n=cloudCoordinates(radial);
 float latitude=abs(radial.y),seed=weatherParameters.z;
 vec3 warp=n+vec3(cloudNoise(n*4.0+seed),cloudNoise(n*4.0+seed+11.0),cloudNoise(n*4.0+seed+23.0))*.11;
 float macro=cloudNoise(warp*6.0+seed),banks=cloudNoise(warp*19.0+seed+17.0),cells=cloudNoise(warp*67.0+seed+31.0);
 float equatorial=gaussian((radial.y+.035*sin(seed)+.10*cloudClimate.y*(1.0-cloudClimate.z))/.17);
 float dry=gaussian((latitude-.44)/.14);
 float fronts=gaussian((latitude-.70)/.19);
 float threshold=.50+.10*dry-.075*equatorial-.055*fronts+( .58-weatherParameters.y)*.30;
 float field=.58*macro+.29*banks+.13*cells;
 float coverage=smoothstep(threshold-.075,threshold+.14,field);
 // Long, broken fronts in the westerlies; small scattered cumulus in trades.
 float front=.5+.5*sin(n.y*34.0+macro*11.0+banks*3.0);
 coverage=max(coverage,fronts*smoothstep(.55,.85,front)*smoothstep(.35,.65,banks)*.78);
 if(thinPolarClouds && latitude>.67){
  // Break up the high-latitude sheets so the ocean remains visible from orbit.
  float polar=smoothstep(.67,.93,latitude);
  float stream=cloudNoise(vec3(n.x*12.0,n.y*110.0,n.z*12.0)+seed+57.0);
  float wisps=smoothstep(.49,.79,stream)*smoothstep(.28,.72,banks);
  coverage=mix(coverage,.04*coverage+.055*wisps,polar);
 }
 for(int i=0;i<3;++i){
  if(weatherStorms[i].w<=0.0)continue;
  vec3 centre=weatherStorms[i].xyz;float cosine=clamp(dot(radial,centre),-1.0,1.0);
  // A chord longer than the storm's outer arc cannot intersect its bands.
  float arc=1.5*weatherShapes[i].x;
  if(2.0*(1.0-cosine)>arc*arc+.00001)continue;
  float radius=acos(cosine)/weatherShapes[i].x;if(radius>1.5)continue;
  vec3 east=normalize(cross(vec3(0,1,0),centre)),north=cross(centre,east);
  float angle=atan(dot(radial,north),dot(radial,east));
  float spiral=.5+.5*cos(3.0*angle-weatherShapes[i].y*(radius*13.0+weatherShapes[i].z));
  float ragged=.75+.25*cloudNoise(radial*220.0+seed+float(i)*7.0);
  float wallRadius=.22+.022*sin(angle*4.0+weatherShapes[i].z)+.018*(cells-.5);
  float eyewall=gaussian((radius-wallRadius)/.105)*ragged;
  float bands=smoothstep(.34,.77,spiral)*exp(-radius*radius*1.8)*smoothstep(.13,.36,radius)*ragged;
  float life=clamp(weatherShapes[i].w,0.0,1.0);
  coverage*=1.0-(1.0-smoothstep(.065,.14,radius))*life;
  float anvil=exp(-radius*radius*3.0)*smoothstep(.12,.22,radius)*.30;
  coverage=max(coverage,(eyewall*.98+bands*.8+anvil)*life);
 }
 float localStorm=precipitationCloud.x;
 if(localStorm>.02){
  float range=length(normalize(p)-normalize(cameraPosition-planetCenter))*weatherParameters.w;
  coverage=max(coverage,localStorm*.95*(1.0-smoothstep(9000.0,33000.0,range)));
 }
 return clamp(coverage,0.0,1.0);
}
vec3 cloudLayers(vec3 p,float coverage){
    vec3 n=cloudCoordinates(normalize(cloudFrame*p));
    float seed=weatherParameters.z;
    float ice=cloudNoise(n*vec3(22.0,66.0,22.0)+seed+51.0);
    if(coverage<=0.)return vec3(0.,0.,.17*smoothstep(.49,.83,ice));
    float front=cloudNoise(n*vec3(11.0,44.0,11.0)+seed+27.0);
    // Match the precipitation model's seasonal surface temperature. Cold
    // fronts favor shallow stratus, warm wet convergence feeds tall towers.
    float lat=abs(n.y);
    float temperature=cloudClimate.x+mix(23.0-52.0*pow(lat,1.65)-11.0*n.y*cloudClimate.y,
        9.0*(.3-lat),cloudClimate.z);
    float cold=1.0-smoothstep(263.0,281.0,temperature);
    float tropical=smoothstep(289.0,302.0,temperature)*(1.0-smoothstep(.21,.52,lat));
    float deck=coverage*mix(smoothstep(.37,.77,front),.63+.35*front,cold)*(1.0-.32*tropical);
    float convective=coverage*(1.0-.60*smoothstep(.42,.81,front))*(1.0-.90*cold);
    convective=mix(convective,coverage*(.82+.18*front),tropical);
    float cirrus=smoothstep(.49,.83,ice)*(.17+.28*coverage)
        +.52*tropical*smoothstep(.48,.90,convective);
    return vec3(deck,convective,cirrus);
}
// Coverage and layer fractions depend on direction from the planet centre
// alone. Project them onto the same tangent plane for view and light paths.
// Keep the three-dimensional density, shadows and erosion per sample.
vec3 layersAt(vec3 p){
    float blend=0.;
    vec3 layers=vec3(0.);
    if(weatherMapMode>0){
        vec3 local=transpose(weatherMapFrame)*p;
        if(local.z>0.0){
            vec2 offset=local.xy*((planetRadius*auToKm/weatherMapKm)/local.z);
            float edge=max(abs(offset.x),abs(offset.y));
            if(edge<.498){
                layers=textureLod(weatherMap,.5+offset,0.).rgb;
                if(edge<.48)return layers;
                blend=1.-smoothstep(.48,.498,edge);
            }
        }
    }
    return mix(cloudLayers(p,weather(p)),layers,blend);
}
// Keep the large-scale weather field procedural. For fine erosion, one
// bilinear fetch replaces eight hashes per octave on every view and shadow ray.
float erosionNoise(vec3 p){
    vec3 base=floor(p),f=p-base;
    f=f*f*(3.0-2.0*f);
    ivec2 size=textureSize(cloudLattice,0);
    ivec2 shift=ivec2()"+std::to_string(sliceX)+","+std::to_string(sliceY)+R"();
    ivec2 cell=(ivec2(base.xy)+int(base.z)*shift)&(size-1);
    vec4 packedValues=textureLod(cloudLattice,(vec2(cell)+f.xy+.5)/vec2(size),0.);
    vec2 slices=(packedValues.rg*256.+packedValues.ba)/257.;
    return mix(slices.x,slices.y,f.z);
}
float cloudDensity(vec3 p,vec3 layers){
    float radius=length(p);
    float height=(radius-planetRadius)*auToKm;
    if(height<cloudBottom || height>cloudTop)return 0.0;
    float region=0.;
    if(forecastArea.w!=0.){
        float distanceToCentre=length(p/radius-forecastArea.xyz)*weatherParameters.w;
        region=1.-smoothstep(abs(forecastArea.w)*.94,abs(forecastArea.w),distanceToCentre);
        if(forecastArea.w<0.)layers*=1.-region;
    }
    float deck=smoothstep(.79,1.23,height)*(1.0-smoothstep(2.25,3.8,height));
    deck*=smoothstep(.08,.45,layers.x);
    float top=mix(3.4,12.6,smoothstep(.34,.86,layers.y));
    float column=smoothstep(1.25,1.85,height)*(1.0-smoothstep(top*.64,top,height));
    column*=layers.y;
    float ice=smoothstep(7.4,8.6,height)*(1.0-smoothstep(11.2,13.8,height));
    ice*=layers.z;
    float weatherHeight=height-precipitationCloud.y;
    // No density function can contribute outside its layer's support.
    float localWeight=0.0;
    if(precipitationCloud.x>.012 && weatherHeight>0.0 && weatherHeight<1.71){
        float range=length(p/radius-normalize(cameraPosition-planetCenter))*weatherParameters.w;
        localWeight=forecastArea.w>0.?region:1.0-smoothstep(3500.0,19000.0,range);
    }
    // Shallow, broken banks can form in saturated air before rain starts.
    float humidHeight=height-lowerAir.z;
    float humidBank=precipitationCloud.z*smoothstep(.95,1.44,humidHeight)
        *(1.0-smoothstep(2.0,2.75,humidHeight));
    if(humidBank>0.0){
        float range=length(p/radius-normalize(cameraPosition-planetCenter))*weatherParameters.w;
        humidBank*=1.0-smoothstep(11000.0,32000.0,range);
    }
    if(deck+column+ice+localWeight+humidBank<=0.0)return 0.0;
    // Cirrus-only rays never use the three cumulus erosion octaves.
    vec3 local=cloudCoordinates(normalize(cloudFrame*p))*radius*auToKm;
    if(deck+column+localWeight+humidBank<=0.)
        return .25*ice*smoothstep(.28,.77,erosionNoise(local*vec3(.15,1.2,.24)+9.0));
    float shape=erosionNoise(local*.23+weatherParameters.z);
    float detail=erosionNoise(local*.74);
    // Break the broad coverage map into individual banks. Use the same
    // erosion for camera and sunlight rays so holes cast matching shafts.
    float billow=.56*shape+.29*detail+.15*erosionNoise(local*2.27+17.0);
    if(humidBank>0.)humidBank*=1.55*smoothstep(.46,.65,.40*billow+.35*erosionNoise(local*.58+31.0)
        +.25*erosionNoise(local*1.84+73.0));
    deck*=layers.x*smoothstep(.38,.64,billow+.38*(layers.x-.5));
    column*=smoothstep(.39,.62,billow+.42*(layers.y-.46));
    column*=.70+.60*detail;
    if(ice>0.0)ice*=smoothstep(.28,.77,erosionNoise(local*vec3(.15,1.2,.24)+9.0));
    // The same weather event that spawns particles thickens the cloud
    // directly above the observer, including when the ground is elevated.
    float localDeck=0.0;
    if(localWeight>0.0){
        float aboveBase=weatherHeight-.38*shape;
        float stratus=smoothstep(0.0,.18,aboveBase)*(1.0-smoothstep(.64,1.33,aboveBase));
        localDeck=2.75*smoothstep(.012,.12,precipitationCloud.x)*stratus
            *localWeight*mix(.46,1.3,detail);
    }
    return max(max(localDeck,humidBank),.72*deck+.68*column+.25*ice);
}

)"+R"(
vec2 sphereInterval(vec3 origin, vec3 direction, float radius) {
    // Solve in planet radii and use the product of roots near the surface.
    // Subtracting two nearly equal AU distances loses metre-scale intersections.
    vec3 scaled=origin/radius;
    float along = dot(scaled, direction);
    float radial=length(scaled);
    float c=(radial-1.0)*(radial+1.0);
    float discriminant = along * along - c;
    if (discriminant < 0.0) return vec2(1.0, -1.0);
    float root = sqrt(discriminant);
    float q=-along-(along>=0.0?root:-root);
    if(abs(q)<1e-12)return vec2(-along)*radius;
    vec2 interval=vec2(q,c/q)*radius;
    return vec2(min(interval.x,interval.y),max(interval.x,interval.y));
}

float depthDistance(float z){return (exp2(z*log2(1.0+20000.0*1e12))-1.0)/1e12;}

// Ambient and direct light have fixed spectra throughout a ray. Integrate
// their weights separately so the two weights, distance moment (km) and
// transmittance fit into a single RGBA texture without packing colour bits.
vec4 cloudIntegral(vec3 origin,vec3 direction,float begin,float end){
    if(end<=begin)return vec4(0,0,0,1);
    // Keep the weather sampling separate from the fine density samples.
    vec3 layers[5];
    vec3 peak=vec3(0);
    for(int k=0;k<5;++k){
        vec3 p=origin+direction*mix(begin,end,float(k)/4.0);
        layers[k]=layersAt(p);
        peak=max(peak,layers[k]);
    }
    // Interpolation cannot introduce clouds absent from every knot.
    // Local precipitation and humid banks can still fill an otherwise clear ray.
    if(peak.x<.08 && peak.y==0. && peak.z==0. &&
       precipitationCloud.x<=.012 && precipitationCloud.z<=0.)return vec4(0,0,0,1);
    float travel=end-begin;
    // Keep each sample in place when the path grows by a fraction of a step.
    // Lower-resolution views cover larger angular footprints. Keep the near
    // samples dense, then integrate the entire remaining path with wider steps.
    float budget=cloudStepBudget;
    float step=clamp(.42/auToKm,travel/budget,travel/24.0);
    // A grazing ray may travel 200 km through the shell. Resolve nearby
    // banks first, then grow intervals into the distant haze.
    float nearStep=min(step,.16/auToKm);
    float growth=max(0.0,(travel-budget*nearStep)/(budget*budget));
    float start=0.0;
    vec4 result=vec4(0,0,0,1);
    for(int i=0;i<128;++i){
        if(start>=travel || float(i)>=budget)break;
        float interval=min(nearStep+growth*(2.0*float(i)+1.0),travel-start);
        float midpoint=start+.5*interval;
        start+=interval;
        vec3 p=origin+direction*(begin+midpoint);
        float knot=4.0*midpoint/travel;
        int index=min(3,int(knot));
        vec3 localLayers=mix(layers[index],layers[index+1],clamp(knot-float(index),0.0,1.0));
        float density=cloudDensity(p,localLayers);if(density<=0.0)continue;
        vec3 sun=normalize(lightPosition-planetCenter-p);
        float daylight=smoothstep(-.12,.10,dot(normalize(p),sun));
        float shadow=0.;
        if(daylight>0.){
            // Keep the same optical path length when changing the sample count.
            vec3 stepKm=sun/auToKm;
            if(cloudShadowLevel==0)shadow=4.75*cloudDensity(p+stepKm*1.90,localLayers);
            else if(cloudShadowLevel==1)shadow=cloudDensity(p+stepKm*.64,localLayers)*1.35
                +cloudDensity(p+stepKm*2.4,localLayers)*3.4;
            else shadow=.675*(cloudDensity(p+stepKm*.32,localLayers)+cloudDensity(p+stepKm*.96,localLayers))
                +1.7*(cloudDensity(p+stepKm*1.55,localLayers)+cloudDensity(p+stepKm*3.25,localLayers));
        }
        float phase=.25+.65*pow(max(dot(direction,sun),0.0),8.0);
        vec2 lighting=vec2(.08+.92*daylight,daylight*exp(-shadow)*(.55+phase));
        float passing=exp(-density*interval*auToKm);
        float weight=result.a*(1.0-passing);
        result.xy+=weight*lighting;
        result.z+=weight*(begin+midpoint);
        result.a*=passing;
        if(result.a<.00003){result.a=0.0;break;}
    }
    result.z*=auToKm;
    return result;
}

vec4 cloudRadiance(vec4 ray,out float depthMoment){
    depthMoment=ray.z/auToKm;
    return vec4(vec3(.12,.17,.25)*ray.x+vec3(1.0,.96,.88)*ray.y,ray.w);
}

float cloudSunlight(vec3 p,vec3 sun){
    float base=mix(1.85+lowerAir.z*precipitationCloud.z,precipitationCloud.y+.69,smoothstep(.012,.12,precipitationCloud.x));
    float height=(length(p)-planetRadius)*auToKm;
    vec2 shell=sphereInterval(p,sun,planetRadius+max(base,height+.15)/auToKm);
    float distance=shell.y-max(0.0,shell.x);
    if(distance<=0.0)return 1.0;
    vec3 entry=p+sun*shell.y;
    float slope=max(.18,dot(normalize(entry),sun));
    // Project actual gaps in the low cloud bank down the incident light path.
    vec3 layers=layersAt(entry);
    vec3 stepKm=sun/(slope*auToKm);
    float dense;
    if(cloudShadowLevel==0)dense=4.*cloudDensity(entry+stepKm*.99,layers)
        +3.8*cloudDensity(entry+stepKm*5.1,layers);
    else if(cloudShadowLevel==1)dense=1.6*cloudDensity(entry,layers)
        +2.4*cloudDensity(entry+stepKm*1.65,layers)+3.8*cloudDensity(entry+stepKm*5.1,layers);
    else dense=1.6*cloudDensity(entry,layers)
        +1.2*(cloudDensity(entry+stepKm*1.05,layers)+cloudDensity(entry+stepKm*2.25,layers))
        +1.9*(cloudDensity(entry+stepKm*4.15,layers)+cloudDensity(entry+stepKm*6.05,layers));
    return exp(-dense/slope);
}

// Pack 64 view-aligned slices into an 8x8 atlas. Only incident sunlight
// is shared. Geometry, the visible cloud march and extinction stay per ray.
const float shaftRangeKm=24.0;
float shaftSlice(vec2 uv,float slice){
    vec2 tile=vec2(mod(slice,8.0),floor(slice/8.0));
    vec2 border=4.0/vec2(textureSize(shaftGrid,0));
    return textureLod(shaftGrid,(tile+clamp(uv,border,1.0-border))/8.0,0.0).r;
}
float shaftLight(vec3 p,vec3 sun,float distanceKm){
    float weight=shaftGridWeight*(1.0-smoothstep(20.0,shaftRangeKm,distanceKm));
    float direct=1.0;
    if(weight<1.0)direct=cloudSunlight(p,sun);
    if(weight<=0.0)return direct;
    float slice=63.0*sqrt(max(0.0,distanceKm)/shaftRangeKm);
    vec2 uv=screenPosition*.5+.5;
    float light=mix(shaftSlice(uv,floor(slice)),shaftSlice(uv,ceil(slice)),fract(slice));
    return mix(direct,light,weight);
}

// Advect the same planet-fixed dust field for the view and light paths.
float dustBank(vec3 p){
    vec3 local=cloudFrame*p*auToKm;
    float a=lowerAir.w;
    local.xz=mat2(cos(a),-sin(a),sin(a),cos(a))*local.xz;
    float bank=.72*cloudNoise(local*.34)+.28*cloudNoise(local*1.13);
    return smoothstep(.32,.71,bank);
}

float lightningBolt(vec3 origin,vec3 direction,float finish){
    if(localPrecipitation.z<.018)return 0.0;
    vec3 up=normalize(origin);
    vec3 across=cross(normalize(lightningOffset),up);
    float denominator=dot(direction,normalize(lightningOffset-up*dot(up,lightningOffset)));
    if(denominator<=.01)return 0.0;
    vec3 hit=direction*(length(lightningOffset-up*dot(up,lightningOffset))/denominator);
    if(length(hit)>finish*auToKm*1000.0)return 0.0;
    vec3 relative=hit-lightningOffset;
    float y=dot(up,relative);
    if(y< -2100.0 || y>220.0)return 0.0;
    float bend=(cloudNoise(vec3(y*.003,24.0,3.0))-.52)*260.0;
    float fork=(cloudNoise(vec3(y*.004,17.0,5.0))-.46)*110.0+max(0.0,-y-320.0)*.18;
    float x=dot(relative,normalize(across));
    float channel=1.0-smoothstep(1.4,7.0,abs(x-bend));
    float branch=(1.0-smoothstep(.8,4.0,abs(x-fork)))*smoothstep(-1780.0,-1520.0,y)*(1.0-smoothstep(-500.0,-330.0,y));
    return localPrecipitation.z*(channel*1.7+branch*.67+exp(-abs(x-bend)/12.0)*.18);
}

)"+R"(
// Periodic value noise in magnetic longitude. Both the longitude seam and
// every wrapped time phase must join continuously at accelerated time rates.
vec2 arcValueSlope(float turns,float cells){
    float x=fract(turns)*cells;
    float k=floor(x),t=fract(x);
    float a=cloudHash(uint(k)+137u);
    float b=cloudHash(uint(k+1.0>=cells?0.0:k+1.0)+137u);
    // Value and derivative per radian, including the final wrap interval.
    return vec2(mix(a,b,t*t*(3.0-2.0*t)),6.0*t*(1.0-t)*(b-a)*cells*.15915494309);
}
float arcNoise(float turns,float cells){return arcValueSlope(turns,cells).x;}

// A ray can cross several thin strands in one step near the horizon.
// Fade unresolved detail to its mean instead of drawing repeated stripes.
float strandNoise(float turns,float cells,float footprint){
    return mix(arcNoise(turns,cells),.5,smoothstep(.23,.95,footprint*cells));
}

// Two coherent modes propagate down the field and in opposite directions
// around the oval. The phase follows simulation time, including on rewind.
const vec2 alfvenOmega=vec2(1.0/23.0,2.0/4.7);
const vec2 alfvenModes=vec2(37.0,-131.0);
const vec2 fluxAmplitude=vec2(.23,.15);

// Solve dN/dt = excitation - N/tauEff for periodic forcing cos(m*phi-omega*t).
// The delayed solution is exact for each mode. Collisions both shorten the
// lifetime and reduce the probability of a photon escaping the excited state.
float lineResponse(vec2 waveCos,vec2 waveSin,float lifetime,float yieldFraction){
    vec2 lag=alfvenOmega*(lifetime*yieldFraction);
    vec2 delayed=(waveCos-lag*waveSin)/(1.0+lag*lag);
    return yieldFraction*(1.0+dot(fluxAmplitude,delayed));
}

// A thinner core inside the sheet makes a long, bright sightline where
// the fold turns edge-on. Use the gradient of the actual dipole footprint,
// not screen derivatives in a divergent ray march. Filter unresolved cores.
float foldCore(float ribbon,float slope,vec3 n,vec3 axis,vec3 ray,float polar,
               float foot,float stepAngle,float pixelAngle){
    float p2=1.0-polar*polar;
    vec3 grad=-.5*foot*n-(foot*polar*(axis-polar*n)+slope*cross(axis,n))/p2;
    float along=abs(dot(ray,grad));
    float normalScale=length(grad);
    float tangent=1.0-smoothstep(.045,.37,along/normalScale);
    float blur=.42*stepAngle*along+.32*pixelAngle*normalScale;
    const float width=.00033;
    float w=sqrt(width*width+blur*blur);
    return tangent*gaussian(ribbon/w)*width/w;
}

// The emission pattern lives at the foot of a dipole field line. Mapping all
// heights to that same footprint produces tall, inclined rays instead of smoke.
vec3 auroralLight(vec3 origin,vec3 direction,float finish,float distanceScale,float rayOffset,float pixelAngle){
    if(auroraAxis.w<=0.0 || finish<=0.0)return vec3(0);
    bool giant=auroraFlattening>1.0;
    float top=min(giant?(saturnAurora?1400.0:1250.0):350.0,planetRadius*auToKm*.09);
    float innerRadius=planetRadius+.225*top/auToKm;
    vec2 outer=sphereInterval(origin,direction,planetRadius+top/auToKm);
    float begin=max(0.0,outer.x),end=min(finish,outer.y);
    if(end<=begin)return vec3(0);

    vec3 axis=auroraAxis.xyz;
    vec3 o=cloudFrame*origin,d=cloudFrame*direction;
    float a=dot(o,axis),b=dot(d,axis);
    // Linear projection bounds the whole ray, including both limb crossings.
    // A large measured geomagnetic storm can reach well outside the usual
    // polar cap. Keep both the segment and sample bounds conservative.
    float polarLimit=.825-.80*auroraScale.y;
    if(max(abs(a+b*begin),abs(a+b*end))<polarLimit*innerRadius)return vec3(0);
    vec2 inner=sphereInterval(origin,direction,innerRadius);
    vec2 gap=clamp(inner,begin,end);
    if(gap.y<=gap.x)gap=vec2(end);
    vec3 east=normalize(cross(vec3(0,0,1),axis)),north=cross(axis,east);
    vec3 sun=cloudFrame*(lightPosition-planetCenter);
    sun*=inversesqrt(max(1e-24,dot(sun,sun)));
    vec3 noon=sun-dot(sun,axis)*axis;
    noon*=inversesqrt(max(.0025,dot(noon,noon)));
    float activity=auroraAxis.w;
    float drift=auroraMotion.x,fold=auroraMotion.y,pulse=auroraMotion.z;
    float seed=auroraMotion.w;
    float azimuthRate=abs(dot(cross(o,d),axis));
    vec3 light=vec3(0);
    // Interleave the step positions across pixels so a narrow folded sheet
    // cannot line up with entire rows of samples at reduced quality.
    float samplePhase=fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));

    // The two sections are disconnected for a grazing ray passing below
    // the emitting layer but above the terrain. Never march the empty gap.
    for(int section=0;section<2;++section){
        float lo=section==0?begin:gap.y,hi=section==0?gap.x:end;
        if(hi<=lo)continue;
        // A straight segment stays inside a convex cone if both ends
        // are inside. Skip the central hole of either polar oval and the
        // sunlit cap without shifting any surviving sample positions.
        float lowAxis=a+b*lo,highAxis=a+b*hi;
        if(max(abs(lowAxis),abs(highAxis))<polarLimit*innerRadius)continue;
        vec3 p0=o+d*lo,p1=o+d*hi;
        vec2 radii=vec2(length(p0),length(p1));
        vec2 latitudes=vec2(lowAxis,highAxis)/radii;
        if(min(latitudes.x,latitudes.y)>.99701 || max(latitudes.x,latitudes.y)<-.99701)continue;
        if(!giant && min(dot(p0,sun)/radii.x,dot(p1,sun)/radii.y)>.09001)continue;
        // Keep the sample grid stable across neighbouring sky pixels.
        // Near-tangent paths through the limb need the most samples.
        bool close=length(origin)<planetRadius+top/auToKm;
        int count=(hi-lo)*auToKm>3.0*top?144:(close?112:48);
        if(auroraScale.x<1.0)count/=2;
        float stride=(hi-lo)/float(count);
        float ds=stride*auToKm/distanceScale;
        for(int i=0;i<count;++i){
            float distanceAlongRay=lo+(float(i)+samplePhase)*stride;
            vec3 p=o+d*distanceAlongRay;
            float r=length(p);
            vec3 n=p/r;
            float polar=dot(n,axis);
            if(abs(polar)<polarLimit || abs(polar)>.997)continue;
            vec3 normal=normalize(vec3(n.x,n.y*auroraFlattening,n.z));
            float night=1.0-smoothstep(-.18,.09,dot(normal,sun));
            if(!giant && night<=0.0)continue;
            // Dipole invariant r/sin^2(theta). The centre of the oval
            // shifts equatorward near magnetic midnight and during storms.
            vec3 around=normalize(n-polar*axis);
            float midnight=.5-.5*dot(around,noon);
            float foot=sqrt(max(0.0,(1.0-polar*polar)*planetRadius/r));
            float centre=giant?.224+.035*midnight+.030*activity:
                               .248+.079*midnight+.066*activity+auroraScale.y;
            float across=foot-centre;
            if(abs(across)>.085)continue;
            float phi=atan(dot(around,north),dot(around,east))+seed;
            float u=phi*.15915494309;
            vec2 surgeField=arcValueSlope(u+.018*sin(drift),11.0);
            vec2 foldField=arcValueSlope(u+.006*sin(fold)+.37,28.0);
            float surge=surgeField.x,folds=foldField.x;
            float broad=sin(3.0*phi+drift)*.009+sin(7.0*phi-drift)*.005;
            float rho=r*sqrt(1.0-polar*polar);
            // Include camera distance even when the integration origin was
            // moved near the planet for numerical precision.
            float pixelWidth=pixelAngle*(rayOffset+distanceAlongRay);
            float footprint=.15915494309*max(azimuthRate*stride/rho,pixelWidth)/rho;
            float h=(r-planetRadius)*auToKm/top;
            float edge=smoothstep(.225,.25,h)*(1.0-smoothstep(.88,1.0,h));
            float twistPhase=17.0*phi+2.4*surge+fold+1.8*folds;
            float twist=sin(twistPhase);
            float ripplePhase=43.0*phi+2.7*twist-fold;
            float ripple=sin(ripplePhase);
            float curlPhase=97.0*phi+3.0*ripple+fold;
            float curl=sin(curlPhase);
            vec3 amplitude=(giant?vec3(.004,.004,.0017):vec3(.010,.007,.0034));
            amplitude.x+=.010*folds;
            float ribbon=across-broad-dot(amplitude,vec3(twist,ripple,curl));
            // Retard the driver by the travel time from a representative
            // 6000 km acceleration region along the local dipole direction.
            float radialB=2.0*abs(polar)*inversesqrt(1.0+3.0*polar*polar);
            float travel=(6000.0-h*top)*auroraResponse.x/radialB;
            vec2 phase=alfvenModes*phi-vec2(fold,2.0*pulse)+alfvenOmega*travel;
            vec2 waveSin=sin(phase),waveCos=cos(phase);
            vec2 displacement=vec2(.00112,.00023)*activity;
            float deflection=dot(displacement,waveSin);
            ribbon-=deflection;
            float intensity=(.22+.78*surge)*(.58+.80*folds);
            // Separate the returning arc from the bright, narrow leading
            // curtain. A broad, faint background fills the polar side.
            float width=giant?.0038:.00105;
            float blur=.37*stride/r+.22*azimuthRate*stride/(rho*rho);
            if(!giant){
                blur+=.18*pixelWidth/r;
                // Looking straight along a meridian, changes of height and
                // field inclination still move the sample across a ray.
                footprint=max(footprint,.026*stride/rho);
            }
            float w=sqrt(width*width+blur*blur);
            float primary=gaussian(ribbon/w)*width/w;
            float secondary=gaussian((ribbon+.014+.006*ripple-.003*twist)/(1.35*w))*width/w;
            float veil=gaussian((ribbon+.006)/.018);
            if(veil<.0005)continue;
            float arc=primary+.54*secondary*(.55+.45*sin(11.0*phi-drift));
            if(!giant){
                float returning=gaussian((ribbon-.010+.007*twist-.004*curl)/(1.12*w))*width/w;
                arc+=.68*returning*(.58+.42*sin(19.0*phi+fold))+.24*secondary;
            }
            float grain=u+.00032*ripple+.00016*curl;
            float wave=strandNoise(grain+.0023*sin(fold),153.0,footprint);
            float rays=strandNoise(grain+sin(fold)*.00071,746.0,footprint);
            float detail=strandNoise(grain+.00018*sin(pulse)+.31,2179.0,footprint);
            float filaments=(.25+1.55*wave)*(.24+2.1*rays*rays*(.48+detail));
            // Differentiate the folded centreline, including the magnetic
            // midnight shift. Only a grazing path can form a narrow glint.
            float glint=0.0;
            if(abs(ribbon)<.003+3.0*blur){
                float dt=cos(twistPhase)*(17.0+2.4*surgeField.y+1.8*foldField.y);
                float dr=cos(ripplePhase)*(43.0+2.7*dt);
                float dc=cos(curlPhase)*(97.0+3.0*dr);
                float slope=.027*cos(3.0*phi+drift)+.035*cos(7.0*phi-drift)
                    +.010*foldField.y*twist+dot(amplitude,vec3(dt,dr,dc))
                    +dot(displacement*alfvenModes,waveCos)
                    -.5*(giant?.035:.079)*dot(cross(axis,around),noon);
                glint=foldCore(ribbon,slope,n,axis,d,polar,foot,stride/r,pixelWidth/r);
            }

            // Lookup axes are equivalent column altitude and Maxwellian
            // characteristic energy (0.5 to 4.5 keV). Hardness varies on the
            // scale of a fold. Fine fibres do not disturb its lower edge.
            float pump=dot(fluxAmplitude,waveCos);
            float hardness=clamp(.11+.51*activity+.11*wave-.12*ripple+.17*pump,0.0,1.0);
            float altitude=h*auroraResponse.y;
            if(!giant)altitude-=8.0*log(clamp(airDensity,.25,4.0));
            vec2 extent=vec2(textureSize(auroraProfile,0));
            vec2 uv=(vec2(altitude-75.0,hardness*(extent.y-1.0))+.5)/extent;
            vec4 profile=textureLod(auroraProfile,uv,0.0);
            float direct=profile.x,soft=profile.y;
            float prompt=1.0+pump;
            if(!giant){
                // Oxygen outlives the prompt nitrogen bands. The longer
                // lived red line also retains the recent wave displacement.
                float green=lineResponse(waveCos,waveSin,auroraResponse.z,profile.z);
                float red=lineResponse(waveCos,waveSin,auroraResponse.w,profile.w);
                vec2 lag=alfvenOmega*(auroraResponse.w*profile.w);
                float redShift=dot(displacement,(waveSin+lag*waveCos)/(1.0+lag*lag));
                float redArc=gaussian((ribbon+deflection-redShift)/(2.6*w))*width/(2.6*w);
                float shafts=arc*(.32+1.23*wave)*(.42+1.25*rays+.96*detail*detail);
                float purple=smoothstep(.24,.82,arcNoise(u+.002*sin(fold)+.42,83.0));
                float oxygen=(33.0*direct+12.0*soft)*green;
                float fringe=direct*(1.0-smoothstep(94.0,123.0,altitude))*prompt;
                float violet=(11.0*direct+83.0*soft)*(.11+.52*purple)*prompt;
                vec3 curtain=vec3(.29,1.0,.24)*oxygen*(shafts+.074*veil)
                    +vec3(.69,.66,.64)*fringe*19.0*shafts
                    +vec3(.54,.29,1.0)*violet*shafts
                    +vec3(.26,.033,.096)*soft*red*244.0*(redArc+.27*arc+.025*veil)
                    +vec3(.44,.08,.60)*fringe*15.0*arc*filaments*purple
                    +glint*(vec3(.48,.76,.28)*oxygen+vec3(.5,.51,.6)*violet);
                curtain*=intensity;
                light+=curtain*night*(.36+.64*midnight)*edge*ds;
                continue;
            }
            // Scale the deposition column to the giant's emitting layer.
            // Its hydrogen bands are prompt, without Earth's oxygen lines.
            vec3 low=saturnAurora?vec3(.95,.007,.14):vec3(.065,.48,1.0);
            vec3 high=saturnAurora?vec3(.47,.013,.87):vec3(.38,.095,.98);
            float glow=(arc*filaments*1.15+.042*veil+.32*glint)*intensity;
            vec3 emission=(low*direct*35.0+high*soft*56.0)*prompt*glow*(.12+.88*night);
            light+=emission*edge*ds;
        }
    }
    float strength=auroraScale.x*smoothstep(0.0,.25,activity);
    return light*((giant?1.34:23.0)/top)*(.30+1.15*activity)*strength;
}

)"+R"(
vec3 oceanReflection(vec3 background,vec3 origin,vec3 direction,float z){
    if(!oceanReflections || z>=.99999)return background;
    float waterMask=texture(scene,screenPosition*.5+.5).a;
    bool puddle=waterMask<-.001;
    if(!puddle && (waterMask<.049 || waterMask>.405))return background;
    float wetEdge=puddle?clamp(-waterMask,0.0,1.0):waterMask<.099?clamp((waterMask-.05)/.048,0.0,1.0):1.0;
    float distance=depthDistance(z);
    vec3 water=origin+direction*distance;
    // Only liquid receivers, never the sky or foreground spacecraft.
    if(abs(length(water)-planetRadius)>planetRadius*.0025)return background;
    vec3 radial=normalize(water);
    // Depth reconstruction includes the actual large ocean waves. Add the
    // same two metre-scale travelling wave terms as the ground material,
    // with derivative-aware filtering instead of a rigid reflected stripe.
    vec3 dx=dFdx(water*149597870700.0),dy=dFdy(water*149597870700.0);
    vec3 coarse=cross(dx,dy);float normalLength=length(coarse);
    vec3 n=normalLength>1e-8?coarse/normalLength:radial;
    if(dot(n,radial)<0.0)n=-n;
    // Logarithmic D24 depth becomes quantized at grazing angles. Reject large
    // spurious slopes and let the continuous material waves supply fine detail.
    if(dot(n,radial)<.995)n=radial;else n=normalize(mix(radial,n,.15));
    vec3 surface=waterOriginMetres+cloudFrame*(direction*distance*149597870700.0);
    if(puddle){
        float splash;
        n=transpose(cloudFrame)*puddleNormal(surface,normalize(cloudFrame*radial),
            localPrecipitation.x,distance*149597870700.0,splash);
    }
    else{
        vec3 gradient=weatherWaveGradient(surface,normalize(cloudFrame*radial),true);
        gradient=transpose(cloudFrame)*gradient;gradient-=radial*dot(gradient,radial);
        n=normalize(n-gradient);
    }
    vec3 reflected=reflect(direction,n);
    if(dot(reflected,normalize(water))<=0.0)return background;
    // Concentrate depth samples near the water so adjacent shores and objects
    // can be reflected as well as the background sky.
    vec2 hitUv=vec2(-1);float confidence=0.0;
    vec3 start=cameraPosition+direction*distance+n*((puddle?.025:1.0)/149597870700.0);
    float previousTravel=0.0;
    for(int i=0;i<24;++i){
        float u=float(i+1)/24.0;
        // Centimetre-scale steps near a puddle, planet-scale reach at sea.
        float travel=puddle?(36.0/149597870700.0)*u*u:planetRadius*.5*u*u*u*u;
        vec3 point=start+reflected*travel;
        vec4 clip=viewProjection*vec4(point,1);
        if(clip.w<=0.0)break;
        vec2 uv=clip.xy/clip.w*.5+.5;
        if(min(uv.x,uv.y)<=0.0 || max(uv.x,uv.y)>=1.0)break;
        float sampleDepth=texture(sceneDepth,uv).r;
        float rayDistance=length(point-cameraPosition);
        float gap=rayDistance-depthDistance(sampleDepth);
        float thickness=max((puddle?.035:20.0)/149597870700.0,travel-previousTravel);
        previousTravel=travel;
        if(sampleDepth<.99999 && gap>=0.0 && gap<thickness){
            float receiver=texture(scene,uv).a;
            if(receiver<-.001 || (receiver>=.049 && receiver<=.405))continue;
            hitUv=uv;confidence=1.0;break;
        }
    }
    if(confidence==0.0){
        vec4 clip=viewProjection*vec4(reflected,0);
        if(clip.w<=0.0)return background;
        hitUv=clip.xy/clip.w*.5+.5;
        if(min(hitUv.x,hitUv.y)<=0.0 || max(hitUv.x,hitUv.y)>=1.0)return background;
        // Nearby geometry cannot stand in for an infinite reflected star.
        if(depthDistance(texture(sceneDepth,hitUv).r)<planetRadius*4.0)return background;
        confidence=1.0;
    }
    float border=min(min(hitUv.x,hitUv.y),min(1.0-hitUv.x,1.0-hitUv.y));
    confidence*=smoothstep(0.0,.055,border);
    confidence*=smoothstep(0.0,.025,dot(reflected,radial));
    if(puddle)confidence*=.78;
    else confidence*=1.0-.85*weatherOceanFoam(surface,normalize(cloudFrame*radial));
    confidence*=1.0-smoothstep(1.12,1.32,length(origin)/planetRadius);
    confidence*=wetEdge;
    vec2 texel=1.0/vec2(textureSize(scene,0));
    vec3 reflectedLight=texture(scene,hitUv).rgb*.5;
    reflectedLight+=(texture(scene,hitUv+texel*vec2(1,0)).rgb+texture(scene,hitUv-texel*vec2(1,0)).rgb
        +texture(scene,hitUv+texel*vec2(0,1)).rgb+texture(scene,hitUv-texel*vec2(0,1)).rgb)*.125;
    float fresnel=.0204+.9796*pow(1.0-max(dot(n,-direction),0.0),5.0);
    float analyticSpecular=clamp((waterMask-.1)/.3,0.0,1.0)*waterSpecularScale;
    // Replace the material's direct solar highlight only where a valid screen
    // reflection exists; retain that fallback when the source goes offscreen.
    float altitude=max(0.0,length(water)/planetRadius-1.0);
    float sunElevation=dot(radial,normalize(lightPosition-planetCenter-water));
    vec3 directSun=surfaceSunlight(surfaceSunModel,planetRadius*auToKm,altitude,sunElevation);
    vec3 transmitted=max(background-directSun*(analyticSpecular*confidence),vec3(0));
    return mix(transmitted,reflectedLight,fresnel*confidence);
}

)" + R"(
// Whole cycles across the water tile keep caustics attached to the scene as the camera moves.
float underwaterCaustic(vec3 point,float blur){
    const float tileFrequency=6.28318530718/4096.0;
    vec3 phase=vec3(dot(point,vec3(658,201,477)),dot(point,vec3(-431,549,632)),
        dot(point,vec3(347,653,-546)))*tileFrequency;
    phase+=.84*sin(phase.yzx+vec3(waveTime,-waveTime,2.0*waveTime));
    phase+=.41*cos(phase.zxy*2.0-waveTime);
    // Folds in the wavefront collect light in branching, soft-edged ribbons.
    vec3 fold=abs(sin(phase)+.46*cos(phase.zxy));
    float seam=min(fold.x,min(fold.y,fold.z));
    float network=.65*exp(-seam*seam*85.)+.35*exp(-seam*seam*9.);
    return mix(network,.24,smoothstep(.12,1.0,blur));
}

// Sample broad patches of moving surface light separately from the fine
// caustics. Integer wave counts make the 4096 m origin wrap invisible.
float waterCanopy(vec3 p){
    vec3 phase=vec3(dot(p,vec3(83,-67,134)),dot(p,vec3(-172,53,77)),
        dot(p,vec3(113,167,-43)))*(6.28318530718/4096.);
    vec3 swell=sin(phase+.61*sin(phase.yzx+vec3(0,1.5,-1.1)+waveTime)*.6);
    float pattern=dot(swell,vec3(.46,.32,.22));
    return .28*smoothstep(-.48,.5,pattern)+.72*smoothstep(.18,.56,pattern);
}

float marineSnow(vec3 direction,float travel,float pixelCone){
    // A ray visits only the nearby cells. Their centres drift in planet coordinates,
    // so particles hold their position in the world and stay behind opaque surfaces.
    const float cellSize=2.0;
    vec3 origin=mod(waterOriginMetres-waterParticleDrift,4096.0)/cellSize;
    vec3 cell=floor(origin);
    vec3 stepDirection=2.0*step(vec3(0),direction)-1.0;
    vec3 stride=cellSize/max(abs(direction),vec3(.00001));
    vec3 next=mix(fract(origin),1.0-fract(origin),step(vec3(0),stepDirection))*stride;
    float limit=min(travel,10.0),brightness=0.0;
    for(int index=0;index<10;++index){
        ivec3 key=ivec3(mod(cell,2048.0));
        float seed=cloudCellHash(key);
        if(seed>.31){
            vec3 offset=.12+.76*vec3(cloudCellHash(key+ivec3(47,19,5)),
                cloudCellHash(key+ivec3(11,53,17)),cloudCellHash(key+ivec3(7,31,59)));
            vec3 relative=(cell-origin+offset)*cellSize;
            float distance=dot(relative,direction);
            if(distance>.20 && distance<limit){
                float size=mix(.002,.012,seed*seed);
                float footprint=max(size,pixelCone*distance*.66);
                vec3 miss=relative-direction*distance;
                float coverage=1.0-smoothstep(.12,1.0,dot(miss,miss)/(footprint*footprint));
                float glint=.77+.23*sin(2.*waveTime+seed*53.);
                brightness+=glint*coverage*(size*size)/(footprint*footprint)*exp(-.14*distance)
                    *smoothstep(.2,.65,distance)*(1.0-smoothstep(6.0,10.0,distance));
            }
        }
        float boundary=min(next.x,min(next.y,next.z));
        if(boundary>=limit)break;
        vec3 advance=step(next,vec3(boundary));
        cell+=stepDirection*advance;
        next+=stride*advance;
    }
    return brightness;
}

vec4 underwaterScene(vec4 source,vec3 origin,vec3 direction,float sceneZ){
    const float metresPerAu=149597870700.0;
    const float waterIor=1.333;
    vec3 radial=normalize(origin);
    vec3 localUp=normalize(cloudFrame*radial),localRay=cloudFrame*direction;
    vec3 rayDx=cloudFrame*dFdx(direction),rayDy=cloudFrame*dFdy(direction);
    float up=dot(direction,radial),pixelCone=max(length(rayDx),length(rayDy));
    float radius=length(origin)*metresPerAu;
    float offset=depthBelowWater*(2.0*radius+depthBelowWater);
    float b=radius*up,root=sqrt(b*b+offset);
    float exitDistance=b>0.0?offset/(root+b):root-b;
    if(up>.38 && exitDistance<80.0){
        vec3 surfaceOrigin=waterOriginMetres+localUp*depthBelowWater;
        float wave=weatherWaveHeight(waterOriginMetres+localRay*exitDistance,localUp)
            -weatherWaveHeight(surfaceOrigin,localUp);
        float correction=min(3.0,.68*exitDistance);
        exitDistance+=clamp(wave/up,-correction,correction);
    }
    float sceneDistance=depthDistance(sceneZ)*metresPerAu;
    float travel=min(sceneDistance,exitDistance);
    vec3 light=normalize(lightPosition-cameraPosition);
    float elevation=dot(radial,light);
    float daylight=smoothstep(-.16,.24,elevation);
    float surfaceRoughness=smoothstep(.4,8.0,weatherWind(localUp));
    vec3 sunlight=surfaceSunlight(surfaceSunModel,radius*.001,0.0,elevation)
        *smoothstep(-.015,.16,elevation);
    vec3 submergedSun=-refract(-light,radial,1.0/waterIor);
    vec3 localSun=cloudFrame*submergedSun;
    float sunVertical=max(.36,dot(submergedSun,radial));
    vec3 extinction=vec3(.135,.052,.036);
    vec3 transmission=exp(-travel*extinction);
    float ambientLight=daylight*exp(-depthBelowWater*.026);
    vec3 radiance=source.rgb;
    if(exitDistance<sceneDistance){
        radiance=vec3(0);
        if(exitDistance<145.0){
            vec3 point=waterOriginMetres+localRay*exitDistance;
            vec3 normal=normalize(radial-transpose(cloudFrame)*weatherFilteredWaveGradient(point,localUp,
                rayDx*exitDistance+vec3(.035,0,0),rayDy*exitDistance+vec3(0,0,.035))*.73);
            float incidence=max(dot(direction,normal),0.0);
            float airCosSquared=1.0-waterIor*waterIor*(1.0-incidence*incidence);
            // Fresnel reflection grows to unity at the critical angle. Beyond it
            // the underside reflects the water, with no view of the sky.
            float reflected=1.0;
            vec3 sky=vec3(0);
            float angularSpread=.009+.042*surfaceRoughness;
            if(airCosSquared>-angularSpread){
                // The pixel averages the angles of unresolved capillary waves.
                float airCos=sqrt(max(.12*angularSpread,airCosSquared));
                float rs=(waterIor*incidence-airCos)/(waterIor*incidence+airCos);
                float rp=(incidence-waterIor*airCos)/(incidence+waterIor*airCos);
                reflected=mix(1.0,.5*(rs*rs+rp*rp),smoothstep(-angularSpread,angularSpread,airCosSquared));
                vec3 skyRay=normalize(waterIor*(direction-normal*incidence)+normal*airCos);
                float height=clamp(dot(skyRay,radial),0.0,1.0);
                vec3 skyDay=mix(vec3(.40,.61,.72),vec3(.10,.32,.66),sqrt(height));
                float horizon=pow(1.0-height,5)*smoothstep(-.12,.06,elevation)*(1.0-smoothstep(.08,.32,elevation));
                float sunAlignment=max(dot(skyRay,light),0.0);
                float clouds=0.0;
                if(earthClouds && daylight>.012){
                    const float cloudHeight=2200.0;
                    float cloudOffset=cloudHeight*(2.0*radius+cloudHeight);
                    float along=radius*height;
                    float cloudDistance=cloudOffset/(sqrt(along*along+cloudOffset)+along);
                    vec3 cloudPoint=radial*planetRadius+skyRay*(cloudDistance/metresPerAu);
                    float coverage=weather(cloudPoint);
                    float shape=cloudNoise(cloudCoordinates(normalize(cloudFrame*cloudPoint))*(radius*.00049)
                        +weatherParameters.z);
                    clouds=smoothstep(.48,.79,.68*coverage+.46*shape);
                    skyDay=mix(skyDay,mix(vec3(.27,.38,.46),vec3(.63,.71,.75),height),clouds);
                }
                sky=vec3(.0009,.0018,.0036)+skyDay*daylight+vec3(.30,.12,.045)*horizon
                    +sunlight*(1.0-.91*clouds)*(1.4*pow(sunAlignment,82.0)+8.0*pow(sunAlignment,1800.0));
            }
            float reflectedUp=dot(reflect(direction,normal),radial);
            float foam=weatherFilteredOceanFoam(point,localUp,rayDx*exitDistance,rayDy*exitDistance);
            vec3 underside=mix(vec3(.004,.032,.099),vec3(.024,.30,.33),
                smoothstep(-1.0,.21,reflectedUp))*daylight;
            float sheen=underwaterCaustic(point,pixelCone*exitDistance);
            underside*=1.0+(sheen-.23)*(.46+.53*surfaceRoughness);
            underside+=sunlight*vec3(.14,.32,.26)*sheen*sheen*waterCanopy(point);
            radiance=mix(mix(sky,underside,reflected),vec3(.24,.32,.33)*daylight,.48*foam)
                *(1.0-smoothstep(100.0,145.0,exitDistance));
        }
    }else{
        float objectDepth=max(0.0,depthBelowWater-up*sceneDistance);
        vec3 illumination=exp(-extinction*objectDepth*.56);
        radiance*=illumination;
        if(sceneDistance<145.0 && objectDepth<95.0){
            vec3 projected=waterOriginMetres+localRay*sceneDistance+localSun*(objectDepth/sunVertical);
            float caustic=underwaterCaustic(projected,pixelCone*sceneDistance+objectDepth*.009);
            float focus=smoothstep(.01,.22,elevation)*exp(-objectDepth*.041)*(.72+.28*surfaceRoughness)
                *(1.0-smoothstep(60.0,95.0,objectDepth))*(1.0-smoothstep(100.0,145.0,sceneDistance));
            float pool=waterCanopy(projected);
            vec3 sparkle=vec3(1.55,1.38,.92)*(caustic*caustic*3.6+.76*pool-.18);
            radiance*=max(vec3(.32),1.0+sunlight*focus*sparkle);
        }
    }
    float diffuseDepth=max(0.0,depthBelowWater-up*min(travel*.45,22.0));
    float diffuseLight=daylight*exp(-diffuseDepth*.027);
    float facing=clamp(dot(direction,submergedSun),0.,1.);
    float shallows=exp(-diffuseDepth*.048);
    float glow=smoothstep(-.53,.86,up+.22*facing);
    vec3 lagoon=mix(vec3(.002,.023,.104),vec3(.005,.17,.235),shallows);
    lagoon=mix(lagoon,vec3(.042,.48,.44),glow*shallows);
    vec3 waterLight=vec3(.00016,.00072,.0028)+lagoon*diffuseLight*(.48+.78*glow);
    vec3 color=radiance*transmission+waterLight*(1.0-transmission);
    if(sunlight.g>.003 && depthBelowWater<105.0){
        // Integrate forward scatter along the visible segment. Projecting
        // each sample toward the refracted Sun carries wave patterns into shafts.
        float phase=.3825/pow(max(.12,1.0+.64*.64-1.28*dot(direction,submergedSun)),1.5);
        float stepSize=min(travel,74.0)/7.;
        vec3 passed=exp(-extinction*stepSize*.5),stepTransmission=passed*passed;
        vec3 beam=vec3(0);
        for(int sampleIndex=0;sampleIndex<7;++sampleIndex){
            float distance=stepSize*(float(sampleIndex)+.5);
            float depth=max(0.0,depthBelowWater-up*distance);
            vec3 projected=waterOriginMetres+localRay*distance+localSun*(depth/sunVertical);
            float shaft=waterCanopy(projected);
            beam+=passed*exp(-extinction*depth/sunVertical)*(.045+shaft*shaft);
            passed*=stepTransmission;
        }
        // Fine crepuscular rays fan out from the refracted sun. Use a
        // planet-fixed basis so they rotate with the view without sliding.
        vec3 axis=normalize(cross(localSun,abs(localSun.y)<.95?vec3(0,1,0):vec3(1,0,0)));
        vec2 plane=vec2(dot(localRay,axis),dot(localRay,cross(localSun,axis)));
        float spread=length(plane);
        vec2 fan=plane/max(.0001,spread);
        float flicker=sin(13.*fan.x+7.*fan.y+.38*sin(waveTime));
        float veil=sin(33.*fan.y-21.*fan.x+2.*flicker+.31*cos(waveTime));
        float split=sin(61.*fan.x+49.*fan.y+3.*veil+.62*sin(waveTime));
        float rays=smoothstep(-.14,.98,.63*veil+.37*split)*smoothstep(.04,.31,spread)
            *smoothstep(-.15,.76,facing)*(.68+.32*flicker);
        color+=sunlight*beam*vec3(.014,.022,.017)*((.47+.61*phase)*stepSize);
        color+=sunlight*vec3(.23,.31,.19)*rays*exp(-depthBelowWater*.065)
            *(1.-exp(-min(60.,travel)*.11))*(.48+.52*glow);
    }
    if(ambientLight>.025 && travel>.3){
        float particles=marineSnow(localRay,travel,pixelCone);
        color+=vec3(.48,.81,.75)*particles*ambientLight*(.55+.85*facing);
    }
    return vec4(color,0);
}

)"+R"(
vec4 giantCloudMaterial(vec3 pointKm,float height,vec3 sunlightLocal){
    // The zero-altitude ellipsoid is the 1 bar reference level. Approximate
    // the upper ammonia, hydrosulfide and deeper water condensation decks.
    const vec3 lower=vec3(-43.0,-132.0,-299.0),upper=vec3(35.0,-60.0,-146.0);
    float topFade=1.0-smoothstep(82.0,145.0,height);
    float baseGas=.0029*exp(clamp((-height-80.0)/88.0,-5.0,4.4))*topFade;
    float haze=.0018*smoothstep(-105.0,-5.0,height)*topFade;
    vec3 material=baseGas*giantGas+haze*giantHaze;
    float extinction=baseGas+haze;
    for(int deck=0;deck<3;++deck){
        if(height<lower[deck]-18.0 || height>upper[deck]+18.0)continue;
        float sine=sin(giantWindPhase[deck]),cosine=cos(giantWindPhase[deck]);
        vec2 drift=mat2(cosine,-sine,sine,cosine)*pointKm.xz;
        vec3 longitude=vec3(drift.x,pointKm.y*.36,drift.y);
        float bank=cloudNoise(longitude*.009+float(deck)*31.72);
        float shifted=height-(bank-.5)*34.0;
        float envelope=smoothstep(lower[deck],lower[deck]+13.0,shifted)
            *(1.0-smoothstep(upper[deck]-11.0,upper[deck],shifted));
        if(envelope<=0.0)continue;
        vec3 billowPoint=longitude*.037+vec3(-.047,.053,.036)*height+float(deck)*12.23;
        float billow=cloudNoise(billowPoint);
        float wisps=cloudNoise(billowPoint*3.13+vec3(11.2,-7.7,6.1));
        float structure=bank*.43+billow*.43+wisps*.14;
        float density=envelope*smoothstep(.41,.65,structure);
        density*=deck==0?.32:deck==1?.24:.19;
        // Sample the nearby cloud toward the Sun to expose sun-facing
        // billows and leave the dense lee side in soft shadow.
        float upstream=cloudNoise(billowPoint+.45*sunlightLocal+vec3(-.13,.24,.10));
        float shade=exp(-3.0*envelope*smoothstep(.38,.72,bank*.43+upstream*.57));
        vec3 tint=deck==0?giantUpperDeck:deck==1?giantMiddleDeck:giantLowerDeck;
        material+=density*tint*(.39+.72*shade);
        extinction+=density;
    }
    return vec4(material,extinction);
}

vec4 giantCloudVolume(vec3 origin,vec3 ray,float geometryEnd,vec3 background){
    float topKm=145.0*giantDepthScale,bottomKm=-640.0*giantDepthScale;
    vec3 deepGas=.00065*(giantGas*vec3(1.0/.61,.585/.51,.369/.40));
    float originHeight=(length(origin)-planetRadius)*auToKm;
    if(originHeight<bottomKm)return vec4(deepGas,0);
    vec2 shell=sphereInterval(origin,ray,planetRadius+topKm/auToKm);
    float start=max(0.0,shell.x),finish=min(shell.y,geometryEnd);
    if(finish<=start)return vec4(background,1);
    vec2 deep=sphereInterval(origin,ray,planetRadius+bottomKm/auToKm);
    bool meetsDeep=deep.x>0.0 && deep.y>deep.x && deep.x<finish;
    if(meetsDeep)finish=deep.x;
    float travel=min(840.0*giantDepthScale/auToKm,finish-start);
    const int samples=80;
    float stepSize=max(travel/float(samples),.68*giantDepthScale/auToKm);
    float transmission=1.0;
    vec3 radiance=vec3(0);
    vec3 sun=normalize(lightPosition-planetCenter);
    vec3 sunlightLocal=cloudFrame*sun;
    float phase=.75+.70*pow(max(dot(ray,sun),0.0),7.0);
    // Fixed screen-space stratification avoids coherent sampling bands
    // without changing the seed on each frame.
    float jitter=.41+.18*cloudCellHash(ivec3(gl_FragCoord.xy,109));
    for(int index=0;index<samples;++index){
        float along=stepSize*float(index);
        if(along>=travel || transmission<.002)break;
        float step=min(stepSize,travel-along);
        vec3 samplePoint=origin+ray*(start+along+jitter*step);
        float altitude=(length(samplePoint)-planetRadius)*auToKm/giantDepthScale;
        vec3 localKm=cloudFrame*samplePoint*auToKm;
        vec4 cloud=giantCloudMaterial(localKm,altitude,sunlightLocal);
        float incidence=dot(normalize(samplePoint),sun);
        float day=smoothstep(-.10,.09,incidence);
        float overhead=.10+.85*(1.0-smoothstep(-45.0,33.0,altitude))
            +1.0*(1.0-smoothstep(-133.0,-57.0,altitude))
            +2.1*(1.0-smoothstep(-299.0,-144.0,altitude));
        float direct=day*exp(-overhead/max(.21,incidence));
        float ambient=(.023+.111*day)*exp(-max(0.0,-altitude)/155.0)*smoothstep(-630.0,-475.0,altitude);
        vec3 cloudColor=cloud.rgb/max(.00001,cloud.a);
        vec3 light=deepGas+cloudColor*(ambient+direct*phase*exp(-4.8*cloud.a));
        float passing=exp(-cloud.a*step*auToKm/giantDepthScale);
        radiance+=transmission*(1.0-passing)*light;
        transmission*=passing;
    }
    return vec4(radiance+transmission*(meetsDeep?deepGas:background),meetsDeep?0.0:transmission);
}

)"+R"(
void main() {
    vec2 uv=screenPosition*.5+.5;
    if(!orbitalPreview && weatherMapMode<0){
        vec3 p=weatherMapFrame*vec3(screenPosition*(.5*weatherMapKm/auToKm),planetRadius);
        fragColor=vec4(cloudLayers(p,weather(p)),1.);
        return;
    }
    if(!orbitalPreview && shaftGridWeight<0.0){
        vec2 tile=floor(uv*8.0);
        float t=(tile.x+tile.y*8.0)/63.0;
        vec4 farPoint=inverseViewProjection*vec4(fract(uv*8.0)*2.0-1.0,1.0,1.0);
        vec3 dir=normalize(farPoint.xyz-cameraPosition*farPoint.w);
        vec3 p=cameraPosition-planetCenter+dir*(t*t*shaftRangeKm/auToKm);
        float altitudeKm=(length(p)-planetRadius)*auToKm-lowerAir.z;
        vec3 sun=normalize(lightPosition-planetCenter-p);
        float light=altitudeKm>6.5?1.0:cloudSunlight(p,sun);
        fragColor=vec4(light);
        return;
    }
    vec4 farPoint = inverseViewProjection * vec4(screenPosition, 1.0, 1.0);
    vec3 direction = normalize(farPoint.xyz - cameraPosition * farPoint.w);
    if(!orbitalPreview && cloudPass<0){
        // Below the cloud base there is only one forward segment. Cache
        // complete rays only. A negative transmission means to march live.
        vec3 origin=cameraPosition-planetCenter;
        float begin=sphereInterval(origin,direction,planetRadius+cloudBottom/auToKm).y;
        float end=min(begin+200.0/auToKm,sphereInterval(origin,direction,planetRadius+cloudTop/auToKm).y);
        float z=textureLod(sceneDepth,uv,0.).r;
        fragColor=vec4(0,0,0,-1);
        if(begin>0.0 && end>begin && (z>=1.0 || depthDistance(z)>=end))
            fragColor=cloudIntegral(origin,direction,begin,end);
        return;
    }
    // Compute derivatives before any per-pixel branch. This also follows the
    // camera's field of view when zoomed in from telescope distances.
    float pixelAngle=max(length(dFdx(direction)),length(dFdy(direction)));
    vec4 source = texture(scene, uv);
    bool diskEmitter=source.a>1.5;
    if(diskForegroundPass!=0 && !diskEmitter){
        fragColor=vec4(0);return;
    }
    // Measuring the same transport with no background yields just the
    // foreground weather and air light. A nearer shell also attenuates any
    // foreground light already accumulated by a previous pass.
    vec3 background=diskForegroundPass==0?source.rgb:diskForegroundPass==2
        ?texture(previousDiskForeground,uv).rgb:vec3(0);
    vec3 viewOrigin = cameraPosition - planetCenter;
    float opaqueDepth=texture(sceneDepth,uv).r;
    if(!orbitalPreview && depthBelowWater>0.0){
        fragColor=underwaterScene(source,viewOrigin,direction,opaqueDepth);return;
    }
    bool waterReceiver=(source.a<-.001 || (source.a>=.049 && source.a<=.405)) && opaqueDepth<.99999;
    if(!orbitalPreview && reflectionOnly){
        if(!waterReceiver){fragColor=source;return;}
        background=oceanReflection(background,viewOrigin,direction,opaqueDepth);
        if(!deferWaterAtmosphere){fragColor=vec4(background,max(source.a,0.0));return;}
    }else if(deferWaterAtmosphere && waterReceiver){
        // Keep the surface signal available while we finish the sky it will
        // reflect. The return path through the air is integrated afterwards.
        fragColor=source;return;
    }
    source.a=max(source.a,0.0);
    if(auroraFlattening>1.0){
        // Trace the aurora in ellipsoid-scaled coordinates. The cloud deck
        // supplies the orbital color and scene depth.
        vec3 pole=vec3(cloudFrame[0].y,cloudFrame[1].y,cloudFrame[2].y);
        vec3 origin=viewOrigin+pole*dot(viewOrigin,pole)*(auroraFlattening-1.0);
        vec3 ray=direction+pole*dot(direction,pole)*(auroraFlattening-1.0);
        float distanceScale=length(ray);
        ray/=distanceScale;
        float finish=opaqueDepth<1.0?depthDistance(opaqueDepth)*distanceScale:20000.0;
        // At telescope distances the root discriminant loses precision for
        // a thin shell. Move the ray origin just outside the auroral layer.
        float originShift=-dot(origin,ray)-1.12*planetRadius;
        if(originShift>0.0){
            origin=cross(ray,cross(origin,ray))-1.12*planetRadius*ray;
            finish-=originShift;
        }
        vec2 ground=sphereInterval(origin,ray,planetRadius);
        bool hitsGlobe=ground.x>0.0 && ground.y>ground.x;
        float auroraEnd=hitsGlobe?min(finish,ground.x):finish;
        vec3 aurora=auroralLight(origin,ray,auroraEnd,distanceScale,max(0.0,originShift),pixelAngle);
        vec3 color=background+aurora;
        float visibility=1.0;
        if(giantVolumeWeight>0.0){
            // During the orbital-to-local blend, the globe provides
            // the distant color. Its reference pressure level is permeable
            // to the cloud ray; closer geometry still stops the march.
            bool mappedGlobe=giantVolumeWeight<1.0 && opaqueDepth<1.0 && hitsGlobe &&
                finish>=ground.x-2.0/auToKm;
            float cloudEnd=mappedGlobe?20000.0:finish;
            vec3 behindClouds=(mappedGlobe?vec3(0):background);
            bool beneathClouds=(length(viewOrigin+pole*dot(viewOrigin,pole)*(auroraFlattening-1.0))-planetRadius)*auToKm<145.0*giantDepthScale;
            if(beneathClouds)behindClouds+=aurora;
            vec4 volume=giantCloudVolume(origin,ray,cloudEnd,behindClouds);
            if(!beneathClouds)volume.rgb+=aurora;
            color=mix(color,volume.rgb,giantVolumeWeight);
            visibility=mix(1.0,volume.a,giantVolumeWeight);
        }
        fragColor=vec4(color,source.a*visibility);
        return;
    }
    float viewDistance=length(viewOrigin);
    vec3 origin=viewOrigin;
    float rayOffset=0.0;
    if((earthAtmosphere || martianAtmosphere || venusAtmosphere || auroraAxis.w>0.0) && viewDistance>planetRadius*8.0){
        float closestDistance=-dot(viewOrigin,direction);
        if(closestDistance>planetRadius*2.0){
            // Move the integration origin just outside the atmosphere. At a
            // fraction of an AU, a float cannot represent kilometre-scale
            // sample spacing on a ray measured from the camera.
            float entryOffset=planetRadius*1.12;
            vec3 perpendicular=cross(direction,cross(viewOrigin,direction));
            origin=perpendicular-direction*entryOffset;
            rayOffset=closestDistance-entryOffset;
        }
    }
    float auroraTop=auroraAxis.w>0.0?min(350000.0/149597870700.0,planetRadius*.09):0.0;
    vec2 shell = sphereInterval(origin, direction, max(planetRadius * 1.025,planetRadius+auroraTop));
    vec2 ground = sphereInterval(origin, direction, planetRadius);
    bool hitsGround=ground.x>0.0 && ground.y>=ground.x;
    float start = max(shell.x, 0.0);
    float finish = shell.y;
    if (opaqueDepth < 1.0) {
        float geometryDistance;
        if (logarithmicDepth) {
            geometryDistance=depthDistance(opaqueDepth)-rayOffset;
            if(rayOffset>0.0 && hitsGround){
                // At long range, multiple atmospheric layers fit in a depth
                // buffer step. Use the analytic surface for depths that agree
                // to within two D24 steps. Closer occluders still clip normally.
                float surfaceDepth=log2(1.0+(ground.x+rayOffset)*1e12)/log2(1.0+20000.0*1e12);
                if(abs(opaqueDepth-surfaceDepth)<=2.0/16777215.0)geometryDistance=ground.x;
            }
        } else {
            vec4 geometry = inverseViewProjection * vec4(screenPosition, opaqueDepth * 2.0 - 1.0, 1.0);
            geometryDistance = dot(geometry.xyz / geometry.w - cameraPosition, direction)-rayOffset;
        }
        finish = min(finish, geometryDistance);
    }
    // The opaque terrain depth is authoritative near displaced surfaces.
    // The reference sphere can cross a line of sight through a real valley.
    if(hitsGround && !martianAtmosphere && !(ruggedGround && viewDistance<planetRadius*1.05))finish=min(finish,ground.x);
    if (finish <= start) {
        fragColor = vec4(background, source.a);
        return;
    }
    if(venusAtmosphere){
        vec2 outer=sphereInterval(origin,direction,planetRadius+72.0/auToKm);
        vec2 inner=sphereInterval(origin,direction,planetRadius+48.0/auToKm);
        float cloudStart=max(start,outer.x),cloudEnd=min(finish,outer.y);
        if(inner.y>inner.x){
            if(cloudStart<inner.x)cloudEnd=min(cloudEnd,inner.x);
            else cloudStart=max(cloudStart,inner.y);
        }
        float cloudKm=max(0.0,(cloudEnd-cloudStart)*auToKm);
        vec3 cloudPoint=origin+direction*(cloudKm>0.0?(cloudStart+cloudEnd)*.5:start);
        vec3 cloudNormal=normalize(cloudPoint);
        vec3 local=cloudNormal*cloudFrame;
        float c=cos(venusWindPhase),s=sin(venusWindPhase);
        local.xz=mat2(c,s,-s,c)*local.xz;
        float latitude=asin(clamp(local.y,-1.0,1.0));
        float broad=cloudNoise(vec3(local.x*5.0,latitude*27.0,local.z*5.0));
        float detail=cloudNoise(vec3(local.x*15.0,latitude*83.0+broad*2.0,local.z*15.0));
        float light=smoothstep(-.12,.96,dot(cloudNormal,normalize(lightPosition-planetCenter)));
        float underside=smoothstep(-.25,.35,dot(cloudNormal,direction));
        vec3 cloudColor=mix(vec3(.93,.84,.69),vec3(.50,.33,.16),underside);
        cloudColor*=light*(.86+.16*broad+.09*detail)+.003;
        float cloudTransmission=exp(-cloudKm*.22);

        // Integrate the lower haze only along the portion visible in front of the cloud deck.
        float hazeEnd=cloudKm>0.0?cloudStart:finish;
        float hazeStart=inner.y>inner.x?max(start,inner.x):hazeEnd;
        hazeEnd=max(hazeStart,min(hazeEnd,inner.y));
        float stepSize=(hazeEnd-hazeStart)/6.0;
        float column=0.0;
        for(int i=0;i<6;++i){
            float t=hazeStart+(float(i)+.5)*stepSize;
            float altitude=max(0.0,(length(origin+direction*t)-planetRadius)*auToKm);
            column+=exp(-altitude/10.0);
        }
        float hazeTransmission=exp(-.041*column*stepSize*auToKm);
        float hazeDay=smoothstep(-.15,.80,dot(normalize(origin+direction*hazeStart),normalize(lightPosition-planetCenter)));
        vec3 hazeColor=vec3(.41,.265,.125)*(.009+.81*hazeDay);
        vec3 color=mix(cloudColor,background,cloudTransmission);
        fragColor=vec4(mix(hazeColor,color,hazeTransmission),source.a*cloudTransmission*hazeTransmission);
        return;
    }
    float sourceEligibility=diskEmitter?source.a-2.0:source.a;
    float altitudeKm=(viewDistance-planetRadius)*auToKm;
    float cloudT=1.0,cloudDistance=finish;
    vec3 cloudLight=vec3(0);
    if(earthClouds){
        // A shell approximation and a bounded volume share weather and optical
        // depth. Fade by altitude; never replace the weather map on descent.
        float volumeWeight=orbitalPreview?0.0:1.0-smoothstep(60.0,200.0,altitudeKm);
        vec2 sheet=sphereInterval(origin,direction,planetRadius+orbitalCloudHeightKm/auToKm);
        float sheetDistance=sheet.x>0.0?sheet.x:sheet.y;
        // Only distant rays and the altitude crossfade need the orbital sheet.
        // Find both traced cloud intervals before sampling its weather field.
        float cloudBegin=0.,nearEnd=0.,farBegin=0.,farEnd=0.,distantWeight=0.;
        bool sheetInBack=false,completeRay=false;
        if(volumeWeight>0.0){
            vec2 cloudShell=sphereInterval(origin,direction,planetRadius+cloudTop/auToKm);
            cloudBegin=max(0.0,cloudShell.x);
            float cloudEnd=min(finish,cloudShell.y);
            if(cloudEnd>cloudBegin){
                vec2 cloudBase=sphereInterval(origin,direction,planetRadius+cloudBottom/auToKm);
                const float marchLimit=200.0/auToKm;
                bool intersectsBase=cloudBase.y>cloudBase.x;
                nearEnd=min(intersectsBase?min(cloudEnd,cloudBase.x):cloudEnd,cloudBegin+marchLimit);
                farBegin=intersectsBase?max(cloudBegin,cloudBase.y):cloudEnd;
                farEnd=min(cloudEnd,farBegin+marchLimit);
                completeRay=farEnd>=min(cloudShell.y,farBegin+marchLimit);
                sheetInBack=farEnd>farBegin && sheetDistance>=farBegin;
                float tracedEnd=sheetInBack?farEnd:nearEnd;
                distantWeight=smoothstep(0.0,40.0,(sheetDistance-tracedEnd)*auToKm);
            }
        }
        float sheetOpticalDepth=0.0;vec3 sheetSource=vec3(0);
        if((volumeWeight<1.0 || distantWeight>0.0) && sheetDistance>=start && sheetDistance<finish){
            vec3 p=origin+direction*sheetDistance;
            float grazing=max(.10,abs(dot(normalize(p),direction)));
            float coverage=weather(p);
            if(thinPolarClouds){
                // Keep the orbital cloud layer translucent across the ocean.
                vec3 n=cloudCoordinates(normalize(cloudFrame*p));
                float windBands=cloudNoise(vec3(n.x*12.0,n.y*85.0,n.z*12.0)+weatherParameters.z+83.0);
                coverage*=mix(.14,.40,smoothstep(.40,.77,windBands));
                sheetOpticalDepth=coverage*2.8/grazing;
            }else{
                vec3 layers=cloudLayers(p,coverage);
                sheetOpticalDepth=(1.35*layers.x+2.35*layers.y+.45*layers.z)/grazing;
            }
            vec3 sun=normalize(lightPosition-planetCenter-p);
            float illumination=smoothstep(-.12,.12,dot(normalize(p),sun));
            sheetSource=vec3(.83,.87,.94)*(.025+.975*illumination);
        }
        float sheetT=exp(-sheetOpticalDepth);
        vec3 sheetLight=sheetSource*(1.0-sheetT);
        vec4 volume=vec4(0,0,0,1);
        float volumeMoment=0.0;
        if(!orbitalPreview && (nearEnd>cloudBegin || farEnd>farBegin || distantWeight>0.0)){
            float distantT=exp(-sheetOpticalDepth*distantWeight);
            vec3 distantLight=sheetSource*(1.0-distantT);
            if(nearEnd>cloudBegin)
                volume=cloudRadiance(cloudIntegral(origin,direction,cloudBegin,nearEnd),volumeMoment);
            if(!sheetInBack){
                volumeMoment+=volume.a*(1.0-distantT)*sheetDistance;
                volume.rgb+=volume.a*distantLight;
                volume.a*=distantT;
            }
            if(farEnd>farBegin && volume.a>0.0){
                float backMoment;
                vec4 ray=vec4(0,0,0,-1);
                if(cloudPass>0 && completeRay)ray=textureLod(cloudRays,uv,0.);
                if(ray.w<0.)ray=cloudIntegral(origin,direction,farBegin,farEnd);
                vec4 back=cloudRadiance(ray,backMoment);
                if(sheetInBack){
                    backMoment+=back.a*(1.0-distantT)*sheetDistance;
                    back.rgb+=back.a*distantLight;
                    back.a*=distantT;
                }
                volumeMoment+=volume.a*backMoment;
                volume.rgb+=volume.a*back.rgb;
                volume.a*=back.a;
            }
        }
        cloudT=mix(sheetT,volume.a,volumeWeight);
        cloudLight=mix(sheetLight,volume.rgb,volumeWeight);
        // Opacity-weighted distance keeps the air in front of a bank visible
        // while attenuating sky radiance and haze on the far side.
        float moment=mix((1.0-sheetT)*sheetDistance,volumeMoment,volumeWeight);
        cloudDistance=clamp(moment/max(1.0-cloudT,1e-7),start,finish);
        if(!waterReceiver)sourceEligibility*=cloudT;
    }
)"+R"(
    // Adjacent rays must keep the same quadrature when viewing the bright limb.
    int samples=detailedScattering?24:12;
    int lightSamples=detailedScattering?8:4;
    // Quadratic intervals resolve the dense air next to a landed camera.
    // Earth-like Rayleigh and aerosol scale heights, scaled with body radius.
    // Light-path extinction produces a warm low Sun; Mie forward scattering
    // supplies the circumsolar aureole without introducing an optical emitter.
    vec3 betaRayleigh,betaMie,betaOzone;
    vec2 scaleHeight;
    sunlightExtinction(planetRadius*auToKm,martianAtmosphere,betaRayleigh,betaMie,betaOzone,scaleHeight);
    betaRayleigh*=airDensity/planetRadius;betaMie*=airDensity/planetRadius;betaOzone*=airDensity/planetRadius;
    float rayleighHeight=planetRadius*scaleHeight.x,aerosolHeight=planetRadius*scaleHeight.y;
    float betaMist=0.0,betaSeaSpray=0.0,mistHalfAngle=0.0,mistRadiance=0.0;
    if(marineHazeLight.x>0.0){
        betaMist=19.0/planetRadius;
        betaSeaSpray=500.0/planetRadius;
        mistHalfAngle=atan(marineHazeLight.x/length(lightPosition-planetCenter))*.48;
        // Sea mist spreads the disk's light over a broad forward lobe.
        const float g=.54;
        float lightCosine=clamp(dot(direction,normalize(lightPosition-cameraPosition)),-1.0,1.0);
        float forward=pow((1.0-g)*(1.0-g)/(1.0+g*g-2.0*g*lightCosine),1.5);
        mistRadiance=marineHazeLight.y*(.10+.90*forward);
    }
    vec3 transmittance = vec3(1);
    vec3 scattering = vec3(0);
    float sprayOpticalDepth=0.0;
    vec3 airToCloud=vec3(1);
    float shaftViewWeight=earthClouds && !orbitalPreview?1.0-smoothstep(3.0,6.0,altitudeKm-lowerAir.z):0.0;
    float weatherDepth=0.0;
    // Logarithmic spacing keeps many samples inside the lowest few km
    // even when the auroral shell moves the far endpoint hundreds of km away.
    float localWeight=max(shaftViewWeight,smoothstep(0.0,.08,lowerAir.x+lowerAir.y));
    float logSpan=log(1.0+(finish-start)*auToKm);
    float end=start;
    // No light behind an opaque low bank reaches the eye. Keep the full
    // path when the aurora or water mask still depends on air transmission.
    bool opaqueBank=cloudT==0.0 && altitudeKm<=50.0 && !waterReceiver;
    for (int sampleIndex = 0; sampleIndex < samples; ++sampleIndex) {
        if(opaqueBank && end>=cloudDistance)break;
        float u1=float(sampleIndex+1)/float(samples);
        float begin=end;
        end=mix(start,finish,u1*u1);
        if(localWeight>0.)end=mix(end,start+(exp(logSpan*u1)-1.0)/auToKm,localWeight);
        if(sampleIndex==samples-1)end=finish;
        float interval=end-begin;
        vec3 samplePosition = origin + direction * ((begin+end)*.5);
        float sampleRadius=length(samplePosition);
        float altitude = max(sampleRadius - planetRadius, 0.0);
        float density = exp(-altitude / rayleighHeight);
        float haze = exp(-altitude / aerosolHeight);
        float ozone = max(0.0,1.0-abs(altitude/planetRadius-ozonePeakRadius)/ozoneHalfWidth);
        vec3 sunDirection = normalize(lightPosition - planetCenter - samplePosition);
        float elevation=clamp(dot(samplePosition,sunDirection)/sampleRadius,-1.0,1.0);
        // A sample in a valley can be below the reference radius and still
        // above real terrain. A positive sphere-entry root fails at that point
        // and would abruptly turn the night-side air into daylight.
        float radius=1.0+altitude/planetRadius;
        float horizon=-sqrt((radius-1.0)*(radius+1.0))/radius;
        float lightAboveHorizon=elevation-horizon;
        float illumination=smoothstep(-.00465,.00465,lightAboveHorizon);
        float cosine = dot(direction, sunDirection);
        float rayleighPhase = .75 * (1.0 + cosine * cosine);
        const float g=.76;
        float miePhase=(1.0-g*g)/pow(max(1.0+g*g-2.0*g*cosine,.001),1.5);
        vec3 sunlightDepth=vec3(0);
        if(illumination>0.0){
            if(earthAtmosphere){
                vec2 extent=vec2(textureSize(earthSunColumns,0));
                vec2 layerSize=extent*vec2(1.0,.5);
                float mu=.5+.5*sign(elevation)*sqrt(abs(elevation));
                float height=sqrt(clamp(altitude/(planetRadius*.025),0.0,1.0));
                vec2 pixel=.5+vec2(mu,height)*(layerSize-1.0);
                if(detailedScattering)pixel.y+=layerSize.y;
                vec3 column=textureLod(earthSunColumns,pixel/extent,0.0).rgb*planetRadius;
                sunlightDepth=betaRayleigh*column.x+betaMie*column.y*aerosolExtinction+betaOzone*column.z;
            }else{
                float sunlightLength=max(0.0,sphereInterval(samplePosition,sunDirection,planetRadius*1.025).y);
                // Quadratically spaced samples concentrate work near dense air.
                for(int lightSample=0;lightSample<lightSamples;++lightSample){
                    float u=(float(lightSample)+.5)/float(lightSamples);
                    float h=max(0.0,length(samplePosition+sunDirection*(sunlightLength*u*u))-planetRadius);
                    float rd=exp(-h/rayleighHeight),md=exp(-h/aerosolHeight);
                    float od=max(0.0,1.0-abs(h/planetRadius-ozonePeakRadius)/ozoneHalfWidth);
                    sunlightDepth+=(betaRayleigh*rd+betaMie*md*aerosolExtinction+betaOzone*od)
                        *(sunlightLength*2.0*u/float(lightSamples));
                }
            }
        }
        vec3 sunTransmission=exp(-sunlightDepth)*illumination;
        float mistExtinction=0.0;
        vec3 mistScattering=vec3(0.0);
        if(betaMist>0.0){
            mistExtinction=betaMist*exp(-altitude/(planetRadius*.00061));
            // The upper disk can light marine droplets after its center has
            // set. Approximate the visible fraction of the extended emitter.
            float visibleDisk=smoothstep(-mistHalfAngle,mistHalfAngle,elevation);
            // The droplets also scatter blue skylight into the marine layer.
            mistScattering=vec3(.88,1.04,1.43)*mistExtinction*mistRadiance*visibleDisk;
            // Sea spray adds broadband extinction along the shallow path
            // above the ocean. Its softer scattered light prevents a thin,
            // intensely red image of the disk from dominating the horizon.
            float sprayExtinction=betaSeaSpray*exp(-altitude/(planetRadius*.00016));
            sprayOpticalDepth+=sprayExtinction*interval;
            mistExtinction+=sprayExtinction;
            mistScattering+=vec3(1.0,.94,.84)*sprayExtinction*(.053*mistRadiance)*visibleDisk;
        }
        float heightKm=max(0.0,(sampleRadius-planetRadius)*auToKm-lowerAir.z);
        float lowAir=1.0-smoothstep(2.5,5.5,heightKm);
        float direct=1.0;
        if(shaftViewWeight*lowAir>0.0 && illumination>0.0){
            direct=mix(1.0,shaftLight(samplePosition,sunDirection,(begin+end)*(.5*auToKm)),shaftViewWeight*lowAir);
        }
        float fog=0.,dust=0.;
        if(lowAir>0. && lowerAir.x+lowerAir.y>0.){
            fog=lowerAir.x*exp(-heightKm/.95)*lowAir;
            dust=lowerAir.y*exp(-heightKm/2.1)*lowAir;
            direct*=exp(-fog*.95/max(.16,elevation));
        }
        if(dust>0.0){
            // Project shadows through elevated dust plumes even on dry worlds.
            float pathKm=1.3/max(.22,elevation);
            float bank=dustBank(samplePosition+sunDirection*(pathKm/auToKm));
            direct*=exp(-dust*pathKm*(.12+.80*bank));
            dust*=.036+.19*dustBank(samplePosition);
        }
        float weatherExtinction=(fog+dust)*auToKm;
        weatherDepth+=weatherExtinction*interval;
        vec3 extinction=betaRayleigh*density+betaMie*haze*aerosolExtinction+betaOzone*ozone+mistExtinction+weatherExtinction;
        vec3 segment=exp(-extinction*interval);
        // Dust scatters warm light over most of the sky, with a cooler,
        // narrow forward lobe close to the low Sun on Mars.
        vec3 dustColor=vec3(1);
        if(martianAtmosphere){
            // Continuous angular tail. A finite cone painted a blue disk
            // even in daytime, independent of the slant path through dust.
            float lowSun=1.0-smoothstep(.0,.42,elevation);
            float forward=(.15+.81*lowSun)/(1.0+330.0*max(0.0,1.0-cosine));
            dustColor=mix(vec3(1.0,.80,.62),vec3(.43,.82,1.72),forward);
        }
        vec3 scatterCoefficient=betaRayleigh*density*rayleighPhase+betaMie*haze*miePhase*dustColor;
        vec3 dustTint=martianAtmosphere?.86*dustColor:vec3(.89,.65,.41);
        vec3 particles=(vec3(.96,.98,1.0)*fog+dustTint*dust)*auToKm;
        scatterCoefficient+=particles*(.37+.63*miePhase);
        vec3 single=(scatterCoefficient*sunTransmission*.30+mistScattering)*direct/max(extinction,vec3(1e-10));
        // Indirect daylight lingers through twilight and fades in full shadow.
        float twilight=smoothstep(-.095,.00465,lightAboveHorizon);
        vec3 multiple=vec3(.055,.095,.16)*(1.0-exp(-density*.6))*mix(illumination,twilight,.26);
        multiple+=(martianAtmosphere?vec3(.15,.098,.062):vec3(.08,.11,.15))*twilight*weatherExtinction/max(extinction,vec3(1e-10));
        vec3 front=end<=cloudDistance?segment:begin>=cloudDistance?vec3(1):exp(-extinction*(cloudDistance-begin));
        airToCloud*=front;
        scattering+=transmittance*mix(1.0-front,1.0-segment,cloudT)*(single+multiple);
        transmittance *= segment;
    }
    if(waterReceiver && source.a>=.099)sourceEligibility=.1+(source.a-.1)*dot(transmittance,vec3(.2126,.7152,.0722));
    vec3 transmitted=background*transmittance*cloudT;
    if(sprayOpticalDepth>0.0){
        // Approximate the broadband veil from unresolved scattering in the
        // spray. Keep the transmitted luminance and the warmer sunset hue.
        const vec3 luminance=vec3(.2126,.7152,.0722);
        const vec3 warm=vec3(1.045,1.0,.89);
        float veil=.78*(1.0-exp(-1.65*sprayOpticalDepth));
        transmitted=mix(transmitted,warm*(dot(transmitted,luminance)/dot(warm,luminance)),veil);
    }
    float auroraT=mix(cloudT,1.0,smoothstep(50.0,100.0,altitudeKm));
    vec3 aurora=auroralLight(origin,direction,finish,1.0,rayOffset,pixelAngle);
    vec3 color=transmitted+scattering+cloudLight*airToCloud+aurora*sqrt(transmittance)*auroraT;
    if(!waterReceiver)sourceEligibility*=exp(-weatherDepth);
    if(localPrecipitation.x+localPrecipitation.y>.012){
        float flash=localPrecipitation.z;
        if(flash>.008){
            float glow=pow(max(0.0,dot(direction,normalize(lightningOffset))),6.0);
            color+=vec3(.69,.80,1.0)*(flash*(.038+.21*glow)+lightningBolt(origin,direction,finish));
        }
    }
    // Preserve the disk marker as weather attenuates the background radiance.
    if(diskEmitter)sourceEligibility+=2.0;
    fragColor=vec4(color,sourceEligibility);
}
)";
    program = compileShaderProgram(vertex, fragment.c_str());
    int linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        Release();
        return false;
    }
    weatherUniforms.Resolve(program);
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(program,name);};
        airUniform={
            .cloudShadowLevel=loc("cloudShadowLevel"), .cloudStepBudget=loc("cloudStepBudget"),
            .cloudLattice=loc("cloudLattice"), .earthSunColumns=loc("earthSunColumns"),
            .auroraProfile=loc("auroraProfile"), .auroraResponse=loc("auroraResponse"),
            .inverseViewProjection=loc("inverseViewProjection"), .viewProjection=loc("viewProjection"),
            .cameraPosition=loc("cameraPosition"), .planetCenter=loc("planetCenter"),
            .lightPosition=loc("lightPosition"), .marineHazeLight=loc("marineHazeLight"),
            .planetRadius=loc("planetRadius"), .martianAtmosphere=loc("martianAtmosphere"),
            .venusAtmosphere=loc("venusAtmosphere"), .ruggedGround=loc("ruggedGround"),
            .airDensity=loc("airDensity"), .venusWindPhase=loc("venusWindPhase"),
            .surfaceSunModel=loc("surfaceSunModel"), .saturnAurora=loc("saturnAurora"),
            .auroraFlattening=loc("auroraFlattening"), .giantDepthScale=loc("giantDepthScale"),
            .giantVolumeWeight=loc("giantVolumeWeight"), .giantWindPhase=loc("giantWindPhase"),
            .giantGas=loc("giantGas"), .giantHaze=loc("giantHaze"), .giantUpperDeck=loc("giantUpperDeck"),
            .giantMiddleDeck=loc("giantMiddleDeck"), .giantLowerDeck=loc("giantLowerDeck"),
            .earthAtmosphere=loc("earthAtmosphere"), .detailedScattering=loc("detailedScattering"),
            .depthBelowWater=loc("depthBelowWater"), .earthClouds=loc("earthClouds"),
            .orbitalCloudHeightKm=loc("orbitalCloudHeightKm"), .oceanReflections=loc("oceanReflections"),
            .reflectionOnly=loc("reflectionOnly"), .deferWaterAtmosphere=loc("deferWaterAtmosphere"),
            .cloudClimate=loc("cloudClimate"), .waveTime=loc("waveTime"),
            .waterSpecularScale=loc("waterSpecularScale"), .waterOriginMetres=loc("waterOriginMetres"),
            .waterParticleDrift=loc("waterParticleDrift"), .cloudFrame=loc("cloudFrame"),
            .lowerAir=loc("lowerAir"), .precipitationCloud=loc("precipitationCloud"), .forecastArea=loc("forecastArea"),
            .localPrecipitation=loc("localPrecipitation"), .lightningOffset=loc("lightningOffset"),
            .scene=loc("scene"), .sceneDepth=loc("sceneDepth"), .diskForegroundPass=loc("diskForegroundPass"),
            .logarithmicDepth=loc("logarithmicDepth"), .weatherMapMode=loc("weatherMapMode"),
            .weatherMap=loc("weatherMap"), .weatherMapFrame=loc("weatherMapFrame"),
            .shaftGridWeight=loc("shaftGridWeight"), .shaftGrid=loc("shaftGrid"),
            .previousDiskForeground=loc("previousDiskForeground"),
            .cloudPass=loc("cloudPass"), .cloudRays=loc("cloudRays"),
        };
    }
    glGenVertexArrays(1, &vao);
    glGenFramebuffers(1,&diskForegroundFramebuffer);
    glGenFramebuffers(1,&shaftFramebuffer);
    glGenFramebuffers(1,&cloudFramebuffer);
    glGenFramebuffers(1,&weatherFramebuffer);
    if(precipitation.Initialize())return true;
    Release();
    return false;
}

Atmosphere::Coverage Atmosphere::Project(const glm::mat4& viewProjection,const glm::dvec3& center,
                                         double distance,double radius,const int* viewport){
    Coverage result{};
    if(viewport[2]<=0 || viewport[3]<=0)return result;
    result.viewport={viewport[0],viewport[1],viewport[2],viewport[3]};
    result.distance=distance;
    result.region=distance>radius*2 ? ScreenPass::SphereBounds(viewProjection,center,radius*1.15,viewport,2.)
                                    : glm::ivec4(0,0,viewport[2],viewport[3]);
    return result;
}

bool Atmosphere::CloudView::Near(const CloudView& other,float tolerance,double metres)const{
    if(quality!=other.quality || reduced!=other.reduced || forecast!=other.forecast ||
       std::abs(seconds-other.seconds)>.085 || std::abs(ground-other.ground)>2.f ||
       glm::distance(eye,other.eye)>metres ||
       glm::distance(sun,other.sun)>.0002f || glm::distance(bank,other.bank)>.002f)return false;
    for(int i=0;i<3;++i)if(glm::distance(rays[i],other.rays[i])>tolerance)return false;
    return true;
}

void Atmosphere::Render(const glm::mat4& viewProjection, const glm::dvec3& camera,
                        const glm::dvec3& center, double radius, bool logarithmicDepth,
                        const glm::vec3& lightPosition,bool earthClouds,double seconds,const glm::dmat3& rotation,bool oceanReflections,float waterSpecularScale,
                        const PlanetWeather::State* weather,glm::vec2 marineHazeLight,bool captureDiskForeground,bool renderAir,
                        float depthBelowWater,bool reflectionCapture,Scattering scattering,float surfaceGravity,const GiantAtmosphere::Profile* giant,float airDensity,const Coverage* projected) const {
#ifdef RENDER_ENGINE_DX12
    oceanReflections = oceanReflections && NativeDX12::ScreenSpaceReflectionsEnabled();
#endif
    const double distance=projected?projected->distance:glm::length(center-camera);
    const bool reflectOcean=oceanReflections && depthBelowWater<=0 && distance<radius*1.32f;
    if(!renderAir && !reflectOcean)return;
    Coverage local;
    if(!projected){
        int size[4];
        glGetIntegerv(GL_VIEWPORT,size);
        local=Project(viewProjection,center,distance,radius,size);
        projected=&local;
    }
    if(!projected->Visible())return;
    const int* viewport=glm::value_ptr(projected->viewport);
    const glm::ivec4 region=reflectOcean || captureDiskForeground || depthBelowWater>0
        ? glm::ivec4(0,0,viewport[2],viewport[3]):projected->region;
    GLint target=0,attachedDepth=0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING,&target);
    if(target && viewport[0]==0 && viewport[1]==0){
        GLint type=0;
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,&type);
        if(type==GL_TEXTURE){
            glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,&attachedDepth);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D,attachedDepth);
            GLint w=0,h=0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
            if(w!=viewport[2] || h!=viewport[3])attachedDepth=0;
        }
    }
    auto& [sceneTexture,depthTexture,textureWidth,textureHeight]=reflectionCapture?reflectionCopy:cameraCopy;
    if(!sceneTexture){glGenTextures(1,&sceneTexture);glGenTextures(1,&depthTexture);}
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneTexture);
    if (textureWidth != viewport[2] || textureHeight != viewport[3]) {
        textureWidth = viewport[2];
        textureHeight = viewport[3];
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, textureWidth, textureHeight, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, depthTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, textureWidth, textureHeight, 0,
            GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, sceneTexture);
    }
    const auto copyRegion=[](const glm::ivec4& rect,const int* vp){
        glCopyTexSubImage2D(GL_TEXTURE_2D,0,rect.x,rect.y,vp[0]+rect.x,vp[1]+rect.y,rect.z,rect.w);
    };
    copyRegion(region,viewport);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D,attachedDepth?attachedDepth:depthTexture);
    if(!attachedDepth){
#ifdef RENDER_ENGINE_DX12
        copyRegion(glm::ivec4(0,0,textureWidth,textureHeight),viewport);
#else
        copyRegion(region,viewport);
#endif
    }
    const bool earth=scattering==Scattering::Earth || scattering==Scattering::DetailedEarth;
    GLint previousColumns=0;
    if(earth){
        glActiveTexture(GL_TEXTURE3);glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousColumns);
        if(!earthSunColumns)earthSunColumns=UploadEarthSunColumns();
        else glBindTexture(GL_TEXTURE_2D,earthSunColumns);
        glActiveTexture(GL_TEXTURE1);
    }
    const bool auroral=weather && weather->auroraAxis.w>0;
    GLint previousAurora=0;
    if(auroral){
        glActiveTexture(GL_TEXTURE7);glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousAurora);
        if(!auroraProfile)auroraProfile=UploadAuroraProfile();
        else glBindTexture(GL_TEXTURE_2D,auroraProfile);
        glActiveTexture(GL_TEXTURE1);
    }
    GLint previousLattice=0;
    if(earthClouds){
        glActiveTexture(GL_TEXTURE6);glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousLattice);
        if(!cloudLattice)cloudLattice=UploadCloudLattice();
        else glBindTexture(GL_TEXTURE_2D,cloudLattice);
        glActiveTexture(GL_TEXTURE1);
    }
    glUseProgram(program);
    glUniform1i(airUniform.cloudShadowLevel,int(shadowQuality));
    glUniform1f(airUniform.cloudStepBudget,reducedFlightDetail && !reflectionCapture?48.f:128.f);
    glUniform1i(airUniform.cloudLattice,earthClouds?6:0);
    glUniform1i(airUniform.earthSunColumns,3);
    glUniform1i(airUniform.auroraProfile,auroral?7:0);
    glUniform4f(airUniform.auroraResponse,float(1./AuroraPhysics::AlfvenSpeedKmS()),350.f,
        float(AuroraPhysics::greenSeconds),float(AuroraPhysics::redSeconds));
    weatherUniforms.Upload(weather?*weather:PlanetWeather::Make(PlanetWeather::Profile{},seconds));
    const auto inverse = glm::inverse(viewProjection);
    glUniformMatrix4fv(airUniform.inverseViewProjection, 1, GL_FALSE, glm::value_ptr(inverse));
    glUniformMatrix4fv(airUniform.viewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));
    glUniform3fv(airUniform.cameraPosition, 1, glm::value_ptr(glm::vec3(camera)));
    glUniform3fv(airUniform.planetCenter, 1, glm::value_ptr(glm::vec3(center)));
    glUniform3fv(airUniform.lightPosition, 1, glm::value_ptr(lightPosition));
    glUniform2f(airUniform.marineHazeLight, marineHazeLight.x, marineHazeLight.y);
    glUniform1f(airUniform.planetRadius, static_cast<float>(radius));
    glUniform1i(airUniform.martianAtmosphere,scattering==Scattering::Mars);
    glUniform1i(airUniform.venusAtmosphere,scattering==Scattering::Venus);
    glUniform1i(airUniform.ruggedGround,scattering==Scattering::RuggedGround);
    glUniform1f(airUniform.airDensity,airDensity);
    if(scattering==Scattering::Venus){
        const double phase=6.283185307179586*std::remainder(seconds/(4.*86400.),1.);
        glUniform1f(airUniform.venusWindPhase,static_cast<float>(phase));
    }
    glUniform1i(airUniform.surfaceSunModel,renderAir?SurfaceSunModel(scattering):0);
    glUniform1i(airUniform.saturnAurora,giant==&GiantAtmosphere::saturn);
    glUniform1f(airUniform.auroraFlattening,
        giant?static_cast<float>(giant->FlatteningScale()):1.f);
    if(giant){
        glUniform1f(airUniform.giantDepthScale,static_cast<float>(giant->depthScale));
        glUniform1f(airUniform.giantVolumeWeight,
            GiantAtmosphere::VolumeWeight(*giant,GiantAtmosphere::AltitudeKm(*giant,camera-center,rotation[1])));
        const auto wind=[&](double speedKmPerSecond){
            return static_cast<float>(std::remainder(seconds*speedKmPerSecond/giant->equatorialKm,6.283185307179586));
        };
        glUniform3f(airUniform.giantWindPhase,wind(giant->windKmPerSecond.x),
            wind(giant->windKmPerSecond.y),wind(giant->windKmPerSecond.z));
        glUniform3fv(airUniform.giantGas,1,glm::value_ptr(giant->gas));
        glUniform3fv(airUniform.giantHaze,1,glm::value_ptr(giant->haze));
        glUniform3fv(airUniform.giantUpperDeck,1,glm::value_ptr(giant->upperDeck));
        glUniform3fv(airUniform.giantMiddleDeck,1,glm::value_ptr(giant->middleDeck));
        glUniform3fv(airUniform.giantLowerDeck,1,glm::value_ptr(giant->lowerDeck));
    }
    glUniform1i(airUniform.earthAtmosphere,earth);
    glUniform1i(airUniform.detailedScattering, scattering==Scattering::DetailedEarth);
    glUniform1f(airUniform.depthBelowWater,depthBelowWater);
    glUniform1i(airUniform.earthClouds,earthClouds);
    // The distant cloud sheet clears the maximum relief of the procedural globe.
    // The local march still resolves clouds that sit below mountains.
    const double orbitalCloudHeight=scattering==Scattering::Stellar?
        std::max(5.5,radius*149597870.7*.0039):5.5;
    glUniform1f(airUniform.orbitalCloudHeightKm,static_cast<float>(orbitalCloudHeight));
    glUniform1i(airUniform.oceanReflections,oceanReflections);
    glUniform1i(airUniform.reflectionOnly,false);
    glUniform1i(airUniform.deferWaterAtmosphere,renderAir && reflectOcean);
    glUniform3f(airUniform.cloudClimate,weather?weather->climate.temperature:288.f,
        PlanetWeather::Season(seconds),weather && weather->climate.oceanOnly?1.f:0.f);
    glUniform1f(airUniform.waveTime,static_cast<float>(std::remainder(seconds,6.283185307179586)));
    glUniform1f(airUniform.waterSpecularScale,waterSpecularScale);
    const auto cloudFrame=glm::mat3(glm::transpose(rotation));
    const glm::dvec3 cameraMetres=glm::transpose(rotation)*(camera-center)*Astronomy::metresPerAu;
    const auto waterOrigin=glm::vec3(glm::mod(cameraMetres,glm::dvec3(4096)));
    glUniform3fv(airUniform.waterOriginMetres,1,glm::value_ptr(waterOrigin));
    if(depthBelowWater>0){
        const auto drift=glm::vec3(glm::mod(seconds*glm::dvec3(.11,-.019,.076),glm::dvec3(4096)));
        glUniform3fv(airUniform.waterParticleDrift,1,glm::value_ptr(drift));
    }
    glUniformMatrix3fv(airUniform.cloudFrame,1,GL_FALSE,glm::value_ptr(cloudFrame));
    const bool localWeather=std::abs(distance-radius)*Astronomy::metresPerAu<13500;
    PlanetWeather::LocalConditions conditions;
    if(localWeather && earthClouds && weather && renderAir && depthBelowWater<=0)
        conditions=PlanetWeather::ConditionsAtView(*weather,camera-center,radius,rotation,seconds);
    const float amount=conditions.rain+conditions.snow;
    glm::vec4 forecastArea(0);
    if(weather && localWeather && weather->forecast.mode!=Multiplayer::WeatherOverride::Auto){
        const auto& command=weather->forecast;
        const double radiusMetres=glm::length(command.center);
        if(radiusMetres>0 && glm::distance(glm::normalize(camera-center),rotation*(command.center/radiusMetres))*radiusMetres<=command.radius)
            forecastArea=glm::vec4(glm::vec3(rotation*(command.center/radiusMetres)),
                command.mode==Multiplayer::WeatherOverride::Clear?-float(command.radius):float(command.radius));
    }
    // Replace only the nearby bank with observed coverage. Keep the
    // procedural weather visible beyond it and respect the host's area.
    const auto* live=localWeather && weather && earthClouds?
        weather->ObservationAt(glm::vec3(glm::normalize(cameraMetres))):nullptr;
    if(live)forecastArea=glm::vec4(glm::vec3(rotation*glm::dvec3(weather->observationCenter)),-34000.f);
    glUniform4fv(airUniform.forecastArea,1,glm::value_ptr(forecastArea));
    float driftSpeed=weather?weather->parameters.x:0.f;
    if(localWeather && weather && weather->dustWind>0 && scattering==Scattering::Mars){
        driftSpeed=weather->dustWind;
        conditions.groundMetres=float(PlanetTerrain::MarsElevationMetres(glm::normalize(cameraMetres)));
        const float aboveGround=float(glm::length(cameraMetres)-radius*Astronomy::metresPerAu)-conditions.groundMetres;
        conditions.dust=glm::smoothstep(0.f,16.f,driftSpeed)*(1-glm::smoothstep(3000.f,6500.f,aboveGround))
            *(1-glm::smoothstep(11000.f,13500.f,float(std::abs(glm::length(cameraMetres)-radius*Astronomy::metresPerAu))));
    }
    const float fog=live && (live->code==45 || live->code==48)?.38f:0.f;
    const float moisture=.17f*conditions.rain+.27f*conditions.snow+fog+
        .065f*glm::smoothstep(.70f,.98f,conditions.humidity);
    const float drift=float(std::remainder(seconds*driftSpeed/(radius*Astronomy::metresPerAu),glm::two_pi<double>()));
    glUniform4f(airUniform.lowerAir,moisture,conditions.dust,conditions.groundMetres*.001f,drift);
    const glm::vec3 bank(amount,conditions.cloudBaseMetres*.001f,
        live?live->cloudCover:glm::smoothstep(.74f,.96f,conditions.humidity)*(1-glm::smoothstep(.012f,.22f,amount)));
    glUniform3fv(airUniform.precipitationCloud,1,glm::value_ptr(bank));
    const int precipitationLocation=airUniform.localPrecipitation;
    if(reflectionCapture)glUniform3f(precipitationLocation,0,0,0);
    else glUniform3f(precipitationLocation,conditions.rain,conditions.snow,conditions.flash);
    if(!reflectionCapture && amount>.012f){
        const auto lightning=glm::vec3(rotation*glm::dvec3(conditions.bolt));
        glUniform3fv(airUniform.lightningOffset,1,glm::value_ptr(lightning));
    }
    glUniform1i(airUniform.scene, 0);
    glUniform1i(airUniform.sceneDepth, 1);
    const int foregroundPass=airUniform.diskForegroundPass;
    glUniform1i(foregroundPass,0);
    glUniform1i(airUniform.logarithmicDepth, logarithmicDepth);
    const bool blending=glIsEnabled(GL_BLEND);glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    if(attachedDepth)glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,0,0);
    glBindVertexArray(vao);
    // Reflection probes and small views use direct sampling. The light grid
    // is view dependent, while the layer map can rotate with the planet.
    const auto drawMap=[&](GLenum unit,GLint& previous,GLuint fbo,GLuint& texture,int width,int height,
                           int first=0,int count=CloudHistory::strips){
        glActiveTexture(unit);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        if(!texture){
            glGenTextures(1,&texture);
            glBindTexture(GL_TEXTURE_2D,texture);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,width,height,0,GL_RGBA,GL_FLOAT,nullptr);
            const auto filter=fbo==cloudFramebuffer?GL_NEAREST:GL_LINEAR;
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
        }
        glBindTexture(GL_TEXTURE_2D,0);
        glViewport(0,0,width,height);
        if(count==CloudHistory::strips)glDrawArrays(GL_TRIANGLES,0,3);
        else{
            const int view[]={0,0,width,height};
            const int left=width*first/CloudHistory::strips;
            ScreenPass::Draw(view,{left,0,width*(first+count)/CloudHistory::strips-left,height});
        }
        glBindFramebuffer(GL_FRAMEBUFFER,target);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        glBindTexture(GL_TEXTURE_2D,texture);
        glActiveTexture(GL_TEXTURE1);
    };
    const bool localMaps=earthClouds && renderAir && localWeather && depthBelowWater<=0 && !reflectionCapture &&
        viewport[2]*viewport[3]>=300000 && !glIsEnabled(GL_SCISSOR_TEST);
    const bool mapLayers=localMaps && weather && radius*Astronomy::metresPerAu>=3000000;
    const int mapMode=airUniform.weatherMapMode;
    glUniform1i(airUniform.cloudPass,0);
    glUniform1i(airUniform.cloudRays,0);
    glUniform1i(airUniform.weatherMap,mapLayers?5:0);
    GLint previousWeather=0,previousGrid=0;
    float gridWeight=0;
    if(localMaps){
        const auto up=glm::normalize(camera-center);
        if(mapLayers){
            // At 60 m/s a quarter second moves the field only 15 m, well
            // below one 667 m texel. Reproject the existing 512 km patch
            // until the eye approaches its margin. Local rain follows the
            // camera so it needs a much tighter movement bound.
            const auto localUp=glm::normalize(cameraMetres);
            const auto& climate=weather->climate;
            const bool refresh=!weatherTexture || layerMap.radius!=radius ||
                std::abs(seconds-layerMap.seconds)>.25 || layerMap.parameters!=weather->parameters ||
                layerMap.temperature!=climate.temperature || layerMap.ocean!=climate.oceanOnly ||
                layerMap.thinPoles!=weather->thinPolarClouds || layerMap.stormActivity!=weather->stormActivity ||
                std::abs(layerMap.rain-amount)>.001f || (layerMap.rain>.02f)!=(amount>.02f) ||
                glm::distance(localUp,layerMap.localFrame[2])*radius*Astronomy::metresPerAu>(amount>.02f?25.:4000.);
            if(refresh){
                shaftValid=cloudHistory.valid=false;
                const auto pole=std::abs(localUp.y)<.95?glm::dvec3(0,1,0):glm::dvec3(1,0,0);
                const auto east=glm::normalize(glm::cross(pole,localUp));
                layerMap={{east,glm::cross(localUp,east),localUp},weather->parameters,seconds,radius,
                    amount,climate.temperature,weather->stormActivity,climate.oceanOnly,weather->thinPolarClouds};
            }
            const glm::mat3 frame(rotation*layerMap.localFrame);
            glUniformMatrix3fv(airUniform.weatherMapFrame,1,GL_FALSE,glm::value_ptr(frame));
            if(refresh){
                glUniform1i(mapMode,-1);
                drawMap(GL_TEXTURE5,previousWeather,weatherFramebuffer,weatherTexture,768,768);
            }else{
                glActiveTexture(GL_TEXTURE5);
                glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousWeather);
                glBindTexture(GL_TEXTURE_2D,weatherTexture);
                glActiveTexture(GL_TEXTURE1);
            }
        }
        if((distance-radius)*Astronomy::metresPerAu-conditions.groundMetres<6000){
            // Low-angle light paths sweep across more of the field between
            // slices. Fade back to per-sample shadows near the horizon.
            const auto sun=glm::normalize(glm::dvec3(lightPosition)-camera);
            gridWeight=float(glm::smoothstep(.12,.25,glm::dot(up,sun)));
        }
    }
    glUniform1i(mapMode,mapLayers?1:0);
    CloudView view;
    if(mapLayers){
        // Compare directions in the rotating planet's frame. Orbital motion
        // can move the world by kilometres without changing the local sky.
        view.eye=cameraMetres;
        const auto ray=[&](glm::vec4 p){return cloudFrame*(glm::vec3(p)-glm::vec3(camera)*p.w);};
        view.rays={ray(inverse[0]),ray(inverse[1]),ray(inverse[2]+inverse[3])};
        view.sun=cloudFrame*glm::vec3(glm::normalize(glm::dvec3(lightPosition)-camera));
        view.seconds=seconds;
        view.ground=conditions.groundMetres;
        view.bank=bank;
        view.forecast=forecastArea;
        view.quality=shadowQuality;
        view.reduced=reducedFlightDetail;
    }
    const int gridUniform=airUniform.shaftGridWeight;
    glUniform1i(airUniform.shaftGrid,gridWeight>0?4:0);
    if(gridWeight>0){
        if(mapLayers && shaftValid && view.Near(shaftView,.001f,4.)){
            glActiveTexture(GL_TEXTURE4);
            glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousGrid);
            glBindTexture(GL_TEXTURE_2D,shaftTexture);
            glActiveTexture(GL_TEXTURE1);
        }else{
            glUniform1f(gridUniform,-1.f);
            drawMap(GL_TEXTURE4,previousGrid,shaftFramebuffer,shaftTexture,128*8,72*8);
            shaftValid=mapLayers;
            shaftView=view;
        }
    }
    glUniform1f(gridUniform,gridWeight);

    // Share full-resolution, unoccluded integrals only below the 700 m
    // base. Recheck depth every frame. Fast pans and time jumps use the
    // direct path and never pay to build a history they cannot reuse.
    GLint previousRays=0;
    const bool belowBase=mapLayers && logarithmicDepth && (distance-radius)*Astronomy::metresPerAu<680.;
    const float tolerance=.45f*glm::length(view.rays[1])/textureHeight;
    auto& history=cloudHistory;
    const bool useRays=belowBase && previousValid && view.Near(previousView,tolerance*.5f,1.05)
                       && std::abs(seconds-previousView.seconds)<=.042;
    if(useRays){
        const glm::ivec2 extent(textureWidth,textureHeight);
        if(history.extent!=extent){
            if(history.texture)glDeleteTextures(1,&history.texture);
            history={};
            history.extent=extent;
        }
        // Update more strips at lower frame rates or in flight. Always
        // compare retained strips to their actual sampling pose, so a
        // sequence of small movements cannot build up a large reprojection error.
        const double elapsed=std::abs(seconds-previousView.seconds);
        int count=elapsed<=.017 && view.Near(previousView,tolerance/5,.42)?1:
                  elapsed<=.034 && view.Near(previousView,tolerance/2,.95)?2:3;
        if(history.next+count>CloudHistory::strips)count=CloudHistory::strips-history.next;
        for(int i=0;i<CloudHistory::strips;++i)
            if((i<history.next || i>=history.next+count) && !view.Near(history.view[i],tolerance,2.2))history.valid=false;
        if(!history.valid){
            count=CloudHistory::strips;
            history.next=0;
        }else ++cloudHistoryHits;
        glUniform1i(airUniform.cloudPass,-1);
        drawMap(GL_TEXTURE8,previousRays,cloudFramebuffer,history.texture,textureWidth,textureHeight,history.next,count);
        for(int i=0;i<count;++i)history.view[history.next+i]=view;
        history.next=(history.next+count)%CloudHistory::strips;
        history.valid=true;
        glUniform1i(airUniform.cloudRays,8);
        glUniform1i(airUniform.cloudPass,1);
    }else history.valid=false;
    previousValid=belowBase;
    previousView=view;
    if(renderAir)ScreenPass::Draw(viewport,region);
    if(captureDiskForeground){
        const int nextIndex=diskForegroundIndex==0?1:0;
        auto& layer=diskForeground[nextIndex];
        glActiveTexture(GL_TEXTURE2);
        if(!layer.texture)glGenTextures(1,&layer.texture);
        if(layer.width!=textureWidth || layer.height!=textureHeight){
            layer.width=textureWidth;layer.height=textureHeight;
            glBindTexture(GL_TEXTURE_2D,layer.texture);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,layer.width,layer.height,0,GL_RGBA,GL_FLOAT,nullptr);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        }
        glBindTexture(GL_TEXTURE_2D,DiskForegroundTexture());
        glBindFramebuffer(GL_FRAMEBUFFER,diskForegroundFramebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,layer.texture,0);
        glUniform1i(airUniform.previousDiskForeground,2);
        glUniform1i(foregroundPass,diskForegroundIndex<0?1:2);
        glDrawArrays(GL_TRIANGLES,0,3);
        glBindFramebuffer(GL_FRAMEBUFFER,target);
        diskForegroundIndex=nextIndex;
        glUniform1i(foregroundPass,0);
        glBindTexture(GL_TEXTURE_2D,0);
        glActiveTexture(GL_TEXTURE1);
    }
    if(reflectOcean){
        // Sample the finished sky, then apply the camera-to-water atmosphere
        // to the reflected surface signal exactly once.
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,sceneTexture);
        if(renderAir)glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],textureWidth,textureHeight);
        glUniform1i(airUniform.reflectionOnly,true);
        glDrawArrays(GL_TRIANGLES,0,3);
    }
    glBindVertexArray(0);
    if(attachedDepth)glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,attachedDepth,0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);if(blending)glEnable(GL_BLEND);
    glBindTexture(GL_TEXTURE_2D, 0);
    if(useRays){glActiveTexture(GL_TEXTURE8);glBindTexture(GL_TEXTURE_2D,previousRays);}
    if(auroral){glActiveTexture(GL_TEXTURE7);glBindTexture(GL_TEXTURE_2D,previousAurora);}
    if(earthClouds){glActiveTexture(GL_TEXTURE6);glBindTexture(GL_TEXTURE_2D,previousLattice);}
    if(mapLayers){glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,previousWeather);}
    if(gridWeight>0){glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,previousGrid);}
    if(earth){glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,previousColumns);}
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if(localWeather && !reflectionCapture){
        if(weather && amount>.012f)
            precipitation.Render(viewProjection,logarithmicDepth,camera-center,radius,rotation,
                glm::normalize(lightPosition-glm::vec3(camera)),surfaceGravity,seconds,*weather,conditions);
        else precipitation.Clear();
    }
}

void Atmosphere::Release() {
    precipitation.Release();
    if (program) glDeleteProgram(program);
    if (vao) glDeleteVertexArrays(1, &vao);
    if(cloudLattice)glDeleteTextures(1,&cloudLattice);
    cloudLattice=0;
    if(earthSunColumns)glDeleteTextures(1,&earthSunColumns);
    earthSunColumns=0;
    if(auroraProfile)glDeleteTextures(1,&auroraProfile);
    auroraProfile=0;
    if(shaftTexture)glDeleteTextures(1,&shaftTexture);
    if(shaftFramebuffer)glDeleteFramebuffers(1,&shaftFramebuffer);
    shaftTexture=shaftFramebuffer=0;
    if(cloudHistory.texture)glDeleteTextures(1,&cloudHistory.texture);
    if(cloudFramebuffer)glDeleteFramebuffers(1,&cloudFramebuffer);
    cloudFramebuffer=0;
    cloudHistory={};
    previousValid=shaftValid=false;
    if(weatherTexture)glDeleteTextures(1,&weatherTexture);
    if(weatherFramebuffer)glDeleteFramebuffers(1,&weatherFramebuffer);
    weatherTexture=weatherFramebuffer=0;
    for(auto* copy:{&cameraCopy,&reflectionCopy}){
        if(copy->color)glDeleteTextures(1,&copy->color);
        if(copy->depth)glDeleteTextures(1,&copy->depth);
        *copy={};
    }
    if(diskForegroundFramebuffer)glDeleteFramebuffers(1,&diskForegroundFramebuffer);
    for(auto& layer:diskForeground){
        if(layer.texture)glDeleteTextures(1,&layer.texture);
        layer={};
    }
    diskForegroundFramebuffer=0;
    ResetDiskForeground();
    program = vao = 0;
}
