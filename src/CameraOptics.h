#pragma once
#include <glm/glm.hpp>
#include <array>
#include <span>
#include "ExposureMeter.h"
#include "LensCalibration.h"

class CameraOptics
{
  public:
    enum Effect { Bloom, DepthOfField, ChromaticAberration, AmbientOcclusion, ColorGrade, EffectCount };
    struct PostProcessing {
        bool enabled=true;
        std::array<bool,EffectCount> effects{true,true,true,true,true};
        bool Has(Effect effect)const{return enabled && effects[effect];}
    };
    // Sphere centre in view-space metres and radius. A zero radius keeps
    // the calibrated astronomical view without a local lighting volume.
    void SetPostProcessing(PostProcessing settings,glm::vec4 volume,bool logarithmic,
                           const glm::mat4& projection);
    bool Initialize();
    void BeginFrame();
    void Render(int profile, float fieldOfView, float exposureEv, bool hdrMode, float flareStrength = .45f,
                bool reuseScene = false, float realSeconds = 1.0f/60) const;
    void SetAutoExposure(bool value) { autoExposure = value; exposureMeter.Reset(); }
    bool UsesAutoExposure(int profile,bool hdrMode) const {
        return !hdrMode && autoExposure && !LensCalibration::IsInstrument(profile);
    }
    void SetAtmosphereMetering(float weight) { atmosphereMetering = weight; }
    void SetMarineMetering(float weight) { marineMetering = weight; }
    void SetGalacticCore(bool value) { galacticCore = value; }
    void SetReferenceGlare(bool value) { referenceGlare = value; }
    void SetStellarHint(const glm::vec3& value) { stellarHint = value; }
    void SetStellarAir(float amount){stellarAir=amount;}
    // xy = projected centre, z = angular radius / vertical FOV, w = 1 star,
    // 0 accretion flow. Zero accepts no sources; -1 finds point sources across the image.
    void SetSystemSources(const std::array<glm::vec4,8>& sources,int count);
    void SetBlackHoleHint(const glm::vec3& value) { blackHoleHint=value; }
    void SetDiskForegroundTexture(unsigned int texture) { diskForegroundTexture=texture; }
    void SetBlackHoleVisibility(bool value) { blackHoleVisibility=value;exposureMeter.Reset(); }
    struct Flashlight {
        // View-space metres. A zero axis selects the local free-camera mount.
        glm::vec3 mount,axis;
        float candela;
        bool adaptive;
        bool redSpot=false;
    };
    void SetFlashlights(std::span<const Flashlight> lights,const glm::mat4& projection,
                        bool logarithmic,float depthBelowWater,const glm::vec3& waterUp,bool screenAO=false);
    void Release();
    unsigned int SceneTexture() const { return resolvedScene; }
    unsigned int SceneInputTexture() const { return sceneColor; }
    unsigned int SceneDepthTexture() const { return frameActive ? depthTexture : 0; }
    bool UsesScreenOcclusion() const { return screenOcclusion; }
    unsigned int HdrDiskTexture() const { return hdrDiskTexture; }
    static const char *Name(int profile);
    static float FieldOfView(int profile, float aspect);
    static glm::vec2 MapScreen(int profile, const glm::vec2 &screen, float aspect, float fieldOfView);

  private:
    void PrepareHdrDisk() const;
    void PrepareBloom(unsigned source,bool hdrMode) const;
    void IlluminateScene() const;
    unsigned int program = 0;
    struct LampUniforms {
        int scene,sceneDepth,projection,inverseViewProjection,logarithmicDepth,screenOcclusion,lampCount;
        int lampMounts,lampAxes,water;
    } lampUniform{};
    struct DiskUniforms {
        int scene,diskForeground,hasDiskForeground,exposureState;
    } diskUniform{};
    struct BloomUniforms {
        int scene,localDepth,hdrMode,stellarAir,stellarHint,texel,volume,depthParameters;
    } bloomUniform{};
    struct FlareUniforms {
        int scene,stellarHint,systemSourceCount,systemSources;
    } flareUniform{};
    struct OpticsUniforms {
        int stellarHint,stellarAir,scene,flareSources,systemSourceCount,exposureState,automaticExposure;
        int atmosphereMetering,marineMetering,localDepth,bloom,referenceGlare,flareStrength,profile;
        int distortionModel,distortion,redTca,blueTca,vignetting,sensorScale,captureSlope,geometricVignetting;
        int fixedInstrument,nativeEdges,webbDiffraction,diffractionSigma,exposureGain,hdrMode,texel;
        int lensEffects,depthParameters;
    } opticsUniform{};
    PostProcessing post{};
    glm::vec4 bloomVolume{},depthParameters{};
    unsigned int vao = 0;
    unsigned int reconstructionTexture = 0;
    unsigned int framebuffer = 0;
    unsigned int sceneColor = 0;
    unsigned int depthTexture = 0;
    unsigned int flashlightProgram=0, flashlightSource=0;
    mutable glm::ivec2 flashlightExtent{0};
    glm::mat4 flashlightProjection{1};
    glm::vec4 flashlightWater{0};
    // Up to eight avatars with a helmet and two independent prop effects.
    std::array<glm::vec4,24> lampMounts{},lampAxes{};
    int lampCount=0;
    bool flashlightLogarithmic=false,screenOcclusion=false;
    unsigned int hdrDiskProgram=0,hdrDiskFramebuffer=0,hdrDiskTexture=0;
    unsigned int bloomProgram=0,bloomFramebuffer=0,bloomTexture=0;
    unsigned int diskForegroundTexture=0;
    mutable unsigned int resolvedScene=0,bloomInput=0,flareInput=0;
    mutable bool sceneMipsValid=false,bloomHdr=false;
    mutable glm::ivec2 hdrDiskExtent{0};
    mutable glm::ivec2 resolvedExtent{0},bloomExtent{0};
    mutable glm::vec3 bloomStellarHint{0},flareStellarHint{0};
    unsigned int flareProgram = 0, flareFramebuffer = 0, flareTexture = 0;
    bool frameActive = false;
    bool autoExposure = true, referenceGlare = true;
    float atmosphereMetering = 0, marineMetering = 0;
    float stellarAir=0;
    mutable float bloomAir=-1;
    bool blackHoleVisibility=true,galacticCore=false;
    ExposureMeter exposureMeter;
    glm::vec3 stellarHint = glm::vec3(-1,-1,0);
    glm::vec3 blackHoleHint=glm::vec3(-1,-1,0);
    std::array<glm::vec4,8> systemSources{};
    int systemSourceCount=-1; // Standalone image probes may use image extraction.
    mutable int width = 0;
    mutable int height = 0;
};
