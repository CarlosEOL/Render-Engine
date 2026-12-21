#pragma once
#include <glm/glm.hpp>
#include "Precipitation.h"
#include "ShadowQuality.h"

namespace GiantAtmosphere { struct Profile; }

class Atmosphere {
public:
    ShadowQuality shadowQuality=ShadowQuality::Medium;
    bool reducedFlightDetail=false;
    Precipitation::Shelters& WeatherShelters(){return precipitation.shelters;}
    enum class Scattering { Standard, Earth, DetailedEarth, Mars, Stellar, Venus, RuggedGround };
    static constexpr Scattering EarthScattering(double cameraDistanceAu) {
        return cameraDistanceAu <= .5 ? Scattering::DetailedEarth : Scattering::Earth;
    }
    static constexpr int SurfaceSunModel(Scattering scattering) {
        if(scattering==Scattering::Mars)return 2;
        if(scattering==Scattering::Venus)return 3;
        return scattering==Scattering::Standard?0:1;
    }
    static const char* SunlightShaderFunctions();
    // A system pass can reject an invisible shell before sampling weather
    // or rotating the planet, then reuse the same bounds in the compositor.
    struct Coverage {
        glm::ivec4 viewport{},region{};
        double distance=0;
        bool Visible()const{return region.z>0 && region.w>0;}
    };
    static Coverage Project(const glm::mat4& viewProjection,const glm::dvec3& center,
                            double distance,double radius,const int* viewport);

    bool Initialize();
    void Render(const glm::mat4& viewProjection, const glm::dvec3& camera,
                const glm::dvec3& center, double radius, bool logarithmicDepth = false,
                const glm::vec3& lightPosition = glm::vec3(0),bool earthClouds=false,
                double seconds=0,const glm::dmat3& rotation=glm::dmat3(1),bool oceanReflections=false,float waterSpecularScale=1,
                const PlanetWeather::State* weather=nullptr,
                glm::vec2 marineHazeLight=glm::vec2(0),bool captureDiskForeground=false,bool renderAir=true,
                float depthBelowWater=0,bool reflectionCapture=false,Scattering scattering=Scattering::Standard,
                float surfaceGravity=9.80665f,const GiantAtmosphere::Profile* giant=nullptr,float airDensity=1,
                const Coverage* projected=nullptr) const;
    void ResetDiskForeground() const { diskForegroundIndex=-1; }
    unsigned CloudHistoryHits()const{return cloudHistoryHits;}
    unsigned int DiskForegroundTexture() const {
        return diskForegroundIndex<0?0:diskForeground[diskForegroundIndex].texture;
    }
    void Release();
private:
    unsigned int program = 0;
    struct AirUniforms {
        int cloudShadowLevel,cloudStepBudget,cloudLattice,earthSunColumns,auroraProfile,auroraResponse,inverseViewProjection;
        int viewProjection,cameraPosition,planetCenter,lightPosition,marineHazeLight,planetRadius;
        int martianAtmosphere,venusAtmosphere,ruggedGround,airDensity,venusWindPhase,surfaceSunModel;
        int saturnAurora,auroraFlattening,giantDepthScale,giantVolumeWeight,giantWindPhase,giantGas,giantHaze;
        int giantUpperDeck,giantMiddleDeck,giantLowerDeck,earthAtmosphere,detailedScattering,depthBelowWater;
        int earthClouds,orbitalCloudHeightKm,oceanReflections,reflectionOnly,deferWaterAtmosphere;
        int cloudClimate,waveTime,waterSpecularScale,waterOriginMetres,waterParticleDrift,cloudFrame,lowerAir;
        int precipitationCloud,forecastArea,localPrecipitation,lightningOffset,scene,sceneDepth,diskForegroundPass;
        int logarithmicDepth,weatherMapMode,weatherMap,weatherMapFrame,shaftGridWeight,shaftGrid;
        int previousDiskForeground,cloudPass,cloudRays;
    } airUniform{};
    PlanetWeather::Uniforms weatherUniforms{};
    unsigned int vao = 0;
    struct SceneCopy {
        unsigned color=0,depth=0;
        int width=0,height=0;
    };
    mutable SceneCopy cameraCopy,reflectionCopy;
    mutable unsigned earthSunColumns=0;
    mutable unsigned auroraProfile=0;
    mutable unsigned cloudLattice=0;
    mutable unsigned shaftTexture=0;
    unsigned shaftFramebuffer=0;
    mutable unsigned weatherTexture=0;
    unsigned weatherFramebuffer=0;
    struct LayerMap {
        glm::dmat3 localFrame{1.};
        glm::vec4 parameters{};
        double seconds=0,radius=0;
        float rain=0,temperature=0,stormActivity=0;
        bool ocean=false,thinPoles=false;
    };
    mutable LayerMap layerMap;
    // Only the atmosphere is reusable. Depth, weather particles, reflections,
    // the sky behind the cloud layer and all foreground objects stay live.
    struct CloudView {
        glm::dvec3 eye{};
        glm::mat3 rays{1.f};
        glm::vec3 sun{},bank{};
        glm::vec4 forecast{};
        double seconds=0;
        float ground=0;
        ShadowQuality quality{};
        bool reduced=false;
        bool Near(const CloudView& other,float rayTolerance,double metres)const;
    };
    mutable CloudView shaftView,previousView;
    mutable bool shaftValid=false,previousValid=false;
    struct CloudHistory {
        static constexpr int strips=6;
        CloudView view[strips]{};
        glm::ivec2 extent{};
        unsigned texture=0;
        int next=0;
        bool valid=false;
    };
    mutable CloudHistory cloudHistory;
    mutable unsigned cloudHistoryHits=0;
    unsigned cloudFramebuffer=0;
    unsigned int diskForegroundFramebuffer=0;
    struct ForegroundLayer {
        unsigned int texture=0;
        int width=0,height=0;
    };
    mutable ForegroundLayer diskForeground[2];
    mutable int diskForegroundIndex=-1;
    mutable Precipitation::Renderer precipitation;
};
