#pragma once
#include <glm/glm.hpp>
#include "Precipitation.h"
#include "ShadowQuality.h"

namespace GiantAtmosphere { struct Profile; }

class Atmosphere {
public:
    ShadowQuality shadowQuality=ShadowQuality::Medium;
    bool reducedFlightDetail=false;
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

    bool Initialize();
    void Render(const glm::mat4& viewProjection, const glm::dvec3& camera,
                const glm::dvec3& center, double radius, bool logarithmicDepth = false,
                const glm::vec3& lightPosition = glm::vec3(0),bool earthClouds=false,
                double seconds=0,const glm::dmat3& rotation=glm::dmat3(1),bool oceanReflections=false,float waterSpecularScale=1,
                const PlanetWeather::State* weather=nullptr,
                glm::vec2 marineHazeLight=glm::vec2(0),bool captureDiskForeground=false,bool renderAir=true,
                float depthBelowWater=0,bool reflectionCapture=false,Scattering scattering=Scattering::Standard,
                float surfaceGravity=9.80665f,const GiantAtmosphere::Profile* giant=nullptr,float airDensity=1) const;
    void ResetDiskForeground() const { diskForegroundIndex=-1; }
    unsigned int DiskForegroundTexture() const {
        return diskForegroundIndex<0?0:diskForeground[diskForegroundIndex].texture;
    }
    void Release();
private:
    unsigned int program = 0;
    unsigned int vao = 0;
    struct SceneCopy {
        unsigned color=0,depth=0;
        int width=0,height=0;
    };
    mutable SceneCopy cameraCopy,reflectionCopy;
    mutable unsigned earthSunColumns=0;
    mutable unsigned cloudLattice=0;
    mutable unsigned shaftTexture=0;
    unsigned shaftFramebuffer=0;
    mutable unsigned weatherTexture=0;
    unsigned weatherFramebuffer=0;
    unsigned int diskForegroundFramebuffer=0;
    struct ForegroundLayer {
        unsigned int texture=0;
        int width=0,height=0;
    };
    mutable ForegroundLayer diskForeground[2];
    mutable int diskForegroundIndex=-1;
    mutable Precipitation::Renderer precipitation;
};
