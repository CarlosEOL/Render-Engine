#include "glad/glad.h"
#include "BlackHole.h"
#include "StartupScreen.h"
#include "Astronaut.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#include "dx12/ShipEmitters.h"
#endif
#include "GalacticCore.h"
#include "StellarPhotometry.h"
#include "OrbitalMechanics.h"
#include "PlanetTerrain.h"
#include "EarthExcavation.h"
#include "StarSystem.h"
#include "InterstellarWorlds.h"
#include "EnduranceModel.h"
#include "RangerModel.h"
#include "PublicShipReader.h"
#include "SurfaceMaterial.h"
#include "ShipLighting.h"
#include "KerrSpacetime.h"
#include "WormholePhysics.h"

#include <cmath>
#include <algorithm>
#include <limits>
#include <numeric>
#include <cstddef>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

unsigned int compileShaderProgram(const char* vertexSrc, const char* fragmentSrc);

namespace {
    constexpr double gravitationalParameter = Astronomy::gargantuaGravityAu;
    constexpr float horizonRadius = static_cast<float>(Astronomy::gargantuaHorizonAu);
    constexpr float innerDiskRadius = 3.0f * horizonRadius;
    constexpr float outerDiskRadius = horizonRadius * (1.03f/.24f);
    constexpr double distanceScale = Astronomy::gargantuaHorizonAu / .24;
    const double timeScale = std::sqrt(distanceScale*distanceScale*distanceScale*1.8/gravitationalParameter);
    const double boosterAcceleration=InterstellarWorlds::EngineAccelerationMetres/Astronomy::metresPerAu;
    constexpr float craftScale = static_cast<float>(EnduranceModel::moduleRadiusMetres/Astronomy::metresPerAu/.045);

    enum Surface { Planet = 2, Star = 3 };

    struct Body {
        OrbitalMechanics::Orbit orbit;
        float radius;
        glm::vec3 color;
        Surface surface;
        float temperature;
    };

    const Body bodies[] = {
        {InterstellarWorlds::Get(0).orbit,static_cast<float>(InterstellarWorlds::Get(0).radiusEarth*Astronomy::earthRadiusAu),InterstellarWorlds::Get(0).color,Planet,0},
        {InterstellarWorlds::Get(1).orbit,static_cast<float>(InterstellarWorlds::Get(1).radiusEarth*Astronomy::earthRadiusAu),InterstellarWorlds::Get(1).color,Planet,0},
        {InterstellarWorlds::Get(2).orbit,static_cast<float>(InterstellarWorlds::Get(2).radiusEarth*Astronomy::earthRadiusAu),InterstellarWorlds::Get(2).color,Planet,0},
        {InterstellarWorlds::CompanionOrbit(0), static_cast<float>(Astronomy::solarRadiusAu), {1.0f, 0.77f, 0.45f}, Star, 5200.0f},
        {InterstellarWorlds::CompanionOrbit(1), static_cast<float>(Astronomy::solarRadiusAu*2), {0.64f, 0.80f, 1.0f}, Star, 10000.0f},
        {InterstellarWorlds::CompanionOrbit(2), static_cast<float>(Astronomy::solarRadiusAu*.65), {1.0f, 0.52f, 0.36f}, Star, 3500.0f},
        {InterstellarWorlds::CompanionOrbit(3), static_cast<float>(Astronomy::solarRadiusAu*1.2), {1.0f, 0.92f, 0.77f}, Star, 6200.0f},
        {InterstellarWorlds::CompanionOrbit(4), static_cast<float>(InterstellarWorlds::neutronStarRadiusMetres/Astronomy::metresPerAu), {0.82f, 0.88f, 1.0f}, Star, static_cast<float>(InterstellarWorlds::neutronStarTemperature)},
    };

    // These orbits and the disk orientation are fixed. Share the sample
    // across terrain, atmosphere, lighting and reflection faces at the exact
    // simulation time. Server work can use a different clock concurrently.
    struct BodySample {
        double time=std::numeric_limits<double>::quiet_NaN();
        glm::dvec3 center{};
        glm::vec3 velocity{};
    };
    const BodySample& SampleBody(int index,double seconds){
        thread_local std::array<BodySample,std::size(bodies)> samples{};
        auto& result=samples[index];
        if(result.time!=seconds){
            const auto orbit=OrbitalMechanics::StateAtTime(bodies[index].orbit,gravitationalParameter,seconds);
            const auto frame=InterstellarWorlds::Orientation();
            result={seconds,frame*orbit.position,glm::mat3(frame)*glm::vec3(orbit.velocity)};
        }
        return result;
    }

    glm::mat4 DiskOrientation() {
        return glm::mat4(glm::mat3(InterstellarWorlds::Orientation()));
    }

    glm::mat4 AttitudeAlong(const glm::vec3& direction) {
        const auto forward = glm::normalize(direction);
        const glm::vec3 referenceUp = std::abs(forward.y) < 0.95f
            ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
        const auto right = glm::normalize(glm::cross(referenceUp, forward));
        glm::mat4 orientation(1.0f);
        orientation[0] = glm::vec4(right, 0.0f);
        orientation[1] = glm::vec4(glm::cross(forward, right), 0.0f);
        orientation[2] = glm::vec4(forward, 0.0f);
        return orientation;
    }

    const char* vertexBody = R"(
layout (location = 0) in vec3 position;
layout (location = 1) in vec3 packetColor;
layout (location = 2) in float stellarTemperature;
layout (location = 3) in float stellarLuminosity;
layout (location = 4) in vec3 positionLow;
layout (location = 5) in float residencyRadius;
layout (location = 6) in vec3 roughnessVisibilityMetallic;
uniform bool streamed;
uniform vec3 cameraLow;
uniform bool stellarPackets;
uniform vec3 detectorHigh,detectorLow;
uniform float stellarSeconds;
uniform float limitingMagnitude;
uniform bool infraredStars;
uniform mat4 model;
uniform bool patchEnabled;
uniform mat4 viewProjection;
uniform float wavePhase;
uniform int surface;
uniform bool oceanWorld;
uniform float millerSeabedElevation;
out vec3 localPosition;
out vec3 worldPosition;
out vec3 relativePosition;
out vec3 patchDeltaMetres;
out vec2 patchTangentMetres;
flat out int cavityIndex;
uniform vec3 cameraPosition;
out vec3 photonColor;
out float sourceTemperature;
out float sourceLuminosity;
out vec3 craftFinish;

void main() {
    craftFinish=roughnessVisibilityMetallic;
    patchDeltaMetres=vec3(0);
    patchTangentMetres=vec2(0);
    cavityIndex=-1;
    if(surface==2 && patchDrawing){
        if(drawingInterior && gl_InstanceID<cavityCount){
            cavityIndex=gl_InstanceID;
            patchDeltaMetres=cavityVertex(cavityIndex,position,patchTangentMetres);
            localPosition=surfacePatchDirection(patchTangentMetres);
        }else{
            patchTangentMetres=position.xy+patchGrid.xy;
            localPosition=surfacePatchDirection(patchTangentMetres);
            float elevation=oceanWorld && millerSeabedElevation<0.0
                ?millerSeabedElevation:interstellarElevation(localPosition,wavePhase);
            patchDeltaMetres=surfacePatchDelta(patchTangentMetres,elevation);
        }
        relativePosition=surfacePatchRelative(patchDeltaMetres);
        worldPosition=relativePosition+cameraPosition;
        photonColor=vec3(0);sourceTemperature=0;sourceLuminosity=0;
        gl_Position=viewProjection*vec4(relativePosition,1);return;
    }
    vec3 displaced = position;
    if (surface == 2) {
        float elevation=oceanWorld && millerSeabedElevation<0.0
            ?millerSeabedElevation:interstellarElevation(position,wavePhase);
        displaced=position*(1.0+elevation);
    }
    vec4 world = model * vec4(displaced, 1.0);
    localPosition = position;
    relativePosition = world.xyz;
    worldPosition = world.xyz + cameraPosition;
    photonColor = packetColor;
    sourceTemperature=stellarTemperature;
    sourceLuminosity=stellarLuminosity;
    gl_Position = viewProjection * world;
    if(surface==7){
        relativePosition=(position-cameraPosition)+(positionLow-cameraLow);
        if(streamed)sourceLuminosity*=1.0-smoothstep(residencyRadius*.65,residencyRadius,length(relativePosition));
        if(!stellarPackets){
            if(infraredStars){
                // Estimate the 2 micron to visible flux ratio from catalogue
                // temperature, with a Sun-like source as the calibration point.
                float temperature=max(2500.0,sourceTemperature);
                float ratio=(exp(26159.6/temperature)-1.0)/(exp(7193.9/temperature)-1.0);
                const float solarRatio=(exp(26159.6/5772.0)-1.0)/(exp(7193.9/5772.0)-1.0);
                sourceLuminosity*=clamp(ratio/solarRatio,.12,4.0);
            }
            float pc=max(length(relativePosition)/206264.806247,1e-12);
            float magnitude=4.74-2.5*log(max(sourceLuminosity,1e-12))/log(10.0)+5.0*log(pc/10.0)/log(10.0);
            float starVisibility=1.0-smoothstep(limitingMagnitude-.2,limitingMagnitude+.2,magnitude);
            if(starVisibility<=0.0){gl_Position=vec4(2,2,2,1);return;}
        }
        if(stellarPackets){
            vec3 toDetector=(detectorHigh-position)+(detectorLow-positionLow);
            float duration=max(length(toDetector)/0.0020039888,.001);
            float fraction=fract(stellarSeconds/duration+float(gl_InstanceID)*.25);
            relativePosition+=toDetector*fraction;
        }else if(length(relativePosition)<3.0){gl_Position=vec4(2,2,2,1);return;}
        gl_Position=viewProjection*vec4(relativePosition,1);
        gl_Position.z=gl_Position.w*.999999;
    }
}
)";

    const char* fragmentBody = R"(
in vec3 localPosition;
in vec3 worldPosition;
in vec3 relativePosition;
in vec3 patchDeltaMetres;
in vec2 patchTangentMetres;
flat in int cavityIndex;
in vec3 photonColor;
in float sourceTemperature;
in float sourceLuminosity;
in vec3 craftFinish;
uniform vec2 craftDisk;
layout(location=0) out vec4 fragColor;
#ifdef WRITE_RAY_WATER_NORMAL
layout(location=1) out vec4 rayWaterNormal;
#endif
uniform int surface;
uniform bool oceanWorld;
uniform float millerSeabedElevation;
uniform vec3 bodyColor;
uniform vec3 cameraPosition;
uniform vec3 velocityBeta;
uniform float temperature;
uniform bool stellarPackets;
uniform float wavePhase;
uniform mat4 model;
uniform bool patchEnabled;
uniform bool physicalObserver;
uniform sampler2D stellarCorona;
uniform sampler2D galacticDust,previousGalacticDust;
uniform mat3 worldToGalactic;
uniform float galacticDustBlend;
uniform bool galacticDustEnabled;
uniform float limitingMagnitude;
uniform bool telescopeStars,infraredStars;

void main() {
#ifdef WRITE_RAY_WATER_NORMAL
    rayWaterNormal=vec4(0);
#endif
    gl_FragDepth=surface==7?0.999999:clamp(log2(1.0+length(relativePosition)*1e12)/log2(1.0+20000.0*1e12),0.0,.999998);
    if (surface == 2) {
        vec3 radial = normalize(localPosition);
        if(patchEnabled && ((dot(radial,patchCenter)>cos(.020))!=patchDrawing))discard;
        vec3 lightDirection = normalize(-worldPosition);
        vec3 viewDirection = normalize(-relativePosition);
        mat3 normalFrame=mat3(transpose(inverse(model)));
        if(oceanWorld && millerSeabedElevation<0.0){
            vec3 p=patchDrawing?patchTextureOrigin+patchDeltaMetres:radial*weatherParameters.w;
            float variation=mix(.5,groundNoise(p*.12),1.0-smoothstep(.7,5.0,length(fwidth(p))));
            vec3 sediment=mix(vec3(.09,.11,.13),vec3(.22,.19,.15),variation);
            vec3 n=normalize(normalFrame*radial);
            // Sand grains have much less index contrast under water than in air.
            vec3 indirect=pbrAmbient(sediment,.84,0.,.004,n,viewDirection);
            vec3 direct=pbrDirect(sediment,.84,0.,.004,n,viewDirection,lightDirection);
            fragColor=vec4(.12*indirect+.88*direct,0);return;
        }
        vec3 material=bodyColor;
        vec3 localNormal=radial;
        float roughness=.88,f0=.04;
        if(!oceanWorld){
            clipCavities(patchDeltaMetres,cavityIndex);
            float elevation=interstellarElevation(radial,wavePhase);
            vec3 field=patchDrawing?surfacePatchDelta(patchTangentMetres,elevation):radial*(1.0+elevation);
            localNormal=terrainNormal(field,radial);
            if(interstellarPlanet==1){
                float fractures=abs(sin(dot(radial,vec3(31,19,43)))+sin(dot(radial,vec3(73,-41,17))));
                float frost=smoothstep(.06,.5,fractures);
                material=mix(vec3(.18,.32,.42),vec3(.82,.88,.91),frost);
                roughness=mix(.26,.78,frost);
                f0=.018; // Ice, index of refraction about 1.31.
            }else material*=.7+.3*sin(radial.x*36.0+sin(radial.z*17.0));
            if(cavityIndex>=0){
                fragColor=cavityWall(cavityIndex,patchDeltaMetres,relativePosition,field,radial,
                                     mat3(model),lightDirection,vec3(1),material);
                return;
            }
        }
        if(oceanWorld) {
            localNormal=radial;
            vec3 wavePosition=patchDrawing?patchTextureOrigin+patchDeltaMetres:radial*weatherParameters.w;
            localNormal=normalize(radial-weatherWaveGradient(wavePosition,radial,true));
        }
        if(!oceanWorld)groundDetail(material,localNormal,patchDeltaMetres,0.0,length(relativePosition)*149597870700.0,wavePhase);
        vec3 normal = normalize(normalFrame * localNormal);
        if(oceanWorld) {
            vec3 wavePosition=patchDrawing?patchTextureOrigin+patchDeltaMetres:radial*weatherParameters.w;
            float foam=weatherOceanFoam(wavePosition,radial);
            float wind=smoothstep(.4,8.,weatherWind(radial));
            float waterRoughness=mix(mix(.19,.34,wind),.65,foam);
            float specular=clamp(pbrSpecular(waterRoughness,vec3(.0204),normal,viewDirection,lightDirection).r,0.,1.);
            specular*=1.0-.85*foam;
            // The reflection pass supplies the view-dependent Fresnel mix.
            vec3 ocean=mix(vec3(.006,.025,.065),vec3(.72,.80,.82),foam);
            float light=max(dot(normal,lightDirection),0.);
            // Water carries its analytic-specular contribution below the
            // optical-emitter threshold, so SSR can replace rather than add it.
            fragColor=vec4(ocean*(.03+.97*light)+specular*.65,.1+.3*specular);
#ifdef WRITE_RAY_WATER_NORMAL
            rayWaterNormal=vec4(normal,1);
#endif
            return;
        }
        vec3 indirect=pbrAmbient(material,roughness,0.,f0,normal,viewDirection);
        vec3 direct=pbrDirect(material,roughness,0.,f0,normal,viewDirection,lightDirection);
        float shadow=explorerShadow(relativePosition,normalize(-model[3].xyz),lightDirection);
        fragColor=vec4(.035*indirect+.965*direct*shadow,0);
    } else if (surface == 3) {
        float shift = physicalObserver?1.0:frequencyRatio(length(worldPosition), length(cameraPosition),
            velocityBeta, normalize(-relativePosition));
        vec3 radial=normalize(localPosition);
        float mu=dot(normalize(mat3(model)*radial),normalize(-relativePosition));
        fragColor = vec4(stellarSurface(radial,blackbody(temperature * shift),mu,temperature*shift), 1.0);
    } else if (surface == 8) {
        fragColor = vec4(photonColor, 1.0);
    } else if (surface == 7) {
        if(stellarPackets){fragColor=vec4(.35,.65,.85,1);return;}
        float seed = fract(sin(dot(localPosition, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
        float distanceSquared = dot(relativePosition,relativePosition);
        vec2 psf=gl_PointCoord*2.0-1.0;
        float pointRadius=dot(psf,psf);
        if(pointRadius>1.0)discard;
        // Flux decays continuously; no floor reveals distant cell boundaries
        // or artificially preserves a survey volume as a bright sphere.
        float pc=max(sqrt(distanceSquared)/206264.806247,1e-12);
        float luminosity=sourceLuminosity;
        if(galacticDustEnabled && pc>110.0){
            vec3 ray=normalize(worldToGalactic*relativePosition);
            vec2 uv=vec2(atan(ray.z,ray.x)/6.283185307+.5,asin(clamp(ray.y,-1.0,1.0))/3.141592654+.5);
            float depth=mix(texture(previousGalacticDust,uv).a,texture(galacticDust,uv).a,galacticDustBlend);
            // The cache describes the foreground column. Apply its growing
            // share with distance and keep foreground/infrared stars visible.
            luminosity*=exp(-depth*smoothstep(110.0,2300.0,pc)*(infraredStars?.20:1.0));
        }
        float magnitude=4.74-2.5*log(max(luminosity,1e-12))/log(10.0)+5.0*log(pc/10.0)/log(10.0);
        float starVisibility=1.0-smoothstep(limitingMagnitude-.2,limitingMagnitude+.2,magnitude);
        // Limiting magnitude is also detector sensitivity. Raising the limit
        // must make newly detectable stars visible on a finite-range display,
        // while retaining their relative flux and measured catalogue values.
        float displayReference=4.0+max(0.0,limitingMagnitude-7.0);
        float flux=min(2.0*pow(10.0,-.4*(magnitude-displayReference)),40.0)*starVisibility;
        float angle=seed*6.2831853,c=cos(angle),s=sin(angle);
        vec4 corona=texture(stellarCorona,mat2(c,-s,s,c)*psf*.5+.5);
        float core=exp(-pointRadius*35.0)*4.0;
        float streamers=dot(corona.rgb,vec3(.2126,.7152,.0722))*corona.a*.12;
        if(telescopeStars){
            float detected=limitingMagnitude-magnitude;
            float rawFlux=1.6*pow(10.0,.4*(min(detected,22.0)-3.7));
            // A fixed display shoulder keeps bright stars distinct when a
            // deep limiting magnitude would otherwise saturate them together.
            flux=rawFlux/pow(1.0+rawFlux/.48,.74)*starVisibility;
            float size=smoothstep(0.5,11.0,detected);
            core=exp(-pointRadius*mix(48.0,7.5,size))*4.0;
            streamers*=size;
        }
        vec3 tint = blackbody(max(sourceTemperature,2500.0));
        if(infraredStars){
            // Map representative NIRCam wavelengths (3.56, 2.0 and 1.15 um)
            // to display RGB and balance a Sun-like continuum to neutral.
            const vec3 wavelengthScale=vec3(4041.5,7193.9,12511.1);
            tint=(exp(wavelengthScale/5772.0)-1.0)/(exp(wavelengthScale/max(sourceTemperature,2500.0))-1.0);
        }
        tint/=max(max(tint.r,tint.g),max(tint.b,.00001));
        fragColor = vec4(tint * flux*(core+streamers),pointRadius<.08?1.0:0.0);
    } else if (surface == 5 || surface == 9) {
        // AU-scale derivatives underflow when crossed/squared on metre-sized
        // craft. Compute the face normal in metres before normalization.
        vec3 faceNormal=cross(dFdx(relativePosition*149597870700.0),dFdy(relativePosition*149597870700.0));
        vec3 normal=faceNormal*inversesqrt(max(dot(faceNormal,faceNormal),1e-16));
        vec3 viewDirection = normalize(-relativePosition);
        if (dot(normal, viewDirection) < 0.0)
            normal = -normal;
        // The disk is the same radial source used by terrain and hardware rays.
        vec3 lightDirection = normalize(-worldPosition);
        vec3 tint=blackbody(craftDisk.x);
        tint/=max(max(tint.r,tint.g),max(tint.b,1e-8));
        vec3 irradiance=mix(vec3(1),tint,.55)*sqrt(craftDisk.y/6.4);
        float roughness=craftFinish.x;
        float visibility=craftFinish.y;
        float metallic=craftFinish.z;
        vec3 material=photonColor;
        if(visibility<0.){
            fragColor=vec4(material*(-visibility),0.);
            return;
        }
        mat3 toHull=transpose(mat3(model))*149597870700.;
        vec3 onboard=missionLighting(surface==5,localPosition,toHull*normal,toHull*viewDirection,
                                     material,vec3(roughness,metallic,.04));
        vec3 ambient=pbrAmbient(material,roughness,metallic,.04,normal,viewDirection);
        vec3 direct=pbrDirect(material,roughness,metallic,.04,normal,viewDirection,lightDirection);
        // Opaque hulls must clear the stellar flare mask, even on bright highlights.
        fragColor=vec4((vec3(.038,.045,.061)*ambient+onboard)*visibility+irradiance*direct,0.0);
    } else if (surface == 6) {
        vec3 normal = normalize(mat3(transpose(inverse(model))) * localPosition);
        float facing = max(dot(normal, normalize(-relativePosition)), 0.0);
        float head = clamp(0.5 + 0.5 * localPosition.z, 0.0, 1.0);
        vec3 flame = mix(vec3(0.02, 0.12, 0.8), vec3(0.8, 0.95, 1.0), head);
        fragColor = vec4(flame, 0.8 * pow(facing, 0.7) * smoothstep(0.0, 0.5, head));
    } else {
        fragColor = vec4(bodyColor, 1.0);
    }
}
)";

    const char* screenVertexSource = R"(
#version 330 core
out vec2 screenPosition;
void main() {
    vec2 corner = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    screenPosition = corner * 2.0 - 1.0;
    gl_Position = vec4(screenPosition, 0.0, 1.0);
}
)";

    const std::string lensFragmentBody = std::string(R"(
in vec2 screenPosition;
out vec4 fragColor;
uniform mat4 inverseViewProjection;
uniform mat4 viewProjection;
uniform mat4 inverseDiskOrientation;
uniform vec3 cameraPosition;
uniform vec3 diskAxis;
uniform vec2 diskRadii;
uniform float diskPhase;
uniform float plasmaTime;
uniform float diskEmission,diskTemperature;
uniform bool quasarJet;
uniform int accretionModel;
uniform float diskThickness;
uniform bool hotFlowDiagnostic;
uniform float flowTime;
uniform float rayPixelAngle;
uniform bool accretionCloudsEnabled;
uniform bool accretionPlaneEnabled;
uniform bool gargantuaAppearance;
uniform sampler2D sourceScene;
uniform sampler2D sourceDepth;
uniform samplerCube sky;
uniform float blackHoleSpin,blackHoleCharge;
uniform int rayStepBudget;
uniform int lensingDiagnostic;
uniform float captureRadius;
uniform float captureStopRadius;
uniform bool physicalObserver;
uniform vec3 physicalObserverBeta;

float depthDistance(float depth) {
    return (exp2(depth*log2(1.0+20000.0*1e12))-1.0)/1e12;
}

// Analytic integration of the Gaussian vertical slab avoids tiny steps
// asymptotically approaching its plane and consuming the ray budget.
vec3 raySegmentPoint(vec3 start,vec3 end,vec3 initial,vec3 final,float interval,float t){
    float t2=t*t,t3=t2*t;
    return (2.0*t3-3.0*t2+1.0)*start+(t3-2.0*t2+t)*interval*initial
        +(-2.0*t3+3.0*t2)*end+(t3-t2)*interval*final;
}
float gaussianErf(float x){
    float a=abs(x),t=1.0/(1.0+.3275911*a);
    float polynomial=(((((1.061405429*t-1.453152027)*t)+1.421413741)*t-.284496736)*t+.254829592)*t;
    return sign(x)*(1.0-polynomial*exp(-a*a));
}
float slabAverage(float before,float after,float sigma){
    float delta=after-before;
    if(abs(delta)<sigma*.001){float q=(before+after)*.5/sigma;return exp(-.5*q*q);}
    float scale=1.41421356237*sigma;
    return clamp(1.25331413732*sigma*(gaussianErf(after/scale)-gaussianErf(before/scale))/delta,0.0,1.0);
}

float hash13(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

float valueNoise(vec3 p) {
    vec3 cell = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float n000 = hash13(cell + vec3(0.0, 0.0, 0.0));
    float n100 = hash13(cell + vec3(1.0, 0.0, 0.0));
    float n010 = hash13(cell + vec3(0.0, 1.0, 0.0));
    float n110 = hash13(cell + vec3(1.0, 1.0, 0.0));
    float n001 = hash13(cell + vec3(0.0, 0.0, 1.0));
    float n101 = hash13(cell + vec3(1.0, 0.0, 1.0));
    float n011 = hash13(cell + vec3(0.0, 1.0, 1.0));
    float n111 = hash13(cell + vec3(1.0, 1.0, 1.0));
    return mix(mix(mix(n000, n100, f.x), mix(n010, n110, f.x), f.y),
               mix(mix(n001, n101, f.x), mix(n011, n111, f.x), f.y), f.z);
}

float fbm(vec3 p) {
    float value = 0.0;
    float amplitude = 0.55;
    for (int octave = 0; octave < 4; ++octave) {
        value += amplitude * valueNoise(p);
        p = p * 2.07 + vec3(11.3, 7.7, 5.1);
        amplitude *= 0.48;
    }
    return value;
}

float filteredFbm(vec3 p,float footprint){
    float value=0.0,amplitude=.55;
    for(int octave=0;octave<4;++octave){
        // Once the footprint covers this octave the rest are unresolved
        // too. Keep their mean radiance without evaluating the lattice.
        float band=.5;
        if(footprint<.9){
            float resolved=1.0-smoothstep(.35,.9,footprint);
            band=mix(.5,valueNoise(p),resolved);
            p=p*2.07+vec3(11.3,7.7,5.1);
            footprint*=2.07;
        }
        value+=amplitude*band;
        amplitude*=.48;
    }
    return value;
}

)") + R"(
void main() {
    vec2 originalUv=screenPosition*.5+.5;
    float originalDepth=texture(sourceDepth,originalUv).r;
    const float localSceneRadius=1000000.0/149597870700.0;
    float backgroundStart=max(localSceneRadius,length(cameraPosition)-3.0*horizonRadius);
    if(originalDepth<.99999 && depthDistance(originalDepth)<backgroundStart) {
        fragColor=texture(sourceScene,originalUv);gl_FragDepth=originalDepth;return;
    }
    vec4 farPoint = inverseViewProjection * vec4(screenPosition, 1.0, 1.0);
    vec3 cameraDirection = normalize(farPoint.xyz);
    vec3 direction = physicalObserver?cameraDirection:observerRayDirection(cameraDirection);
    bool spinning=abs(blackHoleSpin)>.0001 || blackHoleCharge!=0.0 || physicalObserver;
    mat3 toDisk=mat3(inverseDiskOrientation),fromDisk=transpose(toDisk);
    vec3 kx=toDisk*cameraPosition,kp=vec3(0);
    float pt=1.0;
    if(spinning){
        if(physicalObserver)kerrObserverPastRay(kx,toDisk*direction,horizonRadius,blackHoleSpin,blackHoleCharge,toDisk*physicalObserverBeta,kp,pt);
        else kerrPastRay(kx,toDisk*direction,horizonRadius,blackHoleSpin,blackHoleCharge,kp,pt);
    }
    float angularZ=cross(kx,kp).z;
    float observerRadius = length(cameraPosition);
    bool insideHorizon = (spinning?kerrRadius(kx,.5*horizonRadius*blackHoleSpin):observerRadius) < captureRadius;
    float impact=length(cross(cameraPosition,direction));
    bool outward=dot(cameraPosition,direction)>0.0;
    float distantSky=!physicalObserver
        ?smoothstep(48.0,96.0,observerRadius/horizonRadius):0.0;
    if (!physicalObserver && distantSky==0.0 &&
        ((outward && observerRadius>diskRadii.y*1.5) || impact>diskRadii.y*1.5))
        discard;
    // A distant source can form an Einstein ring well outside the emitting disk.
    // Use the finite-observer weak-field bend there; retain geodesics near the hole.
    float weakStart=max(32.0*horizonRadius,1.5*diskRadii.y);
    float weakWeight=outward?1.0:smoothstep(weakStart,2.0*weakStart,impact);
    bool weakOnly=distantSky>0.0 && weakWeight==1.0;

    vec3 position = cameraPosition;
    vec3 tangent = photonInitialTangent(position, direction);
    // The derivative at an accepted endpoint is also the next RK4 first stage.
    vec3 dx1=vec3(0),dp1=vec3(0);
    if(spinning){
        kerrDerivative(kx,kp,pt,horizonRadius,blackHoleSpin,blackHoleCharge,dx1,dp1);
        tangent=fromDisk*dx1;
    }
    vec3 momentum = cross(position, tangent);
    float angularMomentumSquared = dot(momentum, momentum);
    float travelled = 0.0;
    bool hit = false;
    int rayResult=weakOnly?3:0; // unresolved, captured, disk, escaped
    vec3 radiance = vec3(0.0);
    float opticalEligibility = 1.0;
    vec3 plasma = vec3(0.0);
    float flowTransmission=1.0;
    bool crossedDisk=false, crossedDiskVolume=false;
    float firstEmissionDistance=1e30;
    // Distant observers need the empty weak-field approach and escape legs in
    // addition to the strong-field orbit. Budget exhaustion is not a shadow.
    int effectiveBudget=observerRadius>diskRadii.y*(gargantuaAppearance?16.0:6.0)?384:rayStepBudget;
    bool usedNearHoleReserve=false;
    // Retain actual-horizon tracing where a nearby finite emitter may sit
    // inside the otherwise empty capture region.
    float stopRadius=originalDepth<.99999 && depthDistance(originalDepth)<observerRadius+3.0*horizonRadius
        ?captureRadius*.9999:captureStopRadius;

    for (int step = 0; step < 384 && !weakOnly; ++step) {
        float radius = length(position);
        float metricRadius=spinning?kerrRadius(kx,.5*horizonRadius*blackHoleSpin):radius;
        if(step>=effectiveBudget){
            // Near-extremal past rays need extra affine steps. Reserve work
            // only for rays already inside the disk's inner edge.
            if(!usedNearHoleReserve && spinning && metricRadius<diskRadii.x && effectiveBudget<384){
                effectiveBudget=min(384,rayStepBudget+192);usedNearHoleReserve=true;
            }else break;
        }
        if (!insideHorizon && metricRadius < stopRadius) {
            hit = true;rayResult=1;
            break;
        }
        float innerLimit=max(horizonRadius*.03,(horizonRadius-captureRadius)*1.05);
        if (insideHorizon && metricRadius < innerLimit) {
            hit = true;rayResult=1;
            break;
        }
        if (radius > max(observerRadius, diskRadii.y*1.5) + 4.0 && dot(position, tangent) > 0.0) {
            rayResult=3;break;
        }

        float interval = clamp(radius * (spinning?.06:.055), 0.003, spinning?(!gargantuaAppearance?2.0:1.0):.45);
        // AU-sized fixed steps exhausted the budget before a ray from Mann's
        // distance ever reached Gargantua. Resolve the weak-field approach
        // proportionally, retaining fine steps around the disk and photon shell.
        float weakFieldStart=gargantuaAppearance?horizonRadius*(2.0*1.03/.24):diskRadii.y*1.4;
        if(radius>weakFieldStart)interval=max(interval,radius*(spinning?.18:.10));
        // Geometry controls the step; the emitting slab is integrated per segment.

        vec3 nextPosition,nextTangent;
        if(spinning){
            vec3 dx2,dp2,dx3,dp3,dx4,dp4;
            interval/=max(1.0,length(dx1));
            kerrDerivative(kx+.5*interval*dx1,kp+.5*interval*dp1,pt,horizonRadius,blackHoleSpin,blackHoleCharge,dx2,dp2);
            kerrDerivative(kx+.5*interval*dx2,kp+.5*interval*dp2,pt,horizonRadius,blackHoleSpin,blackHoleCharge,dx3,dp3);
            kerrDerivative(kx+interval*dx3,kp+interval*dp3,pt,horizonRadius,blackHoleSpin,blackHoleCharge,dx4,dp4);
            kx+=interval*(dx1+2.0*dx2+2.0*dx3+dx4)/6.0;
            kp+=interval*(dp1+2.0*dp2+2.0*dp3+dp4)/6.0;
            kerrDerivative(kx,kp,pt,horizonRadius,blackHoleSpin,blackHoleCharge,dx1,dp1);
            nextPosition=fromDisk*kx;nextTangent=fromDisk*dx1;
        }else{
            vec3 acceleration=photonAcceleration(position,angularMomentumSquared);
            nextPosition=position+interval*tangent+.5*interval*interval*acceleration;
            nextTangent=tangent+.5*interval*(acceleration+photonAcceleration(nextPosition,angularMomentumSquared));
        }

        if(any(isnan(nextPosition)) || any(isinf(nextPosition)) || any(isnan(nextTangent)) || any(isinf(nextTangent))){
            hit=true;rayResult=0;opticalEligibility=0.0;break;
        }
        vec3 segment = nextPosition - position;
        float segmentLength = length(segment);
        vec3 midpoint = position + 0.5 * segment;
        float midRadius = length(midpoint);
        if(spinning)midRadius=kerrRadius(toDisk*midpoint,.5*horizonRadius*blackHoleSpin);
        float midFraction = (midRadius - diskRadii.x) / (diskRadii.y - diskRadii.x);
        float midPlane = dot(midpoint, diskAxis);
)" + R"(
        // Reference-inspired polar outflow: an artistic quasar preset, not
        // a resolved measurement of TON 618's jet geometry.
        if(quasarJet){
            vec3 p=toDisk*midpoint/horizonRadius;
            float axial=abs(p.z),radial=length(p.xy),width=.15+axial*.055;
            float edge=smoothstep(1.0,2.2,axial)*(1.0-smoothstep(.45,.75,axial*horizonRadius/diskRadii.y));
            float density=exp(-radial*radial/(width*width))*edge;
            if(density>0.0){
                density*=.7+.3*valueNoise(vec3(p.xy*8.0,axial*3.0-plasmaTime*.4));
                vec3 velocity=diskAxis*sign(p.z)*.35;
                float shift=clamp(frequencyRatio(midRadius,observerRadius,velocity,-normalize(tangent)),.15,4.0);
                float passing=exp(-density*segmentLength/horizonRadius*.18);
                plasma+=flowTransmission*(1.0-passing)*blackbody(diskTemperature*shift/(1.0+axial*.12))*pow(shift,3.0)*diskEmission*.12;
                flowTransmission*=passing;
            }
        }
        if(accretionModel==2){
            // Bound the flared disk at its outer edge. No point on the segment
            // is farther from its midpoint than half its length.
            float maxHeight=3.0*(.06*horizonRadius+.065*diskRadii.y)*diskThickness;
            if(abs(midPlane)<=maxHeight+.5*segmentLength) for(int cloudSample=0;cloudSample<4;++cloudSample){
                vec3 samplePoint=mix(position,nextPosition,(float(cloudSample)+.5)/4.0);
                vec3 p=toDisk*samplePoint/horizonRadius;
                float rho=length(p.xy),inner=diskRadii.x/horizonRadius,outer=diskRadii.y/horizonRadius;
                float radial=(rho-inner)/(outer-inner);
                float thickness=(.06+.065*rho)*diskThickness;
                float envelope=smoothstep(0.0,.13,radial)*(1.0-smoothstep(.63,1.0,radial));
                if(envelope>.0001 && abs(p.z)<thickness*3.0){
                    float angle=atan(p.y,p.x)-flowTime/(pow(max(2.0*rho,3.0),1.5)+blackHoleSpin);
                    float whirl=angle+.8*log(max(rho/inner,1.0));
                    vec3 q=vec3(cos(whirl),sin(whirl),p.z/thickness)*(3.0+rho*1.4);
                    q.xy+=.45*vec2(sin(q.z*1.7+rho),cos(q.z*1.3-rho));
                    float footprint=max(length(samplePoint-cameraPosition)*rayPixelAngle,segmentLength*.125)/horizonRadius
                        *max(2.4,1.4*abs(dot(normalize(segment),diskAxis))/thickness);
                    float turbulent=filteredFbm(q+vec3(0,0,flowTime*.006),footprint);
                    float vortex=.5+.5*sin(5.0*whirl+rho*2.7+turbulent*9.0);
                    float vertical=abs(p.z)/thickness;
                    float density=envelope*exp(-.5*vertical*vertical)*(1.0-smoothstep(2.0,3.0,vertical))
                        *mix(.55,1.85,smoothstep(.22,.78,turbulent))*(.75+.25*vortex);
                    float shift=spinning?kerrDiskShift(max(rho*horizonRadius,diskRadii.x*1.02),horizonRadius,blackHoleSpin,blackHoleCharge,pt,angularZ,vec3(0),direction):1.0;
                    float temperature=diskTemperature*pow(max(rho/inner,1.0),-.63)*mix(.91,1.09,turbulent);
                    float passing=exp(-density*segmentLength/horizonRadius*2.8/4.0);
                    plasma+=flowTransmission*(1.0-passing)*blackbody(temperature*shift)*pow(clamp(shift,.1,4.0),3.0)*diskEmission;
                    flowTransmission*=passing;
                    if(density>.01){crossedDisk=true;firstEmissionDistance=min(firstEmissionDistance,travelled+segmentLength*(float(cloudSample)+.5)/4.0);}
                }
            }
            if(flowTransmission<.002){travelled+=segmentLength;hit=true;rayResult=2;break;}
        }
        if(accretionModel==1){
            // Original RIAF-style illustration, not a GRMHD/measured spectrum.
            vec3 p=toDisk*midpoint/horizonRadius;
            float rho=length(p.xy),height=abs(p.z),inner=diskRadii.x/horizonRadius,outer=diskRadii.y/horizonRadius;
            if(length(p)<outer){
                float outerFade=1.0-smoothstep(.68,1.0,length(p)/outer);
                float envelope=smoothstep(inner*.85,inner*1.3,rho)*outerFade;
                float thickness=(.22+.28*rho)*diskThickness;
                float density=envelope*exp(-.5*p.z*p.z/(thickness*thickness))*pow(max(rho/inner,1.0),-1.1);
                float cone=.65+height*.45,width=.45+height*.15;
                float wind=exp(-pow((rho-cone)/width,2.0)-height/4.0)*smoothstep(1.5,3.0,height)*outerFade;
                if(density+wind>.0001){
                    float emissionTime=flowTime-2.0*(travelled+.5*segmentLength)/horizonRadius;
                    float angle=atan(p.y,p.x)-emissionTime/(pow(max(2.0*rho,3.0),1.5)+blackHoleSpin);
                    vec3 cloudPoint=vec3(cos(angle),sin(angle),p.z*.45)*(2.0+rho*.7);
                    float footprint=max(length(midpoint-cameraPosition)*rayPixelAngle,segmentLength*.5)/horizonRadius*(2.0+rho*.7);
                    float turbulent=filteredFbm(cloudPoint+vec3(0,0,-emissionTime*.012),footprint);
                    density=(density+.13*wind)*mix(.2,2.2,smoothstep(.18,.76,turbulent));
                    float shift=spinning?kerrDiskShift(max(midRadius,diskRadii.x*1.05),horizonRadius,blackHoleSpin,blackHoleCharge,pt,angularZ,vec3(0),direction):1.0;
                    float temperature=diskTemperature*pow(max(midRadius/diskRadii.x,1.0),-.7);
                    // Normalize the hot-plasma tint. Treating billion-K gas
                    // as an optically thick optical blackbody blows out the sky.
                    vec3 spectrum=blackbody(min(40000.0,temperature*shift));
                    spectrum/=max(max(spectrum.r,spectrum.g),max(spectrum.b,.00001));
                    float innerHeat=exp(-max(0.0,midRadius/diskRadii.x-1.0)*.45);
                    vec3 tint=mix(spectrum,vec3(1),innerHeat*.35)*vec3(.7,1.0,1.7);
                    float path=segmentLength/horizonRadius,tau=density*path*.004,passing=exp(-tau);
                    float integral=tau<.0001?1.0:(1.0-passing)/tau;
                    float emissivity=density*pow(max(midRadius/diskRadii.x,1.0),-.45)*pow(clamp(shift,.1,4.0),3.0);
                    plasma+=flowTransmission*tint*emissivity*path*integral*diskEmission*1.8;
                    flowTransmission*=passing;
                }
            }
        }
        float planeBefore = dot(position, diskAxis);
        float planeAfter = dot(nextPosition, diskAxis);
        // Other presets retain their existing thin-disk atmosphere.
        if (accretionCloudsEnabled && accretionModel==0 && midFraction > 0.0 && midFraction < 1.0) {
            float flare = (0.012 + 0.065 * pow(midFraction, 1.35))*diskThickness;
            float vertical = slabAverage(planeBefore,planeAfter,flare);
            if (vertical > 0.02) {
                // All four density samples share the spectrum at the segment midpoint.
                float shift;
                if(spinning)shift=kerrDiskShift(midRadius,horizonRadius,blackHoleSpin,blackHoleCharge,
                    pt,angularZ,physicalObserver?vec3(0):observerBeta,direction);
                else shift=clamp(frequencyRatio(midRadius,observerRadius,circularVelocityBeta(midpoint,diskAxis),
                    -localPhotonDirection(midpoint,tangent)),.05,6.0);
                float temperature = diskTemperature * pow(max(midRadius / diskRadii.x, 1.0), -0.75);
                float beaming = pow(shift, physicalObserver?3.0:3.2);
                vec3 spectrum=flowTransmission*blackbody(temperature * shift)*beaming;
                float radialFade=smoothstep(0.0,.06,midFraction)*(1.0-smoothstep(.78,1.0,midFraction));
                float cloudAngle = diskPhase * 0.35;
                float cloudCos = cos(cloudAngle);
                float cloudSin = sin(cloudAngle);
                // Consecutive subintervals share one endpoint on the curved ray.
                float before=planeBefore;
                for(int cloudSample=0;cloudSample<4;++cloudSample){
                    float a=float(cloudSample)/4.0,b=float(cloudSample+1)/4.0;
                    float after=cloudSample==3?planeAfter:
                        dot(raySegmentPoint(position,nextPosition,tangent,nextTangent,interval,b),diskAxis);
                    float cloudVertical=slabAverage(before,after,flare);
                    before=after;
                    if(cloudVertical<.0001)continue;
                    vec3 samplePoint=raySegmentPoint(position,nextPosition,tangent,nextTangent,interval,(a+b)*.5);
                    vec3 diskPosition = (inverseDiskOrientation * vec4(samplePoint, 1.0)).xyz;
                    vec2 rotated = vec2(cloudCos * diskPosition.x - cloudSin * diskPosition.y,
                                        cloudSin * diskPosition.x + cloudCos * diskPosition.y);
                    vec3 cloudPosition = vec3(rotated * 7.5, diskPosition.z * 26.0)
                        + vec3(0.0, 0.0, plasmaTime * 0.3);
                    float footprint=max(length(samplePoint-cameraPosition)*rayPixelAngle,segmentLength*.25)*26.0;
                    float turbulence = filteredFbm(cloudPosition,footprint);
                    float clumps = smoothstep(0.30, 0.78, turbulence);
                    float density = cloudVertical * (0.20 + 1.8 * clumps);
                    vec3 emission=spectrum*density*segmentLength*.25*.55*diskEmission*radialFade;
                    plasma+=emission;
                    if(dot(emission,vec3(.2126,.7152,.0722))>1e-6){
                        crossedDiskVolume=true;
                        firstEmissionDistance=min(firstEmissionDistance,travelled+length(samplePoint-position));
                    }
                }
            }
        }

)" + R"(
        if (accretionModel==0 && accretionPlaneEnabled && planeBefore * planeAfter < 0.0) {
            float lower=0.0,upper=1.0;
            // Locate the plane event on the curved RK segment, rather than
            // using a chord whose radius jumps when the step count changes.
            for(int refine=0;refine<12;++refine){
                float t=(lower+upper)*.5;
                float height=dot(raySegmentPoint(position,nextPosition,tangent,nextTangent,interval,t),diskAxis);
                if((height>0.0)==(planeBefore>0.0))lower=t;else upper=t;
            }
            float fraction=(lower+upper)*.5;
            vec3 intersection=raySegmentPoint(position,nextPosition,tangent,nextTangent,interval,fraction);
            float diskRadius = length(intersection);
            if(spinning)diskRadius=kerrRadius(toDisk*intersection,.5*horizonRadius*blackHoleSpin);
            if (diskRadius > diskRadii.x && diskRadius < diskRadii.y) {
                vec3 diskPosition = (inverseDiskOrientation * vec4(intersection, 1.0)).xyz;
                float radial = (diskRadius - diskRadii.x) / (diskRadii.y - diskRadii.x);
                float angle = atan(diskPosition.y, diskPosition.x) - diskPhase;
                float sheared=angle+.7*log(diskRadius/diskRadii.x)-plasmaTime*.16/pow(diskRadius/diskRadii.x,1.5);
                float footprint=length(intersection-cameraPosition)*rayPixelAngle/max(diskRadii.y-diskRadii.x,1e-6)*38.0;
                float turbulent=filteredFbm(vec3(vec2(cos(sheared),sin(sheared))*(3.0+radial*9.0),radial*38.0),footprint);
                float bands=.82+.18*sin(22.0*radial+9.0*turbulent);
                float fineBands=.40+1.25*smoothstep(.24,.76,turbulent);
                float spiral=.85+.15*cos(6.0*angle+18.0*radial+4.0*turbulent);
                vec3 toObserver = -localPhotonDirection(intersection, mix(tangent, nextTangent, fraction));
                float shift = clamp(frequencyRatio(diskRadius, observerRadius,
                    circularVelocityBeta(intersection, diskAxis), toObserver), 0.05, 6.0);
                if(spinning)shift=kerrDiskShift(kerrRadius(toDisk*intersection,.5*horizonRadius*blackHoleSpin),horizonRadius,blackHoleSpin,blackHoleCharge,pt,angularZ,physicalObserver?vec3(0):observerBeta,direction);
                float temperature = diskTemperature * pow(diskRadius / diskRadii.x, -0.75);
                float edge = smoothstep(0.0, 0.06, radial) * (1.0 - smoothstep(0.82, 1.0, radial));
                float beaming = pow(shift, physicalObserver?3.0:3.6);
                vec3 emission = 3.2 * diskEmission * blackbody(temperature * shift) * beaming
                    * (0.4 + 0.3 * bands + 0.3 * spiral) * fineBands;
                // Integrate emission and transmission instead of terminating at
                // an opaque plane. Thin outskirts fade to the lensed background;
                // dense inner gas still hides it, especially at grazing angles.
                float incidence=max(.12,abs(dot(normalize(mix(tangent,nextTangent,fraction)),diskAxis)));
                float density=(.45+1.55*turbulent)*(1.0-.75*smoothstep(.45,1.0,radial));
                float passing=exp(-2.8*edge*density*diskThickness/incidence);
                plasma+=flowTransmission*emission*(1.0-passing);
                flowTransmission*=passing;
                crossedDisk=true;
                firstEmissionDistance=min(firstEmissionDistance,travelled+length(intersection-position));
                if(flowTransmission<.002){travelled+=length(intersection-position);hit=true;rayResult=2;break;}
            }
        }
        travelled += segmentLength;
        position = nextPosition;
        tangent = nextTangent;
    }
    // Exhausting the integrator is not evidence that a ray reached infinity.
    if(!hit && rayResult!=3){
        if(gargantuaAppearance || insideHorizon){hit=true;opticalEligibility=0.0;}
        else{
            // An unfinished exterior ray has no reliable sky deflection.
            vec4 source=texture(sourceScene,originalUv);
            radiance=source.rgb;opticalEligibility=source.a;
        }
    }
    if(!hit && rayResult==3) {
        vec3 incoming=normalize(tangent);
        if(distantSky>0.0 && weakWeight>0.0){
            vec3 toLens=-cameraPosition/observerRadius;
            vec3 normal=cross(direction,toLens);
            float sine=length(normal),cosine=clamp(dot(direction,toLens),-1.0,1.0);
            // alpha = Rs/D * cot(theta/2). Use the well-conditioned half-angle
            // identity on each hemisphere, including rays directly away from the lens.
            float bend=(horizonRadius/observerRadius)*(cosine>0.0
                ?(1.0+cosine)/max(sine,1e-20):sine/(1.0-cosine));
            vec3 weak=cos(bend)*direction+sin(bend)*cross(normal,direction)/max(sine,1e-20);
            incoming=weakOnly?weak:normalize(mix(incoming,weak,weakWeight));
        }
        vec4 skySample=texture(sky,incoming);
        radiance=skySample.rgb;opticalEligibility=skySample.a;
        vec4 mapped=viewProjection*vec4(incoming,0);
        if(mapped.w>0) {
            vec2 mappedUv=mapped.xy/mapped.w*.5+.5;
            if(min(mappedUv.x,mappedUv.y)>0 && max(mappedUv.x,mappedUv.y)<1) {
                float mappedDepth=texture(sourceDepth,mappedUv).r;
                if(mappedDepth>=.99999 || depthDistance(mappedDepth)>backgroundStart) {
                    // A coordinate ramp provides a known background for lens
                    // checks even when a distant quasar faces an empty sky.
                    vec4 source=lensingDiagnostic==2?vec4(mappedUv,1,0):texture(sourceScene,mappedUv);
                    radiance=source.rgb;
                    opticalEligibility=source.a;
                }
            }
        }
        if(!physicalObserver){
            float nearInfluence=outward && observerRadius>diskRadii.y*1.5?0.0:
                1.0-smoothstep(diskRadii.y*1.1,diskRadii.y*1.5,impact);
            float influence=mix(nearInfluence,1.0,distantSky);
            vec4 original=texture(sourceScene,originalUv);
            radiance=mix(original.rgb,radiance,influence);
            opticalEligibility=mix(original.a,opticalEligibility,influence);
        }
        if(physicalObserver){
            // The ray was normalized to unit received energy in the camera
            // tetrad. A stationary source at infinity measures pt. RGB sky
            // intensities use the specific-radiance g^3 invariant; finite-body
            // emission velocities and galaxy spectra remain approximations.
            float shift=pt>0.0?clamp(1.0/pt,.02,32.0):0.0;
            radiance*=shift*shift*shift;
        }
    }
    float lensDistance=hit?min(travelled,firstEmissionDistance):firstEmissionDistance;
    if(lensDistance<1e30 && originalDepth<.99999 && depthDistance(originalDepth)<lensDistance){
        fragColor=texture(sourceScene,originalUv);gl_FragDepth=originalDepth;return;
    }
    // Preserve stellar-plasma exclusion through lensing; the accretion disk's
    // own emissive plasma remains an eligible optical light source.
    // Keep extreme blueshift within finite RGBA16F storage; this is a numeric
    // target limit, not an event-horizon blackout or a change in ray geometry.
    // Alpha 2..3 identifies disk emission; the fractional part carries optical
    // eligibility through foreground weather. Ordinary stellar sources use 0..1.
    const vec3 luminanceWeights=vec3(.2126,.7152,.0722);
    float diskLight=dot(plasma,luminanceWeights);
    if(gargantuaAppearance && crossedDisk && diskLight>.0001)opticalEligibility=3.0;
    else if((crossedDisk || crossedDiskVolume || accretionModel==1) && diskLight>.0001){
        float skyLight=dot(radiance*flowTransmission,luminanceWeights);
        // Fade the disk grading into faint gas at the edge of the flow.
        float diskCoverage=smoothstep(.5,4.0,diskLight/max(skyLight,gargantuaAppearance?.0001:.006));
        if(diskCoverage>0.0)opticalEligibility=2.0+diskCoverage;
    }
    if(gargantuaAppearance){
        // Grade only the disk's emitted RGB, keeping its original luminance
        // and the background's transmission through the plasma.
        plasma*=vec3(1.16,1.02,.78);
        float luminance=dot(plasma,luminanceWeights);
        vec3 tint=mix(vec3(1.06,1.0,.88),vec3(1.01,1.0,.985),smoothstep(.3,8.0,luminance));
        plasma=mix(plasma,tint*(luminance/dot(tint,luminanceWeights)),.18);
    }
    fragColor = vec4(clamp(radiance*flowTransmission + plasma,vec3(0),vec3(60000)), opticalEligibility);
    if(hotFlowDiagnostic)fragColor=vec4(vec3(flowTransmission),0);
    if(lensingDiagnostic==1)fragColor=vec4(crossedDisk?vec3(0,1,0):rayResult==1?vec3(1,0,0):rayResult==2?vec3(0,1,0):rayResult==3?vec3(0,0,1):vec3(1,0,1),0);
    // Approximate depth allows the rasterized orbiting bodies to cross the lensed disk.
    // Translucent emission is not an opaque depth occluder. Only capture or an
    // effectively opaque ray writes a finite lens depth, so foreground air is
    // never cut by the first transparent disk crossing.
    gl_FragDepth = hit?clamp(log2(1.0+travelled*1e12)/log2(1.0+20000.0*1e12),0.0,.999998):.999999;
}
)";

}

bool BlackHole::Initialize() {
    StartupScreen::Report(StartupScreen::Stage::Lensing);
    const std::string vertexSource = std::string("#version 330 core\n")
        + PlanetTerrain::ShaderFunctions() + InterstellarWorlds::ShaderFunctions() + vertexBody;
    const std::string fragmentSource = std::string("#version 330 core\n"
#ifdef RENDER_ENGINE_DX12
        "#define WRITE_RAY_WATER_NORMAL\n"
#endif
        "uniform float horizonRadius;\nuniform vec3 observerBeta;\n")
        + OrbitalMechanics::RelativityShaderFunctions() + PlanetTerrain::ShaderFunctions() + PlanetTerrain::SurfaceDetailShaderFunctions() + InterstellarWorlds::ShaderFunctions() + StellarActivity::ShaderFunctions()
        + SurfaceMaterial::GLSL + ShipLighting::lamp
        + "\nconst float stationRadius=" + std::to_string(EnduranceModel::moduleRadiusMetres)
        + ";\nconst float stationScale=" + std::to_string(EnduranceModel::planScale) + ";\n"
        + ShipLighting::mission + fragmentBody;
    program = compileShaderProgram(vertexSource.c_str(), fragmentSource.c_str());
    const std::string lensSource = std::string("#version 330 core\nuniform float horizonRadius;\nuniform vec3 observerBeta;\n")
        + OrbitalMechanics::RelativityShaderFunctions() + KerrSpacetime::ShaderFunctions() + lensFragmentBody;
    lensProgram = compileShaderProgram(screenVertexSource, lensSource.c_str());
    int linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    int lensLinked = GL_FALSE;
    glGetProgramiv(lensProgram, GL_LINK_STATUS, &lensLinked);
    if (linked != GL_TRUE || lensLinked != GL_TRUE) {
        Release();
        return false;
    }

    weatherUniforms.Resolve(program);
    patchUniforms.Resolve(program);
    suitShadowUniforms.Resolve(program);
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(program,name);};
        bodyUniform={
            .viewProjection=loc("viewProjection"), .model=loc("model"), .surface=loc("surface"),
            .bodyColor=loc("bodyColor"), .oceanWorld=loc("oceanWorld"),
            .millerSeabedElevation=loc("millerSeabedElevation"), .physicalObserver=loc("physicalObserver"),
            .seaLevel=loc("seaLevel"), .terrainRelief=loc("terrainRelief"),
            .waterWaveHeight=loc("waterWaveHeight"), .observerBeta=loc("observerBeta"),
            .terrainSeed=loc("terrainSeed"), .cameraPosition=loc("cameraPosition"),
            .horizonRadius=loc("horizonRadius"), .wavePhase=loc("wavePhase"),
            .interstellarPlanet=loc("interstellarPlanet"),
            .groundClearanceMetres=loc("groundClearanceMetres"), .patchEnabled=loc("patchEnabled"),
            .patchDrawing=loc("patchDrawing"), .velocityBeta=loc("velocityBeta"),
            .temperature=loc("temperature"), .craftDisk=loc("craftDisk"), .cameraLow=loc("cameraLow"),
            .detectorHigh=loc("detectorHigh"), .detectorLow=loc("detectorLow"),
            .stellarPackets=loc("stellarPackets"), .streamed=loc("streamed"),
            .stellarSeconds=loc("stellarSeconds"), .limitingMagnitude=loc("limitingMagnitude"),
            .telescopeStars=loc("telescopeStars"), .infraredStars=loc("infraredStars"),
        };
    }
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(lensProgram,name);};
        lensUniform={
            .rayPixelAngle=loc("rayPixelAngle"), .accretionCloudsEnabled=loc("accretionCloudsEnabled"),
            .accretionPlaneEnabled=loc("accretionPlaneEnabled"),
            .gargantuaAppearance=loc("gargantuaAppearance"),
            .inverseViewProjection=loc("inverseViewProjection"), .viewProjection=loc("viewProjection"),
            .inverseDiskOrientation=loc("inverseDiskOrientation"), .cameraPosition=loc("cameraPosition"),
            .observerBeta=loc("observerBeta"), .physicalObserverBeta=loc("physicalObserverBeta"),
            .physicalObserver=loc("physicalObserver"), .diskAxis=loc("diskAxis"),
            .horizonRadius=loc("horizonRadius"), .diskEmission=loc("diskEmission"),
            .diskTemperature=loc("diskTemperature"), .diskThickness=loc("diskThickness"),
            .quasarJet=loc("quasarJet"), .accretionModel=loc("accretionModel"),
            .hotFlowDiagnostic=loc("hotFlowDiagnostic"), .flowTime=loc("flowTime"),
            .blackHoleSpin=loc("blackHoleSpin"), .blackHoleCharge=loc("blackHoleCharge"),
            .rayStepBudget=loc("rayStepBudget"), .lensingDiagnostic=loc("lensingDiagnostic"),
            .captureRadius=loc("captureRadius"), .captureStopRadius=loc("captureStopRadius"),
            .diskRadii=loc("diskRadii"), .diskPhase=loc("diskPhase"), .plasmaTime=loc("plasmaTime"),
            .sourceScene=loc("sourceScene"), .sourceDepth=loc("sourceDepth"), .sky=loc("sky"),
        };
    }
    const auto upload = [](Mesh& mesh, const std::vector<glm::vec3>& vertices) {
        mesh.vertexCount = static_cast<int>(vertices.size());
        glGenVertexArrays(1, &mesh.vao);
        glGenBuffers(1, &mesh.buffer);
        glBindVertexArray(mesh.vao);
        glBindBuffer(GL_ARRAY_BUFFER, mesh.buffer);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec3), vertices.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
        glEnableVertexAttribArray(0);
    };
    sphere.Upload(PlanetTerrain::SphereVertices(64,96));
    const auto uploadCraft=[](Mesh& mesh,const std::vector<EnduranceModel::Vertex>& vertices){
        mesh.vertexCount=static_cast<int>(vertices.size());
        glGenVertexArrays(1,&mesh.vao);glGenBuffers(1,&mesh.buffer);
        glBindVertexArray(mesh.vao);glBindBuffer(GL_ARRAY_BUFFER,mesh.buffer);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(EnduranceModel::Vertex),vertices.data(),GL_STATIC_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(EnduranceModel::Vertex),nullptr);glEnableVertexAttribArray(0);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(EnduranceModel::Vertex),reinterpret_cast<void*>(offsetof(EnduranceModel::Vertex,color)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(6,3,GL_FLOAT,GL_FALSE,sizeof(EnduranceModel::Vertex),reinterpret_cast<void*>(offsetof(EnduranceModel::Vertex,roughnessVisibilityMetallic)));
        glEnableVertexAttribArray(6);
    };
    const auto fixture=[](std::vector<EnduranceModel::Vertex>& hull){
        return [&hull](glm::vec3 p,glm::vec3,glm::vec3 tint,PublicShipReader::Finish finish){
            const float exposure=finish.emission>0?-finish.emission:.93f;
            hull.push_back({p,tint,{finish.roughness,exposure,finish.metallic}});
        };
    };
    for(bool detailed:{true,false}){
        auto ring=EnduranceModel::Build(detailed);
        // Far hulls omit the raised hatch. Seat both fixtures on the remaining skin.
        auto deckReader=ShipReaders::EnduranceDeck(),entry=ShipReaders::EnduranceDeck(-1.f);
        if(!detailed)deckReader.center.z=entry.center.z=3.9f;
        PublicShipReader::Append(deckReader,detailed,fixture(ring));
        PublicShipReader::AppendHatch(entry,detailed,HatchDisplay::State::Enter,fixture(ring));
        uploadCraft(detailed?craftRing:craftRingFar,ring);
        auto geometry=RangerModel::Build(detailed);
        auto rangerReader=ShipReaders::Ranger();
        if(!detailed)rangerReader.center.z=-.71f;
        PublicShipReader::Append(rangerReader,detailed,fixture(geometry.hull));
        auto& meshes=detailed?rangerNear:rangerFar;
        uploadCraft(meshes.hull,geometry.hull);
        uploadCraft(meshes.glass,geometry.glass);
    }
    glGenVertexArrays(1, &photonPackets.vao);
    glGenBuffers(1, &photonPackets.buffer);
    glBindVertexArray(photonPackets.vao);
    glBindBuffer(GL_ARRAY_BUFFER, photonPackets.buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(PhotonPacket), nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(PhotonPacket), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(PhotonPacket),
        reinterpret_cast<void*>(offsetof(PhotonPacket, color)));
    glEnableVertexAttribArray(1);
    glGenVertexArrays(1, &craftTrail.vao);
    glGenBuffers(1, &craftTrail.buffer);
    glBindVertexArray(craftTrail.vao);
    glBindBuffer(GL_ARRAY_BUFFER, craftTrail.buffer);
    glBufferData(GL_ARRAY_BUFFER, 2048 * sizeof(glm::vec3), nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
    glEnableVertexAttribArray(0);
    glGenVertexArrays(1, &screenVao);
    glGenVertexArrays(1,&guides.vao);
    glGenBuffers(1,&guides.buffer);
    glBindVertexArray(guides.vao);
    glBindBuffer(GL_ARRAY_BUFFER,guides.buffer);
    glBufferData(GL_ARRAY_BUFFER,sizeof(glm::vec3),nullptr,GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(glm::vec3),nullptr);
    glEnableVertexAttribArray(0);
    StartupScreen::Report(StartupScreen::Stage::Catalog);
    catalogue.Generate();const auto& destinations=catalogue.Positions();const auto& order=catalogue.DrawOrder();
    StartupScreen::Report(StartupScreen::Stage::Stars);
    std::vector<glm::vec3> stars,residuals;stars.reserve(destinations.size()+1);residuals.reserve(destinations.size()+1);
    std::vector<glm::vec2> properties;properties.reserve(destinations.size()+1);
    starLuminosities.resize(destinations.size());starBatches.clear();starDrawValid=false;
    constexpr int batchSize=256;
    for(int first=0;first<static_cast<int>(order.size());first+=batchSize){
        const int count=std::min(batchSize,static_cast<int>(order.size())-first);
        glm::dvec3 low(std::numeric_limits<double>::max()),highBound(-std::numeric_limits<double>::max());float brightest=0;
        for(int k=first;k<first+count;++k){
            const int index=order[k];const auto& position=destinations[index];const glm::vec3 high(position);
            stars.push_back(high);residuals.push_back(glm::vec3(position-glm::dvec3(high)));
            double temperature,luminosity;
            if(index<Universe::LegacyStarCount){const auto metadata=StarSystem::DescribeStar(Universe::StarId(index),"");temperature=metadata.temperature;luminosity=metadata.luminositySolar;}
            else {const auto metadata=Universe::Properties(index);temperature=metadata.temperature;luminosity=metadata.luminositySolar;}
            properties.push_back({static_cast<float>(temperature),static_cast<float>(luminosity)});
            starLuminosities[index]=static_cast<float>(luminosity);brightest=std::max(brightest,static_cast<float>(luminosity));
            low=glm::min(low,position);highBound=glm::max(highBound,position);
        }
        starBatches.push_back({(low+highBound)*.5,glm::length(highBound-low)*.5,
                               std::sqrt(double(brightest)),first,count});
    }
    // The authored Solar preset shares the same far-point tier when left behind.
    stars.push_back(glm::vec3(0));residuals.push_back(glm::vec3(0));
    upload(backgroundStars,stars);
    glGenBuffers(1,&stellarResiduals);glBindBuffer(GL_ARRAY_BUFFER,stellarResiduals);
    glBufferData(GL_ARRAY_BUFFER,residuals.size()*sizeof(glm::vec3),residuals.data(),GL_STATIC_DRAW);
    glVertexAttribPointer(4,3,GL_FLOAT,GL_FALSE,sizeof(glm::vec3),nullptr);glEnableVertexAttribArray(4);
    properties.push_back({5772,1});
    glGenBuffers(1,&stellarProperties);glBindBuffer(GL_ARRAY_BUFFER,stellarProperties);
    glBufferData(GL_ARRAY_BUFFER,properties.size()*sizeof(glm::vec2),properties.data(),GL_STATIC_DRAW);
    glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(glm::vec2),nullptr);glEnableVertexAttribArray(2);
    glVertexAttribPointer(3,1,GL_FLOAT,GL_FALSE,sizeof(glm::vec2),reinterpret_cast<void*>(sizeof(float)));glEnableVertexAttribArray(3);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    ResetSpacecraft(0.0);
    if (!atmosphere.Initialize() || !stellarActivity.Initialize(program) || !gargantuaWormhole.Initialize()) {
        Release();
        return false;
    }
    StartupScreen::Report(StartupScreen::Stage::Galaxies);
    galaxies.Initialize();
    if(!milkyWay.Initialize(program)){Release();return false;}
    glGenTextures(1,&skyCube);
    StartupScreen::Report(StartupScreen::Stage::Sky);
    BuildSkyCube();
    return true;
}

void BlackHole::ResetSpacecraft(double seconds) {
    spacecraft=InterstellarWorlds::DepartureState(seconds);
    spacecraftTime = seconds;
    fuelSeconds = InterstellarWorlds::FuelSeconds;
    boosterFiring = false;
    lastThrustAxis={};
    lastThrustPower=1.;
    manualBoost = false;
    spacecraftCaptured = false;
    spacecraftProperTime=0;rangersDetached=false;rangerSeparationTime=0;rangerHistory.clear();
    spinHistory.clear();
    berths={};
    rangers=InterstellarWorlds::SeparateRangers(spacecraft);
    trailSampleTime = seconds;
    trail.assign(1, spacecraft.position);
    missionStart = seconds;
    flightHistory = {{seconds, spacecraft, false, false}};
}

void BlackHole::SetCentrifuge(bool enabled){
    if(enabled==CentrifugeEnabled())return;
    const auto motion=SpinAt(spacecraftProperTime);
    if(!spinHistory.empty() && spinHistory.back().properTime==spacecraftProperTime)
        spinHistory.pop_back();
    spinHistory.push_back({spacecraftProperTime,motion,enabled});
}

RingDrive::Motion BlackHole::SpinAt(double properTime) const {
    // A distant observer sees the command in effect when the light left
    // the ring. Preserve both phase and speed across mid-ramp reversals.
    const auto next=std::upper_bound(spinHistory.begin(),spinHistory.end(),properTime,
        [](double t,const SpinChange& change){return t<change.properTime;});
    if(next==spinHistory.begin())return {};
    const auto& start=*(next-1);
    const double fullSpeed=std::sqrt(double(RingDrive::earthG)/EnduranceModel::moduleRadiusMetres);
    return start.motion.After(properTime-start.properTime,start.enabled,fullSpeed);
}

void BlackHole::BoostSpacecraft() {
    if (!spacecraftCaptured && fuelSeconds > 0.0){
        boosterFiring = true;
        manualBoost=true;
    }
}

double BlackHole::SpacecraftEnergy() const {
    return InterstellarWorlds::SpecificEnergy(spacecraft);
}

const char* BlackHole::SpacecraftStatus() const {
    if (spacecraftCaptured)
        return "Captured";
    if (boosterFiring && fuelSeconds > 0.0)
        return lastThrustPower>0?"Boosting":"Manual thrust idle";
    if(InterstellarWorlds::SpecificEnergy(spacecraft)>0)
        return glm::dot(spacecraft.position,spacecraft.velocity)>0?"Unbound outbound / escaping":"Unbound flyby";
    if (fuelSeconds > 0.0)
        return "Inbound from Mann / Oberth burn armed";
    const double specificEnergy = 0.5 * glm::dot(spacecraft.velocity, spacecraft.velocity)
        - gravitationalParameter / glm::length(spacecraft.position);
    return specificEnergy > 0.0 ? "Escape trajectory" : "Bound orbit";
}

void BlackHole::Update(double seconds,glm::dvec3 thrustAxis,double manualPower) {
    if (seconds <= spacecraftTime || spacecraftCaptured)
        return;
    lastThrustAxis=thrustAxis;
    lastThrustPower=manualBoost?glm::clamp(manualPower,0.,1.):1.;
    while (spacecraftTime < seconds && !spacecraftCaptured) {
        const double radius = glm::length(spacecraft.position);
        if (radius <= horizonRadius * 1.05) {
            spacecraftCaptured = true;
            flightHistory.push_back({spacecraftTime, spacecraft, false, true,spacecraftProperTime});
            break;
        }
        const double fuelBefore=fuelSeconds;
        double proper=0;
        const double interval=InterstellarWorlds::AdvanceMission(spacecraft,fuelSeconds,boosterFiring,manualBoost,
            seconds-spacecraftTime,&proper,thrustAxis,lastThrustPower);
        spacecraftProperTime+=proper;
        if(rangersDetached){
            for(auto& ranger:rangers)OrbitalMechanics::AdvanceSchwarzschild(ranger,gravitationalParameter,Astronomy::lightSpeedAu,0,interval);
        }
        const bool burning=fuelBefore>fuelSeconds;
        spacecraftTime += interval;
        const bool separation=!rangersDetached && fuelBefore>0 && fuelSeconds==0;
        if(separation){
            const auto axis=glm::dmat3(TargetRotation(9,spacecraftTime))*glm::dvec3(1,0,0);
            const double lapse=std::sqrt(1-Astronomy::gargantuaHorizonAu/glm::length(spacecraft.position));
            for(int i=0;i<2;++i){
                rangers[i]=RangerAt(spacecraftTime,i);
                rangers[i].velocity+=axis*((i==0?-1:1)*3*lapse/Astronomy::metresPerAu);
            }
            rangersDetached=true;rangerSeparationTime=spacecraftTime;
            rangerHistory.push_back({spacecraftTime,rangers});
        }
        const double sampleInterval = std::max(1.0,std::min(std::max(0.02*timeScale,(spacecraftTime-missionStart)*.01),
            .02*std::sqrt(radius*radius*radius/gravitationalParameter)));
        if (spacecraftTime - flightHistory.back().time >= sampleInterval || burning || separation)
            flightHistory.push_back({spacecraftTime, spacecraft, boosterFiring && lastThrustPower>0, false,spacecraftProperTime});
        if(rangersDetached && spacecraftTime-rangerHistory.back().time>=sampleInterval)
            rangerHistory.push_back({spacecraftTime,rangers});
        if (spacecraftTime - trailSampleTime >= 0.04*timeScale) {
            if (trail.size() == 2048)
                trail.erase(trail.begin(), trail.begin() + 512);
            trail.push_back(spacecraft.position);
            trailSampleTime = spacecraftTime;
        }
    }
}

BlackHole::FlightSample BlackHole::FlightAt(double seconds) const {
    if(seconds<=spacecraftTime && seconds>=spacecraftTime-1.0) {
        const double dt=spacecraftTime-seconds;
        const bool burning=boosterFiring && lastThrustPower>0;
        const auto acceleration=OrbitalMechanics::SchwarzschildAcceleration(spacecraft,gravitationalParameter,
            Astronomy::lightSpeedAu,burning?boosterAcceleration*lastThrustPower:0,lastThrustAxis);
        return {seconds,{spacecraft.position-spacecraft.velocity*dt+.5*acceleration*dt*dt,
            spacecraft.velocity-acceleration*dt},burning,spacecraftCaptured,
            spacecraftProperTime-dt*OrbitalMechanics::SchwarzschildClockRate(spacecraft,horizonRadius,Astronomy::lightSpeedAu)};
    }
    if (seconds < missionStart) {
        const auto position=PlanetPosition(seconds,1);
        auto state=OrbitalMechanics::ParticleState{position+glm::normalize(position)*(bodies[1].radius+100000/Astronomy::metresPerAu),
            InterstellarWorlds::Orientation()*glm::dvec3(OrbitalMechanics::VelocityAtTime(bodies[1].orbit,gravitationalParameter,seconds))};
        return {seconds, state, false, false};
    }
    auto upper = std::lower_bound(flightHistory.begin(), flightHistory.end(), seconds,
        [](const FlightSample& sample, double time) { return sample.time < time; });
    if (upper == flightHistory.begin())
        return *upper;
    if (upper == flightHistory.end()) {
        const auto& lower = flightHistory.back();
        const double span = spacecraftTime - lower.time;
        const double fraction = span > 0.0 ? glm::clamp((seconds - lower.time) / span, 0.0, 1.0) : 0.0;
        return {seconds, {glm::mix(lower.state.position, spacecraft.position, fraction),
                          glm::mix(lower.state.velocity, spacecraft.velocity, fraction)},
                lower.firing, spacecraftCaptured,glm::mix(lower.properTime,spacecraftProperTime,fraction)};
    }
    const auto& lower = *(upper - 1);
    const double fraction = (seconds - lower.time) / (upper->time - lower.time);
    return {seconds, {glm::mix(lower.state.position, upper->state.position, fraction),
                      glm::mix(lower.state.velocity, upper->state.velocity, fraction)},
            lower.firing, lower.captured,glm::mix(lower.properTime,upper->properTime,fraction)};
}

BlackHole::FlightSample BlackHole::ObservedFlight(const glm::dvec3& camera, double seconds) const {
    // Solve t_observe = t_emit + travelDelay(t_emit) against the simulated history.
    double lower = missionStart - OrbitalMechanics::LightTravelDelay(
        flightHistory.front().state.position, glm::dvec3(camera), gravitationalParameter, horizonRadius) - 10.0;
    double upper = seconds;
    for (int iteration = 0; iteration < 56; ++iteration) {
        const double emission = 0.5 * (lower + upper);
        const auto sample = FlightAt(emission);
        const double arrival = emission + OrbitalMechanics::LightTravelDelay(
            sample.state.position, glm::dvec3(camera), gravitationalParameter, horizonRadius);
        if (arrival < seconds)
            lower = emission;
        else
            upper = emission;
    }
    return FlightAt(0.5 * (lower + upper));
}

OrbitalMechanics::ParticleState BlackHole::RangerAt(double seconds,int index) const {
    const auto& berth=berths[index];
    if(berth.controlled || !rangersDetached || seconds<rangerSeparationTime){
        const auto flight=FlightAt(seconds);
        const auto rotation=glm::dmat3(TargetRotation(9,seconds));
        const double sign=index==0?-1:1;
        const auto offset=rotation*(glm::dvec3(sign*EnduranceModel::moduleRadiusMetres,0,0)+berth.offset)/Astronomy::metresPerAu;
        const double rate=OrbitalMechanics::SchwarzschildClockRate(flight.state,horizonRadius,Astronomy::lightSpeedAu);
        const double spinRate=SpinAt(flight.properTime).speed*rate;
        return {flight.state.position+offset,flight.state.velocity+glm::cross(rotation*glm::dvec3(0,0,spinRate),offset)+
                rotation*berth.speed/Astronomy::metresPerAu};
    }
    if(seconds>=spacecraftTime-1){
        const auto& current=rangers[index];const double dt=spacecraftTime-seconds;
        const auto acceleration=OrbitalMechanics::SchwarzschildAcceleration(current,gravitationalParameter,Astronomy::lightSpeedAu);
        return {current.position-current.velocity*dt+.5*acceleration*dt*dt,current.velocity-acceleration*dt};
    }
    auto upper=std::lower_bound(rangerHistory.begin(),rangerHistory.end(),seconds,
        [](const RangerSample& sample,double time){return sample.time<time;});
    if(upper==rangerHistory.begin())return upper->state[index];
    const auto& lower=*(upper-1);
    const auto& next=upper==rangerHistory.end()?rangers[index]:upper->state[index];
    const double nextTime=upper==rangerHistory.end()?spacecraftTime:upper->time;
    const double t=glm::clamp((seconds-lower.time)/(nextTime-lower.time),0.0,1.0);
    return {glm::mix(lower.state[index].position,next.position,t),glm::mix(lower.state[index].velocity,next.velocity,t)};
}

OrbitalMechanics::ParticleState BlackHole::ObservedRanger(const glm::dvec3& camera,double seconds,int index) const {
    double lower=missionStart-OrbitalMechanics::LightTravelDelay(flightHistory.front().state.position,camera,gravitationalParameter,horizonRadius)-10,upper=seconds;
    for(int iteration=0;iteration<56;++iteration){
        const double t=.5*(lower+upper);
        const auto sample=RangerAt(t,index);
        if(t+OrbitalMechanics::LightTravelDelay(sample.position,camera,gravitationalParameter,horizonRadius)<seconds)lower=t;
        else upper=t;
    }
    return RangerAt(.5*(lower+upper),index);
}

double BlackHole::ObserverClockRate(const glm::dvec3& camera,double seconds,const glm::dvec3& velocity) const {
    double rate=OrbitalMechanics::SchwarzschildClockRate({camera,velocity},Astronomy::gargantuaHorizonAu,Astronomy::lightSpeedAu);
    if(Charge()!=0){
        const auto toDisk=glm::transpose(InterstellarWorlds::Orientation());
        rate=KerrSpacetime::CoordinateClockRate(toDisk*camera,toDisk*velocity/Astronomy::lightSpeedAu,horizonRadius,spin,Charge());
    }
    const double c2=Astronomy::lightSpeedAu*Astronomy::lightSpeedAu;
    double potential=0;
    if(glm::length(camera)>20000)return rate;
    for(int planet=0;planet<3;++planet){
        const double r=std::max(glm::length(camera-PlanetPosition(seconds,planet)),static_cast<double>(bodies[planet].radius));
        potential+=Astronomy::solarGravityAu*(InterstellarWorlds::Get(planet).massEarth/332946.0487)/r;
    }
    return rate*std::sqrt(std::max(0.0,1-2*potential/c2));
}

double BlackHole::SpacecraftLightAge(const glm::dvec3& camera, double seconds) const {
    return seconds - ObservedFlight(camera, seconds).time;
}

glm::dvec3 BlackHole::ObservedSpacecraftPosition(const glm::dvec3& camera,double seconds) const {
    return ObservedFlight(camera,seconds).state.position;
}

BlackHole::VehiclePose BlackHole::CockpitPose(int vehicle,double seconds) const {
    auto rotation=glm::dmat3(TargetRotation(9,seconds));
    if(vehicle==1){
        const auto flight=FlightAt(seconds);
        const auto seat=flight.state.position+rotation*glm::dvec3((EnduranceModel::moduleRadiusMetres-2.)/Astronomy::metresPerAu,0,0);
        rotation*=glm::dmat3(glm::rotate(glm::dmat4(1),-glm::half_pi<double>(),glm::dvec3(0,1,0)));
        return {seat,flight.state.velocity,rotation};
    }
    const auto state=RangerAt(seconds,glm::clamp(vehicle-2,0,1));
    if(rangersDetached && !berths[glm::clamp(vehicle-2,0,1)].controlled && seconds>=rangerSeparationTime)
        rotation=glm::dmat3(AttitudeAlong(glm::vec3(state.velocity)));
    const auto seat=state.position+rotation*glm::dvec3(RangerModel::pilot)/Astronomy::metresPerAu;
    // The cabin camera looks down -Z while AttitudeAlong maps +Z to velocity.
    rotation[0]=-rotation[0];
    rotation[2]=-rotation[2];
    return {seat,state.velocity,rotation};
}

glm::dvec3 BlackHole::PlanetPosition(double seconds, int planet) {
    return SampleBody(planet,seconds).center;
}

int BlackHole::NearestPlanet(const glm::dvec3& position, double seconds) {
    int nearest = 0;
    double distance = glm::length(position - PlanetPosition(seconds));
    for (int planet = 1; planet < 3; ++planet) {
        const double candidate = glm::length(position - PlanetPosition(seconds, planet));
        if (candidate < distance) {
            distance = candidate;
            nearest = planet;
        }
    }
    return nearest;
}

BlackHole::Target BlackHole::ResolveTarget(int id, double seconds) const {
    if(id==12)return {GargantuaWormholePosition(seconds),static_cast<float>(WormholePhysics::ThroatRadiusAu()),"Gargantua Wormhole"};
    if(GalacticCores::IsCore(id)){const auto core=GalacticCores::Get(id);return {core.position,static_cast<float>(core.RadiusAu()),core.name};}
    if (id == 0)
        return {glm::vec3(0), horizonRadius, "Black hole"};
    if (id >= 1 && id <= 8) {
        const auto& body = bodies[id - 1];
        const auto position=PlanetPosition(seconds,id-1);
        return {position, body.radius, body.surface == Planet
            ? InterstellarWorlds::Get(id-1).name : id==InterstellarWorlds::neutronStarId?"Panurge":"Orbiting star " + std::to_string(id - 3)};
    }
    if (id == 9)
        return {SpacecraftPosition(), static_cast<float>(RingDrive::outerRadius/Astronomy::metresPerAu), "Spacecraft"};
    const int star = Universe::StarIndex(id);
    if (star >= 0) {
        const auto name=Universe::StarName(star);
        const auto metadata=StarSystem::DescribeStar(id,name);
        return {catalogue.Position(star),static_cast<float>(metadata.radiusSolar*Astronomy::solarRadiusAu), name};
    }
    return {glm::vec3(0), horizonRadius, "Black hole"};
}

glm::mat3 BlackHole::TargetRotation(int id,double seconds) const {
    if(id==12)return glm::mat3(1);
    if (id>=1 && id<=3) return glm::mat3(PlanetRotation(seconds,id-1));
    if (id==9) {
        const auto flight=FlightAt(seconds);
        return glm::mat3(AttitudeAlong(glm::vec3(flight.state.position))
            *glm::rotate(glm::mat4(1),float(SpinAt(flight.properTime).angle),glm::vec3(0,0,1)));
    }
    if (id>=4) return glm::mat3(glm::rotate(glm::mat4(1),
        static_cast<float>(std::remainder(seconds*glm::two_pi<double>()/(25.38*Astronomy::secondsPerDay),glm::two_pi<double>())),glm::vec3(0,1,0)));
    return glm::mat3(1); // Schwarzschild's central object has no intrinsic spin.
}

int BlackHole::PickCatalogueStar(const glm::dvec3& origin,const glm::vec3& direction,double angularTolerance,int exclude) const {
    int selected=-1;
    double best=std::max(0.0,angularTolerance);
    const auto ray=glm::normalize(glm::dvec3(direction));
    const auto& destinations=catalogue.Positions();const auto& order=catalogue.DrawOrder();
    const auto consider=[&](int index){
        const bool sun=index<0;const int id=sun?-2:Universe::StarId(index);if(id==exclude)return;
        const auto offset=(sun?glm::dvec3(0):catalogue.Position(index))-origin;
        const double along=glm::dot(offset,ray),distance=glm::length(offset);
        if(along<=0 || distance<3)return;
        const double luminosity=sun?1:index<Universe::StarCount?starLuminosities[index]:Universe::Properties(index).luminositySolar;
        if(!StellarPhotometry::Visible(luminosity,distance,magnitudeLimit))return;
        const double separation=glm::length(offset-along*ray)/distance;
        if(separation<best){best=separation;selected=id;}
    };
    consider(-1);
    if(catalogue.GeneratedHidden())return selected;
    const double solarReach=StellarPhotometry::SolarVisibilityDistanceAu(magnitudeLimit);
    for(const auto& batch:starBatches){
        const auto delta=batch.center-origin;
        const double along=glm::dot(delta,ray),d2=glm::dot(delta,delta);
        if(along+batch.radius<=0 || !batch.InRange(d2,solarReach,1.))continue;
        const double limit=batch.radius+best*(std::sqrt(d2)+batch.radius);
        const auto lateral=delta-along*ray;
        if(glm::dot(lateral,lateral)>limit*limit)continue;
        for(int k=batch.first;k<batch.first+batch.count;++k)consider(order[k]);
    }
    for(const auto& star:catalogue.StreamStars())if(glm::length(star.position-origin)<star.radiusAu*.95)consider(star.index);
    return selected;
}

int BlackHole::PickTarget(const glm::dvec3& origin, const glm::vec3& direction, double seconds, double angularTolerance) const {
    int selected = -1;
    float bestScore = 1.0f;
    for (int id = 0; id <= 12; ++id) {
        if(id==10 || id==11)continue;
        const auto target = ResolveTarget(id, seconds);
        const auto offset = target.position - origin;
        const double distance = glm::length(offset);
        const double along = glm::dot(offset, glm::dvec3(direction));
        if (along <= 0.0 || distance < 1e-14)
            continue;
        const float separation = static_cast<float>(glm::length(offset - along * glm::dvec3(direction)) / distance);
        const float tolerance = static_cast<float>(std::max(angularTolerance,double(target.radius)/distance));
        const float score = separation / tolerance;
        if (score < bestScore) {
            bestScore = score;
            selected = id;
        }
    }
    return selected>=0?selected:PickCatalogueStar(origin,direction,angularTolerance);
}

void BlackHole::RenderCatalogueSelection(const glm::mat4& vp,const glm::dvec3& camera,int selected,double seconds) const {
    if(selected<10 || !guides.vao)return;
    const auto delta=ResolveTarget(selected,seconds).position-camera;
    if(glm::dot(delta,delta)>0.)DrawSelection(vp,glm::vec3(glm::normalize(delta)*10.0));
}

void BlackHole::DrawSelection(const glm::mat4& vp,glm::vec3 target)const{
    const auto clip=vp*glm::vec4(target,1);
    if(clip.w<=0)return;
    const float distance=glm::length(target);
    if(distance<=.00001f)return;
    const auto forward=target/distance;
    const auto reference=std::abs(forward.y)<.95f?glm::vec3(0,1,0):glm::vec3(1,0,0);
    const auto right=glm::normalize(glm::cross(forward,reference)),up=glm::cross(right,forward);
    std::array<glm::vec3,8> vertices;
    int n=0;
    for(auto axis:{right,up})for(int sign:{-1,1}){
        vertices[n++]=target+axis*(sign*distance*.005f);
        vertices[n++]=target+axis*(sign*distance*.014f);
    }
    glUseProgram(program);
    glUniformMatrix4fv(bodyUniform.viewProjection,1,GL_FALSE,glm::value_ptr(vp));
    const glm::mat4 identity(1);
    glUniformMatrix4fv(bodyUniform.model,1,GL_FALSE,glm::value_ptr(identity));
    glUniform1i(bodyUniform.surface,4);
    glUniform3f(bodyUniform.bodyColor,.15f,1,.65f);
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(guides.vao);glBindBuffer(GL_ARRAY_BUFFER,guides.buffer);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(glm::vec3),vertices.data(),GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES,0,static_cast<int>(vertices.size()));
    glBindVertexArray(0);glEnable(GL_DEPTH_TEST);
}

glm::mat4 BlackHole::PlanetRotation(double seconds,int planet) {
    return glm::mat4(glm::mat3(PlanetRotationDouble(seconds,planet)));
}

glm::dmat3 BlackHole::PlanetRotationDouble(double seconds,int planet) {
    if(planet==0){
        const auto& orbit=bodies[0].orbit;
        const double tilt=std::sin(orbit.inclination),node=orbit.ascendingNode;
        // A synchronous planet has a fixed pole given by its orbital plane.
        const auto up=InterstellarWorlds::Orientation()*glm::dvec3(tilt*std::sin(node),-tilt*std::cos(node),std::cos(orbit.inclination));
        const auto toward=glm::normalize(-PlanetPosition(seconds,0));
        return glm::dmat3(glm::normalize(glm::cross(up,toward)),up,toward);
    }
    const double day=(planet==1?30.0:28.0)*3600;
    return glm::dmat3(glm::rotate(glm::rotate(glm::dmat4(1),planet==1?.14:.4,glm::dvec3(1,0,0)),
        std::remainder(seconds/day,1.0)*glm::two_pi<double>(),glm::dvec3(0,1,0)));
}

double BlackHole::PlanetLandingRadius(const glm::dvec3& direction,int planet) {
    // Miller's landing frame stays at mean sea level while the ocean moves.
    const float elevation=planet==0?0:InterstellarWorlds::Elevation(glm::vec3(direction),planet,0);
    return bodies[planet].radius*(1.0+elevation)+Astronomy::observerClearanceAu;
}

float BlackHole::MarineMeteringWeight(const glm::dvec3& camera,double seconds) const {
    const double altitude=(glm::length(camera-PlanetPosition(seconds,0))-bodies[0].radius)*Astronomy::metresPerAu;
    return static_cast<float>(1.0-glm::smoothstep(15000.0,100000.0,altitude));
}

const PlanetWeather::State& BlackHole::MillerWeather(double seconds) const {
    const float wind=weatherEnabled?weatherWindScale:0,storm=weatherEnabled?weatherStormScale:0;
    if(miller.time!=seconds || miller.wind!=wind || miller.storm!=storm){
        miller={seconds,wind,storm,PlanetWeather::Make(PlanetWeather::Miller(),seconds,wind,storm,{auroraMode})};
        if(weatherEnabled && forecast.body==0)miller.state.forecast=forecast;
    }
    return miller.state;
}

PlanetAudio::Environment BlackHole::LocalAudio(const glm::dvec3& camera,double seconds,float waterDepth,
        const glm::vec3& listenerRight,const glm::vec3& listenerVelocity) const {
    using PlanetAudio::Terrain;
    constexpr Terrain terrain[]{Terrain::Ocean,Terrain::Ice,Terrain::Desert};
    for(int planet=0;planet<3;++planet){
        const auto centre=PlanetPosition(seconds,planet);
        const auto delta=camera-centre;
        const double distance=glm::length(delta);
        const float altitude=static_cast<float>((distance-bodies[planet].radius)*Astronomy::metresPerAu);
        if(distance<=0 || altitude>80000)continue;
        const auto rotation=PlanetRotationDouble(seconds,planet);
        const auto radial=delta/distance;
        const auto local=glm::transpose(rotation)*radial;
        const float height=planet==0?altitude:static_cast<float>((distance-PlanetLandingRadius(local,planet)
            +Astronomy::observerClearanceAu)*Astronomy::metresPerAu);
        PlanetWeather::State dryWeather{};
        if(planet!=0){
            PlanetWeather::Profile profile;
            profile.seed=4417+planet*271;
            profile.wind=planet==1?18.f:12.f;
            profile.temperature=planet==1?145.f:322.f;
            profile.radiusMetres=bodies[planet].radius*Astronomy::metresPerAu;
            profile.atmosphere=true;
            profile.waterCycle=false;
            dryWeather=PlanetWeather::Make(profile,seconds,weatherEnabled?weatherWindScale:0,0);
        }
        const float daylight=glm::smoothstep(-.15f,.23f,static_cast<float>(glm::dot(radial,glm::normalize(-centre))));
        return PlanetAudio::Sample(terrain[planet],planet==0?MillerWeather(seconds):dryWeather,rotation,radial,altitude,height,
            planet==0?waterDepth:0.f,planet==0?1.f:0.f,daylight,listenerRight,seconds,listenerVelocity);
    }
    return {};
}

double BlackHole::PlanetSurfaceRadius(const glm::vec3& worldDirection, double seconds, int planet) const {
    const auto direction=glm::vec3(glm::transpose(PlanetRotationDouble(seconds,planet))*glm::dvec3(worldDirection));
    const float phase = static_cast<float>(std::remainder(seconds, glm::two_pi<double>()));
    if(planet==0){const auto& weather=MillerWeather(seconds);
        return bodies[planet].radius*(1.0+PlanetWeather::WaveHeight(weather,glm::dvec3(direction)*static_cast<double>(weather.parameters.w),direction)/weather.parameters.w);}
    return bodies[planet].radius*(1.0+InterstellarWorlds::Elevation(direction,planet,phase));
}

void BlackHole::Render(const glm::mat4& viewProjection, const glm::dvec3& cameraPosition, double seconds,
                      const glm::vec3& observerVelocity, bool trajectories, int selected,int interiorVehicle,
                      const glm::vec3& physicalObserverBeta,bool physicalObserver,bool captureDiskForeground,
                      float depthBelowMiller,unsigned reflectionSky,bool captureReflectionSky,const Astronaut* player,
                      const std::function<void()>& drawCabin,std::array<glm::dvec3,3>* craftOffsets) const {
    // Keep HUD contacts aligned with the actual light-delayed models.
    if(craftOffsets)*craftOffsets={};
    atmosphere.ResetDiskForeground();
    if(!skyRefreshDeferred && (skyCubeDirty || glm::length(skyCubeOrigin)>1))BuildSkyCube();
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    const glm::mat4 identity(1.0f);
    const glm::vec3 cameraFloat(cameraPosition);
    const auto diskTilt = DiskOrientation();
    const float diskPhase = static_cast<float>(std::remainder(
        OrbitalMechanics::MeanMotion(gravitationalParameter, outerDiskRadius) * seconds,
        glm::two_pi<double>()));
    auto observerBeta = observerVelocity / static_cast<float>(std::sqrt(2.0 * gravitationalParameter / horizonRadius));
    if (glm::length(observerBeta) > 0.99f)
        observerBeta = glm::normalize(observerBeta) * 0.99f;

    glUseProgram(program);
    glUniform1i(bodyUniform.oceanWorld, true);
    const float seabedElevation=depthBelowMiller>0
        ?static_cast<float>(-MillerOceanDepthMetres/(bodies[0].radius*Astronomy::metresPerAu)):0;
    glUniform1f(bodyUniform.millerSeabedElevation,seabedElevation);
    glUniform1i(bodyUniform.physicalObserver, physicalObserver);
    glUniform1f(bodyUniform.seaLevel, 0.035f);
    glUniform1f(bodyUniform.terrainRelief, 0.1f);
    glUniform1f(bodyUniform.waterWaveHeight, 0.0015f);
    glUniform3fv(bodyUniform.observerBeta, 1, glm::value_ptr(observerBeta));
    glUniform1f(bodyUniform.terrainSeed, static_cast<float>(terrainSeed));
    glUniform3fv(bodyUniform.cameraPosition, 1, glm::value_ptr(cameraFloat));
    glUniform1f(bodyUniform.horizonRadius, horizonRadius);
    const auto diskAxis = glm::vec3(diskTilt * glm::vec4(0.0f, 0.0f, 1.0f, 0.0f));
    glUniform1f(bodyUniform.wavePhase, static_cast<float>(std::remainder(seconds, glm::two_pi<double>())));
    glUniformMatrix4fv(bodyUniform.viewProjection, 1, GL_FALSE, glm::value_ptr(viewProjection));
    const int modelLocation = bodyUniform.model;
    const int surfaceLocation = bodyUniform.surface;
    const int colorLocation = bodyUniform.bodyColor;

    RenderBackground(viewProjection,cameraPosition,false,0,glm::dvec3(0),true,captureReflectionSky?2.f:7.f,1.f,false);

#ifdef RENDER_ENGINE_DX12
    bool rayScene=false;
    if(!captureReflectionSky && NativeDX12::HardwareRaysEnabled()){
        glm::vec4 raySky(0);
        float closest=80000.f;
        if(atmospheresEnabled)for(int p=0;p<3;++p){
            const auto offset=cameraPosition-PlanetPosition(seconds,p);
            const double distance=glm::length(offset);
            const float height=static_cast<float>((distance-bodies[p].radius)*Astronomy::metresPerAu);
            if(height>=closest || distance<=0)continue;
            closest=height;
            raySky=glm::vec4(glm::vec3(offset/distance),1.f-glm::smoothstep(10000.f,80000.f,height));
        }
        const auto millerOffset=cameraPosition-PlanetPosition(seconds);
        const double millerAltitude=(glm::length(millerOffset)-bodies[0].radius)*Astronomy::metresPerAu;
        if(depthBelowMiller>0)raySky=glm::vec4(glm::vec3(glm::normalize(millerOffset)),raySky.w);
        auto rayLight=glm::normalize(-cameraFloat);
#ifdef RENDER_SANDBOX
        rayLight=Astronaut::PreviewFrame::Key(rayLight);
#endif
        rayScene=NativeDX12::BeginRayScene({viewProjection,glm::vec3(0),rayLight,
            125000.f,true,depthBelowMiller,true,true,raySky,atmospheresEnabled && millerAltitude<125000.0});
    }
#endif
    glUseProgram(program);
    const auto& weather=MillerWeather(seconds);
    const auto drawSphere = [&](const glm::dvec3& center, float radius, Surface surface, const glm::vec3& color, int seed, float temperature) {
        if(captureReflectionSky){
            const double distance=glm::length(center-cameraPosition);
            if(surface==Planet && distance-radius<125000.0/Astronomy::metresPerAu)return;
            const auto clip=viewProjection*glm::vec4(center-cameraPosition,1);
            const float guard=radius*1.5f;
            if(clip.w+guard<std::max(std::abs(clip.x),std::abs(clip.y)))return;
        }
        const bool blend=glIsEnabled(GL_BLEND);glDisable(GL_BLEND);
        auto model = glm::translate(identity, glm::vec3(center-cameraPosition));
        if (surface == Planet)
            model *= PlanetRotation(seconds,seed-1);
        else if (surface == Star)
            model *= glm::mat4(TargetRotation(seed,seconds));
        model = glm::scale(model, glm::vec3(radius));
        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(model));
        glUniform1i(surfaceLocation, surface);
        glUniform3fv(colorLocation, 1, glm::value_ptr(color));
        if(surface==Star){
            stellarActivity.RenderCorona(viewProjection,model,temperature,seed);
            stellarActivity.BindSurface(seed,seconds);
        }
        const int planet=seed-1;
        weatherUniforms.Upload(surface==Planet && planet==0?weather:PlanetWeather::State{});
        glUniform1i(bodyUniform.interstellarPlanet,glm::clamp(planet,0,2));
        glUniform1i(bodyUniform.oceanWorld,planet==0);
        double groundClearance=20000.0;
        if(surface==Planet)
            groundClearance=(glm::length(cameraPosition-center)-
                PlanetSurfaceRadius(glm::normalize(glm::vec3(cameraPosition-center)),seconds,planet))*Astronomy::metresPerAu;
        const bool patch=groundClearance<20000.0;
        Astronaut::BindShadows(suitShadowUniforms,patch?player:nullptr,atmosphere.shadowQuality);
        glUniform1f(bodyUniform.groundClearanceMetres,static_cast<float>(std::max(0.0,groundClearance)));
        glUniform1i(bodyUniform.patchEnabled,patch);
        glUniform1i(bodyUniform.patchDrawing,false);
        int cavityCount=0;
        if(patch) {
            const auto rotation=PlanetRotationDouble(seconds,planet);
            const auto direction=glm::normalize(glm::transpose(rotation)*(cameraPosition-center));
            const double metres=radius*Astronomy::metresPerAu;
            const bool rebuild=waterPatch.Empty() || waterPatchRadiusMetres!=metres;
            waterGrid.Track(direction,metres,rebuild);
            if(rebuild) {
                waterPatchRadiusMetres=metres;
                waterPatch.Upload(PlanetTerrain::SurfaceLodVertices(metres));
            }
            const auto waterPatchDirection=waterGrid.anchor;
            const float elevation=planet==0?(depthBelowMiller>0?seabedElevation:
                static_cast<float>(PlanetWeather::WaveHeight(weather,waterPatchDirection*metres,glm::vec3(waterPatchDirection))/metres)):
                InterstellarWorlds::Elevation(glm::vec3(waterPatchDirection),planet,static_cast<float>(std::remainder(seconds,glm::two_pi<double>())));
            cavityCount=patchUniforms.Upload(waterGrid,rotation,center-cameraPosition,metres,elevation,
                EarthExcavation::Local({0,planet}));
        }
#ifdef RENDER_ENGINE_DX12
        const bool rayPlanet=rayScene && surface==Planet && groundClearance<125000.0;
        // Miller is entirely ocean. Its wave mesh is a receiver but does not
        // supply opaque mirror hits on neighboring wave facets.
        const NativeDX12::RayMaterial raySurface{NativeDX12::RayKind::Surface,
            NativeDX12::RaySpace::RelativeAu,color,0.f,planet!=0,planet==0 && depthBelowMiller<=0,
            planet==1?.19f:planet==0?0.f:.012f,
            planet==0?(depthBelowMiller>0?.84f:.27f):planet==1?.68f:.88f,0.f};
        if(rayPlanet && !patch)NativeDX12::SetRayMaterial(raySurface);
#endif
        sphere.Draw();
#ifdef RENDER_ENGINE_DX12
        if(rayPlanet && !patch)NativeDX12::SetRayMaterial({});
#endif
        if(patch) {
            glUniform1i(bodyUniform.patchDrawing,true);
#ifdef RENDER_ENGINE_DX12
            if(rayPlanet)NativeDX12::SetRayMaterial(raySurface);
#endif
            waterPatch.Draw();
#ifdef RENDER_ENGINE_DX12
            if(rayScene && planet==0 && depthBelowMiller<=0){
                glUniform1f(bodyUniform.millerSeabedElevation,
                    static_cast<float>(-MillerOceanDepthMetres/(radius*Astronomy::metresPerAu)));
                NativeDX12::SetRayMaterial({NativeDX12::RayKind::Bottom,NativeDX12::RaySpace::RelativeAu,
                    {.15f,.24f,.23f},0,true,false,0.f,.84f,0.f},true);
                waterPatch.Draw();
                glUniform1f(bodyUniform.millerSeabedElevation,seabedElevation);
            }
            if(rayScene)NativeDX12::SetRayMaterial({});
#endif
            patchUniforms.DrawInteriors(caveMesh,cavityCount);
        }
        glUniform1i(bodyUniform.patchEnabled,false);
        glUniform1i(bodyUniform.patchDrawing,false);
        if(surface==Star)stellarActivity.Render(viewProjection,model,temperature,seed,seconds);
        if(blend)glEnable(GL_BLEND);
    };
    const auto lightSpeed=static_cast<float>(std::sqrt(2.0 * gravitationalParameter / horizonRadius));
    for (int bodyIndex=0;bodyIndex<int(std::size(bodies));++bodyIndex) {
        const auto& body=bodies[bodyIndex];
        const auto& sample=SampleBody(bodyIndex,seconds);
        glUniform1f(bodyUniform.terrainSeed, static_cast<float>((terrainSeed + bodyIndex * 137) % 10000));
        const auto beta=sample.velocity/lightSpeed;
        glUniform3fv(bodyUniform.velocityBeta, 1, glm::value_ptr(beta));
        glUniform1f(bodyUniform.temperature, body.temperature);
        glUniform1f(bodyUniform.waterWaveHeight,static_cast<float>(2.0/Astronomy::metresPerAu/body.radius));
        drawSphere(sample.center,body.radius,body.surface,body.color,bodyIndex+1,body.temperature);
    }
    glUniform3f(bodyUniform.velocityBeta, 0, 0, 0);
    for (int id : catalogue.Nearby(cameraPosition)) {
            const int star=Universe::StarIndex(id);
            const auto metadata=StarSystem::DescribeStar(id,"");
            glUniform1f(bodyUniform.temperature,static_cast<float>(metadata.temperature));
            drawSphere(catalogue.Position(star),static_cast<float>(metadata.radiusSolar*Astronomy::solarRadiusAu), Star, glm::vec3(1),id,static_cast<float>(metadata.temperature));
    }
    if(!captureReflectionSky){
    // Nearby crew and the deck must share a single rotating reference frame.
    const auto observed = glm::distance(cameraPosition,spacecraft.position)*Astronomy::metresPerAu<60.
        ? FlightAt(seconds) : ObservedFlight(cameraPosition,seconds);
    glUniform2f(bodyUniform.craftDisk,DiskAppearance().y,diskBrightness);
    const float focalScale=glm::length(glm::vec3(viewProjection[0][1],viewProjection[1][1],viewProjection[2][1]));
    const auto ringFrame=AttitudeAlong(glm::vec3(observed.state.position))*
        glm::rotate(identity,float(SpinAt(observed.properTime).angle),glm::vec3(0,0,1));
    if (!observed.captured) {
        glUniform1i(surfaceLocation, 4);
        glUniform3f(colorLocation, 0.22f, 0.65f, 0.82f);
        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(identity));
        glBindVertexArray(craftTrail.vao);
        std::vector<glm::vec3> relativeTrail;
        for(const auto& point:trail)relativeTrail.push_back(glm::vec3(point-cameraPosition));
        glBindBuffer(GL_ARRAY_BUFFER,craftTrail.buffer);
        glBufferData(GL_ARRAY_BUFFER,relativeTrail.size()*sizeof(glm::vec3),relativeTrail.data(),GL_DYNAMIC_DRAW);
        if (trajectories) glDrawArrays(GL_LINE_STRIP, 0, static_cast<int>(trail.size()));

        if(interiorVehicle!=1){
        // Attitude guidance keeps the ring axis radial while the engine thrusts prograde.
        if(craftOffsets)(*craftOffsets)[0]=observed.state.position-cameraPosition;
        auto craftModel = glm::translate(identity,glm::vec3(observed.state.position-cameraPosition))*ringFrame;
        craftModel=glm::scale(craftModel,glm::vec3(1.0f/static_cast<float>(Astronomy::metresPerAu)));
        glUniform1i(surfaceLocation, 9);
        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(craftModel));
        glUniform3f(colorLocation, 0.75f, 0.80f, 0.84f);
        // Keep the detailed mesh when zoomed in. Both passes use the same LOD.
        const double rangeMetres=glm::length(observed.state.position-cameraPosition)*Astronomy::metresPerAu;
        const auto& ring=rangeMetres<EnduranceModel::planScale*glm::max(80.f,360.f*focalScale)?craftRing:craftRingFar;
        glBindVertexArray(ring.vao);
#ifdef RENDER_ENGINE_DX12
        const bool rayCraft=rayScene && rangeMetres<125000;
        if(rayCraft && rangeMetres<800.)
            NativeDX12::ShipEmitters{glm::vec3((observed.state.position-cameraPosition)*Astronomy::metresPerAu),
                                     glm::mat3(ringFrame)}.endurance();
        // The ray proxy covers the entire ring. Keep area-weighted values from
        // the detailed station for both LODs so reflected finishes stay stable.
        if(rayCraft)NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeAu,
            {.52f,.54f,.53f},.32f,true,false,0.f,.58f,.36f});
#endif
        glDisable(GL_BLEND);
        glDrawArrays(GL_TRIANGLES, 0, ring.vertexCount);
        glEnable(GL_BLEND);
#ifdef RENDER_ENGINE_DX12
        if(rayCraft)NativeDX12::SetRayMaterial({});
#endif
        if (observed.firing) {
            glUniform1i(surfaceLocation, 6);
            const auto direction = glm::normalize(glm::vec3(observed.state.velocity));
            auto exhaust = glm::translate(identity, glm::vec3(observed.state.position-cameraPosition) - 0.075f*craftScale * direction)
                * AttitudeAlong(direction);
            exhaust = glm::scale(exhaust, glm::vec3(0.018f, 0.018f, 0.075f)*craftScale);
            glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(exhaust));
            glUniform3f(colorLocation, 0.25f, 0.65f, 1.0f);
            sphere.Draw();
        }
    }
    }
    const bool detached=rangersDetached && observed.time>=rangerSeparationTime;
    glDisable(GL_BLEND);
    for(int ranger=0;ranger<2;++ranger){
        if(interiorVehicle==ranger+2)continue;
        // The +X berth sits two metres from the Endurance cockpit.
        // Hide its exterior with the ring while the Ranger is docked.
        const auto& berth=berths[ranger];
        const bool coasting=detached && !berth.controlled;
        if(interiorVehicle==1 && !coasting && berth.offset.z<2. && ranger==1)continue;
        // Use one emission time and one frame for the whole docked assembly.
        // Independent light-time solutions can visibly pull a berth apart.
        auto frame=ringFrame;
        auto relative=observed.state.position-cameraPosition;
        if(coasting){
            const auto state=ObservedRanger(cameraPosition,seconds,ranger);
            relative=state.position-cameraPosition;
            frame=AttitudeAlong(glm::vec3(state.velocity));
            if(craftOffsets)(*craftOffsets)[ranger+1]=relative;
        }else{
            const double dock=(ranger==0?-1.:1.)*EnduranceModel::moduleRadiusMetres;
            relative+=glm::dmat3(frame)*(glm::dvec3(dock,0,0)+berth.offset)/Astronomy::metresPerAu;
            if(berth.controlled && craftOffsets)(*craftOffsets)[ranger+1]=relative;
        }
        const double range=glm::length(relative)*Astronomy::metresPerAu;
        const auto& meshes=range<glm::max(25.f,105.f*focalScale)?rangerNear:rangerFar;
        auto model=glm::translate(identity,glm::vec3(relative))*frame;
        model=glm::scale(model,glm::vec3(1.0f/static_cast<float>(Astronomy::metresPerAu)));
        glUniform1i(surfaceLocation,5);
        glUniformMatrix4fv(modelLocation,1,GL_FALSE,glm::value_ptr(model));
#ifdef RENDER_ENGINE_DX12
        const bool rayRanger=rayScene && range<125000;
        if(rayRanger && range<800.)
            NativeDX12::ShipEmitters{glm::vec3(relative*Astronomy::metresPerAu),glm::mat3(frame)}.ranger();
        if(rayRanger)NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeAu,
            {.48f,.51f,.52f},.25f,true,false,0.f,.54f,.18f});
#endif
        glBindVertexArray(meshes.hull.vao);
        glDrawArrays(GL_TRIANGLES,0,meshes.hull.vertexCount);
#ifdef RENDER_ENGINE_DX12
        if(rayRanger)NativeDX12::SetRayMaterial({NativeDX12::RayKind::Glass,NativeDX12::RaySpace::RelativeAu,
            {.027f,.10f,.155f},.04f,true,false,0.f,.095f,0.f});
#endif
        glBindVertexArray(meshes.glass.vao);
        glDrawArrays(GL_TRIANGLES,0,meshes.glass.vertexCount);
#ifdef RENDER_ENGINE_DX12
        if(rayRanger)NativeDX12::SetRayMaterial({});
#endif
    }
    glEnable(GL_BLEND);
    }
    glBindVertexArray(0);
    if (trajectories && guides.vao) {
        if(orbitGuides.empty()) {
            orbitGuides.resize(std::size(bodies));
            for(size_t body=0;body<std::size(bodies);++body) {
                const double period=glm::two_pi<double>()/OrbitalMechanics::MeanMotion(gravitationalParameter,bodies[body].orbit.semiMajorAxis);
                for(int point=0;point<=256;++point)orbitGuides[body].push_back(glm::dmat3(diskTilt)*OrbitalMechanics::PositionAtTimeDouble(bodies[body].orbit,gravitationalParameter,period*point/256));
            }
        }
        glUseProgram(program);
        glUniform1i(surfaceLocation,4);
        glUniformMatrix4fv(modelLocation,1,GL_FALSE,glm::value_ptr(identity));
        glUniform3f(colorLocation,.06f,.18f,.26f);
        glBindVertexArray(guides.vao);
        glBindBuffer(GL_ARRAY_BUFFER,guides.buffer);
        for (const auto& orbit:orbitGuides) {
            std::vector<glm::vec3> vertices;
            for(const auto& point:orbit)vertices.push_back(glm::vec3(point-cameraPosition));
            glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(glm::vec3),vertices.data(),GL_DYNAMIC_DRAW);
            glDrawArrays(GL_LINE_STRIP,0,static_cast<int>(vertices.size()));
        }
        glBindVertexArray(0);
    }
    std::array<bool,3> foregroundAtmosphere{};
    const glm::vec2 diskRadiance(GargantuaDiskOuterRadius(),diskBrightness*3.5f);
    const double foregroundEnd=std::max(1000000.0/Astronomy::metresPerAu,
        glm::length(cameraPosition)-3.0*horizonRadius);
    for (int planet = 0; atmospheresEnabled && planet < 3; ++planet){
        if(planet==0 && depthBelowMiller>0)continue;
        const auto center=PlanetPosition(seconds,planet)-cameraPosition;
        const double shellRadius=static_cast<double>(bodies[planet].radius)*1.025;
        const double distance=glm::length(center);
        // Use the same foreground distance as the lens-depth guard, including
        // the entire shell. Protect foreground air from orbit, not just while
        // the camera is inside it. Atmospheres behind the lens remain lensed.
        foregroundAtmosphere[planet]=distance<=shellRadius || distance+shellRadius<foregroundEnd;
        if(!foregroundAtmosphere[planet]){
            atmosphere.Render(viewProjection,glm::dvec3(0),center,bodies[planet].radius,true,-cameraFloat,
                planet==0 && weatherEnabled && weatherCloudsEnabled,seconds,glm::dmat3(PlanetRotation(seconds,planet)),false,1,&weather,
                planet==0?diskRadiance:glm::vec2(0),false,true,0,captureReflectionSky,
                planet==0?Atmosphere::Scattering::Standard:Atmosphere::Scattering::RuggedGround);
        }
    }
    if (photonView && !captureReflectionSky) {
        packetCache.clear();
        packetCache.reserve(100);
        const auto appendStream = [&](const glm::dvec3& emitter, const glm::vec3& color, bool historical) {
            const double delay = glm::max(0.001, OrbitalMechanics::LightTravelDelay(
                glm::dvec3(emitter), glm::dvec3(photonDetector), gravitationalParameter, horizonRadius));
            for (int packet = 0; packet < 4; ++packet) {
                const double progress = std::fmod(seconds / delay + packet / 4.0, 1.0);
                const auto source = historical ? FlightAt(seconds - progress * delay).state.position : emitter;
                packetCache.push_back({glm::vec3(glm::mix(source, photonDetector, progress)-cameraPosition), color});
            }
        };
        for (int point = 0; point < 8; ++point) {
            const float angle = glm::two_pi<float>() * point / 8.0f;
            appendStream(glm::vec3(DiskOrientation() * glm::vec4(
                GargantuaDiskOuterRadius() * std::cos(angle), GargantuaDiskOuterRadius() * std::sin(angle), 0, 1)),
                glm::vec3(1.0f, 0.7f, 0.2f), false);
        }
        for (int id = 1; id <= 8; ++id)
            appendStream(ResolveTarget(id, seconds).position,
                id <= 3 ? glm::vec3(0.2f, 0.65f, 1.0f) : glm::vec3(1.0f, 0.9f, 0.65f), false);
        appendStream(glm::vec3(spacecraft.position), glm::vec3(0.2f, 0.9f, 1.0f), true);
        RenderBackground(viewProjection,cameraPosition,true,seconds,photonDetector,true,7.f,1.f,false);
        if(!catalogue.GeneratedHidden())for (const auto& group : GalaxyBackground::Groups())
            appendStream(group.center, glm::vec3(0.7f, 0.55f, 1.0f), false);
        packetCache.push_back({glm::vec3(photonDetector-cameraPosition), glm::vec3(0.4f, 1.0f, 0.5f)});
        glUseProgram(program);
        glUniform1i(surfaceLocation, 8);
        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(identity));
        glBindVertexArray(photonPackets.vao);
        glBindBuffer(GL_ARRAY_BUFFER, photonPackets.buffer);
        glBufferData(GL_ARRAY_BUFFER, packetCache.size() * sizeof(PhotonPacket), packetCache.data(), GL_DYNAMIC_DRAW);
        glPointSize(3.0f);
        glDrawArrays(GL_POINTS, 0, static_cast<int>(packetCache.size() - 1));
        glPointSize(9.0f);
        glDrawArrays(GL_POINTS, static_cast<int>(packetCache.size() - 1), 1);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
    RenderLensing(viewProjection,cameraPosition,seconds,observerBeta,physicalObserverBeta,physicalObserver,-1,captureReflectionSky);
    ExplorerExhaust::View foregroundExhaust;
    if(player && !captureReflectionSky){
        glm::vec4 waterPlane(0);
        const auto offset=cameraPosition-PlanetPosition(seconds);
        const double range=glm::length(offset);
        if(range>0. && (range-bodies[0].radius)*Astronomy::metresPerAu<180.){
            const glm::vec3 radial(offset/range);
            const float depth=depthBelowMiller>0?depthBelowMiller:
                float((PlanetSurfaceRadius(radial,seconds)-range)*Astronomy::metresPerAu);
            waterPlane=glm::vec4(radial,depth);
        }
        player->Draw(viewProjection,glm::normalize(-cameraFloat),-1.,&foregroundExhaust,waterPlane);
    }
    if(interiorVehicle && !captureReflectionSky && drawCabin)drawCabin();
#ifdef RENDER_ENGINE_DX12
    if(rayScene)NativeDX12::ResolveRayScene(reflectionSky);
#endif
    for(int planet=0;atmospheresEnabled && planet<3;++planet){
        const auto center=PlanetPosition(seconds,planet)-cameraPosition;
        if(foregroundAtmosphere[planet])
            atmosphere.Render(viewProjection,glm::dvec3(0),center,bodies[planet].radius,true,-cameraFloat,
                planet==0 && weatherEnabled && weatherCloudsEnabled,seconds,glm::dmat3(PlanetRotation(seconds,planet)),
                !captureReflectionSky && planet==0 && oceanReflectionsEnabled,.65f,&weather,
                planet==0?diskRadiance:glm::vec2(0),captureDiskForeground,true,0,captureReflectionSky,
                planet==0?Atmosphere::Scattering::Standard:Atmosphere::Scattering::RuggedGround,
                static_cast<float>(9.80665*InterstellarWorlds::Get(planet).massEarth/
                    std::pow(InterstellarWorlds::Get(planet).radiusEarth,2)));
    }
    if(!captureReflectionSky)
        gargantuaWormhole.Render(viewProjection,GargantuaWormholePosition(seconds)-cameraPosition,
            WormholePhysics::ThroatRadiusAu(),solarWormholeSky,wormholeSkyCache.Texture(),true);
    if(player && !captureReflectionSky)player->DrawForegroundExhaust(foregroundExhaust);
    if(selected>=0 && guides.vao)
        DrawSelection(viewProjection,glm::vec3(ResolveTarget(selected,seconds).position-cameraPosition));
    if(depthBelowMiller>0){
        const auto center=PlanetPosition(seconds)-cameraPosition;
        atmosphere.Render(viewProjection,glm::dvec3(0),center,bodies[0].radius,true,-cameraFloat,
            false,seconds,glm::dmat3(PlanetRotation(seconds)),false,1,&weather,glm::vec2(0),false,true,depthBelowMiller);
    }
}

#ifdef RENDER_ENGINE_DX12
bool BlackHole::HasLocalReflectionReceivers(const glm::dvec3& camera,double seconds) const {
    constexpr double range=125000.0/Astronomy::metresPerAu;
    for(int planet=0;planet<3;++planet){
        if(glm::length(camera-PlanetPosition(seconds,planet))-bodies[planet].radius<range)return true;
    }
    const auto craft=ObservedFlight(camera,seconds);
    if(!craft.captured && glm::length(craft.state.position-camera)<range)return true;
    for(int ranger=0;ranger<2;++ranger){
        if(glm::length(ObservedRanger(camera,seconds,ranger).position-camera)<range)return true;
    }
    return false;
}
#endif

void BlackHole::UploadStream(const glm::dvec3& camera) const {
    catalogue.UpdateStream(camera,magnitudeLimit);
    if(uploadedStreamRevision==catalogue.StreamRevision())return;
    struct Point {glm::vec3 high,low;float temperature,luminosity,radius;};
    std::vector<Point> points;points.reserve(catalogue.StreamStars().size());
    for(const auto& star:catalogue.StreamStars()){
        const glm::vec3 high(star.position);
        points.push_back({high,glm::vec3(star.position-glm::dvec3(high)),star.temperature,star.luminosity,star.radiusAu});
    }
    if(!streamedStars.vao){glGenVertexArrays(1,&streamedStars.vao);glGenBuffers(1,&streamedStars.buffer);}
    glBindVertexArray(streamedStars.vao);glBindBuffer(GL_ARRAY_BUFFER,streamedStars.buffer);
    glBufferData(GL_ARRAY_BUFFER,std::max<size_t>(1,points.size())*sizeof(Point),points.empty()?nullptr:points.data(),GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Point),reinterpret_cast<void*>(offsetof(Point,high)));glEnableVertexAttribArray(0);
    glVertexAttribPointer(4,3,GL_FLOAT,GL_FALSE,sizeof(Point),reinterpret_cast<void*>(offsetof(Point,low)));glEnableVertexAttribArray(4);
    glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(Point),reinterpret_cast<void*>(offsetof(Point,temperature)));glEnableVertexAttribArray(2);
    glVertexAttribPointer(3,1,GL_FLOAT,GL_FALSE,sizeof(Point),reinterpret_cast<void*>(offsetof(Point,luminosity)));glEnableVertexAttribArray(3);
    glVertexAttribPointer(5,1,GL_FLOAT,GL_FALSE,sizeof(Point),reinterpret_cast<void*>(offsetof(Point,radius)));glEnableVertexAttribArray(5);
    streamedStars.vertexCount=static_cast<int>(points.size());uploadedStreamRevision=catalogue.StreamRevision();
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
}

void BlackHole::UpdateStarDrawRanges(const glm::mat4& vp,const glm::dvec3& camera,bool photons,bool guarded) const {
    if(catalogue.GeneratedHidden()){
        starDrawRanges.clear();
        starDrawValid=false;
        return;
    }
    // Planetary motion changes both the camera and its co-rotating view every
    // frame. Keep the original anchor until a rebuild so small changes cannot
    // accumulate outside the padding used to select the submitted batches.
    constexpr double travelAu=1.,normalChange=.0005;
    const bool matching=starDrawValid && starDrawGuarded==guarded && starDrawPhotons==photons &&
        starDrawMagnitude==magnitudeLimit && starDrawInfrared==infraredStars;
    if(matching && starDrawCamera==camera && starDrawProjection==vp)return;
    const auto sidePlanes=[](const glm::mat4& matrix){
        const auto rows=glm::transpose(glm::dmat4(matrix));
        const glm::dvec3 x(rows[0]),y(rows[1]),w(rows[3]);
        return std::array<glm::dvec3,4>{w+x,w-x,w+y,w-y};
    };
    const auto planes=sidePlanes(vp);
    if(matching && guarded && glm::distance(camera,starDrawCamera)<=travelAu && vp[3]==starDrawProjection[3]){
        const auto anchor=sidePlanes(starDrawProjection);
        bool reuse=true;
        for(size_t i=0;i<planes.size();++i){
            const double a=glm::length(anchor[i]),b=glm::length(planes[i]);
            // Keep the same projection scale apart from float roundoff.
            if(!(a>0 && b>0 && std::abs(a-b)<=a*1.e-6 &&
                 glm::distance(anchor[i]/a,planes[i]/b)<=normalChange)){
                reuse=false;break;
            }
        }
        if(reuse)return;
    }
    starDrawCamera=camera;starDrawProjection=vp;starDrawPhotons=photons;
    starDrawGuarded=guarded;
    starDrawMagnitude=magnitudeLimit;starDrawInfrared=infraredStars;starDrawValid=true;
    starDrawRanges.clear();
    const glm::dmat4 precise(vp);
    const double left=glm::length(planes[0]),right=glm::length(planes[1]),bottom=glm::length(planes[2]),top=glm::length(planes[3]);
    const double solarReach=StellarPhotometry::SolarVisibilityDistanceAu(magnitudeLimit);
    const double bandScale=infraredStars?2.:1.;
    for(const auto& batch:starBatches){
        const auto delta=batch.center-camera;
        const double distanceSquared=glm::dot(delta,delta);
        if(!batch.InRange(distanceSquared,solarReach,bandScale,guarded?travelAu:0.))continue;
        if(!photons){
            // A unit plane's signed distance can change by at most the eye
            // displacement plus |delta| times the change in its unit normal.
            // The shader still projects and grades every star at the live eye.
            const double radius=batch.radius+(guarded?travelAu+normalChange*std::sqrt(distanceSquared):0.);
            const auto clip=precise*glm::dvec4(delta,1);
            if(clip.w+clip.x < -radius*left || clip.w-clip.x < -radius*right ||
               clip.w+clip.y < -radius*bottom || clip.w-clip.y < -radius*top)continue;
        }
        const int end=batch.first+batch.count;
        if(!starDrawRanges.empty() && starDrawRanges.back().end==batch.first)starDrawRanges.back().end=end;
        else starDrawRanges.push_back({batch.first,end});
    }
    constexpr size_t maxDraws=64;
    const size_t count=starDrawRanges.size();
    if(count<=maxDraws)return;
    if(photons){
        // Moving photon packets use their existing source groupings.
        const size_t stride=(count+maxDraws-1)/maxDraws;
        size_t written=0;
        for(size_t i=0;i<count;i+=stride)
            starDrawRanges[written++]={starDrawRanges[i].first,starDrawRanges[std::min(count,i+stride)-1].end};
        starDrawRanges.resize(written);
        return;
    }
    // With a fixed draw budget, leaving the largest gaps out submits the fewest vertices.
    auto& splits=starDrawSplits;
    splits.resize(count-1);
    std::iota(splits.begin(),splits.end(),size_t{1});
    const auto gap=[&](size_t i){return starDrawRanges[i].first-starDrawRanges[i-1].end;};
    std::nth_element(splits.begin(),splits.begin()+maxDraws-1,splits.end(),
        [&](size_t a,size_t b){return gap(a)>gap(b);});
    splits.resize(maxDraws-1);
    std::sort(splits.begin(),splits.end());
    splits.push_back(count);
    size_t start=0;
    for(size_t i=0;i<splits.size();++i){
        const size_t end=splits[i];
        starDrawRanges[i]={starDrawRanges[start].first,starDrawRanges[end-1].end};
        start=end;
    }
    starDrawRanges.resize(maxDraws);
}

void BlackHole::RenderBackground(const glm::mat4& vp,const glm::dvec3& camera,bool photons,double seconds,const glm::dvec3& detector,
                                bool includeLocal,float starPointSize,float diffuseSkyScale,bool includeSolarPreset) const {
    const bool drawStream=includeLocal && !catalogue.GeneratedHidden();
    if(drawStream)UploadStream(camera);
    // Local diffuse-sky radiance relative to the scenic free-camera grade.
    // Apply the fixed calibration before shutter gain so long exposures still
    // collect faint sky light.
    if(!photons)milkyWay.Render(vp,camera,std::min(diffuseSkyScale,instrumentSky?1.f/256.f:1.f));
    if(!photons)galaxies.Render(vp,camera,galaxyMagnitudeLimit,includeLocal,diffuseSkyScale,catalogue.GeneratedHidden());
    const bool blend=glIsEnabled(GL_BLEND);GLint src,dst,srcA,dstA;
    glGetIntegerv(GL_BLEND_SRC_RGB,&src);glGetIntegerv(GL_BLEND_DST_RGB,&dst);
    glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcA);glGetIntegerv(GL_BLEND_DST_ALPHA,&dstA);
    glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
    glUseProgram(program);
    const glm::vec3 high(camera),low(camera-glm::dvec3(high)),detectorHigh(detector),detectorLow(detector-glm::dvec3(detectorHigh));
    glUniformMatrix4fv(bodyUniform.viewProjection,1,GL_FALSE,glm::value_ptr(vp));
    glUniform1i(bodyUniform.surface,7);
    glUniform3fv(bodyUniform.cameraPosition,1,glm::value_ptr(high));
    glUniform3fv(bodyUniform.cameraLow,1,glm::value_ptr(low));
    glUniform3fv(bodyUniform.detectorHigh,1,glm::value_ptr(detectorHigh));
    glUniform3fv(bodyUniform.detectorLow,1,glm::value_ptr(detectorLow));
    glUniform1i(bodyUniform.stellarPackets,photons);
    glUniform1i(bodyUniform.streamed,false);
    glUniform1f(bodyUniform.stellarSeconds,static_cast<float>(seconds));
    glUniform1f(bodyUniform.limitingMagnitude,magnitudeLimit);
    glUniform1i(bodyUniform.telescopeStars,telescopeStars);
    glUniform1i(bodyUniform.infraredStars,infraredStars);
    milkyWay.BindForegroundDust(!photons);
    stellarActivity.BindCorona(3);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(backgroundStars.vao);glPointSize(photons?2.f:starPointSize);
    // Packet paths and displaced or auxiliary captures keep exact culling.
    const bool guarded=!photons && includeLocal && starPointSize==7.f && vp[3].x==0 && vp[3].y==0 && vp[3].w==0;
    UpdateStarDrawRanges(vp,camera,photons,guarded);
#ifdef RENDER_ENGINE_DX12
    NativeDX12::DrawPointRanges(starDrawRanges,photons?4:1);
#endif
    lastSubmittedStars=0;
    for(const auto& range:starDrawRanges){
        const int count=range.end-range.first;
#ifndef RENDER_ENGINE_DX12
        if(photons)glDrawArraysInstanced(GL_POINTS,range.first,count,4);else glDrawArrays(GL_POINTS,range.first,count);
#endif
        lastSubmittedStars+=count;
    }
    // The Solar and Gargantua presets share a coordinate origin. The Sun is
    // a finite Solar preset emitter; placing it behind Gargantua creates a false ring.
    if(includeSolarPreset){
        if(photons)glDrawArraysInstanced(GL_POINTS,backgroundStars.vertexCount-1,1,4);
        else glDrawArrays(GL_POINTS,backgroundStars.vertexCount-1,1);
    }
    if(drawStream){
        glUniform1i(bodyUniform.streamed,true);
        glBindVertexArray(streamedStars.vao);
        if(photons)glDrawArraysInstanced(GL_POINTS,0,streamedStars.vertexCount,4);else glDrawArrays(GL_POINTS,0,streamedStars.vertexCount);
    }
    glUniform1i(bodyUniform.streamed,false);
    glUniform1i(bodyUniform.stellarPackets,false);
    glBindVertexArray(0);
    glBlendFuncSeparate(src,dst,srcA,dstA);if(!blend)glDisable(GL_BLEND);
}

void BlackHole::BuildSkyCube(const glm::dvec3& origin,float diffuseSkyScale) const {
    const auto cameraSubmissionCount=lastSubmittedStars;
    skyCubeOrigin=origin;
    skyCubeDirty=false;
    int viewport[4],framebuffer;
    glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_FRAMEBUFFER_BINDING,&framebuffer);
    unsigned int capture;glGenFramebuffers(1,&capture);glBindFramebuffer(GL_FRAMEBUFFER,capture);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_CUBE_MAP,skyCube);
    if(!skyCubeAllocated){for(int face=0;face<6;++face)glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+face,0,GL_RGBA16F,1024,1024,0,GL_RGBA,GL_FLOAT,nullptr);skyCubeAllocated=true;}
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);
    const glm::vec3 directions[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    const glm::vec3 ups[]={{0,-1,0},{0,-1,0},{0,0,1},{0,0,-1},{0,-1,0},{0,-1,0}};
    const auto projection=glm::perspective(glm::half_pi<float>(),1.0f,.01f,1e15f);
    glViewport(0,0,1024,1024);glDisable(GL_DEPTH_TEST);
    for(int face=0;face<6;++face) {
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_CUBE_MAP_POSITIVE_X+face,skyCube,0);
        glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
        const auto vp=projection*glm::lookAt(glm::vec3(0),directions[face],ups[face]);
        // Remote wormhole environment capture must not evict the camera's
        // local star cells, selection state or GPU residency.
        RenderBackground(vp,origin,false,0,glm::dvec3(0),false,7.f,diffuseSkyScale);
    }
    glBindVertexArray(0);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);glDeleteFramebuffers(1,&capture);
    glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    lastSubmittedStars=cameraSubmissionCount; // Diagnostics describe the camera, not the last cube face.
}

void BlackHole::RenderLensing(const glm::mat4& vp,const glm::dvec3& camera,double seconds,const glm::vec3& beta,
                             const glm::vec3& physicalBeta,bool physicalObserver,int coreId,bool reflectionCapture) const {
    int viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    auto& [sourceColor,sourceDepth,sourceWidth,sourceHeight]=reflectionCapture?reflectionLensCopy:cameraLensCopy;
    if(!sourceColor){glGenTextures(1,&sourceColor);glGenTextures(1,&sourceDepth);}
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,sourceColor);
    if(sourceWidth!=viewport[2] || sourceHeight!=viewport[3]) {
        sourceWidth=viewport[2];sourceHeight=viewport[3];
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,sourceWidth,sourceHeight,0,GL_RGBA,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D,sourceDepth);
        glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,sourceWidth,sourceHeight,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D,sourceColor);glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],sourceWidth,sourceHeight);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,sourceDepth);
    glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],sourceWidth,sourceHeight);
    glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_CUBE_MAP,skyCube);
    glUseProgram(lensProgram);
    const float projectionScale=glm::length(glm::vec3(vp[0][1],vp[1][1],vp[2][1]));
    glUniform1f(lensUniform.rayPixelAngle,2.f/(std::max(1,viewport[3])*std::max(.001f,projectionScale)));
    glUniform1i(lensUniform.accretionCloudsEnabled,accretionCloudsEnabled);
    glUniform1i(lensUniform.accretionPlaneEnabled,accretionPlaneEnabled);
    const bool core=GalacticCores::IsCore(coreId);
    glUniform1i(lensUniform.gargantuaAppearance,!core);
    const auto preset=core?GalacticCores::Get(coreId):GalacticCores::Get(GalacticCores::firstId);
    const bool hotFlow=core && preset.hotFlow;
    const auto orientation=core?glm::mat4(preset.diskFrame):DiskOrientation();
    const auto inverse=glm::inverse(vp),diskInverse=glm::inverse(orientation);
    const auto cameraFloat=glm::vec3(camera),axis=glm::vec3(orientation*glm::vec4(0,0,1,0));
    glUniformMatrix4fv(lensUniform.inverseViewProjection,1,GL_FALSE,glm::value_ptr(inverse));
    glUniformMatrix4fv(lensUniform.viewProjection,1,GL_FALSE,glm::value_ptr(vp));
    glUniformMatrix4fv(lensUniform.inverseDiskOrientation,1,GL_FALSE,glm::value_ptr(diskInverse));
    glUniform3fv(lensUniform.cameraPosition,1,glm::value_ptr(cameraFloat));
    glUniform3fv(lensUniform.observerBeta,1,glm::value_ptr(beta));
    glUniform3fv(lensUniform.physicalObserverBeta,1,glm::value_ptr(physicalBeta));
    glUniform1i(lensUniform.physicalObserver,physicalObserver);
    glUniform3fv(lensUniform.diskAxis,1,glm::value_ptr(axis));
    glUniform1f(lensUniform.horizonRadius,horizonRadius);
    glUniform1f(lensUniform.diskEmission,core?static_cast<float>(preset.emission):diskBrightness);
    const auto appearance=DiskAppearance(core?coreId:0);
    glUniform1f(lensUniform.diskTemperature,appearance.y);
    glUniform1f(lensUniform.diskThickness,appearance.x);
    glUniform1i(lensUniform.quasarJet,core && preset.quasar);
    glUniform1i(lensUniform.accretionModel,hotFlow?1:core && preset.quasar?2:0);
    glUniform1i(lensUniform.hotFlowDiagnostic,hotFlowDiagnostic);
    glUniform1f(lensUniform.flowTime,static_cast<float>(seconds*Astronomy::lightSpeedAu/(.5*horizonRadius)));
    const double lensSpin=core?preset.spin:spin;
    const double lensCharge=core?0:Charge();
    const bool spinning=std::abs(lensSpin)>.0001 || lensCharge!=0;
    glUniform1f(lensUniform.blackHoleSpin,static_cast<float>(lensSpin));
    glUniform1f(lensUniform.blackHoleCharge,static_cast<float>(lensCharge));
    glUniform1i(lensUniform.rayStepBudget,core?std::max(256,rayBudget):rayBudget);
    glUniform1i(lensUniform.lensingDiagnostic,static_cast<int>(lensingDiagnostic));
    const double horizon=KerrSpacetime::Horizon(horizonRadius,lensSpin,lensCharge);
    glUniform1f(lensUniform.captureRadius,static_cast<float>(horizon));
    // Exterior incoming rays below the innermost photon orbit cannot scatter
    // back to infinity. Stop there before past-directed KS momenta diverge.
    // Near/interior observers retain the actual horizon/inner-limit handling.
    const double photonStop=KerrSpacetime::MinimumPhotonOrbit(horizonRadius,lensSpin,lensCharge)*.99;
    const double observerMetricRadius=KerrSpacetime::Radius(glm::dmat3(diskInverse)*camera,horizonRadius,lensSpin);
    glUniform1f(lensUniform.captureStopRadius,static_cast<float>(
        spinning && observerMetricRadius>photonStop*1.02?std::max(horizon,photonStop):horizon*.9999));
    // Core-space camera and time are already normalized to the shader's
    // Schwarzschild radius. Keep the emitting boundary in those same units.
    const float outer=core?static_cast<float>(preset.diskOuterRadii*horizonRadius):GargantuaDiskOuterRadius();
    glUniform2f(lensUniform.diskRadii,spinning?static_cast<float>(KerrSpacetime::ProgradeIsco(horizonRadius,lensSpin,lensCharge)):innerDiskRadius,outer);
    const double frequency=core?Astronomy::lightSpeedAu/(.5*horizonRadius*(std::pow(2*preset.diskOuterRadii,1.5)+lensSpin))
        :OrbitalMechanics::MeanMotion(gravitationalParameter,outer);
    glUniform1f(lensUniform.diskPhase,static_cast<float>(std::remainder(frequency*seconds,glm::two_pi<double>())));
    glUniform1f(lensUniform.plasmaTime,static_cast<float>(seconds/timeScale));
    glUniform1i(lensUniform.sourceScene,0);glUniform1i(lensUniform.sourceDepth,1);glUniform1i(lensUniform.sky,2);
    const bool blending=glIsEnabled(GL_BLEND);glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);glBindVertexArray(screenVao);glDrawArrays(GL_TRIANGLES,0,3);
    if(blending)glEnable(GL_BLEND);
    glBindVertexArray(0);glEnable(GL_DEPTH_TEST);glActiveTexture(GL_TEXTURE0);
}

void BlackHole::Release() {
    wormholeSkyCache.Release();
    gargantuaWormhole.Release();
    solarWormholeSky=0;
    milkyWay.Release();
    stellarActivity.Release();
    if(stellarProperties)glDeleteBuffers(1,&stellarProperties);stellarProperties=0;
    if(stellarResiduals)glDeleteBuffers(1,&stellarResiduals);stellarResiduals=0;
    for(auto texture:{skyCube,cameraLensCopy.color,cameraLensCopy.depth,reflectionLensCopy.color,reflectionLensCopy.depth})
        if(texture)glDeleteTextures(1,&texture);
    skyCube=0;cameraLensCopy={};reflectionLensCopy={};
    atmosphere.Release();
    galaxies.Release();
    sphere.Release();
    waterPatch.Release();
    caveMesh.Release();
    for (auto* mesh : {&backgroundStars,&streamedStars,&craftRing,&craftRingFar,
                       &rangerNear.hull,&rangerNear.glass,&rangerFar.hull,&rangerFar.glass,
                       &craftTrail,&photonPackets,&guides}) {
        if (mesh->vao)
            glDeleteVertexArrays(1, &mesh->vao);
        if (mesh->buffer)
            glDeleteBuffers(1, &mesh->buffer);
        *mesh = {};
    }
    if (program) {
        glDeleteProgram(program);
        program = 0;
    }
    if (lensProgram) {
        glDeleteProgram(lensProgram);
        lensProgram = 0;
    }
    if (screenVao) {
        glDeleteVertexArrays(1, &screenVao);
        screenVao = 0;
    }
}

glm::dvec3 BlackHole::GargantuaWormholePosition(double seconds) {
    return WormholePhysics::GargantuaPosition(seconds);
}

unsigned int BlackHole::WormholeSky(double seconds) const {
    if(!program || !lensProgram)return 0;
    const auto submissionCount=lastSubmittedStars;
    const auto mouth=GargantuaWormholePosition(seconds);
    const unsigned result=wormholeSkyCache.Capture(seconds,[&](const glm::vec3& direction,const glm::vec3& up){
        if(skyCubeDirty || glm::length(skyCubeOrigin)>1.0)BuildSkyCube();
        const auto vp=glm::perspective(glm::half_pi<float>(),1.f,1e-6f,20000.f)*glm::lookAt(glm::vec3(0),direction,up);
        RenderBackground(vp,mouth,false,seconds,glm::dvec3(0),false,7.f,1.f,false);
        RenderLensing(vp,mouth,seconds,glm::vec3(0),glm::vec3(0),false,-1,true);
    });
    lastSubmittedStars=submissionCount;
    return result;
}

void BlackHole::RenderCore(const glm::mat4& vp,const glm::dvec3& localCamera,int coreId,double seconds,bool physicalObserver,const glm::vec3& physicalBeta) const{
    const auto core=GalacticCores::Get(coreId);
    // Local galaxy volumes are calibrated for wide galactic views. At the
    // nucleus that gain overwhelms disk contrast and the black-hole shadow.
    constexpr float diffuseSkyScale=.008f;
    if(!skyRefreshDeferred && (skyCubeDirty || glm::length(skyCubeOrigin-core.position)>1.0))BuildSkyCube(core.position,diffuseSkyScale);
    RenderBackground(vp,core.position+localCamera,false,0,glm::dvec3(0),true,7.f,diffuseSkyScale);
    const double scale=Astronomy::gargantuaHorizonAu/core.RadiusAu();
    RenderLensing(vp,localCamera*scale,seconds*scale,glm::vec3(0),physicalBeta,physicalObserver,coreId);
}
