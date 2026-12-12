// SPDX-License-Identifier: CC-BY-SA-3.0
// Calibration coefficients extracted from Lensfun contributors' database.
// https://github.com/lensfun/lensfun/tree/master/data/db
// Retrieved 2026-11-10. This subset retains full-frame entries at fixed focal lengths.
// Sources: slr-canon.xml, slr-nikon.xml, slr-zeiss.xml.
// License: https://creativecommons.org/licenses/by-sa/3.0/
#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

namespace LensCalibration {
    // The scene and post-process guides must sample the same pre-lens pixel.
    inline constexpr char inverseDistortionGLSL[]=R"(
uniform int distortionModel;
uniform vec3 distortion;
uniform vec2 sensorScale;
float undoDistortion(float distorted) {
    if(distortionModel==0)return distorted;
    float radius = distorted;
    for (int i = 0; i < 8; ++i) {
        float value = radius;
        float derivative = 1.0;
        if (distortionModel == 1) {
            value = radius * (1.0 - distortion.x + distortion.x * radius * radius);
            derivative = 1.0 - distortion.x + 3.0 * distortion.x * radius * radius;
        } else if (distortionModel == 2) {
            float d = 1.0 - distortion.x - distortion.y - distortion.z;
            value = radius * (((distortion.x * radius + distortion.y) * radius + distortion.z) * radius + d);
            derivative = ((4.0 * distortion.x * radius + 3.0 * distortion.y) * radius + 2.0 * distortion.z) * radius + d;
        }
        radius -= (value - distorted) / derivative;
    }
    return radius;
}
)";

    inline constexpr int hubbleProfile=7;
    inline constexpr int webbProfile=8;
    inline constexpr int defaultProfile=hubbleProfile;
    struct Profile {
        const char* name;
        float focalLength;
        int distortionModel; // 0 ideal, 1 poly3, 2 PTLens
        glm::vec3 distortion;
        glm::vec3 redTca; // b, c, v
        glm::vec3 blueTca;
        glm::vec3 vignetting;
        float fNumber=0;
        float exposureSeconds=0;
    };
    inline const Profile profiles[] = {
        {"Free camera", 0, 0, {0,0,0}, {0,0,1}, {0,0,1}, {0,0,0}},
        {"Human vision approximation", 0, 0, {0,0,0}, {0,0,1}, {0,0,1}, {0,0,0}},
        {"Canon EF 50mm f/1.2L", 50, 2, {0.00476f,-0.01688f,0.00748f}, {0,0,1}, {0,0,1}, {0,0,0},1.2f,1.f/60},
        {"Nikkor 14-24mm at 14mm", 14, 1, {-0.01343f,0,0}, {0.0000628f,0,1.0001266f}, {-0.0000429f,0,1.0001134f}, {0,0,0},2.8f,1.f/60},
        {"ZEISS Otus 85mm f/1.4", 85, 1, {0.001793f,0,0}, {0,0,1}, {0,0,1}, {0,0,0},1.4f,1.f/60},
        {"Ideal 200mm f/4 telephoto", 200, 0, {0,0,0}, {0,0,1}, {0,0,1}, {0,0,0},4.f,1.f/60},
        // Distagon vignetting measured at f/2, focus distance 1000 m.
        {"ZEISS Distagon 35mm f/2", 35, 2, {0.00786f,-0.02862f,0.01911f}, {0,0,1.0001515f}, {0,0,1.0001430f}, {-1.9515f,2.1666f,-0.9851f},2.f,1.f/60},
        // STScI WFC3 Instrument Handbook: visible-light UVIS, f/31 and 162 arcsec wide.
        {"Hubble WFC3 / UVIS", 74400, 0, {0,0,0}, {0,0,1}, {0,0,1}, {0,0,0},31.f,2.f},
        // STScI NIRCam short-wavelength imaging, one 2.2 arcmin module.
        {"James Webb / NIRCam", 131400, 0, {0,0,0}, {0,0,1}, {0,0,1}, {0,0,0},20.f,2.f}
    };
    inline constexpr int profileCount=sizeof(profiles)/sizeof(profiles[0]);
    inline bool IsInstrument(int profile){return profiles[profile].fNumber>0;}
    inline constexpr bool IsSpaceTelescope(int profile){return profile==hubbleProfile || profile==webbProfile;}
    inline float ExposureSeconds(int profile,float ev){return profiles[profile].exposureSeconds*std::exp2(ev);}
    inline float ExposureGain(int profile,float ev){
        if(!IsInstrument(profile))return std::exp2(ev);
        // Relative irradiance and integration, referenced to f/2.8 at 1/60 s.
        const float aperture=2.8f/profiles[profile].fNumber;
        return 60.f*ExposureSeconds(profile,ev)*aperture*aperture;
    }
    inline float InstrumentMagnitudeLimit(int profile,float catalogueLimit,float ev){
        const auto& lens=profiles[profile];
        const float pupil=profile==webbProfile?1000.f*std::sqrt(4.f*25.f/3.14159265f):lens.focalLength/lens.fNumber;
        const float relativePupil=pupil/(50.f/2.8f);
        // Approximate background-limited detection. The signal threshold
        // improves with the square root of collecting area times exposure.
        const float areaTime=relativePupil*relativePupil*60.f*ExposureSeconds(profile,ev);
        return glm::clamp(catalogueLimit+1.25f*std::log10(areaTime),-2.f,30.f);
    }
    inline float FieldOfView(int profile,float aspect){
        if(profile==0)return 45.f;
        if(profile==1)return glm::degrees(2.f*std::atan(std::tan(glm::radians(50.f))/aspect));
        if(IsSpaceTelescope(profile)){
            const float halfFieldArcseconds=profile==webbProfile?66.f:81.f;
            return glm::degrees(2.f*std::atan(std::tan(glm::radians(halfFieldArcseconds/3600.f))/std::max(1.f,aspect)));
        }
        const auto& lens=profiles[profile];
        const float focal=lens.focalLength*(lens.distortionModel==2?1.f-lens.distortion.x-lens.distortion.y-lens.distortion.z:1.f);
        return glm::degrees(2.f*std::atan(18.f/(focal*aspect)));
    }
    inline float NavigationFieldOfView(int profile,float aspect){
        return FieldOfView(IsSpaceTelescope(profile)?0:profile,aspect);
    }
    inline float TelescopeBlurPixels(int profile,float verticalFov,int height){
        if(!IsSpaceTelescope(profile))return 0;
        const bool webb=profile==webbProfile;
        const float mirrorMetres=webb?6.5f:2.4f;
        const float wavelengthMetres=webb?2e-6f:550e-9f;
        const float diffraction=(1.028f/2.355f)*wavelengthMetres/mirrorMetres;
        const float pixelArcseconds=webb?.031f:.04f;
        const float pixelIntegration=glm::radians(pixelArcseconds/3600.f)/std::sqrt(12.f);
        return std::hypot(diffraction,pixelIntegration)*height/(2.f*std::tan(glm::radians(verticalFov*.5f)));
    }
}
