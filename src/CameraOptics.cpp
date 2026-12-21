#include "CameraOptics.h"
#include "SurfaceMaterial.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif
#include "LensCalibration.h"
#include "glad/glad.h"
#include <cmath>
#include <glm/gtc/type_ptr.hpp>
#include <initializer_list>
#include <string>

unsigned int compileShaderProgram(const char *, const char *);

namespace
{
using LensCalibration::profiles;

float UndistortedRadius(int profile, float distorted)
{
    const auto &lens = profiles[profile];
    float radius = distorted;
    for (int iteration = 0; iteration < 8; ++iteration)
    {
        float value = radius;
        float derivative = 1.0f;
        if (lens.distortionModel == 1)
        {
            const float k = lens.distortion.x;
            value = radius * (1.0f - k + k * radius * radius);
            derivative = 1.0f - k + 3.0f * k * radius * radius;
        }
        else if (lens.distortionModel == 2)
        {
            const auto c = lens.distortion;
            const float d = 1.0f - c.x - c.y - c.z;
            value = radius * (((c.x * radius + c.y) * radius + c.z) * radius + d);
            derivative = ((4.0f * c.x * radius + 3.0f * c.y) * radius + 2.0f * c.z) * radius + d;
        }
        radius -= (value - distorted) / derivative;
    }
    return radius;
}
} // namespace

const char *CameraOptics::Name(int profile)
{
    return profiles[profile].name;
}

float CameraOptics::FieldOfView(int profile, float aspect)
{
    return LensCalibration::FieldOfView(profile,aspect);
}

glm::vec2 CameraOptics::MapScreen(int profile, const glm::vec2 &screen, float aspect, float fieldOfView)
{
    const float zoom =
        std::tan(glm::radians(fieldOfView * 0.5f)) / std::tan(glm::radians(FieldOfView(profile, aspect) * 0.5f));
    const float radius = glm::length(screen * glm::vec2(1.5f, 1.5f / aspect)) * zoom;
    return radius > 0.00001f ? screen * (UndistortedRadius(profile, radius) / radius) : screen;
}

bool CameraOptics::Initialize()
{
    const char *vertex = R"(
#version 330 core
out vec2 screenPosition;
void main() {
    vec2 corner = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    screenPosition = corner * 2.0 - 1.0;
    gl_Position = vec4(screenPosition, 0, 1);
}
)";
    const std::string flashlightFragment=std::string("#version 330 core\n")+SurfaceMaterial::GLSL+R"(
in vec2 screenPosition;
uniform sampler2D scene, sceneDepth;
uniform mat4 projection, inverseViewProjection;
uniform bool logarithmicDepth;
uniform bool screenOcclusion;
uniform int lampCount;
uniform vec4 lampMounts[24],lampAxes[24];
uniform vec4 water;
out vec4 result;

// Aim the offset mount slightly down and inward with the camera.
const vec3 cameraAxis=vec3(-.0613,-.1736,-.9829);
const vec3 fixedMount=vec3(.48,.22,-.10);
float beamIntensity(vec3 direction,vec3 lampAxis,float candela,bool adaptiveBeam){
    float angleCos=dot(direction,lampAxis);
    if(!adaptiveBeam)
        return candela*smoothstep(cos(radians(38.0)),cos(radians(16.0)),angleCos);
    float hotspot=smoothstep(cos(radians(24.0)),cos(radians(5.0)),angleCos);
    float spill=smoothstep(cos(radians(42.0)),cos(radians(13.0)),angleCos);
    return candela*(.34*hotspot+.66*spill);
}
vec3 viewRay(vec2 ndc){
    return normalize((inverseViewProjection*vec4(ndc,0.0,1.0)).xyz);
}
vec3 positionAt(ivec2 pixel,ivec2 extent,float z){
    vec2 ndc=(vec2(pixel)+.5)*2.0/vec2(extent)-1.0;
    if(logarithmicDepth)
        return viewRay(ndc)*((exp2(z*log2(1.0+20000.0*1e12))-1.0)*.1495978707);
    vec4 point=inverseViewProjection*vec4(ndc,z*2.0-1.0,1.0);
    return point.xyz/point.w;
}
float flashlightClearance(vec2 uv,ivec2 extent){
    ivec2 pixel=clamp(ivec2(uv*vec2(extent)),ivec2(0),extent-1);
    float depth=texelFetch(sceneDepth,pixel,0).r;
    return depth<.9999985?-positionAt(pixel,extent,depth).z:1e8;
}
vec3 flashlightMount(ivec2 extent){
    // Close surfaces can fall outside an offset projector's cone. Bring the
    // light toward the lens to keep the beam on the surface as we approach.
    vec4 aim=projection*vec4(cameraAxis,0);
    vec2 aimUv=aim.xy/aim.w*.5+.5;
    float clearance=flashlightClearance(vec2(.5),extent);
    if(all(greaterThan(aimUv,vec2(0))) && all(lessThan(aimUv,vec2(1))))
        clearance=min(clearance,flashlightClearance(aimUv,extent));
    return mix(vec3(.042,.024,-.02),fixedMount,smoothstep(.25,1.15,clearance));
}
vec3 surfaceNormal(ivec2 pixel,ivec2 extent,vec3 position,vec3 ray){
    ivec2 right=min(pixel+ivec2(1,0),extent-1),left=max(pixel-ivec2(1,0),ivec2(0));
    ivec2 up=min(pixel+ivec2(0,1),extent-1),down=max(pixel-ivec2(0,1),ivec2(0));
    vec3 dx=positionAt(right,extent,texelFetch(sceneDepth,right,0).r)-position;
    vec3 lx=position-positionAt(left,extent,texelFetch(sceneDepth,left,0).r);
    vec3 dy=positionAt(up,extent,texelFetch(sceneDepth,up,0).r)-position;
    vec3 ly=position-positionAt(down,extent,texelFetch(sceneDepth,down,0).r);
    // Prefer the neighboring depth on the same surface at a silhouette.
    if(right.x==pixel.x || (left.x!=pixel.x && dot(lx,lx)<dot(dx,dx)))dx=lx;
    if(up.y==pixel.y || (down.y!=pixel.y && dot(ly,ly)<dot(dy,dy)))dy=ly;
    vec3 normal=cross(dx,dy);
    float area=dot(normal,normal);
    if(area<1e-20)return -ray;
    return normal*(dot(normal,ray)>0.0?-inversesqrt(area):inversesqrt(area));
}
// Estimate the visible hemisphere around the receiver. Keep the depth
// reach proportional to the sampled footprint even in a zoomed view.
float ambientVisibility(ivec2 pixel,ivec2 extent,vec3 p,vec3 n,float distanceToHit){
    float pixelSpan=max(.01,-p.z)/(.5*float(extent.y)*abs(projection[1][1]));
    float radius=min(clamp(distanceToHit*.105,.064,1.72),125.*pixelSpan);
    float projected=clamp(radius/pixelSpan,2.,70.);
    float invRange2=1./(radius*radius);
    float bias=max(.00018,.15*pixelSpan);
    float blocked=0.;
    // Spread the same twelve taps over six opposed pairs. Quadratic
    // spacing resolves small contacts first. A sub-stratum offset fixed
    // to the screen softens ring boundaries without temporal noise.
    vec2 jitter=fract(vec2(.75487767,.56984029)*float(pixel.x)+
                      vec2(.56984029,-.75487767)*float(pixel.y))-.5;
    vec2 axis=normalize(vec2(.884,.469)+vec2(-.469,.884)*(.18*jitter.y));
    for(int i=0;i<6;++i){
        float t=(float(i)+.5+.68*jitter.x)/6.;
        float ring=.05+.69*t*t;
        ivec2 offset=ivec2(round(axis*max(1.25,projected*ring)));
        for(int side=-1;side<=1;side+=2){
            ivec2 q=pixel+offset*side;
            if(any(lessThan(q,ivec2(0))) || any(greaterThanEqual(q,extent)))continue;
            float z=texelFetch(sceneDepth,q,0).r;
            if(z>=.9999985)continue;
            vec3 delta=positionAt(q,extent,z)-p;
            float d2=dot(delta,delta);
            float rise=max(0.,(dot(n,delta)-bias)*inversesqrt(max(1.e-10,d2))-.056);
            float falloff=max(0.,1.-d2*invRange2);
            blocked+=rise*falloff*falloff;
        }
        axis=mat2(.362375,.932032,-.932032,.362375)*axis;
    }
    // Increase contrast at shallow contacts, roll off in deep crevices.
    float obscurance=1.36*blocked/(12.+.8*blocked);
    return 1.-min(.48,obscurance)*(1.-smoothstep(32.,72.,distanceToHit));
}
float flashlightVisibility(vec3 receiver,vec3 normal,vec3 lampPosition,float metres,ivec2 extent){
    // Project the segment to the lamp, clip it to the viewport, and compare
    // reciprocal depths along the projected line for perspective correctness.
    const float maxTraceMetres=28.0;
    float bias=clamp(metres*.003,.012,.045);
    vec3 start=receiver+normal*bias;
    vec3 finish=mix(start,lampPosition,min(1.0,maxTraceMetres/metres));
    if(start.z>=-.12)return 1.0;
    // A different player's lamp may be behind the camera.
    if(finish.z>-.01)finish=mix(start,finish,(-.01-start.z)/(finish.z-start.z));
    vec4 a=projection*vec4(start,1);
    vec4 b=projection*vec4(finish,1);
    vec2 uv=a.xy/a.w*.5+.5;
    vec2 delta=b.xy/b.w*.5+.5-uv;
    vec2 edge=mix(uv,1.0-uv,step(vec2(0),delta));
    vec2 exitFraction=edge/max(abs(delta),vec2(.00001));
    float finishFraction=clamp(min(exitFraction.x,exitFraction.y),0.0,1.0);
    vec2 pixels=delta*vec2(extent);
    float span=max(abs(pixels.x),abs(pixels.y));
    float tracePixels=span*finishFraction;
    if(tracePixels<1.5)return 1.0;

    int count=int(clamp(ceil(tracePixels*.45),2.0,32.0));
    float visibility=1.0;
    for(int i=1;i<=count;++i){
        // Thin blades close to a receiver merit the densest samples.
        float fraction=float(i)/float(count);
        float offset=mix(1.4,tracePixels,fraction*fraction);
        float t=offset/span;
        ivec2 samplePixel=clamp(ivec2((uv+delta*t)*vec2(extent)),ivec2(0),extent-1);
        float depth=texelFetch(sceneDepth,samplePixel,0).r;
        if(depth>=.9999985)continue;
        float blocker=-positionAt(samplePixel,extent,depth).z;
        float thickness=clamp(.06+.017*blocker,.08,.30);
        float halfStep=min(1.15,(tracePixels-1.4)*fraction/float(count))/span;
        vec2 interval=clamp(vec2(t-halfStep,t+halfStep),0.0,finishFraction);
        vec2 gaps=1.0/mix(vec2(1.0/a.w),vec2(1.0/b.w),interval)-blocker;
        float hit=smoothstep(.006,.022,gaps.x)*(1.0-smoothstep(thickness,thickness*1.70,gaps.y));
        visibility=min(visibility,1.0-hit);
        if(visibility<.01)break;
    }
    return visibility;
}
void main(){
    ivec2 extent=textureSize(sceneDepth,0);
    ivec2 pixel=clamp(ivec2(gl_FragCoord.xy),ivec2(0),extent-1);
    vec4 source=texelFetch(scene,pixel,0);
    result=source;
    vec3 ray=viewRay(screenPosition);
    float depth=texelFetch(sceneDepth,pixel,0).r;
    bool hit=depth<.9999985;
    vec3 position=hit?positionAt(pixel,extent,depth):vec3(0);
    float distanceToHit=hit?length(position):1e8;
    bool liquid=logarithmicDepth && source.a>=.049 && source.a<=.405;
    if(screenOcclusion && distanceToHit<72. && !liquid){
        vec3 n=surfaceNormal(pixel,extent,position,ray);
        float visibility=ambientVisibility(pixel,extent,position,n,distanceToHit);
        // Limit the prelit diffuse contribution. Preserve HDR highlights,
        // material tags and light added by the beam below.
        float peak=max(source.r,max(source.g,source.b));
        source.rgb*=1.-(1.-visibility)*(.38/max(.38,peak));
        result=source;
    }
    if(lampCount==0)return;
    bool wet=water.w>0.0;
    if(!hit && !wet)return;
    float towardSurface=dot(water.xyz,ray);
    float waterExit=wet && towardSurface>.001 ? water.w/towardSurface : 1e8;
    const vec3 extinction=vec3(.155,.057,.034);
    const vec3 lampColor=vec3(1.0,.967,.905);
    // Convert lux to the engine's scene-linear scale, then apply Lambert's law.
    const float scenePerLux=.005;
    vec3 light=vec3(0);
    for(int lamp=0;lamp<lampCount;++lamp){
        vec3 lampPosition=lampMounts[lamp].xyz;
        float candela=lampMounts[lamp].w;
        vec3 lampAxis=lampAxes[lamp].xyz;
        bool adaptiveBeam=lampAxes[lamp].w>.5;
        if(dot(lampAxis,lampAxis)<.5){
            lampAxis=cameraAxis;
            lampPosition=adaptiveBeam?flashlightMount(extent):fixedMount;
        }
        vec3 fromLamp=position-lampPosition;
        if(lampAxes[lamp].w<-.5){
            // Screen-space cosmetic decal. Only shade an actual scene surface.
            float along=dot(fromLamp,lampAxis);
            float radius=max(.018,.0035*distanceToHit);
            float offset=length(fromLamp-lampAxis*along);
            if(hit && along>0. && along<65. && distanceToHit<waterExit && offset<radius*2.){
                vec3 n=surfaceNormal(pixel,extent,position,ray);
                // Stop short of the emitter so its casing cannot shadow its own decal.
                vec3 endPoint=lampPosition+lampAxis*min(.20,along*.3);
                float visibility=flashlightVisibility(position,n,endPoint,length(position-endPoint),extent);
                float r=offset/radius;
                float spot=(1.-smoothstep(.34,1.,r))+.22*(1.-smoothstep(.5,2.,r));
                float intensity=spot*visibility*(1.-smoothstep(48.,65.,along));
                source.rgb=mix(source.rgb,vec3(3.8,.007,.003),min(1.,intensity));
            }
            continue;
        }
        float lampDistance=length(fromLamp);
        vec3 lightDirection=fromLamp/max(.001,lampDistance);
        float illuminance=beamIntensity(lightDirection,lampAxis,candela,adaptiveBeam)/max(.09,lampDistance*lampDistance);
        if(hit && illuminance>.002 && distanceToHit<waterExit){
            vec3 normal=surfaceNormal(pixel,extent,position,ray);
            float cosine=max(0.0,dot(normal,-lightDirection));
            // The shared scene retains prelit RGB, so estimate the diffuse tint.
            vec3 tint=clamp(source.rgb/(.15+dot(source.rgb,vec3(.2126,.7152,.0722))),vec3(0),vec3(1.6));
            vec3 reflectance=vec3(.24)+.24*tint;
            vec3 transmission=wet?exp(-extinction*(distanceToHit+lampDistance)):vec3(1);
            if(cosine>.0){
                float visibility=flashlightVisibility(position,normal,lampPosition,lampDistance,extent);
                vec3 response=pbrDirect(reflectance,wet?.56:.78,0.,wet?.008:.035,normal,-ray,-lightDirection);
                light+=lampColor*response*transmission*(scenePerLux*.318309886*illuminance*visibility);
            }
        }
        if(wet){
            float end=min(min(distanceToHit,waterExit),100.0);
            float start=max(.65,length(lampPosition)-.3);
            if(end>start){
                // Integrate water backscatter between the lens and the first hit
                // or water surface. Reciprocal-distance samples account for 1/r^2.
                float span=1.0/start-1.0/end;
                vec3 integral=vec3(0);
                for(int i=0;i<4;++i){
                    float metres=1.0/(1.0/start-(float(i)+.5)*span*.25);
                    vec3 delta=ray*metres-lampPosition;
                    float lightPath=length(delta);
                    float intensity=beamIntensity(delta/max(.001,lightPath),lampAxis,candela,adaptiveBeam);
                    if(intensity>.001)
                        integral+=exp(-extinction*(metres+lightPath))*
                            (intensity*metres*metres/max(.09,lightPath*lightPath));
                }
                light+=lampColor*vec3(.0014,.0022,.0028)*integral*(scenePerLux*span*.25);
            }
        }
    }
    result=vec4(min(source.rgb+light,vec3(65000.0)),source.a);
}
)";
    flashlightProgram=compileShaderProgram(vertex,flashlightFragment.c_str());
    GLint flashlightLinked=0;
    glGetProgramiv(flashlightProgram,GL_LINK_STATUS,&flashlightLinked);
    if(!flashlightLinked){Release();return false;}
    glGenTextures(1,&flashlightSource);
    const char* sceneGrading=R"(
uniform sampler2D scene;
uniform sampler2D localDepth;
uniform vec3 stellarHint;
uniform vec2 texel;
uniform bool hdrMode;
uniform float stellarAir;
vec3 gradedScene(vec2 uv,float lod){
    vec4 source=textureLod(scene,uv,lod);
    vec3 value=source.rgb;
    // Compress a resolved HDR photosphere while preserving uncovered sky
    // in filtered limb pixels, including the samples used for bloom.
    if(!hdrMode || source.a>1.5 || stellarHint.z<=texel.y*2.0)return value;
    vec2 offset=(uv-stellarHint.xy)*vec2(texel.y/texel.x,1);
    float reach=stellarHint.z*1.25+texel.y*exp2(lod)*2.0;
    if(dot(offset,offset)>=reach*reach)return value;
    float coverage=clamp(source.a,0.0,1.0);
    if(lod<.5){
        coverage=source.a>=.99?1.0:0.0;
        if(texture(localDepth,uv).r>=.99998)coverage=0.0;
        else if(max(value.r,max(value.g,value.b))>128.0)coverage=1.0;
    }
    if(coverage>0.0){
        // In vacuum there is no foreground sky to reconstruct. Sampling a
        // streamer outside the limb otherwise projects it across the disk.
        if(stellarAir<=0. && coverage>=.999)return value*.001;
        // Reconstruct a continuous gradient for atmospheric and filtered
        // edge samples. A radial lookup has a singularity at the centre.
        float span=stellarHint.z*1.35+texel.y*exp2(lod)*2.2;
        vec2 stepUV=span*vec2(texel.x/texel.y,1);
        vec2 t=clamp(.5+.5*offset/span,0.,1.);
        vec3 sky=vec3(0);
        float total=0.;
        for(int i=0;i<4;++i){
            vec2 corner=vec2(i&1,i>>1);
            vec2 tap=stellarHint.xy+(corner*2.-1.)*stepUV;
            if(any(lessThan(tap,vec2(0))) || any(greaterThan(tap,vec2(1))))continue;
            vec2 w=mix(1.-t,t,corner);
            vec4 sampleSky=textureLod(scene,tap,lod);
            float weight=w.x*w.y*(1.-clamp(sampleSky.a,0.,1.));
            sky+=sampleSky.rgb*weight;
            total+=weight;
        }
        sky/=max(total,.0001);
        // The foreground atmosphere is still present across the photosphere.
        // Preserve the local sky and compress only the stellar excess. A
        // bounded shoulder keeps a dust-attenuated Sun brighter than its sky.
        vec3 base=min(sky,value);
        vec3 excess=value-base;
        float air=stellarAir*smoothstep(.015,.16,dot(base,vec3(.2126,.7152,.0722)));
        vec3 disk=base+excess*.001+air*excess/(1.0+excess*.42)*.999;
        value=mix(value*.001+sky*(1.0-coverage)*.999,disk,air);
    }
    return value;
}
)";
    const char* hdrCurve=R"(
const float hdrWhite=.85;
const float hdrKnee=.20;
float hdrShoulder(float peak){
    float excess=max(peak-hdrKnee,0.0);
    return min(peak,hdrKnee)+excess/(1.0+excess/(hdrWhite-hdrKnee));
}
float hdrUnmap(float peak){
    return min(peak,hdrKnee)+max(peak-hdrKnee,0.0)*(hdrWhite-hdrKnee)/max(hdrWhite-peak,.0001);
}
)";
    const char* viewDepth=R"(
// Perspective scales and the two coefficients of the depth projection.
// Logarithmic world views store radial distance in AU, so recover metres
// before comparing a tap to a cockpit, a suit, or a lighting volume.
uniform vec4 depthParameters;
vec3 cameraPoint(vec2 uv){
    float d=textureLod(localDepth,uv,0.).r;
    vec3 ray=vec3((uv*2.-1.)*depthParameters.xy,-1.);
    if(d>=.9999985)return ray*1e7;
    if(depthParameters.w==0.)
        return normalize(ray)*((exp2(d*log2(1.+20000.*1e12))-1.)*.1495978707);
    return ray*(depthParameters.w/min(-1e-8,d*2.-1.+depthParameters.z));
}
)";
    const std::string fragment=std::string("#version 330 core\n")+sceneGrading+hdrCurve+viewDepth+R"(
in vec2 screenPosition;
out vec4 fragColor;
uniform sampler2D bloom;
uniform sampler2D flareSources;
uniform int systemSourceCount;
uniform sampler2D exposureState;
uniform bool automaticExposure;
uniform float atmosphereMetering;
uniform float marineMetering;
uniform bool referenceGlare;
uniform float flareStrength;
uniform int profile;
uniform vec3 redTca;
uniform vec3 blueTca;
uniform vec3 vignetting;
uniform vec2 captureSlope;
uniform float exposureGain;
uniform float diffractionSigma;
uniform bool fixedInstrument;
uniform bool nativeEdges;
uniform bool webbDiffraction;
uniform bool geometricVignetting;
uniform vec4 lensEffects; // bloom, focus, lateral colour, colour grade

// Centre-weighted autofocus measured in dioptres. A wider clear zone
// keeps the helm and nearby hands legible while looking out of a ship.
float focusPower(vec2 at){
    return 1./max(.42,-cameraPoint(at).z);
}
vec3 lensFocus(vec2 uv,vec3 centre){
    float here=focusPower(uv);
    float focus=focusPower(vec2(.5))*.5;
    vec2 r=vec2(.009,0.);
    focus+=.125*(focusPower(vec2(.5)+r)+focusPower(vec2(.5)-r)+
                 focusPower(vec2(.5)+r.yx)+focusPower(vec2(.5)-r.yx));
    float defocus=abs(focus-here);
    float coc=min(4.2,max(0.,defocus-.22)*lensEffects.y);
    if(coc<.35)return centre;
    // Weight out foreground taps at silhouettes to avoid bleeding the
    // edge of a cockpit pillar onto a background star or another ship.
    vec3 sum=centre;
    float total=1.;
    vec2 p=vec2(.45,0.);
    for(int i=0;i<8;++i){
        p=mat2(-.73737,.67549,-.67549,-.73737)*p;
        vec2 at=uv+p*texel*coc*(1.+float(i)*.17);
        float nearEdge=focusPower(at)-here;
        float w=1.-smoothstep(.07,.36,nearEdge);
        sum+=w*gradedScene(at,0.);
        total+=w;
    }
    return mix(centre,sum/total,smoothstep(.35,1.1,coc));
}

// Resolve high-contrast stair steps along a silhouette in linear light.
// Keep point sources, thin lines, and the photometric pipeline untouched.
vec3 resolveEdge(vec2 uv,vec3 center){
    const vec3 weights=vec3(.2126,.7152,.0722);
    float mid=dot(center,weights);
    if(mid>1.0)return center;
    vec2 x=vec2(texel.x,0),y=vec2(0,texel.y);
    vec4 l=textureLod(scene,uv-x,0),r=textureLod(scene,uv+x,0);
    vec4 u=textureLod(scene,uv+y,0),d=textureLod(scene,uv-y,0);
    vec4 lum=vec4(dot(l.rgb,weights),dot(r.rgb,weights),dot(u.rgb,weights),dot(d.rgb,weights));
    float low=min(min(lum.x,lum.y),min(lum.z,lum.w));
    float high=max(max(lum.x,lum.y),max(lum.z,lum.w));
    float span=high-low;
    if(span<max(.012,high*.16) || high>1.0 || mid<low-.01 || mid>high+.01 ||
       max(max(l.a,r.a),max(u.a,d.a))>.41)return center;
    vec2 gradient=vec2(lum.y-lum.x,lum.z-lum.w);
    float slope=max(abs(gradient.x),abs(gradient.y));
    if(slope<span*.5)return center;
    vec2 along=vec2(-gradient.y,gradient.x)*texel*(.72/slope);
    vec3 a=textureLod(scene,uv+along,0).rgb;
    vec3 b=textureLod(scene,uv-along,0).rgb;
    vec3 filtered=(a+b)*.5;
    float value=dot(filtered,weights);
    if(value<low || value>high || max(filtered.r,max(filtered.g,filtered.b))>1.2)return center;
    return mix(center,filtered,.70*smoothstep(.16,.48,span/high));
}

float undoTca(float distorted, vec3 terms) {
    float radius = distorted;
    for (int i = 0; i < 6; ++i) {
        float value = radius * ((terms.x * radius + terms.y) * radius + terms.z);
        float derivative = (3.0 * terms.x * radius + 2.0 * terms.y) * radius + terms.z;
        radius -= (value - distorted) / derivative;
    }
    return radius;
}

)"+LensCalibration::inverseDistortionGLSL+R"(

void main() {
    float radiusSquared = dot(screenPosition, screenPosition);
    float radius = length(screenPosition * sensorScale);
    float scale = radius > 0.00001 ? undoDistortion(radius) / radius : 1.0;
    vec2 mapped = screenPosition * scale;
    vec2 uv = 0.5 + 0.5 * mapped;
    if (any(lessThan(uv, vec2(0))) || any(greaterThan(uv, vec2(1)))) {
        fragColor = vec4(0, 0, 0, 1);
        return;
    }
    vec3 color=gradedScene(uv,0.0);
    if(nativeEdges)color=resolveEdge(uv,color);
    if(lensEffects.y>0.)color=lensFocus(uv,color);
    if(diffractionSigma>.18){
        // Unit-sum approximation to the instrument's diffraction core.
        vec2 stepSize=texel*diffractionSigma*1.82574;
        color=color*.4+.15*(textureLod(scene,uv+vec2(stepSize.x,0),0).rgb
            +textureLod(scene,uv-vec2(stepSize.x,0),0).rgb
            +textureLod(scene,uv+vec2(0,stepSize.y),0).rgb
            +textureLod(scene,uv-vec2(0,stepSize.y),0).rgb);
    }
    if(radius>0.00001 && (any(notEqual(redTca,vec3(0,0,1))) || any(notEqual(blueTca,vec3(0,0,1))))){
        float redScale=undoDistortion(undoTca(radius,redTca))/radius;
        float blueScale=undoDistortion(undoTca(radius,blueTca))/radius;
        color.r=gradedScene(.5+.5*screenPosition*redScale,0.0).r;
        color.b=gradedScene(.5+.5*screenPosition*blueScale,0.0).b;
    }
    if(lensEffects.z>0. && radiusSquared>.08){
        // Residual lateral colour grows radially towards the image circle.
        // Split a fraction of a pixel near the edge. Leave the centre neutral.
        vec2 edge=screenPosition*texel*smoothstep(.08,1.8,radiusSquared)*lensEffects.z;
        vec2 a=clamp(uv+edge,vec2(0),vec2(1)),b=clamp(uv-edge,vec2(0),vec2(1));
        color.rb=mix(color.rb,vec2(gradedScene(a,0.).r,gradedScene(b,0.).b),.67);
    }
    if (profile == 1) {
        vec2 offset = texel * smoothstep(0.05, 1.0, radiusSquared) * 2.5;
        vec3 peripheral = (gradedScene(uv + vec2(offset.x, 0),0.0)
            + gradedScene(uv - vec2(offset.x, 0),0.0)
            + gradedScene(uv + vec2(0, offset.y),0.0)
            + gradedScene(uv - vec2(0, offset.y),0.0)) * 0.25;
        color = mix(color, peripheral, smoothstep(0.05, 0.8, radiusSquared) * 0.65);
    }
    // PA vignetting uses radius normalised to the full-frame corner.
    float vignetteRadiusSquared = radius * radius / 3.25;
    color *= max(0.01, 1.0 + vignetteRadiusSquared * (vignetting.x
        + vignetteRadiusSquared * (vignetting.y + vignetteRadiusSquared * vignetting.z)));
    if(geometricVignetting){
        vec2 slope=mapped*captureSlope;
        float cosineSquared=1.0/(1.0+dot(slope,slope));
        color*=cosineSquared*cosineSquared;
    }
    if(lensEffects.x>0.)color+=texture(bloom,uv).rgb;
    vec3 opticalLight=vec3(0);
    // Analytic optical signatures, not measured coating/internal reflection data.
    if(profile>0 && flareStrength>0) {
        // Known emitters own distinct slots. Only an image search can find
        // one light in several tiles or require a primary for ghost scaling.
        bool imageSearch=systemSourceCount<0;
        int count=imageSearch?8:systemSourceCount;
        float strongest=0.0,primaryEnergy=0.0;
        int primary=-1;
        if(imageSearch && !webbDiffraction){
            int host=-1;
            for(int i=0;i<8;++i){
                vec4 candidate=texelFetch(flareSources,ivec2(i*2,0),0);
                float rank=candidate.z*(1.0+min(candidate.w*40.0,2.0));
                if(rank>strongest){strongest=rank;primary=i;}
                if(candidate.z>0.0 && stellarHint.z>0.0
                    && length((candidate.xy-stellarHint.xy)*vec2(texel.y/texel.x,1))<max(texel.y*4.0,stellarHint.z*.15))host=i;
            }
            // Prefer a visible photosphere over a catalogue point's visibility grade.
            if(host>=0){
                primary=host;
                vec4 source=texelFetch(flareSources,ivec2(host*2,0),0);
                strongest=source.z*(1.0+min(source.w*40.0,2.0));
            }
            float primaryBrightness=primary>=0?texelFetch(flareSources,ivec2(primary*2,0),0).z:0.0;
            primaryEnergy=min(2.5,log2(1.0+primaryBrightness))*.65*flareStrength;
        }
        for(int source=0;source<count;++source) {
            vec4 emitter=texelFetch(flareSources,ivec2(source*2,0),0);
            if(emitter.z<=0)continue;
            if(imageSearch){
                bool duplicate=false;
                for(int previous=0;previous<source;++previous) {
                    vec4 earlier=texelFetch(flareSources,ivec2(previous*2,0),0);
                    if(earlier.z>0 && length((earlier.xy-emitter.xy)*vec2(texel.y/texel.x,1))
                        <max(.008,earlier.w+emitter.w)){duplicate=true;break;}
                }
                if(duplicate)continue;
            }
            vec3 tint=texelFetch(flareSources,ivec2(source*2+1,0),0).rgb;
            vec2 p=(uv-emitter.xy)*vec2(texel.y/texel.x,1);
            float r=length(p);
            float sourceAngle=r>1e-7?atan(p.y,p.x):0.0;
            float energy=min(2.5,log2(1+emitter.z))*.65*flareStrength;
            if(imageSearch && !webbDiffraction && source!=primary){
                float rank=emitter.z*(1.0+min(emitter.w*40.0,2.0));
                energy=min(energy*.12*pow(clamp(rank/max(strongest,.0001),0.0,1.0),2.0),primaryEnergy*.08);
            }
            float sourceRadius=emitter.w;
            float coreRadius=.018+sourceRadius*.7;
            float halo=coreRadius*coreRadius/(r*r+coreRadius*coreRadius)*exp(-r/(coreRadius*4.0));
            if(webbDiffraction){
                // Six main spikes from the hexagonal mirror and two weaker
                // horizontal spikes from the support struts, for point sources.
                float pointWeight=1.0-smoothstep(.001,.009,sourceRadius);
                float width=max(texel.y*.75,.00055)+r*.003;
                float axisOffset=r*sin(3.0*(sourceAngle-.5235987756))/(3.0*width);
                float horizontalOffset=p.y/width;
                float mainSpikes=exp(-axisOffset*axisOffset-r/.044);
                float shortSpikes=exp(-horizontalOffset*horizontalOffset-r/.021);
                opticalLight+=tint*energy*pointWeight*(mainSpikes*.48+shortSpikes*.20)/(1.0+r/.016);
            }else if(profile==1) {
                float irregular=.8+.2*cos(7*sourceAngle+sin(11*sourceAngle));
                opticalLight+=tint*energy*halo*(.65+.35*irregular);
            }else{
                // Canon: eight warm rays; Nikon: broad cool halo/eighteen rays;
                // Otus: fine violet starburst; telephoto: long clean diffraction;
                // Distagon: soft amber glare and green internal reflections.
                float rays=8.0,rotation=.10,reach=.19,sharpness=150.0,ringRadius=.12;
                vec3 coating=vec3(1,.55,.22);
                int ghosts=2;
                if(profile==3){rays=18.0;rotation=.03;reach=.12;sharpness=90.0;ringRadius=.19;coating=vec3(.22,.72,1);ghosts=4;}
                if(profile==4){rays=18.0;rotation=.21;reach=.16;sharpness=270.0;ringRadius=.075;coating=vec3(.65,.28,1);ghosts=1;}
                if(profile==5){rays=10.0;rotation=0;reach=.34;sharpness=340.0;ringRadius=.045;coating=vec3(.55,.72,1);ghosts=0;}
                if(profile==6){rays=18.0;rotation=.33;reach=.14;sharpness=65.0;ringRadius=.145;coating=vec3(.35,1,.42);ghosts=3;}
                float finiteSource=1.0/(1.0+sourceRadius*150.0);
                // Convolve the angular peak with one pixel, conserving its area.
                float angularPixel=.5*rays*texel.y/max(r,texel.y);
                float width=sqrt(1.0+sharpness*angularPixel*angularPixel/12.0);
                float spikes=pow(abs(cos((sourceAngle+rotation)*rays*.5)),sharpness/(width*width))/width;
                vec3 tail=exp(-r/(reach*vec3(1.12,1,.86)))*.018/(r+.018);
                float ring=exp(-pow((r-ringRadius)/(.008+sourceRadius*.25),2.0));
                opticalLight+=energy*(tint*(halo*.55+tail*spikes*finiteSource*2.5)
                    +coating*ring*.045*finiteSource);
                float offAxis=smoothstep(.025,.23,length(emitter.xy-.5));
                for(int ghost=0;ghost<4;++ghost) {
                    if(ghost>=ghosts)break;
                    float index=float(ghost);
                    vec2 ghostCenter=.5+(.5-emitter.xy)*(.35+index*.62);
                    vec2 q=(uv-ghostCenter)*vec2(texel.y/texel.x,1);
                    float size=.012+index*.009+float(profile==3)*.016;
                    float a=atan(q.y,q.x)+rotation;
                    float polygon=cos(3.14159265/rays)/cos(mod(a,6.2831853/rays)-3.14159265/rays);
                    float edge=length(q)/(size*polygon);
                    float aperture=(1.0-smoothstep(.75,1.0,edge))*.32+exp(-pow((edge-.92)*12.0,2.0))*.5;
                    vec3 ghostTint=mix(coating,coating.brg,index*.2);
                    opticalLight+=ghostTint*energy*aperture*offAxis*.13;
                }
                if(referenceGlare) {
                    // Soft radial scatter, broad spectral arcs and a reflection train.
                    // These are analytic light shapes, not a texture over the scene.
                    float detail=.5+.5*sin(sourceAngle*83.0+sin(sourceAngle*37.0)*2.0+rotation);
                    float fineRays=pow(detail,7.0);
                    float scatter=exp(-r/.22)*.018/(r+.025);
                    float smallSource=1.0/(1.0+sourceRadius*90.0);
                    vec3 warmWhite=normalize(tint+vec3(1.2,1.1,.85))*1.7;
                    float core=exp(-r*r/.00012)*6.0;
                    float lineWidth=max(texel.y*.55,.0003)+r*.0008;
                    float streak=exp(-abs(p.y)/lineWidth)*exp(-abs(p.x)/.32)
                        +exp(-abs(p.x)/lineWidth)*exp(-abs(p.y)/.24);
                    opticalLight+=warmWhite*energy*smallSource*(core+scatter*(.2+fineRays*2.0));
                    // A thermal-coloured cross for unresolved star points. Broad
                    // diffuse signatures remain in their existing lens profiles.
                    opticalLight+=tint*energy*smallSource*streak*(profile==5?.7:.24);
                    float aspect=texel.y/texel.x;
                    float arcRadius=(.36+.015*float(profile))*aspect;
                    vec3 bands=exp(-pow((vec3(r)-arcRadius*vec3(1.055,1.0,.945))
                        /(arcRadius*.055),vec3(2)));
                    float lateral=pow(abs(p.x)/max(r,.0001),6.0);
                    opticalLight+=bands*energy*smallSource*lateral*.12;
                    // Soft overlapping discs/rings avoid hard opaque "bubble" ghosts.
                    for(int reflection=0;reflection<5;++reflection) {
                        float index=float(reflection);
                        vec2 center=.5+(.5-emitter.xy)*(.3+index*.70);
                        vec2 q=(uv-center)*vec2(aspect,1);
                        float size=.018+index*.017;
                        float edge=length(q)/size;
                        float soft=exp(-edge*edge*2.0)*.18+exp(-pow((edge-.9)*3.0,2.0))*.22;
                        vec3 tintGhost=mix(vec3(.28,.65,.22),vec3(.45,.18,.65),index*.25);
                        float lensResponse=profile==4?.45:profile==3?1.2:.8;
                        // An ideal telephoto has diffraction/scatter but no internal reflections.
                        if(profile!=5)opticalLight+=tintGhost*energy*soft*offAxis*smallSource*lensResponse*.35;
                    }
                }
            }
        }
    }
    float adaptedGain=automaticExposure?exp2(texelFetch(exposureState,ivec2(0),0).r):1.0;
    float localGain=adaptedGain;
    float commonMetering=max(atmosphereMetering,marineMetering);
    if(automaticExposure && commonMetering<1.0 && adaptedGain<.65 && texture(localDepth,uv).r<.99998){
        vec4 surface=texture(scene,uv);
        float peak=max(surface.r,max(surface.g,surface.b));
        float weight=(1.0-smoothstep(1.0,2.0,peak))*(1.0-smoothstep(.75,.99,surface.a));
        localGain=mix(adaptedGain,.65,weight*(1.0-commonMetering));
    }
    color = max(color * exposureGain * localGain, vec3(0));
    if (hdrMode) {
        // Apply the ordinary HDR shoulder once to the surrounding scene.
        float peak=max(color.r,max(color.g,color.b));
        color*=hdrShoulder(peak)/max(peak,.000001);
    } else {
        if(automaticExposure && marineMetering>0.0){
            // Preserve hue as the disk, haze and reflections approach white.
            float peak=max(color.r,max(color.g,color.b));
            float excess=max(peak-.62,0.0);
            float rolloff=min(peak,.62)+excess/(1.0+excess/.36);
            color*=mix(1.0,rolloff/max(peak,1e-6),marineMetering);
        }
        color = clamp(color, 0.0, 1.0);
    }
    // Expose/tone-map the scene first. Optical artifacts add bounded local light
    // without entering scene metering or rescaling its RGB highlight shoulder.
    vec3 glare=1.0-exp(-max(opticalLight*exposureGain*adaptedGain,vec3(0)));
    color+=(1.0-color)*glare;
    if(lensEffects.w>0.){
        // A display-referred soft S curve with neutral blacks and whites.
        // Apply once, after exposure and before the sRGB transfer.
        vec3 c=clamp(color,0.,1.);
        float y=dot(c,vec3(.2126,.7152,.0722));
        // Shape luminance as a unit so highlights stay neutral and dark
        // materials retain their hue. Roll off the gain near gamut limits.
        float gain=(1.-y)*(.54*y-.215);
        float peak=max(c.r,max(c.g,c.b));
        vec3 curve=c*(1.+min(gain,(1.-peak)/max(.001,peak)));
        float luma=dot(curve,vec3(.2126,.7152,.0722));
        color=clamp(mix(vec3(luma),curve,1.035),0.,1.);
    }
    color = mix(12.92 * color, 1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), color));
    // Static sub-code-value dither for smooth skies. No frame noise or
    // raised black level, including cached views and long exposures.
    if(!fixedInstrument){
        float noise=fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
        color+=(noise-.5)/255.0*smoothstep(vec3(.008),vec3(.055),color);
    }
    fragColor = vec4(color, 1.0);
}
)";
    program = compileShaderProgram(vertex, fragment.c_str());
    int linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked)
    {
        Release();
        return false;
    }
    glGenVertexArrays(1, &vao);
#ifdef RENDER_ENGINE_DX12
    glGenTextures(1, &reconstructionTexture);
#endif
    glGenFramebuffers(1, &framebuffer);
    glGenTextures(1, &sceneColor);
    glGenTextures(1,&depthTexture);
    const char *extract = R"(#version 330 core
out vec4 result;
uniform sampler2D scene;
uniform vec3 stellarHint;
uniform vec4 systemSources[8];
uniform int systemSourceCount;
// Rank real stellar continua above a green selection crosshair at every mip.
float eligibility(vec4 c){return clamp(c.a>1.5?c.a-2.0:c.a,0.0,1.0);}
float brightness(vec4 c){return max(c.r,c.b)*eligibility(c);}
float stellarWeight(vec4 c){
    // Reflections have eligibility <= .405. Keep partial atmospheric transmission.
    return smoothstep(.41,.99,eligibility(c))*(1.0-smoothstep(1.15,1.5,c.g/max(max(c.r,c.b),.0001)));
}
float stellarBrightness(vec4 c){return max(c.r,c.b)*stellarWeight(c);}
vec3 photosphere(vec3 hint,vec2 dimensions){
    vec2 p=hint.xy*dimensions;
    float radius=hint.z*dimensions.y;
    float resolved=smoothstep(1.5,3.5,radius);
    vec3 pointFlux=vec3(0),disk=vec3(0);
    if(resolved<1.0){
        // Integrate the subpixel footprint instead of selecting the hottest texel.
        for(int y=-4;y<=4;++y)for(int x=-4;x<=4;++x){
            ivec2 q=ivec2(floor(p))+ivec2(x,y);
            if(any(lessThan(q,ivec2(0))) || any(greaterThanEqual(q,ivec2(dimensions))))continue;
            vec4 c=texelFetch(scene,q,0);
            float d=length(vec2(q)+.5-p);
            pointFlux+=c.rgb*stellarWeight(c)*(1.0-smoothstep(max(1.0,radius),max(1.0,radius)+1.0,d));
        }
        pointFlux/=max(1.0,3.14159265*radius*radius);
    }
    if(resolved>0.0){
        // Count occulted samples as dark so a transit fades continuously.
        for(int i=0;i<48;++i){
            float angle=float(i)*2.39996323;
            vec2 q=p+radius*.9*sqrt((float(i)+.5)/48.0)*vec2(cos(angle),sin(angle));
            if(any(lessThan(q,vec2(0))) || any(greaterThanEqual(q,dimensions)))continue;
            vec4 c=textureLod(scene,q/dimensions,0);
            disk+=c.rgb*stellarWeight(c)/48.0;
        }
    }
    vec2 edge=min(p,dimensions-p);
    return mix(pointFlux,disk,resolved)*smoothstep(0.0,3.0,min(edge.x,edge.y));
}
float extent(vec2 position,vec2 direction,float threshold,vec2 dimensions) {
    float previous=0;
    for(int step=0;step<24;++step) {
        float distance=pow(float(step+1),2.0)*1.5;
        vec2 candidate=position+direction*distance/dimensions;
        if(any(lessThan(candidate,vec2(0))) || any(greaterThan(candidate,vec2(1))))break;
        if(brightness(textureLod(scene,candidate,0))<threshold)break;
        previous=distance;
    }
    return previous;
}
void main(){
    int pixel=int(gl_FragCoord.x),tile=pixel/2;
    vec2 origin=vec2(tile%4,tile/4)/vec2(4,2);
    vec2 tileSize=1.0/vec2(4,2);
    vec2 dimensions=vec2(textureSize(scene,0));
    if(systemSourceCount>=0){
        if(tile>=systemSourceCount){result=vec4(0);return;}
        vec4 hint=systemSources[tile];
        if(hint.z<=0 || any(lessThan(hint.xy,vec2(0))) || any(greaterThanEqual(hint.xy,vec2(1)))){result=vec4(0);return;}
        if(hint.w>.5){
            // Each member owns a slot, even when two stars share a screen tile.
            // Read real scene radiance at that member, never another sky peak.
            vec3 sum=photosphere(hint.xyz,dimensions);
            float value=max(sum.r,max(sum.g,sum.b));
            float accepted=smoothstep(.70,1.15,value);
            result=pixel%2==0?vec4(hint.xy,value*accepted,hint.z):vec4(sum/max(max(sum.r,sum.g),max(sum.b,.00001)),value);
            return;
        }
        // Accretion flows may have an off-centre beamed highlight. Search only
        // their projected emitting area, rather than unrelated sky tiles.
        vec2 extent=hint.z*vec2(dimensions.y/dimensions.x,1);
        origin=max(vec2(0),hint.xy-extent);
        tileSize=min(vec2(1),hint.xy+extent)-origin;
    }
    // The coarse grid must cover every mip texel, including narrow sources at
    // tile boundaries. Rounding down can skip the central column entirely.
    float level=max(0.0,ceil(log2(max(dimensions.x*tileSize.x/8.0,dimensions.y*tileSize.y/8.0))));
    float best=-1;vec2 position=origin+tileSize*.5;
    for(int y=0;y<8;++y)for(int x=0;x<8;++x){
        vec2 candidate=origin+(vec2(x,y)+.5)*tileSize/8.0;
        vec2 mipSize=vec2(textureSize(scene,int(level)));
        candidate=(floor(candidate*mipSize)+.5)/mipSize;
        float b=brightness(textureLod(scene,candidate,level));
        if(b>best){best=b;position=candidate;}
    }
    for(int step=7;step>=0;--step){
        if(float(step)>=level)continue;
        // Use actual mip sizes: a 1021px framebuffer does not halve evenly.
        vec2 mipSize=vec2(textureSize(scene,step));
        vec2 cell=floor(position*mipSize);
        best=-1;
        for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
            vec2 candidate=(cell+vec2(x,y)+.5)/mipSize;
            if(systemSourceCount>=0 && (any(lessThan(candidate,origin)) || any(greaterThan(candidate,origin+tileSize))))continue;
            float b=brightness(textureLod(scene,candidate,float(step)));
            if(b>best){best=b;position=candidate;}
        }
    }
    // A known host provides a search seed, never synthetic radiance. Visibility
    // and brightness still come from the composited image, including occlusion.
    int hintTile=int(stellarHint.x*4.0)+int(stellarHint.y*2.0)*4;
    if(systemSourceCount<0 && stellarHint.z>0 && all(greaterThanEqual(stellarHint.xy,vec2(0)))
        && all(lessThan(stellarHint.xy,vec2(1))) && hintTile==tile)
        position=stellarHint.xy;
    // Resolve a real highlight beside a selection crosshair. Suppressing green
    // during the coarse mip search would also erase the star underneath it.
    vec2 anchor=(floor(position*dimensions)+.5)/dimensions;
    best=-1;
    for(int y=-3;y<=3;++y)for(int x=-3;x<=3;++x){
        vec2 candidate=anchor+vec2(x,y)/dimensions;
        float b=stellarBrightness(textureLod(scene,candidate,0));
        if(b>best){best=b;position=candidate;}
    }
    vec4 source=textureLod(scene,position,0);
    vec3 color=source.rgb;
    float value=max(color.r,max(color.g,color.b));
    float broad=brightness(textureLod(scene,position,3));
    float compact=smoothstep(1.7,5.0,value/max(broad,.00001))*smoothstep(.70,1.15,value);
    float threshold=max(.35,value*.25);
    float left=extent(position,vec2(-1,0),threshold,dimensions);
    float right=extent(position,vec2(1,0),threshold,dimensions);
    float down=extent(position,vec2(0,-1),threshold,dimensions);
    float up=extent(position,vec2(0,1),threshold,dimensions);
    float radius=max(left+right,down+up)*.5;
    float extended=smoothstep(1.5,6.0,min(left+right,down+up)) * smoothstep(.70,1.4,value);
    vec2 center=position+vec2(right-left,up-down)*.5/dimensions;
    // The navigation reticle is green; real stellar continua are not green-dominant.
    float rejectReticle=1.0-smoothstep(1.15,1.5,color.g/max(max(color.r,color.b),.0001));
    float accepted=max(compact,extended)*rejectReticle*step(.99,eligibility(source));
    bool hostVisible=stellarHint.z>0 && all(greaterThanEqual(stellarHint.xy,vec2(0)))
        && all(lessThan(stellarHint.xy,vec2(1)));
    if(hostVisible && systemSourceCount<0) {
        float distance=length((position-stellarHint.xy)*vec2(dimensions.x/dimensions.y,1));
        if(tile==hintTile) {
            // One disk, one optical center. Read the visible photosphere rather
            // than the brightest erupting strand or active-region footpoint.
            color=photosphere(stellarHint,dimensions);
            value=max(color.r,max(color.g,color.b));
            accepted=smoothstep(.70,1.15,value);
            position=center=stellarHint.xy;radius=stellarHint.z*dimensions.y;
        } else if(distance<stellarHint.z*1.9+4.0/dimensions.y)accepted=0;
    }
    if(pixel%2==0)result=vec4(mix(position,center,extended),value*accepted,radius/dimensions.y);
    else result=vec4(color/max(value,.00001),value);
})";
    flareProgram = compileShaderProgram(vertex, extract);
    glGetProgramiv(flareProgram, GL_LINK_STATUS, &linked);
    if (!linked)
    {
        Release();
        return false;
    }
    glGenFramebuffers(1, &flareFramebuffer);
    glGenTextures(1, &flareTexture);
    glBindTexture(GL_TEXTURE_2D, flareTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 16, 1, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, flareFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, flareTexture, 0);
    const bool flareComplete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!flareComplete)
    {
        Release();
        return false;
    }
    // Grade at native texels before creating bloom mips. Filtering a disk tag
    // first gives a dark silhouette surrounded by ungraded bright mip halos.
    const std::string hdrDisk=std::string("#version 330 core\n")+hdrCurve+R"(
uniform sampler2D scene,diskForeground,exposureState;
uniform bool hasDiskForeground;
out vec4 result;
void main(){
    vec4 source=texelFetch(scene,ivec2(gl_FragCoord.xy),0);vec3 value=source.rgb;
    if(source.a>1.5){
        // Weather and in-scattered light keep their ordinary HDR exposure.
        vec2 uv=gl_FragCoord.xy/vec2(textureSize(scene,0));
        vec3 foreground=hasDiskForeground?min(value,texture(diskForeground,uv).rgb):vec3(0);
        vec3 transmitted=value-foreground;
        float peak=max(transmitted.r,max(transmitted.g,transmitted.b));
        float gain=exp2(texelFetch(exposureState,ivec2(0),0).b);
        float desired=.84*(1.0-exp(-pow(max(peak*gain,0.0),.65)*1.3));
        // Invert the final HDR shoulder, so it is applied exactly once.
        float encoded=hdrUnmap(desired);
        vec3 graded=transmitted*encoded/max(peak,1e-8);
        value=foreground+mix(transmitted,graded,clamp((source.a-2.0)*4.0,0.0,1.0));
    }
    result=vec4(value,source.a);
})";
    hdrDiskProgram=compileShaderProgram(vertex,hdrDisk.c_str());
    glGetProgramiv(hdrDiskProgram,GL_LINK_STATUS,&linked);
    if(!linked){Release();return false;}
    glGenFramebuffers(1,&hdrDiskFramebuffer);glGenTextures(1,&hdrDiskTexture);
    const std::string bloomShader=std::string("#version 330 core\n")+sceneGrading+viewDepth+R"(
in vec2 screenPosition;
out vec4 result;
uniform vec4 volume;
vec3 localGlow(vec2 uv){
    if(volume.w<=0.)return vec3(0.);
    float distanceToSource=length(cameraPoint(uv)-volume.xyz);
    if(distanceToSource>=volume.w)return vec3(0.);
    float influence=1.-smoothstep(.63*volume.w,volume.w,distanceToSource);
    vec3 source=gradedScene(uv,1.);
    float peak=max(source.r,max(source.g,source.b));
    return min(source,vec3(3.))*smoothstep(.66,1.5,peak)*influence;
}
const vec2 offsets[8]=vec2[8](vec2(1,0),vec2(.7071,.7071),vec2(0,1),vec2(-.7071,.7071),
    vec2(-1,0),vec2(-.7071,-.7071),vec2(0,-1),vec2(.7071,-.7071));
void main(){
    vec2 uv=screenPosition*.5+.5;
    vec3 glow=max(gradedScene(uv,2.0)-1.0,vec3(0))*.04;
    for(int i=0;i<8;++i)glow+=max(gradedScene(uv+offsets[i]*texel*12.0,4.0)-.5,vec3(0))*.0035;
    // Evaluate membership at the emitting surface, never at the receiving
    // pixel. The feathered halo can spill over a silhouette without making
    // distant stars or a planet seen through a window glow like cabin lights.
    if(volume.w>0.){
        glow+=localGlow(uv)*.047;
        for(int i=0;i<8;++i)glow+=localGlow(uv+offsets[i]*texel*5.)*.011;
    }
    result=vec4(glow,0);
}
)";
    bloomProgram=compileShaderProgram(vertex,bloomShader.c_str());
    glGetProgramiv(bloomProgram,GL_LINK_STATUS,&linked);
    if(!linked){Release();return false;}
    glGenFramebuffers(1,&bloomFramebuffer);glGenTextures(1,&bloomTexture);
    if(!exposureMeter.Initialize()) { Release(); return false; }
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(flashlightProgram,name);};
        lampUniform={
            .scene=loc("scene"), .sceneDepth=loc("sceneDepth"), .projection=loc("projection"),
            .inverseViewProjection=loc("inverseViewProjection"), .logarithmicDepth=loc("logarithmicDepth"),
            .screenOcclusion=loc("screenOcclusion"), .lampCount=loc("lampCount"),
            .lampMounts=loc("lampMounts"), .lampAxes=loc("lampAxes"), .water=loc("water"),
        };
    }
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(hdrDiskProgram,name);};
        diskUniform={
            .scene=loc("scene"), .diskForeground=loc("diskForeground"),
            .hasDiskForeground=loc("hasDiskForeground"), .exposureState=loc("exposureState"),
        };
    }
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(bloomProgram,name);};
        bloomUniform={
            .scene=loc("scene"), .localDepth=loc("localDepth"), .hdrMode=loc("hdrMode"),
            .stellarAir=loc("stellarAir"), .stellarHint=loc("stellarHint"), .texel=loc("texel"),
            .volume=loc("volume"), .depthParameters=loc("depthParameters"),
        };
    }
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(flareProgram,name);};
        flareUniform={
            .scene=loc("scene"), .stellarHint=loc("stellarHint"), .systemSourceCount=loc("systemSourceCount"),
            .systemSources=loc("systemSources"),
        };
    }
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(program,name);};
        opticsUniform={
            .stellarHint=loc("stellarHint"), .stellarAir=loc("stellarAir"), .scene=loc("scene"),
            .flareSources=loc("flareSources"), .systemSourceCount=loc("systemSourceCount"),
            .exposureState=loc("exposureState"), .automaticExposure=loc("automaticExposure"),
            .atmosphereMetering=loc("atmosphereMetering"), .marineMetering=loc("marineMetering"),
            .localDepth=loc("localDepth"), .bloom=loc("bloom"), .referenceGlare=loc("referenceGlare"),
            .flareStrength=loc("flareStrength"), .profile=loc("profile"),
            .distortionModel=loc("distortionModel"), .distortion=loc("distortion"), .redTca=loc("redTca"),
            .blueTca=loc("blueTca"), .vignetting=loc("vignetting"), .sensorScale=loc("sensorScale"),
            .captureSlope=loc("captureSlope"), .geometricVignetting=loc("geometricVignetting"),
            .fixedInstrument=loc("fixedInstrument"), .nativeEdges=loc("nativeEdges"),
            .webbDiffraction=loc("webbDiffraction"), .diffractionSigma=loc("diffractionSigma"),
            .exposureGain=loc("exposureGain"), .hdrMode=loc("hdrMode"), .texel=loc("texel"),
            .lensEffects=loc("lensEffects"), .depthParameters=loc("depthParameters"),
        };
    }
    return true;
}

void CameraOptics::SetPostProcessing(PostProcessing settings,glm::vec4 volume,bool logarithmic,
                                     const glm::mat4& projection){
    const glm::vec4 depth(1.f/projection[0][0],1.f/projection[1][1],
                          projection[2][2],logarithmic?0.f:projection[3][2]);
    if(bloomVolume!=volume || depth!=depthParameters || post.Has(Bloom)!=settings.Has(Bloom))bloomInput=0;
    post=settings;
    bloomVolume=volume;
    depthParameters=depth;
}

void CameraOptics::BeginFrame()
{
    frameActive = false;
    lampCount=0;
    screenOcclusion=false;
    diskForegroundTexture=0;
    if (!program)
        return;
    int viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (viewport[2] <= 0 || viewport[3] <= 0)
        return;
    glActiveTexture(GL_TEXTURE0);
    if (width != viewport[2] || height != viewport[3])
    {
        width = viewport[2];
        height = viewport[3];
        glBindTexture(GL_TEXTURE_2D,sceneColor);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,width,height,0,GL_RGBA,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D,depthTexture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,width,height,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    sceneMipsValid=false;
    bloomInput=flareInput=0;
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColor, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture, 0);
    frameActive = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (!frameActive)
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
}

void CameraOptics::SetFlashlights(std::span<const Flashlight> lights,const glm::mat4& projection,
                                 bool logarithmic,float depthBelowWater,const glm::vec3& waterUp,bool screenAO) {
    screenOcclusion=screenAO && post.Has(AmbientOcclusion);
    lampCount=static_cast<int>(std::min(lights.size(),lampMounts.size()));
    for(int i=0;i<lampCount;++i){
        lampMounts[i]={lights[i].mount,lights[i].candela};
        lampAxes[i]={lights[i].axis,lights[i].redSpot?-1.f:lights[i].adaptive?1.f:0.f};
    }
    flashlightProjection=projection;
    flashlightLogarithmic=logarithmic;
    flashlightWater=glm::vec4(waterUp,depthBelowWater);
}

void CameraOptics::IlluminateScene() const {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,flashlightSource);
    if(flashlightExtent!=glm::ivec2(width,height)){
        flashlightExtent={width,height};
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,width,height,0,GL_RGBA,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    }
    glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,width,height);
    glViewport(0,0,width,height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    glBindVertexArray(vao);
    glUseProgram(flashlightProgram);
    glUniform1i(lampUniform.scene,0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D,depthTexture);
    glUniform1i(lampUniform.sceneDepth,1);
    const auto inverseProjection=glm::inverse(flashlightProjection);
    glUniformMatrix4fv(lampUniform.projection,1,GL_FALSE,glm::value_ptr(flashlightProjection));
    glUniformMatrix4fv(lampUniform.inverseViewProjection,1,GL_FALSE,glm::value_ptr(inverseProjection));
    glUniform1i(lampUniform.logarithmicDepth,flashlightLogarithmic);
    glUniform1i(lampUniform.screenOcclusion,screenOcclusion);
    glUniform1i(lampUniform.lampCount,lampCount);
    glUniform4fv(lampUniform.lampMounts,lampCount,glm::value_ptr(lampMounts[0]));
    glUniform4fv(lampUniform.lampAxes,lampCount,glm::value_ptr(lampAxes[0]));
    glUniform4fv(lampUniform.water,1,glm::value_ptr(flashlightWater));
    glDrawArrays(GL_TRIANGLES,0,3);
    glActiveTexture(GL_TEXTURE0);
}

void CameraOptics::SetSystemSources(const std::array<glm::vec4,8>& sources,int count) {
    count=glm::clamp(count,-1,8);
    if(systemSourceCount==count && systemSources==sources)return;
    systemSources=sources;
    systemSourceCount=count;
    flareInput=0;
}

void CameraOptics::PrepareHdrDisk() const {
    glActiveTexture(GL_TEXTURE0);
    if(hdrDiskExtent!=glm::ivec2(width,height)){
        hdrDiskExtent={width,height};
        glBindTexture(GL_TEXTURE_2D,hdrDiskTexture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,width,height,0,GL_RGBA,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    }
    glBindFramebuffer(GL_FRAMEBUFFER,hdrDiskFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,hdrDiskTexture,0);
    glViewport(0,0,width,height);
    glUseProgram(hdrDiskProgram);
    glBindTexture(GL_TEXTURE_2D,sceneColor);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,diskForegroundTexture);
    glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,exposureMeter.Texture());
    glUniform1i(diskUniform.scene,0);
    glUniform1i(diskUniform.diskForeground,1);
    glUniform1i(diskUniform.hasDiskForeground,diskForegroundTexture!=0);
    glUniform1i(diskUniform.exposureState,2);
    glDrawArrays(GL_TRIANGLES,0,3);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glActiveTexture(GL_TEXTURE0);
}

void CameraOptics::PrepareBloom(unsigned source,bool hdrMode) const {
    if(bloomInput==source && bloomHdr==hdrMode && (!hdrMode || (bloomStellarHint==stellarHint && bloomAir==stellarAir)))return;
    const glm::ivec2 extent=(resolvedExtent+3)/4;
    glActiveTexture(GL_TEXTURE0);
    if(extent!=bloomExtent){
        bloomExtent=extent;
        glBindTexture(GL_TEXTURE_2D,bloomTexture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,extent.x,extent.y,0,GL_RGBA,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
    glBindFramebuffer(GL_FRAMEBUFFER,bloomFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,bloomTexture,0);
    glViewport(0,0,extent.x,extent.y);
    glUseProgram(bloomProgram);
    glBindTexture(GL_TEXTURE_2D,source);
    glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,depthTexture);
    glUniform1i(bloomUniform.scene,0);
    glUniform1i(bloomUniform.localDepth,3);
    glUniform1i(bloomUniform.hdrMode,hdrMode);
    glUniform4fv(bloomUniform.volume,1,glm::value_ptr(bloomVolume));
    glUniform4fv(bloomUniform.depthParameters,1,glm::value_ptr(depthParameters));
    glUniform1f(bloomUniform.stellarAir,stellarAir);
    bloomAir=stellarAir;
    glUniform3fv(bloomUniform.stellarHint,1,glm::value_ptr(stellarHint));
    glUniform2f(bloomUniform.texel,1.f/resolvedExtent.x,1.f/resolvedExtent.y);
    glDrawArrays(GL_TRIANGLES,0,3);
    bloomInput=source;
    bloomHdr=hdrMode;
    bloomStellarHint=stellarHint;
}

void CameraOptics::Render(int profile, float fieldOfView, float exposureEv, bool hdrMode, float flareStrength,
                          bool reuseScene, float realSeconds) const
{
    if (!program || !frameActive)
        return;
    int viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    const bool instrument=LensCalibration::IsInstrument(profile);
    const bool hubble=profile==LensCalibration::hubbleProfile;
    const bool webb=profile==LensCalibration::webbProfile;
    const bool adaptive=UsesAutoExposure(profile,hdrMode);
    if(hubble || systemSourceCount==0)flareStrength=0;
    const auto diskRadius=1.5f*blackHoleHint.z*glm::vec2(float(viewport[3])/viewport[2],1);
    const auto diskCenter=glm::vec2(blackHoleHint);
    const bool diskVisible=blackHoleVisibility && blackHoleHint.z>0 &&
        glm::all(glm::greaterThan(diskCenter+diskRadius,glm::vec2(0))) &&
        glm::all(glm::lessThan(diskCenter-diskRadius,glm::vec2(1)));
    const auto diskHint=diskVisible?blackHoleHint:glm::vec3(-1,-1,0);
    const bool gradeDisk=hdrMode && diskVisible && !instrument && !galacticCore;
    glActiveTexture(GL_TEXTURE0);
    if (!reuseScene || !resolvedScene)
    {
        glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
        if(lampCount>0 || screenOcclusion){
            // The flashlight samples depth while writing the scene color.
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,0,0);
            IlluminateScene();
            glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        }
        resolvedScene=sceneColor;
        resolvedExtent={width,height};
        if(gradeDisk){
            // Grade while the radiance, disk mask and foreground scattering
            // still describe the same raster sample. Upscale their composite.
            glBindFramebuffer(GL_FRAMEBUFFER,0);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
            glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
            glBindVertexArray(vao);
            glBindTexture(GL_TEXTURE_2D,sceneColor);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            exposureMeter.Update(sceneColor,stellarHint,realSeconds,diskHint,false,false,atmosphereMetering);
            PrepareHdrDisk();
            glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        }
#ifdef RENDER_ENGINE_DX12
        if(NativeDX12::ResolveSceneReconstruction(gradeDisk?hdrDiskTexture:sceneColor,depthTexture,reconstructionTexture,realSeconds)){
            resolvedScene=reconstructionTexture;
            glBindTexture(GL_TEXTURE_2D,resolvedScene);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&resolvedExtent.x);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&resolvedExtent.y);
        }
#endif
    }
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    glBindVertexArray(vao);
    const unsigned source=gradeDisk && resolvedScene==sceneColor?hdrDiskTexture:resolvedScene;
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,source);
    if(!sceneMipsValid){
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        sceneMipsValid=true;
    }
    if(adaptive)
        exposureMeter.Update(resolvedScene,stellarHint,realSeconds,diskHint,reuseScene,adaptive,
            atmosphereMetering,marineMetering,galacticCore);
    else if(!gradeDisk)exposureMeter.Reset();
    const bool useBloom=!instrument && post.Has(Bloom);
    if(useBloom)PrepareBloom(source,hdrMode);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,source);
    if (profile > 0 && flareStrength > 0 && (flareInput!=source || flareStellarHint!=stellarHint))
    {
        glBindFramebuffer(GL_FRAMEBUFFER, flareFramebuffer);
        glViewport(0, 0, 16, 1);
        glDisable(GL_DEPTH_TEST);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glDisable(GL_BLEND);
        glUseProgram(flareProgram);
        glUniform1i(flareUniform.scene, 0);
        glUniform3fv(flareUniform.stellarHint,1,glm::value_ptr(stellarHint));
        glUniform1i(flareUniform.systemSourceCount,systemSourceCount);
        glUniform4fv(flareUniform.systemSources,8,glm::value_ptr(systemSources[0]));
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        flareInput=source;
        flareStellarHint=stellarHint;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    glUseProgram(program);
    const auto gradeHint=instrument?glm::vec3(-1,-1,0):stellarHint;
    glUniform3fv(opticsUniform.stellarHint,1,glm::value_ptr(gradeHint));
    glUniform1f(opticsUniform.stellarAir,stellarAir);
    glUniform1i(opticsUniform.scene, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, flareTexture);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(opticsUniform.flareSources, 1);
    glUniform1i(opticsUniform.systemSourceCount,systemSourceCount);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D,exposureMeter.Texture());
    glUniform1i(opticsUniform.exposureState,2);
    glUniform1i(opticsUniform.automaticExposure,adaptive);
    glUniform1f(opticsUniform.atmosphereMetering,atmosphereMetering);
    glUniform1f(opticsUniform.marineMetering,marineMetering);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D,depthTexture);
    glUniform1i(opticsUniform.localDepth,3);
    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_2D,useBloom?bloomTexture:source);
    glUniform1i(opticsUniform.bloom,4);
    const bool local=!instrument && bloomVolume.w>0;
    const float pixels=glm::clamp(resolvedExtent.y/1080.f,.65f,1.65f);
    glUniform4f(opticsUniform.lensEffects,useBloom?1.f:0.f,
        local && post.Has(DepthOfField)?1.62f*pixels:0.f,
        local && post.Has(ChromaticAberration)?.91f*pixels:0.f,
        local && post.Has(ColorGrade)?1.f:0.f);
    glUniform4fv(opticsUniform.depthParameters,1,glm::value_ptr(depthParameters));
    glUniform1i(opticsUniform.referenceGlare,referenceGlare);
    glActiveTexture(GL_TEXTURE0);
    glUniform1f(opticsUniform.flareStrength, flareStrength);
    glUniform1i(opticsUniform.profile, profile);
    const auto &lens = profiles[profile];
    glUniform1i(opticsUniform.distortionModel, lens.distortionModel);
    glUniform3fv(opticsUniform.distortion, 1, glm::value_ptr(lens.distortion));
    const glm::vec3 neutral(0,0,1);
    const bool tca=instrument || post.Has(ChromaticAberration);
    glUniform3fv(opticsUniform.redTca, 1, glm::value_ptr(tca?lens.redTca:neutral));
    glUniform3fv(opticsUniform.blueTca, 1, glm::value_ptr(tca?lens.blueTca:neutral));
    glUniform3fv(opticsUniform.vignetting, 1, glm::value_ptr(lens.vignetting));
    const float aspect = static_cast<float>(width) / height;
    const float tangent=std::tan(glm::radians(fieldOfView*.5f));
    const float zoom=tangent/std::tan(glm::radians(FieldOfView(profile,aspect)*.5f));
    glUniform2f(opticsUniform.sensorScale, 1.5f * zoom, 1.5f * zoom / aspect);
    glUniform2f(opticsUniform.captureSlope,tangent*aspect,tangent);
    glUniform1i(opticsUniform.geometricVignetting,instrument && !hubble && lens.vignetting==glm::vec3(0));
    glUniform1i(opticsUniform.fixedInstrument,instrument);
    glUniform1i(opticsUniform.nativeEdges,!instrument && resolvedScene==sceneColor);
    glUniform1i(opticsUniform.webbDiffraction,webb);
    glUniform1f(opticsUniform.diffractionSigma,LensCalibration::TelescopeBlurPixels(profile,fieldOfView,resolvedExtent.y));
    glUniform1f(opticsUniform.exposureGain, LensCalibration::ExposureGain(profile,exposureEv));
    glUniform1i(opticsUniform.hdrMode, hdrMode);
    glUniform2f(opticsUniform.texel, 1.f/resolvedExtent.x, 1.f/resolvedExtent.y);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void CameraOptics::Release()
{
    if(flashlightProgram)glDeleteProgram(flashlightProgram);
    if(flashlightSource)glDeleteTextures(1,&flashlightSource);
    flashlightProgram=flashlightSource=0;
    flashlightExtent={0,0};
    if(bloomProgram)glDeleteProgram(bloomProgram);
    if(bloomFramebuffer)glDeleteFramebuffers(1,&bloomFramebuffer);
    if(bloomTexture)glDeleteTextures(1,&bloomTexture);
    bloomProgram=bloomFramebuffer=bloomTexture=bloomInput=flareInput=resolvedScene=0;
    bloomExtent=resolvedExtent={0,0};sceneMipsValid=false;
    if(hdrDiskProgram)glDeleteProgram(hdrDiskProgram);
    if(hdrDiskFramebuffer)glDeleteFramebuffers(1,&hdrDiskFramebuffer);
    if(hdrDiskTexture)glDeleteTextures(1,&hdrDiskTexture);
    hdrDiskProgram=hdrDiskFramebuffer=hdrDiskTexture=0;hdrDiskExtent={0,0};
    exposureMeter.Release();
    if (flareProgram)
        glDeleteProgram(flareProgram);
    if (flareFramebuffer)
        glDeleteFramebuffers(1, &flareFramebuffer);
    if (flareTexture)
        glDeleteTextures(1, &flareTexture);
    flareProgram = flareFramebuffer = flareTexture = 0;
    if (program)
        glDeleteProgram(program);
    if (vao)
        glDeleteVertexArrays(1, &vao);
    if (reconstructionTexture)
        glDeleteTextures(1, &reconstructionTexture);
    if (sceneColor)
        glDeleteTextures(1, &sceneColor);
    if(depthTexture)glDeleteTextures(1,&depthTexture);
    if (framebuffer)
        glDeleteFramebuffers(1, &framebuffer);
    program = vao = reconstructionTexture = sceneColor = depthTexture = framebuffer = 0;
    frameActive = false;
    width = height = 0;
}
