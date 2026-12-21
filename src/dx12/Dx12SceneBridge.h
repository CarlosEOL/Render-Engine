#pragma once
#include "Dx12Dlss.h"
#include "../VertexRange.h"
#include <span>
#include <vector>

namespace NativeDX12 {
void ConfigureSceneBridge(bool validation, bool warp = false);
bool UsingSoftwareRasterizer();
// Records the existing scene graph's render commands directly into DX12.
// No OpenGL context, driver, frame capture or interop copy is involved.
void InitializeSceneBridge(void *window);
void PresentScene();
// With the mesh VAO bound, prepare the opaque HDR pipeline before its first frame.
void PrepareOpaqueMesh(unsigned program);
void PrepareOverlay(unsigned program);
void DrawPointRanges(std::span<const VertexRange> ranges,int instances);
void SetSceneSwapInterval(int interval);
void ReleaseSceneBridge();
unsigned SceneValidationErrors();
enum class RayKind : unsigned { None, Surface, Bottom, Solid, Submerged, Glass, Helmet, Count };
inline constexpr unsigned visorRangeMetres = 25;
enum class RaySpace { RelativeAu, RelativeMetres, World };
struct RayMaterial {
    RayKind kind = RayKind::None;
    RaySpace space = RaySpace::RelativeAu;
    glm::vec3 color{.4f};
    float reflectivity = 0;
    bool visibleInReflections = true;
    bool capturesWaterNormal = false;
    float diffusionMetres = 0; // Effective transport length for opaque terrain.
    // Representative finish for secondary hits outside the raster frame.
    float roughness = .7f, metallic = 0;
    bool capturesFinish = false; // Albedo and finish in the second raster target.
    bool vertexNormals = false; // Set by the bridge when the stream includes packed normals.
};
struct RayView {
    glm::mat4 viewProjection{1.f};
    glm::vec3 eye{0.f}, light{0.f, 1.f, 0.f};
    float range = 10000.f;
    bool logarithmic = true;
    float waterDepth = 0;
    bool reflection = true, refraction = true;
    glm::vec4 sky{0.f};
    bool marineWater = false;
    bool isolatedPackIce = false;
};
// Positions, source area, and falloff are in camera-relative metres.
struct RayAreaLight {
    glm::vec4 positionRadius; // Negative radius marks ship fixtures for secondary transport.
    glm::vec4 normalRange;
    glm::vec4 radianceArea;
};
bool HardwareRaysAvailable();
bool HardwareRaysEnabled();
bool ScreenSpaceReflectionsEnabled();
bool SetHardwareRays(bool enabled);
bool BeginRayScene(const RayView& view);
bool CapturingRayScene();
void AddRayAreaLight(const RayAreaLight& light);
void SetRayWeatherLight(const RayAreaLight& light);
void SetRayMaterial(RayMaterial material, bool only = false);
bool ResolveRayScene(unsigned environment = 0);
unsigned long long RayPassCount();
unsigned long long PackIceRayPassCount();
unsigned RayGeometryCount(RayKind kind);
struct RayCoverage {
    unsigned receivers = 0, sampled = 0, reflectedHits = 0, waterNormals = 0;
    double meanEnvironmentLuminance = 0;
    float brightestEnvironment = 0;
    bool hasWaterNormalTarget = false;
};
RayCoverage InspectRayCoverage(std::vector<float>* environmentLuminance = nullptr);
void SetDlssMode(DlssMode mode);
DlssMode GetDlssMode();
bool DlssAvailable();
const char* DlssStatus();
// Returns the SDK's render size; unchanged scenes accumulate subpixel samples.
glm::uvec2 PrepareSceneReconstruction(unsigned width, unsigned height, bool unchanged);
bool ReconstructionNeedsFrame();
bool ResolveSceneReconstruction(unsigned color, unsigned depth, unsigned destination, float dt);
unsigned long long DlssEvaluationCount();
unsigned long long DlssResetCount();
} // namespace NativeDX12
