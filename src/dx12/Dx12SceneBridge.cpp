#include "Dx12SceneBridge.h"
#include "Dx12Renderer.h"
#include "Dx12RayTracing.h"
#include "ShaderTranslator.h"
#include "glad/glad.h"
#include <d3dcompiler.h>
#include <d3d12sdklayers.h>
#include <d3d11shader.h>
#include <algorithm>
#include <bit>
#include <compare>
#include <cmath>
#include <cctype>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

namespace NativeDX12 {
namespace {
bool sceneValidation = false, sceneWarp = false;
template <class T> using Com = Microsoft::WRL::ComPtr<T>;
void Check(HRESULT result, const char *action) {
  if (FAILED(result)) {
    std::ostringstream text;
    text << action << " (0x" << std::hex << static_cast<unsigned long>(result)
         << ")";
    throw std::runtime_error(text.str());
  }
}
D3D12_HEAP_PROPERTIES Heap(D3D12_HEAP_TYPE type) {
  D3D12_HEAP_PROPERTIES h{};
  h.Type = type;
  h.CreationNodeMask = h.VisibleNodeMask = 1;
  return h;
}
D3D12_RESOURCE_DESC BufferDesc(UINT64 bytes) {
  D3D12_RESOURCE_DESC d{};
  d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  d.Width = std::max<UINT64>(16, bytes);
  d.Height = 1;
  d.DepthOrArraySize = d.MipLevels = 1;
  d.SampleDesc.Count = 1;
  d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  return d;
}
struct Texture {
  Com<ID3D12Resource> resource;
  UINT width = 0, height = 0, levels = 1, layers = 1;
  DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
  bool depth = false, mips = false;
  GLint minFilter = GL_LINEAR, magFilter = GL_LINEAR, wrapS = GL_REPEAT,
        wrapT = GL_REPEAT;
  std::vector<D3D12_RESOURCE_STATES> states;
  // Mip prefix on every face already available to these shader stages.
  UINT sampledLevels = 0;
  D3D12_RESOURCE_STATES sampledState = D3D12_RESOURCE_STATE_COMMON;
  std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> rtvs, dsvs;
};
struct Buffer {
  Com<ID3D12Resource> resource;
  UINT bytes = 0;
};
struct Attribute {
  GLuint buffer = 0;
  GLint components = 4;
  GLsizei stride = 0;
  GLuint divisor = 0;
  size_t offset = 0;
  bool enabled = false;
};
struct VertexArray {
  static constexpr unsigned slotCount=16;
  std::array<Attribute, slotCount> attributes;
  GLuint elements = 0;
};
struct Attachment {
  GLuint texture = 0;
  UINT level = 0, layer = 0;
};
struct Framebuffer {
  Attachment color;
  GLuint depth = 0;
  bool depthIsTexture = false;
};
struct Shader {
  GLenum type = 0;
  std::string source, log;
  bool compiled = true;
};
struct UniformMember {
  enum class Projection { None, Forward, Inverse };
  GLint location;
  UINT offset = 0, bytes = 0, rows = 1, columns = 1, elements = 0;
  D3D_SHADER_VARIABLE_CLASS type = D3D_SVC_SCALAR;
  Projection projection = Projection::None;
};
struct ShaderStage {
  Com<ID3DBlob> code;
  std::vector<UniformMember> uniforms;
  UINT constants = 16;
  // Upload addresses are immutable and reusable only on this recording.
  UINT64 recordingId = 0;
  D3D12_GPU_VIRTUAL_ADDRESS address = 0;
  glm::vec2 jitter{0};
  bool hasProjection = false;
};
struct SamplerBinding {
  GLint location;
  UINT binding = 0;
  D3D_SRV_DIMENSION dimension = D3D_SRV_DIMENSION_TEXTURE2D;
};
struct UniformValue {
  // Scalars, vectors and a single mat4 fit inline. Only arrays need an
  // allocation, which is retained across draws and smaller updates.
  std::array<unsigned char, 64> local{};
  std::vector<unsigned char> array;
  UINT bytes = 0;
  bool vertex = false, pixel = false;
  const unsigned char *Data() const {
    return bytes <= local.size() ? local.data() : array.data();
  }
  void Assign(const void *value, UINT count) {
    if (count > local.size() && count > array.size()) array.resize(count);
    bytes = count;
    std::memcpy(count <= local.size() ? local.data() : array.data(), value, count);
  }
};
struct RasterState {
  DXGI_FORMAT format;
  bool depth, test, write, blending, culling;
  GLenum fill, compare;
  GLenum src=GL_ONE,dst=GL_ZERO,srcAlpha=GL_ONE,dstAlpha=GL_ZERO;
  auto operator<=>(const RasterState&) const = default;
};
struct PipelineKey {
  struct Input {
    DXGI_FORMAT format;
    UINT offset, divisor;
    auto operator<=>(const Input&) const = default;
  };
  RasterState raster;
  GLenum mode;
  bool waterNormals, rayOnly;
  int stream, auxiliary;
  std::array<Input, VertexArray::slotCount> layout{};
  auto operator<=>(const PipelineKey&) const = default;
};
struct Program {
  std::vector<GLuint> shaders;
  std::string log, vertexHlsl, fragmentHlsl;
  bool linked = false, points = false, writesWaterNormal = false;
  ShaderStage vs, ps;
  Com<ID3DBlob> gs;
  std::vector<D3D12_INPUT_ELEMENT_DESC> inputs;
  std::vector<SamplerBinding> samplers;
  std::vector<SamplerBinding> vertexSamplers;
  std::map<std::string, GLint, std::less<>> locations;
  std::vector<UniformValue> values;
  GLint guideOverlay = -1;
  std::map<PipelineKey, Com<ID3D12PipelineState>> pipelines;
  std::array<int,3> raySemantics{-2,-2,-2};
  int rayLiquidSemantic=-2, rayNormalSemantic=-2;

  // Resolve a reflected name once. Indices survive new locations requested
  // by the application after linking, even if the value array reallocates.
  GLint UniformLocation(std::string_view name) {
    const auto found = locations.find(name);
    if (found != locations.end())
      return found->second;
    const auto location = static_cast<GLint>(values.size());
    values.emplace_back();
    locations.emplace(name, location);
    if (name == "guideOverlay")
      guideOverlay = location;
    return location;
  }
};
struct TextureUnit {
  GLuint image = 0, cube = 0;
};
struct TextureView {
  ID3D12Resource *resource = nullptr;
  DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
  UINT levels = 1;
  bool cube = false;
  bool operator==(const TextureView &) const = default;
};
struct SamplerState {
  UINT maxLod = 0;
  bool point = false, repeatU = false, repeatV = false;
  auto operator<=>(const SamplerState &) const = default;
};
// The atmosphere uses nine textures when cloud history is active. Keep
// shader-visible ranges and the descriptor tables allocated per draw in sync.
constexpr UINT sceneTextureSlots = 9;
using SamplerSet = std::array<SamplerState, sceneTextureSlots>;
struct TextureTable {
  std::array<TextureView, sceneTextureSlots> views{};
  SamplerSet sampling{};
  D3D12_GPU_DESCRIPTOR_HANDLE resources{}, samplers{};
  UINT64 recordingId = 0;
};
UINT Mips(UINT w, UINT h) {
  UINT count = 1;
  while (w > 1 || h > 1) {
    w = std::max(1u, w / 2);
    h = std::max(1u, h / 2);
    ++count;
  }
  return count;
}
unsigned short Half(float value) {
  const uint32_t bits = std::bit_cast<uint32_t>(value);
  const unsigned sign = bits >> 16 & 0x8000;
  const int exponent = static_cast<int>(bits >> 23 & 255) - 127 + 15;
  const unsigned fraction = bits & 0x7fffff;
  if (exponent >= 31)
    return static_cast<unsigned short>(sign | 0x7c00 | (fraction ? 0x200 : 0));
  if (exponent <= 0) {
    if (exponent < -10)
      return static_cast<unsigned short>(sign);
    return static_cast<unsigned short>(
        sign | (((fraction | 0x800000) >> (1 - exponent)) + 0x1000) >> 13);
  }
  return static_cast<unsigned short>(
      sign | static_cast<unsigned>(exponent) << 10 | (fraction + 0x1000) >> 13);
}
float Unhalf(unsigned short half) {
  const unsigned sign = (half & 0x8000u) << 16;
  unsigned exponent = (half >> 10) & 31, mantissa = half & 1023;
  if (exponent == 0) {
    if (!mantissa)
      return std::bit_cast<float>(sign);
    int shift = 0;
    while (!(mantissa & 1024)) {
      mantissa <<= 1;
      ++shift;
    }
    return std::bit_cast<float>(sign |
                                static_cast<unsigned>(127 - 14 - shift) << 23 |
                                (mantissa & 1023) << 13);
  }
  return std::bit_cast<float>(
      sign | (exponent == 31 ? 255 : exponent + 112) << 23 | mantissa << 13);
}
UINT PixelBytes(DXGI_FORMAT f) {
  return f == DXGI_FORMAT_R16G16B16A16_FLOAT   ? 8
         : f == DXGI_FORMAT_R32G32B32A32_FLOAT ? 16
                                               : 4;
}
// Store portable DXBC in the OS-managed cache. The exact translated source
// includes the generated shader interfaces and any enabled feature variants.
struct SceneShaderCompiler {
  Com<ID3D12ShaderCacheSession> cache;
  std::unique_ptr<void, decltype(&CloseHandle)> writer{nullptr, &CloseHandle};
  unsigned reused = 0, compiled = 0;

  void Initialize(ID3D12Device *device) {
    Com<ID3D12Device9> modern;
    if (FAILED(device->QueryInterface(IID_PPV_ARGS(&modern))))
      return;
    D3D12_SHADER_CACHE_SESSION_DESC desc{};
    desc.Identifier = {0x4c80b743, 0xb8e3, 0x41fb, {0x81, 0x1e, 0x2c, 0x3c, 0x3a, 0x25, 0x76, 0xcc}};
    desc.Mode = D3D12_SHADER_CACHE_MODE_DISK;
    desc.Version = 1; // Increment if the entry point or compiler options change.
    modern->CreateShaderCacheSession(&desc, IID_PPV_ARGS(&cache));
    if (cache)
      writer.reset(CreateMutexW(nullptr, FALSE, L"Local\\RenderEngine-SceneShaderCache-4c80b743"));
  }

  Com<ID3DBlob> Compile(const std::string &source, const char *profile);
};

Com<ID3DBlob> SceneShaderCompiler::Compile(const std::string &source, const char *profile) {
  Com<ID3DBlob> code, error;
  std::string key;
  if (cache) {
    key.append(profile).push_back('\0');
    key.append(source);
    const UINT length = static_cast<UINT>(key.size());
    UINT bytes = 0;
    if (SUCCEEDED(cache->FindValue(key.data(), length, nullptr, &bytes)) &&
        bytes >= 32 && bytes <= 16 * 1024 * 1024 && SUCCEEDED(D3DCreateBlob(bytes, &code))) {
      auto *data = code->GetBufferPointer();
      if (SUCCEEDED(cache->FindValue(key.data(), length, data, &bytes)) &&
          bytes == code->GetBufferSize() && std::memcmp(data, "DXBC", 4) == 0) {
        ++reused;
        return code;
      }
      code.Reset();
    }
  }
  // Cache support, availability and free space must never gate compilation.
  const auto result = D3DCompile(
      source.data(), source.size(), "shared scene", nullptr, nullptr, "main",
      profile, D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
      &code, &error);
  if (FAILED(result))
    throw std::runtime_error(
        error ? std::string(static_cast<char *>(error->GetBufferPointer()),
                            error->GetBufferSize())
              : "Cannot compile shared HLSL");
  ++compiled;
  // Other launches can finish compiling the same missing key first. Only
  // serialize the second lookup and insert, never compilation or cache hits.
  if (writer) {
    const DWORD lock = WaitForSingleObject(writer.get(), 0);
    if (lock == WAIT_OBJECT_0 || lock == WAIT_ABANDONED) {
      const auto length = static_cast<UINT>(key.size());
      UINT bytes = 0;
      if (FAILED(cache->FindValue(key.data(), length, nullptr, &bytes)))
        cache->StoreValue(key.data(), length, code->GetBufferPointer(),
                          static_cast<UINT>(code->GetBufferSize()));
      ReleaseMutex(writer.get());
    }
  }
  return code;
}
void Reflect(ShaderStage &stage, Program &program) {
  stage.uniforms.clear();
  stage.recordingId = 0;
  stage.hasProjection = false;
  Com<ID3D11ShaderReflection> reflection;
  Check(D3DReflect(stage.code->GetBufferPointer(), stage.code->GetBufferSize(),
                   IID_PPV_ARGS(&reflection)),
        "Reflect shader constants");
  auto *constants = reflection->GetConstantBufferByName("$Globals");
  D3D11_SHADER_BUFFER_DESC cb{};
  if (SUCCEEDED(constants->GetDesc(&cb))) {
    stage.constants = std::max(16u, cb.Size);
    for (UINT i = 0; i < cb.Variables; ++i) {
      auto *variable = constants->GetVariableByIndex(i);
      D3D11_SHADER_VARIABLE_DESC v{};
      variable->GetDesc(&v);
      D3D11_SHADER_TYPE_DESC type{};
      variable->GetType()->GetDesc(&type);
      std::string name = v.Name;
      if (name.starts_with("u_"))
        name.erase(0, 2);
      using Projection = UniformMember::Projection;
      const auto projection = name == "inverseViewProjection" ? Projection::Inverse
          : name == "viewProjection" || name == "vp" || name == "projection"
              ? Projection::Forward : Projection::None;
      const auto location = program.UniformLocation(name);
      auto &value = program.values[location];
      if (&stage == &program.vs) value.vertex = true;
      else value.pixel = true;
      stage.hasProjection |= projection != Projection::None;
      stage.uniforms.push_back({location, v.StartOffset, v.Size, type.Rows,
                                type.Columns, type.Elements, type.Class, projection});
    }
  }
}
void AlignStageInputs(const std::string &vertex, std::string &pixel) {
  const auto vs = vertex.find("struct SPIRV_Cross_Output"),
             ps = pixel.find("struct SPIRV_Cross_Input");
  if (vs == std::string::npos || ps == std::string::npos)
    return;
  const auto vb = vertex.find('{', vs), ve = vertex.find("};", vb),
             pb = pixel.find('{', ps), pe = pixel.find("};", pb);
  auto fields = [](const std::string &text) {
    std::vector<std::pair<std::string, std::string>> result;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
      const auto colon = line.find(':'), end = line.find(';');
      if (colon == std::string::npos || end == std::string::npos)
        continue;
      auto semantic = line.substr(colon + 1, end - colon - 1);
      semantic.erase(
          std::remove_if(semantic.begin(), semantic.end(),
                         [](unsigned char c) { return std::isspace(c) != 0; }),
          semantic.end());
      result.emplace_back(semantic, line);
    }
    return result;
  };
  const auto outputs = fields(vertex.substr(vb + 1, ve - vb - 1)),
             inputs = fields(pixel.substr(pb + 1, pe - pb - 1));
  std::ostringstream body;
  body << "\n";
  std::set<std::string> used;
  for (const auto &[semantic, declaration] : outputs) {
    const auto found =
        std::find_if(inputs.begin(), inputs.end(), [&](const auto &input) {
          return input.first == semantic;
        });
    if (found != inputs.end())
      body << found->second << "\n";
    else {
      const auto colon = declaration.find(':'),
                 nameEnd = declaration.find_last_not_of(" \t", colon - 1),
                 nameStart = declaration.find_last_of(" \t", nameEnd);
      body << declaration.substr(0, nameStart + 1) << "dxUnused_" << semantic
           << declaration.substr(nameEnd + 1) << "\n";
    }
    used.insert(semantic);
  }
  for (const auto &[semantic, declaration] : inputs)
    if (!used.count(semantic))
      body << declaration << "\n";
  pixel.replace(pb + 1, pe - pb - 1, body.str());
}
} // namespace

class SceneBridge {
public:
  struct UploadAllocation {
    unsigned char *first;
    D3D12_GPU_VIRTUAL_ADDRESS second;
    ID3D12Resource *resource;
    UINT64 offset;
  };
  Renderer gpu;
  SceneShaderCompiler compiler;
  HWND window = nullptr;
  bool recording = false, vsync = true;
  UINT64 recordingId = 0;
  bool sceneBindings = false;
  bool defaultExtentChecked = false;
  // Valid between consecutive scene draws on one command list. Blits,
  // ray tracing and reconstruction can install their own root and heaps.
  struct DrawBindings {
    ID3D12PipelineState *pipeline = nullptr;
    std::array<GLint,4> viewport{};
    D3D12_RECT clip{};
    D3D_PRIMITIVE_TOPOLOGY topology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    std::array<D3D12_VERTEX_BUFFER_VIEW,VertexArray::slotCount> vertices{};
    D3D12_INDEX_BUFFER_VIEW indices{};
    D3D12_GPU_VIRTUAL_ADDRESS constants[2]{};
    UINT64 tables[4]{};
  } bound;
  GLuint nextId = 1, boundBuffer = 0, boundVao = 0, boundFbo = 0,
         boundRenderbuffer = 0, boundProgram = 0;
  UINT activeUnit = 0, rtvCursor = 0, dsvCursor = 0, srvCursor = 0,
       samplerCursor = 0;
  GLenum error = GL_NO_ERROR, readBuffer = GL_BACK, polygon = GL_FILL, depthFunction = GL_LESS;
  GLint pack = 4, unpack = 4;
  GLfloat pointSize = 1;
  std::array<float, 4> clearColor{0, 0, 0, 0};
  std::array<GLint, 4> viewport{0, 0, 1280, 720}, scissor{0, 0, 1280, 720};
  bool depthTest = false, depthMask = true, blend = false, scissorTest = false,
       cull = false;
  GLenum sourceRgb = GL_ONE, destRgb = GL_ZERO, sourceAlpha = GL_ONE,
         destAlpha = GL_ZERO;
  std::unordered_map<GLuint, Buffer> buffers;
  std::unordered_map<GLuint, VertexArray> arrays;
  std::unordered_map<GLuint, Texture> textures, renderbuffers;
  std::unordered_map<GLuint, Framebuffer> framebuffers;
  std::unordered_map<GLuint, Shader> shaders;
  std::unordered_map<GLuint, Program> programs;
  // References into an unordered_map survive rehash. Invalidate on erase.
  Program *activeProgram = nullptr;
  std::array<TextureUnit, 32> units;
  Texture defaultColor, defaultDepth;
  Dlss dlss;
  DlssMode dlssMode = DlssMode::Off, preparedMode = DlssMode::Off;
  Texture dlssOutput, dlssMotion;
  // Pipeline prewarming runs before the first normal target is allocated.
  static constexpr DXGI_FORMAT rayNormalsFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
  Texture rayOutput, raySamples, rayGuides, rayNormals;
  SurfaceRayTracing rays;
  RayMaterial rayMaterial{};
  bool rayEnabled = false, rayOnly = false, rayNormalsReady = false;
  glm::uvec2 dlssExtent{};
  glm::vec2 dlssJitter{};
  unsigned stableFrames = 0;
  bool dlssFrame = false, dlssReset = true;
  Com<ID3D12DescriptorHeap> rtvs, dsvs, srvs, samplers;
  Com<ID3D12RootSignature> root, utilityRoot;
  std::map<DXGI_FORMAT, Com<ID3D12PipelineState>> utilityPipelines;
  Com<ID3D12Resource> zeroBuffer;
  std::array<std::vector<Com<ID3D12Resource>>, 2> retired;
  std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> freeRtvs, freeDsvs;
  std::array<std::vector<D3D12_CPU_DESCRIPTOR_HANDLE>, 2> retiredRtvs,
      retiredDsvs;
  std::array<Com<ID3D12Resource>, 2> upload;
  std::array<unsigned char *, 2> mapped{};
  UINT64 uploadCursor = 0;
  static constexpr UINT64 UploadBytes = 16 * 1024 * 1024;
  // Borrow a page from the current frame's retirement list when the ring
  // fills up. Larger imports still get their own right-sized resource.
  static constexpr UINT64 SpillBytes = 1024 * 1024;
  UploadAllocation spill{};
  UINT64 spillRequests = 0, spillPages = 0;
  std::map<SamplerSet, D3D12_GPU_DESCRIPTOR_HANDLE> samplerTables;
  // Keep tables for alternating materials as well as consecutive draws.
  // The same immutable descriptors can serve either shader stage.
  std::array<TextureTable,64> textureTables{};
  UINT64 reusedTables = 0, createdTables = 0;
  UINT rtvStride = 0, dsvStride = 0, srvStride = 0, samplerStride = 0;
  ~SceneBridge() {
    if (sceneValidation)
      std::cout << "Scene shaders reused=" << compiler.reused << " compiled=" << compiler.compiled << "\n";
    if (sceneValidation)
      std::cout << "DX12 small overflow uploads=" << spillRequests << " pages=" << spillPages << "\n";
    if (sceneValidation)
      std::cout << "DX12 texture tables reused=" << reusedTables << " created=" << createdTables << "\n";
    try {
      if (gpu.device && gpu.queue && gpu.fence && gpu.fenceEvent &&
          SUCCEEDED(gpu.device->GetDeviceRemovedReason())) {
        if (recording) Flush();
        else gpu.WaitIdle();
      }
    } catch (const std::exception& failure) {
      std::cerr << "DX12 shutdown: " << failure.what() << "\n";
    }
    for (UINT i = 0; i < 2; ++i)
      if (upload[i] && mapped[i])
        upload[i]->Unmap(0, nullptr);
  }
  void Initialize(HWND hwnd);
  void Begin();
  void Flush();
  void Finish() {
    if (recording) Flush();
    else gpu.WaitIdle();
  }
  void Present();
  glm::uvec2 PrepareReconstruction(unsigned w, unsigned h, bool unchanged);
  bool ResolveReconstruction(unsigned color, unsigned depth, unsigned destination, float dt);
  void Allocate(Texture &texture, UINT w, UINT h, DXGI_FORMAT format,
                bool depth, UINT layers = 1, bool unordered = false);
  void State(Texture &texture, D3D12_RESOURCE_STATES state, UINT level = 0,
             UINT layer = 0);
  UploadAllocation Upload(UINT64 bytes, UINT64 alignment = 256);
  D3D12_CPU_DESCRIPTOR_HANDLE Rtv() {
    if (!freeRtvs.empty()) {
      auto h = freeRtvs.back();
      freeRtvs.pop_back();
      return h;
    }
    auto h = rtvs->GetCPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<SIZE_T>(rtvCursor++) * rtvStride;
    if (rtvCursor >= 16384)
      throw std::runtime_error("RTV capacity exceeded");
    return h;
  }
  D3D12_CPU_DESCRIPTOR_HANDLE Dsv() {
    if (!freeDsvs.empty()) {
      auto h = freeDsvs.back();
      freeDsvs.pop_back();
      return h;
    }
    auto h = dsvs->GetCPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<SIZE_T>(dsvCursor++) * dsvStride;
    if (dsvCursor >= 2048)
      throw std::runtime_error("DSV capacity exceeded");
    return h;
  }
  void RecycleViews(Texture &texture) {
    freeRtvs.insert(freeRtvs.end(), texture.rtvs.begin(), texture.rtvs.end());
    freeDsvs.insert(freeDsvs.end(), texture.dsvs.begin(), texture.dsvs.end());
    texture.rtvs.clear();
    texture.dsvs.clear();
  }
  void RetireTexture(Texture &texture) {
    // The resource and all of its descriptors stay valid until the fence
    // for this command list passes, even when its application ID is gone.
    const auto frame = gpu.frameIndex;
    retired[frame].push_back(std::move(texture.resource));
    retiredRtvs[frame].insert(retiredRtvs[frame].end(), texture.rtvs.begin(), texture.rtvs.end());
    retiredDsvs[frame].insert(retiredDsvs[frame].end(), texture.dsvs.begin(), texture.dsvs.end());
  }
  void DeleteImages(std::unordered_map<GLuint, Texture> &images, GLsizei n, const GLuint *ids) {
    bool waited = false;
    for (GLsizei i = 0; i < n; ++i) {
      auto found = images.find(ids[i]);
      if (found == images.end()) continue;
      if (recording) RetireTexture(found->second);
      else {
        if (!waited) gpu.WaitIdle();
        waited = true;
        RecycleViews(found->second);
      }
      images.erase(found);
    }
  }
  D3D12_CPU_DESCRIPTOR_HANDLE SrvCpu(UINT i) {
    auto h = srvs->GetCPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<SIZE_T>(i) * srvStride;
    return h;
  }
  D3D12_GPU_DESCRIPTOR_HANDLE Srv(UINT i) {
    auto h = srvs->GetGPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<UINT64>(i) * srvStride;
    return h;
  }
  D3D12_CPU_DESCRIPTOR_HANDLE SamplerCpu(UINT i) {
    auto h = samplers->GetCPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<SIZE_T>(i) * samplerStride;
    return h;
  }
  Texture &BoundTexture(GLenum target) {
    const bool cube = target == GL_TEXTURE_CUBE_MAP ||
                      (target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X &&
                       target < GL_TEXTURE_CUBE_MAP_POSITIVE_X + 6);
    return textures[cube ? units[activeUnit].cube : units[activeUnit].image];
  }
  Texture &Color() {
    return boundFbo ? textures[framebuffers[boundFbo].color.texture]
                    : defaultColor;
  }
  Texture *Depth() {
    if (!boundFbo)
      return &defaultDepth;
    const auto& target = framebuffers[boundFbo];
    return target.depth ? (target.depthIsTexture ? &textures.at(target.depth) : &renderbuffers.at(target.depth)) : nullptr;
  }
  Attachment Target() {
    return boundFbo ? framebuffers[boundFbo].color : Attachment{};
  }
  void CheckDefaultExtent();
  void BindTargets(bool waterNormals);
  void BufferData(GLenum target, GLsizeiptr size, const void *data);
  void DeleteBuffers(GLsizei n, const GLuint *ids);
  void TexImage(GLenum target, GLint level, GLint internal, GLsizei w,
                GLsizei h, GLenum format, GLenum type, const void *data);
  void CopyTexture(GLenum target, GLint level, GLint dx, GLint dy, GLint sx,
                   GLint sy, GLsizei w, GLsizei h);
  void GenerateMips(Texture &texture);
  void Clear(GLbitfield bits);
  void Link(Program &program);
  void SetUniform(GLint location, const void *value, UINT bytes);
  void Draw(GLenum mode, GLint first, GLsizei count, GLsizei instances,
            std::span<const VertexRange> remainingPoints={}, bool indexed=false);
  bool StartRays(const RayView& view);
  bool FinishRays(unsigned environment);
  int RayStreamSemantic(Program& program,int& index,const char* varying);
  int RayPositionSemantic(Program& program,RaySpace space);
  D3D12_GPU_VIRTUAL_ADDRESS Constants(ShaderStage &stage,
                                      const Program &program);
  void BindTextures(const Program &program, bool vertex=false);
  ID3D12PipelineState* Pipeline(Program &program, GLenum mode, bool waterNormals, int streamSemantic,int auxiliarySemantic, RasterState state);
  std::vector<unsigned char> Read(Texture &texture, UINT level, UINT layer,
                                  UINT &pitch);
  void GetTexture(GLenum target, GLint level, GLenum format, GLenum type,
                  void *data);
  void ReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format,
                  GLenum type, void *data);
  void Blit(Texture &texture, UINT sourceLevel,
            D3D12_CPU_DESCRIPTOR_HANDLE target, DXGI_FORMAT format, UINT w,
            UINT h, bool flip, Texture* alpha = nullptr);
};
namespace {
std::unique_ptr<SceneBridge> bridge;
SceneBridge &C() {
  if (!bridge)
    throw std::runtime_error("DX12 scene backend is not initialized");
  return *bridge;
}
} // namespace

void SceneBridge::Initialize(HWND hwnd) {
  window = hwnd;
  RECT size{};
  GetClientRect(window, &size);
  gpu.Initialize(window, size.right, size.bottom, sceneWarp, false,
                 sceneValidation);
  compiler.Initialize(gpu.device.Get());
  if (!sceneWarp) dlss.Initialize(gpu.device.Get());
  if (!sceneWarp && rays.Initialize(gpu.device.Get(), gpu.commands.Get()) && sceneValidation)
    std::cout << "DXR 1.1 surface ray tracing available\n";
  auto makeHeap = [&](D3D12_DESCRIPTOR_HEAP_TYPE type, UINT count, bool visible,
                      Com<ID3D12DescriptorHeap> &heap) {
    D3D12_DESCRIPTOR_HEAP_DESC d{};
    d.Type = type;
    d.NumDescriptors = count;
    d.Flags = visible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE
                      : D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    Check(gpu.device->CreateDescriptorHeap(&d, IID_PPV_ARGS(&heap)),
          "Create scene descriptors");
    return gpu.device->GetDescriptorHandleIncrementSize(type);
  };
  rtvStride = makeHeap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 16384, false, rtvs);
  dsvStride = makeHeap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 2048, false, dsvs);
  srvStride =
      makeHeap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 65536, true, srvs);
  samplerStride =
      makeHeap(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, 2048, true, samplers);
  D3D12_ROOT_PARAMETER p[7]{};
  for (UINT i = 0; i < 3; ++i) {
    p[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    p[i].Descriptor.ShaderRegister = i == 2 ? 3 : 0;
    p[i].ShaderVisibility = i == 0   ? D3D12_SHADER_VISIBILITY_VERTEX
                            : i == 1 ? D3D12_SHADER_VISIBILITY_PIXEL
                                     : D3D12_SHADER_VISIBILITY_GEOMETRY;
  }
  D3D12_DESCRIPTOR_RANGE ranges[2]{};
  ranges[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
  ranges[0].NumDescriptors = sceneTextureSlots;
  ranges[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER;
  ranges[1].NumDescriptors = sceneTextureSlots;
  for (UINT i = 0; i < 4; ++i) {
    p[3 + i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    p[3 + i].DescriptorTable = {1, &ranges[i % 2]};
    p[3 + i].ShaderVisibility = i<2?D3D12_SHADER_VISIBILITY_PIXEL:D3D12_SHADER_VISIBILITY_VERTEX;
  }
  D3D12_ROOT_SIGNATURE_DESC desc{};
  desc.NumParameters = static_cast<UINT>(std::size(p));
  desc.pParameters = p;
  desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT |
               D3D12_ROOT_SIGNATURE_FLAG_ALLOW_STREAM_OUTPUT;
  Com<ID3DBlob> signature, error;
  Check(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1,
                                    &signature, &error),
        "Serialize scene signature");
  Check(gpu.device->CreateRootSignature(0, signature->GetBufferPointer(),
                                        signature->GetBufferSize(),
                                        IID_PPV_ARGS(&root)),
        "Create scene root");
  for (UINT i = 0; i < 2; ++i) {
    auto heap = Heap(D3D12_HEAP_TYPE_UPLOAD);
    auto d = BufferDesc(UploadBytes);
    Check(gpu.device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &d,
                                              D3D12_RESOURCE_STATE_GENERIC_READ,
                                              nullptr,
                                              IID_PPV_ARGS(&upload[i])),
          "Create scene upload ring");
    D3D12_RANGE empty{0, 0};
    Check(upload[i]->Map(0, &empty, reinterpret_cast<void **>(&mapped[i])),
          "Map scene ring");
  }
  auto heap = Heap(D3D12_HEAP_TYPE_UPLOAD);
  auto d = BufferDesc(16);
  Check(gpu.device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &d,
                                            D3D12_RESOURCE_STATE_GENERIC_READ,
                                            nullptr, IID_PPV_ARGS(&zeroBuffer)),
        "Create default attributes");
  void *zeros = nullptr;
  D3D12_RANGE empty{0, 0};
  Check(zeroBuffer->Map(0, &empty, &zeros), "Map default attributes");
  std::memset(zeros, 0, 16);
  static_cast<float *>(zeros)[3] = 1;
  zeroBuffer->Unmap(0, nullptr);
  Allocate(defaultColor, gpu.width, gpu.height, DXGI_FORMAT_R8G8B8A8_UNORM,
           false);
  Allocate(defaultDepth, gpu.width, gpu.height, DXGI_FORMAT_R32_TYPELESS, true);
}
void SceneBridge::Begin() {
  if (recording)
    return;
  RECT size{};
  GetClientRect(window, &size);
  const UINT w = std::max<LONG>(1, size.right),
             h = std::max<LONG>(1, size.bottom);
  if (w != gpu.width || h != gpu.height) {
    gpu.Resize(w, h);
    Allocate(defaultColor, w, h, DXGI_FORMAT_R8G8B8A8_UNORM, false);
    Allocate(defaultDepth, w, h, DXGI_FORMAT_R32_TYPELESS, true);
  }
  gpu.Begin();
  ++recordingId;
  sceneBindings = false;
  defaultExtentChecked = false;
  // Tables from previous recordings are rejected by their recording ID.
  spill = {};
  retired[gpu.frameIndex].clear();
  freeRtvs.insert(freeRtvs.end(), retiredRtvs[gpu.frameIndex].begin(),
                  retiredRtvs[gpu.frameIndex].end());
  retiredRtvs[gpu.frameIndex].clear();
  freeDsvs.insert(freeDsvs.end(), retiredDsvs[gpu.frameIndex].begin(),
                  retiredDsvs[gpu.frameIndex].end());
  retiredDsvs[gpu.frameIndex].clear();
  uploadCursor = 0;
  srvCursor = gpu.frameIndex * 32768;
  recording = true;
}
void SceneBridge::Flush() {
  if (!recording)
    return;
  gpu.Submit(false, false);
  recording = false;
  gpu.WaitIdle();
}
SceneBridge::UploadAllocation SceneBridge::Upload(UINT64 bytes,
                                                  UINT64 alignment) {
  Begin();
  const auto offset = (uploadCursor + alignment - 1) & ~(alignment - 1);
  if (bytes <= UploadBytes - offset) {
    uploadCursor = offset + bytes;
    auto *page = upload[gpu.frameIndex].Get();
    return {mapped[gpu.frameIndex] + offset, page->GetGPUVirtualAddress() + offset,
            page, offset};
  }
  const auto allocate = [&](UINT64 capacity) -> UploadAllocation {
    Com<ID3D12Resource> large;
    auto heap = Heap(D3D12_HEAP_TYPE_UPLOAD);
    auto desc = BufferDesc(capacity);
    Check(gpu.device->CreateCommittedResource(
              &heap, D3D12_HEAP_FLAG_NONE, &desc,
              D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&large)),
          "Allocate large scene upload");
    unsigned char *data = nullptr;
    D3D12_RANGE empty{0, 0};
    Check(large->Map(0, &empty, reinterpret_cast<void **>(&data)),
          "Map large scene upload");
    auto *page = large.Get();
    retired[gpu.frameIndex].push_back(std::move(large));
    return {data, page->GetGPUVirtualAddress(), page, 0};
  };
  if (bytes > SpillBytes / 2)
    return allocate(bytes);
  ++spillRequests;
  // Keep constants and small tile uploads together without flushing the
  // command list mid-draw. The frame fence protects all previous pages.
  UINT64 start = (spill.offset + alignment - 1) & ~(alignment - 1);
  if (!spill.resource || start + bytes > SpillBytes) {
    spill = allocate(SpillBytes);
    ++spillPages;
    start = 0;
  }
  spill.offset = start + bytes;
  return {spill.first + start, spill.second + start, spill.resource, start};
}
void SceneBridge::Allocate(Texture &t, UINT w, UINT h, DXGI_FORMAT f,
                           bool depth, UINT layers, bool unordered) {
  if (t.resource) {
    if (recording) {
      RetireTexture(t);
    } else {
      gpu.WaitIdle();
      RecycleViews(t);
    }
  }
  t.width = std::max(1u, w);
  t.height = std::max(1u, h);
  t.depth = depth;
  t.format = f;
  t.layers = layers;
  t.levels = depth ? 1 : Mips(t.width, t.height);
  t.mips = false;
  t.sampledLevels = 0;
  D3D12_RESOURCE_DESC d{};
  d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  d.Width = t.width;
  d.Height = t.height;
  d.DepthOrArraySize = static_cast<UINT16>(layers);
  d.MipLevels = static_cast<UINT16>(t.levels);
  d.Format = f;
  d.SampleDesc.Count = 1;
  d.Flags = depth ? D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL
                  : D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
  if (unordered) d.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  D3D12_CLEAR_VALUE clear{};
  clear.Format = depth ? DXGI_FORMAT_D32_FLOAT : f;
  if (depth)
    clear.DepthStencil.Depth = 1;
  auto heap = Heap(D3D12_HEAP_TYPE_DEFAULT);
  Check(gpu.device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &d,
                                            D3D12_RESOURCE_STATE_COMMON, &clear,
                                            IID_PPV_ARGS(&t.resource)),
        "Allocate scene image");
  t.states.assign(static_cast<size_t>(layers) * t.levels,
                  D3D12_RESOURCE_STATE_COMMON);
  t.rtvs.clear();
  t.dsvs.clear();
  for (UINT layer = 0; layer < layers; ++layer)
    for (UINT level = 0; level < t.levels; ++level) {
      if (depth) {
        auto handle = Dsv();
        D3D12_DEPTH_STENCIL_VIEW_DESC view{};
        view.Format = DXGI_FORMAT_D32_FLOAT;
        view.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        gpu.device->CreateDepthStencilView(t.resource.Get(), &view, handle);
        t.dsvs.push_back(handle);
      } else {
        auto handle = Rtv();
        D3D12_RENDER_TARGET_VIEW_DESC view{};
        view.Format = f;
        view.ViewDimension = layers > 1 ? D3D12_RTV_DIMENSION_TEXTURE2DARRAY
                                        : D3D12_RTV_DIMENSION_TEXTURE2D;
        if (layers > 1) {
          view.Texture2DArray.MipSlice = level;
          view.Texture2DArray.FirstArraySlice = layer;
          view.Texture2DArray.ArraySize = 1;
        } else
          view.Texture2D.MipSlice = level;
        gpu.device->CreateRenderTargetView(t.resource.Get(), &view, handle);
        t.rtvs.push_back(handle);
      }
    }
}
void SceneBridge::State(Texture &t, D3D12_RESOURCE_STATES next, UINT level,
                        UINT layer) {
  Begin();
  const UINT sub = level + layer * t.levels;
  if (t.states[sub] == next)
    return;
  t.sampledLevels = std::min(t.sampledLevels,level);
  D3D12_RESOURCE_BARRIER barrier{};
  barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  barrier.Transition = {t.resource.Get(), sub, t.states[sub], next};
  gpu.commands->ResourceBarrier(1, &barrier);
  t.states[sub] = next;
}
void SceneBridge::CheckDefaultExtent() {
  // Native menus can resize the client after uploads begin. Check at the
  // first screen draw or viewport change, not once per mesh in that pass.
  RECT size{};
  if (GetClientRect(window, &size) &&
      (static_cast<UINT>(std::max<LONG>(1, size.right)) != gpu.width ||
       static_cast<UINT>(std::max<LONG>(1, size.bottom)) != gpu.height)) {
    Flush();
    Begin();
  }
  defaultExtentChecked = true;
}
void SceneBridge::BindTargets(bool waterNormals) {
  if (!boundFbo && !defaultExtentChecked) CheckDefaultExtent();
  auto &color = Color();
  const auto target = Target();
  State(color, D3D12_RESOURCE_STATE_RENDER_TARGET, target.level, target.layer);
  D3D12_CPU_DESCRIPTOR_HANDLE rtvsForDraw[2]{color.rtvs[target.level + target.layer * color.levels]};
  if (waterNormals) {
    if (!rayNormalsReady) {
      if (!rayNormals.resource || rayNormals.width != color.width || rayNormals.height != color.height)
        Allocate(rayNormals, color.width, color.height, rayNormalsFormat, false);
      State(rayNormals, D3D12_RESOURCE_STATE_RENDER_TARGET);
      constexpr float empty[4]{};
      gpu.commands->ClearRenderTargetView(rayNormals.rtvs[0], empty, 0, nullptr);
      rayNormalsReady = true;
    }
    rtvsForDraw[1] = rayNormals.rtvs[0];
  }
  const UINT targetCount = waterNormals ? 2 : 1;
  auto *depth = Depth();
  if (depth && depth->resource) {
    State(*depth, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    const auto dsv = depth->dsvs[0];
    gpu.commands->OMSetRenderTargets(targetCount, rtvsForDraw, FALSE, &dsv);
  } else
    gpu.commands->OMSetRenderTargets(targetCount, rtvsForDraw, FALSE, nullptr);
}

void SceneBridge::BufferData(GLenum target, GLsizeiptr size, const void *data) {
  if (size < 0 || static_cast<UINT64>(size) > UINT_MAX)
    throw std::runtime_error("Mesh exceeds the DX12 vertex-buffer view limit");
  Begin();
  const bool indices = target == GL_ELEMENT_ARRAY_BUFFER;
  auto &buffer = buffers[indices ? arrays[boundVao].elements : boundBuffer];
  if (buffer.resource)
    retired[gpu.frameIndex].push_back(buffer.resource);
  buffer.bytes = static_cast<UINT>(std::max<GLsizeiptr>(16, size));
  auto heap = Heap(D3D12_HEAP_TYPE_DEFAULT);
  auto desc = BufferDesc(buffer.bytes);
  const auto result = gpu.device->CreateCommittedResource(
            &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST,
            nullptr, IID_PPV_ARGS(&buffer.resource));
  if (FAILED(result)) {
    Check(gpu.device->GetDeviceRemovedReason(), "Device lost allocating mesh buffer");
    Check(result, "Allocate mesh buffer");
  }
  auto memory = Upload(buffer.bytes);
  if (data)
    std::memcpy(memory.first, data, static_cast<size_t>(size));
  else
    std::memset(memory.first, 0, buffer.bytes);
  gpu.commands->CopyBufferRegion(buffer.resource.Get(), 0, memory.resource,
                                 memory.offset, buffer.bytes);
  gpu.Transition(buffer.resource.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
                 indices ? D3D12_RESOURCE_STATE_INDEX_BUFFER : D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
}
void SceneBridge::DeleteBuffers(GLsizei n, const GLuint *ids) {
  // A streamed-out tile may still be referenced by commands on this queue.
  // Keep the resource until the recording (or last submitted) frame retires.
  for (int i = 0; i < n; ++i) {
    auto it = buffers.find(ids[i]);
    if (it == buffers.end()) continue;
    if (it->second.resource)
      retired[gpu.frameIndex].push_back(std::move(it->second.resource));
    buffers.erase(it);
  }
}
void SceneBridge::TexImage(GLenum target, GLint level, GLint internal,
                           GLsizei w, GLsizei h, GLenum format, GLenum type,
                           const void *data) {
  if (w <= 0 || h <= 0 || level < 0) {
    error = GL_INVALID_VALUE;
    return;
  }
  Begin();
  auto &texture = BoundTexture(target);
  const bool depth = internal == GL_DEPTH_COMPONENT24 ||
                     internal == GL_DEPTH_COMPONENT ||
                     internal == GL_DEPTH_COMPONENT32F;
  const auto native = depth                    ? DXGI_FORMAT_R32_TYPELESS
                      : internal == GL_RGBA32F ? DXGI_FORMAT_R32G32B32A32_FLOAT
                      : internal == GL_RGBA16F ? DXGI_FORMAT_R16G16B16A16_FLOAT
                                               : DXGI_FORMAT_R8G8B8A8_UNORM;
  const bool cube = target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X &&
                    target < GL_TEXTURE_CUBE_MAP_POSITIVE_X + 6;
  if (!texture.resource || texture.width != static_cast<UINT>(w << level) ||
      texture.height != static_cast<UINT>(h << level) ||
      texture.format != native || texture.layers != (cube ? 6u : 1u))
    Allocate(texture, w << level, h << level, native, depth, cube ? 6 : 1);
  if (!data)
    return;
  const UINT layer = cube ? target - GL_TEXTURE_CUBE_MAP_POSITIVE_X : 0,
             sub = level + layer * texture.levels;
  auto desc = texture.resource->GetDesc();
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
  UINT64 total = 0;
  gpu.device->GetCopyableFootprints(&desc, sub, 1, 0, &layout, nullptr, nullptr,
                                    &total);
  auto uploadMemory = Upload(total, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
  layout.Offset = uploadMemory.offset;
  const UINT channels = format == GL_RGB               ? 3
                        : format == GL_DEPTH_COMPONENT ? 1
                                                       : 4;
  const UINT sourceComponent = type == GL_FLOAT ? 4 : 1;
  const UINT sourcePitch =
      (w * channels * sourceComponent + unpack - 1) / unpack * unpack;
  // Matching formats need no component conversion. In particular, every
  // 960-wide TV frame is already aligned to the D3D12 row pitch.
  const bool direct = (format == GL_RGBA &&
                       ((native == DXGI_FORMAT_R8G8B8A8_UNORM && type == GL_UNSIGNED_BYTE) ||
                        (native == DXGI_FORMAT_R32G32B32A32_FLOAT && type == GL_FLOAT))) ||
                      (depth && format == GL_DEPTH_COMPONENT && type == GL_FLOAT);
  const size_t rowBytes = static_cast<size_t>(w) * channels * sourceComponent;
  if (direct && sourcePitch == rowBytes && layout.Footprint.RowPitch == rowBytes) {
    std::memcpy(uploadMemory.first, data, rowBytes * h);
  } else for (int y = 0; y < h; ++y) {
    const auto *srcRow = static_cast<const unsigned char *>(data) +
                         static_cast<size_t>(y) * sourcePitch;
    auto *dstRow = uploadMemory.first +
                   static_cast<size_t>(y) * layout.Footprint.RowPitch;
    if (direct) {
      std::memcpy(dstRow, srcRow, rowBytes);
      continue;
    }
    for (int x = 0; x < w; ++x) {
      float values[4] = {0, 0, 0, 1};
      for (UINT c = 0; c < channels; ++c) {
        const auto *p = srcRow + (x * channels + c) * sourceComponent;
        if (type == GL_FLOAT)
          std::memcpy(&values[c], p, 4);
        else
          values[c] = *p / 255.f;
      }
      auto *destination = dstRow + x * PixelBytes(native);
      if (native == DXGI_FORMAT_R16G16B16A16_FLOAT) {
        for (UINT c = 0; c < 4; ++c) {
          const auto value = Half(values[c]);
          std::memcpy(destination + c * 2, &value, 2);
        }
      } else if (native == DXGI_FORMAT_R32G32B32A32_FLOAT)
        std::memcpy(destination, values, 16);
      else if (depth)
        std::memcpy(destination, values, 4);
      else
        for (UINT c = 0; c < 4; ++c)
          destination[c] = static_cast<unsigned char>(
              std::clamp(values[c], 0.f, 1.f) * 255 + .5f);
    }
  }
  State(texture, D3D12_RESOURCE_STATE_COPY_DEST, level, layer);
  D3D12_TEXTURE_COPY_LOCATION source{};
  source.pResource = uploadMemory.resource;
  source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  source.PlacedFootprint = layout;
  D3D12_TEXTURE_COPY_LOCATION destination{};
  destination.pResource = texture.resource.Get();
  destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  destination.SubresourceIndex = sub;
  gpu.commands->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
  State(texture, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, level, layer);
}
void SceneBridge::CopyTexture(GLenum target, GLint level, GLint dx, GLint dy,
                              GLint sx, GLint sy, GLsizei w, GLsizei h) {
  Begin();
  auto &destination = BoundTexture(target);
  auto &source = destination.depth ? *Depth() : Color();
  const auto attachment = Target();
  const UINT sourceLevel = destination.depth ? 0 : attachment.level,
             sourceLayer = destination.depth ? 0 : attachment.layer;
  const UINT destinationLayer =
      target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X &&
              target < GL_TEXTURE_CUBE_MAP_POSITIVE_X + 6
          ? target - GL_TEXTURE_CUBE_MAP_POSITIVE_X
          : 0;
  State(source, D3D12_RESOURCE_STATE_COPY_SOURCE, sourceLevel, sourceLayer);
  State(destination, D3D12_RESOURCE_STATE_COPY_DEST, level, destinationLayer);
  D3D12_TEXTURE_COPY_LOCATION from{}, to{};
  from.pResource = source.resource.Get();
  from.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  from.SubresourceIndex = sourceLevel + sourceLayer * source.levels;
  to.pResource = destination.resource.Get();
  to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  to.SubresourceIndex = level + destinationLayer * destination.levels;
  const D3D12_BOX box{static_cast<UINT>(sx),     static_cast<UINT>(sy),     0,
                      static_cast<UINT>(sx + w), static_cast<UINT>(sy + h), 1};
  // Depth copies must cover the entire subresource under D3D12 rules.
  if (source.depth) {
    gpu.commands->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
  } else
    gpu.commands->CopyTextureRegion(&to, dx, dy, 0, &from, &box);
  State(destination, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, level,
        destinationLayer);
}
void SceneBridge::Clear(GLbitfield bits) {
  if (!boundFbo && recording) CheckDefaultExtent();
  else Begin();
  auto &color = Color();
  const auto target = Target();
  const auto rtv = color.rtvs[target.level + target.layer * color.levels];
  D3D12_RECT rect{scissor[0], scissor[1], scissor[0] + scissor[2],
                  scissor[1] + scissor[3]};
  if (bits & GL_COLOR_BUFFER_BIT) {
    State(color, D3D12_RESOURCE_STATE_RENDER_TARGET, target.level,
          target.layer);
    gpu.commands->ClearRenderTargetView(rtv, clearColor.data(),
                                        scissorTest ? 1 : 0,
                                        scissorTest ? &rect : nullptr);
  }
  auto *depth = Depth();
  if ((bits & GL_DEPTH_BUFFER_BIT) && depthMask && depth && depth->resource) {
    State(*depth, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    gpu.commands->ClearDepthStencilView(depth->dsvs[0], D3D12_CLEAR_FLAG_DEPTH,
                                        1, 0, scissorTest ? 1 : 0,
                                        scissorTest ? &rect : nullptr);
  }
}
void SceneBridge::Link(Program &program) {
  try {
    std::string vs, ps;
    for (auto id : program.shaders) {
      const auto &shader = shaders[id];
      if (shader.type == GL_VERTEX_SHADER)
        vs = shader.source;
      else
        ps = shader.source;
    }
    program.points = ps.find("gl_PointCoord") != std::string::npos;
    if (program.points) {
      for (size_t pos = 0;
           (pos = ps.find("gl_PointCoord", pos)) != std::string::npos;
           pos += 13)
        ps.replace(pos, 13, "dxPointCoord");
      const auto insert = ps.find('\n');
      ps.insert(insert + 1, "in vec2 dxPointCoord;\n");
      vs.insert(vs.find('\n') + 1, "out vec2 dxPointCoord;\n");
      const auto main = vs.find("void main"), brace = vs.find('{', main);
      if (brace == std::string::npos)
        throw std::runtime_error("Cannot find vertex entry point");
      vs.insert(brace + 1, "dxPointCoord=vec2(.5);\n");
    }
    TranslatedProgram translated{};
    if (!TranslateSceneShaders(vs.c_str(), ps.c_str(), &translated)) {
      const std::string message = translated.error
                                      ? translated.error
                                      : "Cannot translate scene shaders";
      FreeTranslatedProgram(&translated);
      throw std::runtime_error(message);
    }
    program.vertexHlsl = translated.vertex;
    program.fragmentHlsl = translated.fragment;
    FreeTranslatedProgram(&translated);
    AlignStageInputs(program.vertexHlsl, program.fragmentHlsl);
    program.vs.code = compiler.Compile(program.vertexHlsl, "vs_5_1");
    program.ps.code = compiler.Compile(program.fragmentHlsl, "ps_5_1");
    Reflect(program.vs, program);
    Reflect(program.ps, program);
    Com<ID3D11ShaderReflection> reflection;
    Check(D3DReflect(program.vs.code->GetBufferPointer(),
                     program.vs.code->GetBufferSize(),
                     IID_PPV_ARGS(&reflection)),
          "Reflect vertex layout");
    D3D11_SHADER_DESC desc{};
    reflection->GetDesc(&desc);
    for (UINT i = 0; i < desc.InputParameters; ++i) {
      D3D11_SIGNATURE_PARAMETER_DESC parameter{};
      reflection->GetInputParameterDesc(i, &parameter);
      if (parameter.SystemValueType != D3D_NAME_UNDEFINED)
        continue;
      const UINT components =
          std::popcount(static_cast<unsigned>(parameter.Mask));
      const DXGI_FORMAT formats[] = {
          DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_R32_FLOAT, DXGI_FORMAT_R32G32_FLOAT,
          DXGI_FORMAT_R32G32B32_FLOAT, DXGI_FORMAT_R32G32B32A32_FLOAT};
      if(parameter.SemanticIndex>=VertexArray::slotCount)
        throw std::runtime_error("Scene shader input exceeds vertex attribute slots");
      program.inputs.push_back({"TEXCOORD", parameter.SemanticIndex,
                                formats[components], parameter.SemanticIndex, 0,
                                D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0});
    }
    const auto reflectTextures=[&](std::vector<SamplerBinding>& bindings){
      reflection->GetDesc(&desc);
      for (UINT i = 0; i < desc.BoundResources; ++i) {
        D3D11_SHADER_INPUT_BIND_DESC binding{};
        reflection->GetResourceBindingDesc(i, &binding);
        if (binding.Type != D3D_SIT_TEXTURE)
          continue;
        std::string name = binding.Name;
        if (name.starts_with("tex_"))
          name.erase(0, 4);
        bindings.push_back({program.UniformLocation(name), binding.BindPoint, binding.Dimension});
      }
    };
    reflectTextures(program.vertexSamplers);
    Check(D3DReflect(program.ps.code->GetBufferPointer(),
                     program.ps.code->GetBufferSize(),
                     IID_PPV_ARGS(&reflection)),
          "Reflect scene textures");
    reflectTextures(program.samplers);
    D3D11_SHADER_DESC pixelShader{};
    reflection->GetDesc(&pixelShader);
    for (UINT i = 0; i < pixelShader.OutputParameters; ++i) {
      D3D11_SIGNATURE_PARAMETER_DESC output{};
      reflection->GetOutputParameterDesc(i, &output);
      if (output.SystemValueType == D3D_NAME_TARGET && output.SemanticIndex == 1)
        program.writesWaterNormal = true;
    }
    if (program.points) {
      const auto begin = program.vertexHlsl.find("struct SPIRV_Cross_Output"),
                 end = program.vertexHlsl.find("};", begin);
      const auto declaration =
          program.vertexHlsl.substr(begin, end + 2 - begin);
      std::ostringstream gs;
      gs << declaration
         << "\ncbuffer PointParameters:register(b3){float2 viewport;float "
            "pointSize;float unused;}\n"
         << "[maxvertexcount(4)] void main(point SPIRV_Cross_Output "
            "input[1],inout TriangleStream<SPIRV_Cross_Output> stream){"
         << "float2 "
            "corners[4]={float2(-1,-1),float2(-1,1),float2(1,-1),float2(1,1)};"
         << "float size=max(1,ceil(pointSize-.5));float2 "
            "window=(input[0].gl_Position.xy/"
            "input[0].gl_Position.w*float2(.5,-.5)+.5)*viewport;"
         << "float2 "
            "center=(fmod(size,2)>0?floor(window)+.5:floor(window+.5))/"
            "viewport;"
         << "[unroll]for(int i=0;i<4;++i){SPIRV_Cross_Output "
            "output=input[0];output.gl_Position.xy=((center-.5)*float2(2,-2)+"
            "corners[i]*size/"
            "viewport)*output.gl_Position.w;output.dxPointCoord=corners[i]*.5+."
            "5;stream.Append(output);}stream.RestartStrip();}";
      program.gs = compiler.Compile(gs.str(), "gs_5_1");
    }
    program.linked = true;
  } catch (const std::exception &failure) {
    program.log = failure.what();
    program.linked = false;
    std::cerr << "DX12 scene shader: " << program.log << "\n";
  }
}
void SceneBridge::SetUniform(GLint location, const void *value, UINT bytes) {
  if (!activeProgram || static_cast<size_t>(location) >= activeProgram->values.size())
    return;
  if (!bytes) return;
  if (!value || bytes > D3D12_REQ_CONSTANT_BUFFER_ELEMENT_COUNT * 16u) {
    error = GL_INVALID_VALUE;
    return;
  }
  auto &uniform = activeProgram->values[location];
  if (uniform.bytes == bytes && !std::memcmp(uniform.Data(), value, bytes)) return;
  uniform.Assign(value,bytes);
  if (uniform.vertex) activeProgram->vs.recordingId = 0;
  if (uniform.pixel) activeProgram->ps.recordingId = 0;
}
D3D12_GPU_VIRTUAL_ADDRESS SceneBridge::Constants(ShaderStage &stage,
                                                 const Program &program) {
  GLint guideOverlay = 0;
  if (stage.hasProjection && dlssFrame && program.guideOverlay >= 0) {
    const auto &guide = program.values[program.guideOverlay];
    if (guide.bytes >= sizeof(guideOverlay))
      std::memcpy(&guideOverlay, guide.Data(), sizeof(guideOverlay));
  }
  const bool jitterProjection = stage.hasProjection && dlssFrame && !guideOverlay &&
      viewport[2] == static_cast<GLint>(dlss.InputSize().x) &&
      viewport[3] == static_cast<GLint>(dlss.InputSize().y) && Color().layers == 1;
  const glm::vec2 shift = jitterProjection
      ? glm::vec2(-2 * dlssJitter.x / dlss.InputSize().x, 2 * dlssJitter.y / dlss.InputSize().y)
      : glm::vec2(0);
  if (stage.recordingId == recordingId && stage.jitter == shift) return stage.address;
  auto memory = Upload((stage.constants + 255) & ~255u);
  std::memset(memory.first, 0, stage.constants);
  for (const auto &variable : stage.uniforms) {
    const auto &value = program.values[variable.location];
    if (!value.bytes)
      continue;
    const auto *data = value.Data();
    glm::mat4 matrix;
    // Jitter the actual projection/ray inverse, never the finished image. GL
    // images use bottom-up Y; NGX receives top-down pixel jitter below.
    if (jitterProjection && variable.projection != UniformMember::Projection::None &&
        value.bytes == sizeof(matrix)) {
      glm::mat4 jitter(1);
      std::memcpy(&matrix, data, sizeof(matrix));
      jitter[3][0] = shift.x;
      jitter[3][1] = shift.y;
      matrix = variable.projection == UniformMember::Projection::Inverse
                   ? matrix * glm::inverse(jitter) : jitter * matrix;
      data = reinterpret_cast<const unsigned char *>(&matrix);
    }
    if (variable.type == D3D_SVC_MATRIX_COLUMNS ||
        variable.type == D3D_SVC_MATRIX_ROWS) {
      // SPIRV-Cross represents GLSL matrices transposed in HLSL's row-vector
      // algebra.
      for (UINT r = 0; r < variable.rows; ++r)
        for (UINT c = 0; c < variable.columns; ++c) {
          const UINT source = (r * variable.columns + c) * 4;
          const UINT destination = variable.type == D3D_SVC_MATRIX_COLUMNS
                                       ? c * 16 + r * 4
                                       : r * 16 + c * 4;
          if (source + 4 <= value.bytes)
            std::memcpy(memory.first + variable.offset + destination,
                        data + source, 4);
        }
    } else if (variable.elements && variable.columns > 0 && variable.columns < 4) {
      // Packed GL vec3 arrays (orbit parent origins) have a 12-byte stride.
      // Each HLSL constant-buffer array element starts a fresh 16-byte row.
      const UINT stride = variable.columns * sizeof(float);
      const UINT count = std::min(variable.elements,value.bytes / stride);
      for (UINT i = 0; i < count && i * 16 + stride <= variable.bytes; ++i)
        std::memcpy(memory.first + variable.offset + i * 16, data + i * stride, stride);
    } else
      std::memcpy(memory.first + variable.offset, data,
                  std::min(variable.bytes, value.bytes));
  }
  stage.recordingId = recordingId;
  stage.address = memory.second;
  stage.jitter = shift;
  return stage.address;
}

void SceneBridge::BindTextures(const Program &program, bool vertex) {
  TextureTable current;
  UINT key = 0;
  const auto state = vertex ? (D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE |
                               D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE)
                            : D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
  for (const auto &binding : vertex ? program.vertexSamplers : program.samplers) {
    const auto slot = binding.binding;
    if (slot >= current.views.size())
      throw std::runtime_error("Scene texture binding exceeds the root signature range");
    int unit = 0;
    const auto &value = program.values[binding.location];
    if (value.bytes >= sizeof(unit))
      std::memcpy(&unit, value.Data(), sizeof(unit));
    const auto &textureUnit = units[std::clamp(unit, 0, 31)];
    auto &view = current.views[slot];
    view.cube = binding.dimension == D3D_SRV_DIMENSION_TEXTURECUBE;
    const auto image = view.cube ? textureUnit.cube : textureUnit.image;
    key = (key ^ image) * 2654435761u;
    auto found = textures.find(image);
    if (found == textures.end() || !found->second.resource)
      continue;
    auto &texture = found->second;
    view.resource = texture.resource.Get();
    view.format = texture.depth ? DXGI_FORMAT_R32_FLOAT : texture.format;
    view.levels = texture.mips ? texture.levels : 1;
    // The image may have become a render target since the last bind. Resource
    // transitions are required even if the immutable descriptors can be reused.
    if (texture.sampledLevels < view.levels || (texture.sampledState & state) != state) {
      for (UINT layer = 0; layer < texture.layers; ++layer)
        for (UINT level = 0; level < view.levels; ++level)
          State(texture, state, level, layer);
      texture.sampledState = state;
      texture.sampledLevels = view.levels;
    }
    auto &sampler = current.sampling[slot];
    sampler.point = texture.minFilter == GL_NEAREST && texture.magFilter == GL_NEAREST;
    sampler.repeatU = texture.wrapS == GL_REPEAT;
    sampler.repeatV = texture.wrapT == GL_REPEAT;
    if (texture.minFilter == GL_LINEAR_MIPMAP_LINEAR ||
        texture.minFilter == GL_NEAREST_MIPMAP_LINEAR ||
        texture.minFilter == GL_LINEAR_MIPMAP_NEAREST)
      sampler.maxLod = view.levels - 1;
  }

  // Names select a bucket only. Validate all views and sampler states so
  // a collision, resized target or recycled name can only cause a miss.
  auto &cached = textureTables[key >> 26];
  const auto bind=[&](UINT index,D3D12_GPU_DESCRIPTOR_HANDLE handle){
    if(bound.tables[index]==handle.ptr)return;
    gpu.commands->SetGraphicsRootDescriptorTable(3+index,handle);
    bound.tables[index]=handle.ptr;
  };
  const UINT first = vertex ? 2 : 0;
  if (cached.recordingId == recordingId && cached.views == current.views &&
      cached.sampling == current.sampling) {
    ++reusedTables;
    bind(first,cached.resources);
    bind(first+1,cached.samplers);
    return;
  }
  ++createdTables;
  constexpr UINT count = static_cast<UINT>(std::tuple_size_v<SamplerSet>);
  if (srvCursor + count > (gpu.frameIndex + 1) * 32768)
    throw std::runtime_error("Scene descriptor budget exceeded");
  current.resources = Srv(srvCursor);
  for (const auto &slot : current.views) {
    D3D12_SHADER_RESOURCE_VIEW_DESC view{};
    view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    view.Format = slot.format;
    if (slot.cube) {
      view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
      view.TextureCube.MipLevels = slot.levels;
    } else {
      view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
      view.Texture2D.MipLevels = slot.levels;
    }
    gpu.device->CreateShaderResourceView(slot.resource, &view, SrvCpu(srvCursor++));
  }
  auto table = samplerTables.find(current.sampling);
  if (table == samplerTables.end()) {
    if (samplerCursor + count > 2048)
      throw std::runtime_error("Sampler combinations exceeded capacity");
    auto handle = samplers->GetGPUDescriptorHandleForHeapStart();
    handle.ptr += static_cast<UINT64>(samplerCursor) * samplerStride;
    for (const auto &slot : current.sampling) {
      D3D12_SAMPLER_DESC sampler{};
      sampler.Filter = slot.point ? D3D12_FILTER_MIN_MAG_MIP_POINT
                                  : D3D12_FILTER_MIN_MAG_MIP_LINEAR;
      sampler.AddressU = slot.repeatU ? D3D12_TEXTURE_ADDRESS_MODE_WRAP
                                      : D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
      sampler.AddressV = slot.repeatV ? D3D12_TEXTURE_ADDRESS_MODE_WRAP
                                      : D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
      sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
      sampler.MaxLOD = static_cast<float>(slot.maxLod);
      sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
      sampler.MaxAnisotropy = 1;
      gpu.device->CreateSampler(&sampler, SamplerCpu(samplerCursor++));
    }
    table = samplerTables.emplace(current.sampling, handle).first;
  }
  current.samplers = table->second;
  current.recordingId = recordingId;
  cached = current;
  bind(first,current.resources);
  bind(first+1,current.samplers);
}
namespace {
D3D12_BLEND Blend(GLenum value) {
  switch (value) {
  case GL_ZERO:
    return D3D12_BLEND_ZERO;
  case GL_ONE:
    return D3D12_BLEND_ONE;
  case GL_SRC_ALPHA:
    return D3D12_BLEND_SRC_ALPHA;
  case GL_ONE_MINUS_SRC_ALPHA:
    return D3D12_BLEND_INV_SRC_ALPHA;
  case GL_SRC_COLOR:
    return D3D12_BLEND_SRC_COLOR;
  case GL_ONE_MINUS_SRC_COLOR:
    return D3D12_BLEND_INV_SRC_COLOR;
  case GL_DST_ALPHA:
    return D3D12_BLEND_DEST_ALPHA;
  case GL_ONE_MINUS_DST_ALPHA:
    return D3D12_BLEND_INV_DEST_ALPHA;
  default:
    throw std::runtime_error("Unsupported scene blend factor");
  }
}
} // namespace
ID3D12PipelineState* SceneBridge::Pipeline(Program &program, GLenum mode, bool waterNormals, int streamSemantic,int auxiliarySemantic, RasterState state) {
  // Keep per-draw cache hits allocation-free. Disabled blend factors cannot
  // affect the result, even when the last draw used a different blend mode.
  if(!state.blending){
    state.src=state.srcAlpha=GL_ONE;
    state.dst=state.dstAlpha=GL_ZERO;
  }
  PipelineKey key{state,mode,waterNormals,rayOnly,streamSemantic,auxiliarySemantic};
  const auto &vao = arrays[boundVao];
  constexpr DXGI_FORMAT floatFormats[]{DXGI_FORMAT_UNKNOWN,DXGI_FORMAT_R32_FLOAT,
      DXGI_FORMAT_R32G32_FLOAT,DXGI_FORMAT_R32G32B32_FLOAT,DXGI_FORMAT_R32G32B32A32_FLOAT};
  for (const auto &input : program.inputs) {
    const auto &attribute = vao.attributes[input.InputSlot];
    const auto format=attribute.enabled && attribute.components>=1 && attribute.components<=4
        ? floatFormats[attribute.components] : input.Format;
    key.layout[input.InputSlot]={format,static_cast<UINT>(attribute.offset),attribute.divisor};
  }
  const auto existing = program.pipelines.find(key);
  if (existing != program.pipelines.end())
    return existing->second.Get();
  auto inputs=program.inputs;
  for(auto &input:inputs){
    const auto& slot=key.layout[input.InputSlot];
    input.Format=slot.format;
    input.AlignedByteOffset=slot.offset;
    input.InputSlotClass=slot.divisor?D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA:D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA;
    input.InstanceDataStepRate=slot.divisor;
  }
  D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};
  p.pRootSignature = root.Get();
  p.VS = {program.vs.code->GetBufferPointer(),
          program.vs.code->GetBufferSize()};
  if (!rayOnly) p.PS = {program.ps.code->GetBufferPointer(),program.ps.code->GetBufferSize()};
  const D3D12_SO_DECLARATION_ENTRY entries[]{
    {0,"TEXCOORD",static_cast<UINT>(std::max(0,streamSemantic)),0,3,0},
    {0,auxiliarySemantic>=0?"TEXCOORD":nullptr,static_cast<UINT>(std::max(0,auxiliarySemantic)),0,1,0}};
  const UINT streamStride=SurfaceRayTracing::vertexStride;
  if (streamSemantic >= 0) p.StreamOutput = {entries,2,&streamStride,1,rayOnly ? D3D12_SO_NO_RASTERIZED_STREAM : 0u};
  if (mode == GL_POINTS && program.gs)
    p.GS = {program.gs->GetBufferPointer(), program.gs->GetBufferSize()};
  p.InputLayout = {inputs.data(), static_cast<UINT>(inputs.size())};
  p.RasterizerState.FillMode =
      state.fill == GL_LINE ? D3D12_FILL_MODE_WIREFRAME : D3D12_FILL_MODE_SOLID;
  p.RasterizerState.CullMode =
      state.culling ? D3D12_CULL_MODE_BACK : D3D12_CULL_MODE_NONE;
  p.RasterizerState.DepthClipEnable = TRUE;
  p.DepthStencilState.DepthEnable = !rayOnly && state.test && state.depth;
  p.DepthStencilState.DepthWriteMask =
      state.write ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
  p.DepthStencilState.DepthFunc = static_cast<D3D12_COMPARISON_FUNC>(state.compare-GL_NEVER+1);
  p.DSVFormat = !rayOnly && state.depth ? DXGI_FORMAT_D32_FLOAT : DXGI_FORMAT_UNKNOWN;
  auto &b = p.BlendState.RenderTarget[0];
  b.BlendEnable = state.blending;
  b.SrcBlend = Blend(state.src);
  b.DestBlend = Blend(state.dst);
  b.BlendOp = D3D12_BLEND_OP_ADD;
  b.SrcBlendAlpha = Blend(state.srcAlpha);
  b.DestBlendAlpha = Blend(state.dstAlpha);
  b.BlendOpAlpha = D3D12_BLEND_OP_ADD;
  b.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
  p.NumRenderTargets = rayOnly ? 0 : 1;
  p.RTVFormats[0] = rayOnly ? DXGI_FORMAT_UNKNOWN : state.format;
  if (waterNormals) {
    p.NumRenderTargets = 2;
    p.RTVFormats[1] = rayNormalsFormat;
    p.BlendState.IndependentBlendEnable = TRUE;
    auto& normals = p.BlendState.RenderTarget[1];
    normals = b;
    normals.BlendEnable = FALSE;
  }
  p.SampleMask = UINT_MAX;
  p.SampleDesc.Count = 1;
  p.PrimitiveTopologyType =
      mode == GL_POINTS ? D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT
      : mode == GL_LINES || mode == GL_LINE_STRIP || mode == GL_LINE_LOOP
          ? D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE
          : D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
  Com<ID3D12PipelineState> pipeline;
  const auto result =
      gpu.device->CreateGraphicsPipelineState(&p, IID_PPV_ARGS(&pipeline));
  if (FAILED(result)) {
    gpu.ErrorCount();
    std::cerr << "Failed scene program=" << boundProgram
              << " format=" << p.RTVFormats[0] << "\n";
  }
  Check(result, "Create shared scene pipeline");
  return program.pipelines.emplace(key,std::move(pipeline)).first->second.Get();
}
void SceneBridge::Draw(GLenum mode, GLint first, GLsizei count,
                       GLsizei instances, std::span<const VertexRange> remainingPoints, bool indexed) {
  if (count <= 0 || instances <= 0)
    return;
  Begin();
  if (!activeProgram)
    throw std::runtime_error("Drawing without a scene shader");
  auto &program = *activeProgram;
  if (!program.linked)
    throw std::runtime_error("Drawing an unlinked scene shader: " +
                             program.log);
  D3D12_STREAM_OUTPUT_BUFFER_VIEW stream{};
  int streamSemantic=-1,auxiliarySemantic=-1;
  if (mode==GL_TRIANGLES && rays.Capturing() && rayMaterial.kind!=RayKind::None && UINT64(count)*instances<=UINT_MAX) {
    streamSemantic=RayPositionSemantic(program,rayMaterial.space);
    if(streamSemantic>=0){
      // The fourth stream component is available on dry geometry. Only a
      // liquid mask requires non-opaque ray traversal.
      const bool liquid=rayMaterial.capturesWaterNormal || rayMaterial.kind==RayKind::Bottom;
      if(liquid)auxiliarySemantic=RayStreamSemantic(program,program.rayLiquidSemantic," rayLiquid ");
      else if(rayMaterial.capturesFinish)
        auxiliarySemantic=RayStreamSemantic(program,program.rayNormalSemantic," rayShipNormal ");
      auto material=rayMaterial;
      material.vertexNormals=!liquid && auxiliarySemantic>=0;
      stream=rays.Append(static_cast<UINT>(UINT64(count)*instances),material,liquid && auxiliarySemantic>=0);
    }
    if(!stream.BufferLocation)streamSemantic=auxiliarySemantic=-1;
  }
  if(rayOnly && streamSemantic<0)return;
  const bool waterNormals = !rayOnly && streamSemantic>=0 &&
                            (rayMaterial.capturesWaterNormal || rayMaterial.capturesFinish || rayMaterial.kind==RayKind::Helmet) &&
                            program.writesWaterNormal && Color().layers == 1 && Target().level == 0;
  if(rayOnly)gpu.commands->OMSetRenderTargets(0,nullptr,FALSE,nullptr);
  else BindTargets(waterNormals);
  if (!sceneBindings) {
    ID3D12DescriptorHeap *heaps[] = {srvs.Get(), samplers.Get()};
    gpu.commands->SetDescriptorHeaps(2, heaps);
    gpu.commands->SetGraphicsRootSignature(root.Get());
    bound = {};
    sceneBindings = true;
  }
  const auto bindConstants=[&](UINT slot, ShaderStage& stage){
    const auto address=Constants(stage,program);
    if(bound.constants[slot]!=address){
      gpu.commands->SetGraphicsRootConstantBufferView(slot,address);
      bound.constants[slot]=address;
    }
  };
  bindConstants(0,program.vs);
  bindConstants(1,program.ps);
  if (mode == GL_POINTS && program.gs) {
    auto point = Upload(256);
    const float pointValues[] = {static_cast<float>(viewport[2]),
                                 static_cast<float>(viewport[3]), pointSize, 0};
    std::memcpy(point.first, pointValues, sizeof(pointValues));
    gpu.commands->SetGraphicsRootConstantBufferView(2, point.second);
  }
  if(!program.samplers.empty())BindTextures(program);
  if(!program.vertexSamplers.empty())BindTextures(program,true);
  auto *pipeline=Pipeline(program,mode,waterNormals,streamSemantic,auxiliarySemantic,
      {Color().format,Depth()!=nullptr,depthTest,depthMask,blend,cull,polygon,depthFunction,
       sourceRgb,destRgb,sourceAlpha,destAlpha});
  const bool firstDraw=!bound.pipeline;
  if(pipeline!=bound.pipeline){
    gpu.commands->SetPipelineState(pipeline);
    bound.pipeline=pipeline;
  }
  if(firstDraw || viewport!=bound.viewport){
    const D3D12_VIEWPORT vp{static_cast<float>(viewport[0]),static_cast<float>(viewport[1]),
                            static_cast<float>(viewport[2]),static_cast<float>(viewport[3]),0,1};
    gpu.commands->RSSetViewports(1, &vp);
    bound.viewport=viewport;
  }
  D3D12_RECT rect{viewport[0], viewport[1], viewport[0] + viewport[2],
                  viewport[1] + viewport[3]};
  if (scissorTest) {
    rect.left = std::max<LONG>(rect.left, scissor[0]);
    rect.top = std::max<LONG>(rect.top, scissor[1]);
    rect.right = std::min<LONG>(rect.right, scissor[0] + scissor[2]);
    rect.bottom = std::min<LONG>(rect.bottom, scissor[1] + scissor[3]);
  }
  if(firstDraw || rect.left!=bound.clip.left || rect.right!=bound.clip.right ||
     rect.top!=bound.clip.top || rect.bottom!=bound.clip.bottom){
    gpu.commands->RSSetScissorRects(1, &rect);
    bound.clip=rect;
  }
  auto &vao = arrays[boundVao];
  for (const auto &input : program.inputs) {
    const auto &attribute = vao.attributes[input.InputSlot];
    D3D12_VERTEX_BUFFER_VIEW view{};
    auto found=attribute.enabled?buffers.find(attribute.buffer):buffers.end();
    if (found!=buffers.end() && found->second.resource) {
      const auto &buffer = found->second;
      view.BufferLocation = buffer.resource->GetGPUVirtualAddress();
      view.SizeInBytes = buffer.bytes;
      view.StrideInBytes =
          attribute.stride ? attribute.stride : attribute.components * 4;
    } else {
      view.BufferLocation = zeroBuffer->GetGPUVirtualAddress();
      view.SizeInBytes = 16;
      view.StrideInBytes = 0;
    }
    auto &stored=bound.vertices[input.InputSlot];
    if(stored.BufferLocation!=view.BufferLocation || stored.SizeInBytes!=view.SizeInBytes ||
       stored.StrideInBytes!=view.StrideInBytes){
      gpu.commands->IASetVertexBuffers(input.InputSlot,1,&view);
      stored=view;
    }
  }
  const auto topology = mode == GL_POINTS  ? D3D_PRIMITIVE_TOPOLOGY_POINTLIST
                        : mode == GL_LINES ? D3D_PRIMITIVE_TOPOLOGY_LINELIST
                        : mode == GL_LINE_STRIP || mode == GL_LINE_LOOP
                            ? D3D_PRIMITIVE_TOPOLOGY_LINESTRIP
                        : mode == GL_TRIANGLE_STRIP
                            ? D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP
                            : D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
  if(topology!=bound.topology){
    gpu.commands->IASetPrimitiveTopology(topology);
    bound.topology=topology;
  }
  if(streamSemantic>=0)gpu.commands->SOSetTargets(0,1,&stream);
  if(indexed){
    const auto &indices=buffers.at(vao.elements);
    if(!indices.resource || first<0 || UINT64(first)+count>indices.bytes/sizeof(GLuint))
      throw std::runtime_error("Invalid indexed scene draw");
    const D3D12_INDEX_BUFFER_VIEW view{
        indices.resource->GetGPUVirtualAddress(),indices.bytes,DXGI_FORMAT_R32_UINT};
    if(bound.indices.BufferLocation!=view.BufferLocation || bound.indices.SizeInBytes!=view.SizeInBytes){
      gpu.commands->IASetIndexBuffer(&view);
      bound.indices=view;
    }
    gpu.commands->DrawIndexedInstanced(count,instances,first,0,0);
  }else gpu.commands->DrawInstanced(count,instances,first,0);
  for(const auto& range:remainingPoints)
    gpu.commands->DrawInstanced(range.end-range.first,instances,range.first,0);
  if(streamSemantic>=0){
    const D3D12_STREAM_OUTPUT_BUFFER_VIEW unused{};
    gpu.commands->SOSetTargets(0,1,&unused);
  }
}

bool SceneBridge::StartRays(const RayView& view) {
  if (!rayEnabled || !rays.Available() || rays.Capturing()) return false;
  rayMaterial = {};
  rayOnly = false;
  rayNormalsReady = false;
  const auto zeros = Upload(SurfaceRayTracing::counterBytes);
  auto settings = view;
  if (dlssFrame && viewport[2] == static_cast<GLint>(dlss.InputSize().x) &&
      viewport[3] == static_cast<GLint>(dlss.InputSize().y)) {
    glm::mat4 jitter(1);
    jitter[3][0] = -2 * dlssJitter.x / dlss.InputSize().x;
    jitter[3][1] = 2 * dlssJitter.y / dlss.InputSize().y;
    settings.viewProjection = jitter * settings.viewProjection;
  }
  return rays.Start(gpu.frameIndex, settings, {zeros.first, zeros.resource, zeros.offset, zeros.second});
}

int SceneBridge::RayPositionSemantic(Program& program,RaySpace space) {
  const char* varying=space==RaySpace::World ? " FragPos " :
      space==RaySpace::RelativeMetres ? " relativeMetres " : " relativePosition ";
  return RayStreamSemantic(program,program.raySemantics[static_cast<unsigned>(space)],varying);
}

int SceneBridge::RayStreamSemantic(Program& program,int& index,const char* varying) {
  if(index!=-2)return index;
  index=-1;
  const auto output=program.vertexHlsl.find("struct SPIRV_Cross_Output");
  if(output==std::string::npos)return index;
  const auto field=program.vertexHlsl.find(varying,output);
  if(field==std::string::npos || field>program.vertexHlsl.find("};",output))return index;
  const auto semantic=program.vertexHlsl.find("TEXCOORD",field);
  if(semantic!=std::string::npos && semantic<program.vertexHlsl.find(';',field))
    index=std::stoi(program.vertexHlsl.substr(semantic+8));
  return index;
}

bool SceneBridge::FinishRays(unsigned environment) {
  if (!rays.Capturing()) return false;
  rayMaterial = {};
  rayOnly = false;
  if (!rays.HasGeometry()) {
    rays.Cancel();
    return false;
  }
  auto& color = Color();
  auto* depth = Depth();
  const auto attachment = Target();
  if (!color.resource || !depth || !depth->resource || attachment.level || attachment.layer ||
      color.format != DXGI_FORMAT_R16G16B16A16_FLOAT || viewport[0]<0 || viewport[1]<0 ||
      viewport[2]<=0 || viewport[3]<=0 || viewport[0]+viewport[2]>static_cast<int>(color.width) ||
      viewport[1]+viewport[3]>static_cast<int>(color.height)) {
    rays.Cancel();
    return false;
  }
  if (!rayOutput.resource || rayOutput.width != color.width || rayOutput.height != color.height) {
    Allocate(rayOutput, color.width, color.height, color.format, false, 1, true);
    Allocate(raySamples, color.width, color.height, color.format, false, 1, true);
    Allocate(rayGuides, color.width, color.height, color.format, false, 1, true);
  }
  gpu.commands->OMSetRenderTargets(0, nullptr, FALSE, nullptr);
  State(color, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  State(*depth, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  State(rayOutput, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
  State(raySamples, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
  State(rayGuides, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
  if (srvCursor + 7 > (gpu.frameIndex+1)*32768) {
    rays.Cancel();
    return false;
  }
  const UINT descriptors = srvCursor;
  srvCursor += 7;
  ID3D12Resource* sky = nullptr;
  auto image = textures.find(environment);
  if (image != textures.end() && image->second.resource && image->second.layers == 6) {
    auto& cube = image->second;
    for (UINT face = 0; face < 6; ++face)
      State(cube, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, 0, face);
    sky = cube.resource.Get();
  }
  if (rayNormalsReady)State(rayNormals, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  const glm::uvec4 region(viewport[0], viewport[1], viewport[2], viewport[3]);
  sceneBindings = false;
  const bool traced = rays.Resolve([&](UINT64 bytes) {
    const auto memory = Upload(bytes);
    return SurfaceRayTracing::Upload{memory.first, memory.resource, memory.offset, memory.second};
  }, color.resource.Get(), depth->resource.Get(), sky, rayNormalsReady ? rayNormals.resource.Get() : nullptr,
      rayOutput.resource.Get(), raySamples.resource.Get(), rayGuides.resource.Get(),
      srvs.Get(), SrvCpu(descriptors), Srv(descriptors), srvStride, region);
  if (!traced) return false;
  State(raySamples, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  State(rayGuides, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  State(rayOutput, D3D12_RESOURCE_STATE_COPY_SOURCE);
  State(color, D3D12_RESOURCE_STATE_COPY_DEST);
  D3D12_TEXTURE_COPY_LOCATION from{}, to{};
  from.pResource = rayOutput.resource.Get();
  to.pResource = color.resource.Get();
  from.Type = to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  const D3D12_BOX box{region.x,region.y,0,region.x+region.z,region.y+region.w,1};
  gpu.commands->CopyTextureRegion(&to, region.x, region.y, 0, &from, &box);
  return true;
}

void SceneBridge::Blit(Texture &texture, UINT sourceLevel,
                       D3D12_CPU_DESCRIPTOR_HANDLE target, DXGI_FORMAT format,
                       UINT w, UINT h, bool flip, Texture* alpha) {
  Begin();
  if (!utilityRoot) {
    D3D12_DESCRIPTOR_RANGE range{};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = 2;
    D3D12_ROOT_PARAMETER parameters[2]{};
    parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    parameters[0].Constants.Num32BitValues = 2;
    parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    parameters[1].DescriptorTable = {1, &range};
    parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    D3D12_STATIC_SAMPLER_DESC sampler{};
    sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = sampler.AddressV = sampler.AddressW =
        D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.MaxLOD = D3D12_FLOAT32_MAX;
    sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    D3D12_ROOT_SIGNATURE_DESC desc{};
    desc.NumParameters = 2;
    desc.pParameters = parameters;
    desc.NumStaticSamplers = 1;
    desc.pStaticSamplers = &sampler;
    Com<ID3DBlob> code, error;
    Check(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1,
                                      &code, &error),
          "Serialize image utility root");
    Check(gpu.device->CreateRootSignature(0, code->GetBufferPointer(),
                                          code->GetBufferSize(),
                                          IID_PPV_ARGS(&utilityRoot)),
          "Create image utility root");
  }
  auto pipeline = utilityPipelines.find(format);
  if (pipeline == utilityPipelines.end()) {
    const std::string source =
        R"(Texture2D<float4> image:register(t0);Texture2D<float4> alphaImage:register(t1);SamplerState sampling:register(s0);cbuffer Options:register(b0){float flip;float preserveAlpha;};
struct Pixel{float4 position:SV_Position;float2 uv:TEXCOORD0;};
Pixel main(uint id:SV_VertexID){Pixel p;p.uv=float2((id<<1)&2,id&2);p.position=float4(p.uv*float2(2,-2)+float2(-1,1),0,1);return p;})";
    const std::string pixel =
        R"(Texture2D<float4> image:register(t0);Texture2D<float4> alphaImage:register(t1);SamplerState sampling:register(s0);cbuffer Options:register(b0){float flip;float preserveAlpha;};
struct Pixel{float4 position:SV_Position;float2 uv:TEXCOORD0;};
float4 main(Pixel p):SV_Target{float2 uv=float2(p.uv.x,flip>0?1-p.uv.y:p.uv.y);float4 color=image.SampleLevel(sampling,uv,0);if(preserveAlpha>0){uint w,h;alphaImage.GetDimensions(w,h);color.a=alphaImage.Load(int3(min(uint2(saturate(uv)*float2(w,h)),uint2(w-1,h-1)),0)).a;}return color;})";
    const auto vs = compiler.Compile(source, "vs_5_1"), ps = compiler.Compile(pixel, "ps_5_1");
    D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};
    p.pRootSignature = utilityRoot.Get();
    p.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
    p.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
    p.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    p.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    p.RasterizerState.DepthClipEnable = TRUE;
    p.BlendState.RenderTarget[0].RenderTargetWriteMask =
        D3D12_COLOR_WRITE_ENABLE_ALL;
    p.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    p.SampleMask = UINT_MAX;
    p.NumRenderTargets = 1;
    p.RTVFormats[0] = format;
    p.SampleDesc.Count = 1;
    Com<ID3D12PipelineState> created;
    Check(gpu.device->CreateGraphicsPipelineState(&p, IID_PPV_ARGS(&created)),
          "Create image utility pipeline");
    pipeline = utilityPipelines.emplace(format, created).first;
  }
  State(texture, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, sourceLevel);
  if(srvCursor+2>(gpu.frameIndex+1)*32768)throw std::runtime_error("Image utility descriptor budget exceeded");
  const UINT descriptor = srvCursor;srvCursor+=2;
  D3D12_SHADER_RESOURCE_VIEW_DESC view{};
  view.Format = texture.format;
  view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
  view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  view.Texture2D.MostDetailedMip = sourceLevel;
  view.Texture2D.MipLevels = 1;
  gpu.device->CreateShaderResourceView(texture.resource.Get(), &view,
                                       SrvCpu(descriptor));
  if(alpha)State(*alpha,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  view.Format=alpha?alpha->format:DXGI_FORMAT_R16G16B16A16_FLOAT;
  view.Texture2D.MostDetailedMip=0;view.Texture2D.MipLevels=1;
  gpu.device->CreateShaderResourceView(alpha?alpha->resource.Get():nullptr,&view,SrvCpu(descriptor+1));
  ID3D12DescriptorHeap *heaps[] = {srvs.Get()};
  sceneBindings = false;
  gpu.commands->SetDescriptorHeaps(1, heaps);
  gpu.commands->SetGraphicsRootSignature(utilityRoot.Get());
  const float values[] = {flip ? 1.f : 0.f,alpha ? 1.f : 0.f};
  gpu.commands->SetGraphicsRoot32BitConstants(0, 2, values, 0);
  gpu.commands->SetGraphicsRootDescriptorTable(1, Srv(descriptor));
  gpu.commands->SetPipelineState(pipeline->second.Get());
  gpu.commands->OMSetRenderTargets(1, &target, FALSE, nullptr);
  const D3D12_VIEWPORT vp{0, 0, static_cast<float>(w), static_cast<float>(h),
                          0, 1};
  const D3D12_RECT rect{0, 0, static_cast<LONG>(w), static_cast<LONG>(h)};
  gpu.commands->RSSetViewports(1, &vp);
  gpu.commands->RSSetScissorRects(1, &rect);
  gpu.commands->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  gpu.commands->DrawInstanced(3, 1, 0, 0);
}
void SceneBridge::GenerateMips(Texture &texture) {
  for (UINT level = 1; level < texture.levels; ++level) {
    State(texture, D3D12_RESOURCE_STATE_RENDER_TARGET, level);
    Blit(texture, level - 1, texture.rtvs[level], texture.format,
         std::max(1u, texture.width >> level),
         std::max(1u, texture.height >> level), false);
    State(texture, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, level);
  }
  texture.mips = true;
}
glm::uvec2 SceneBridge::PrepareReconstruction(unsigned w, unsigned h, bool unchanged) {
  dlssFrame=false;
  if (dlssMode == DlssMode::Off || !dlss.Available()) {
    if(preparedMode != DlssMode::Off) {
      Finish(); dlss.ReleaseFeature(); preparedMode=DlssMode::Off;
      RecycleViews(dlssOutput); RecycleViews(dlssMotion);
      dlssOutput={}; dlssMotion={};
    }
    return {w,h};
  }
  if(preparedMode!=dlssMode || dlssExtent!=glm::uvec2(w,h)) {
    Finish(); Begin();
    if(!dlss.Prepare(gpu.commands.Get(),dlssMode,w,h)) return {w,h};
    dlssExtent={w,h}; preparedMode=dlssMode; stableFrames=0;
    const auto input=dlss.InputSize();
    Allocate(dlssOutput,w,h,DXGI_FORMAT_R16G16B16A16_FLOAT,false,1,true);
    Allocate(dlssMotion,input.x,input.y,DXGI_FORMAT_R16G16_FLOAT,false);
    unchanged=false;
  }
  if(!unchanged)stableFrames=0;
  dlssReset=!unchanged || stableFrames==0;
  if(stableFrames<32) {
    const auto halton=[](unsigned index,unsigned base){float value=0,weight=1;while(index){weight/=base;value+=weight*(index%base);index/=base;}return value;};
    dlssJitter={halton(stableFrames+1,2)-.5f,halton(stableFrames+1,3)-.5f};
    ++stableFrames;
    dlssFrame=true;
  }
  return dlss.InputSize();
}
bool SceneBridge::ResolveReconstruction(unsigned color, unsigned depth, unsigned destination, float dt) {
  if(!dlssFrame)return false;
  dlssFrame=false; // Exposure, camera optics and UI never receive projection jitter.
  auto& input=textures.at(color);
  auto& guide=textures.at(depth);
  auto& result=textures.at(destination);
  if(result.width!=dlssExtent.x || result.height!=dlssExtent.y)
    Allocate(result,dlssExtent.x,dlssExtent.y,DXGI_FORMAT_R16G16B16A16_FLOAT,false);
  State(dlssMotion,D3D12_RESOURCE_STATE_RENDER_TARGET);
  const float zero[4]{};
  gpu.commands->ClearRenderTargetView(dlssMotion.rtvs[0],zero,0,nullptr);
  State(input,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  State(guide,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  State(dlssMotion,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  State(dlssOutput,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
  // Zero non-jittered motion is exact for an unchanged scene. Changed scenes
  // reset history until all moving emitters, terrain and Kerr paths have
  // matching velocities; never silently supply fictitious zero velocities.
  sceneBindings = false;
  const bool evaluated=dlss.Evaluate(gpu.commands.Get(),input.resource.Get(),guide.resource.Get(),
      dlssMotion.resource.Get(),dlssOutput.resource.Get(),dlssJitter,dlssReset,dt);
  D3D12_RESOURCE_BARRIER barrier{};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
  barrier.UAV.pResource=dlssOutput.resource.Get();gpu.commands->ResourceBarrier(1,&barrier);
  State(result,D3D12_RESOURCE_STATE_RENDER_TARGET);
  Blit(evaluated?dlssOutput:input,0,result.rtvs[0],result.format,result.width,result.height,false,&input);
  State(result,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  if(!evaluated){dlssMode=DlssMode::Off;stableFrames=0;}
  return true;
}
void SceneBridge::Present() {
  Begin();
  gpu.Transition(gpu.buffers[gpu.frameIndex].Get(),
                 D3D12_RESOURCE_STATE_PRESENT,
                 D3D12_RESOURCE_STATE_RENDER_TARGET);
  Blit(defaultColor, 0, gpu.Rtv(gpu.frameIndex), DXGI_FORMAT_R8G8B8A8_UNORM,
       gpu.width, gpu.height, true);
  gpu.Transition(gpu.buffers[gpu.frameIndex].Get(),
                 D3D12_RESOURCE_STATE_RENDER_TARGET,
                 D3D12_RESOURCE_STATE_PRESENT);
  gpu.Submit(true, vsync);
  recording = false;
}
std::vector<unsigned char> SceneBridge::Read(Texture &texture, UINT level,
                                             UINT layer, UINT &pitch) {
  Begin();
  const auto description = texture.resource->GetDesc();
  const UINT sub = level + layer * texture.levels;
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
  UINT64 total = 0;
  gpu.device->GetCopyableFootprints(&description, sub, 1, 0, &layout, nullptr,
                                    nullptr, &total);
  pitch = layout.Footprint.RowPitch;
  Com<ID3D12Resource> readback;
  auto heap = Heap(D3D12_HEAP_TYPE_READBACK);
  auto desc = BufferDesc(total);
  Check(gpu.device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
                                            D3D12_RESOURCE_STATE_COPY_DEST,
                                            nullptr, IID_PPV_ARGS(&readback)),
        "Create scene test readback");
  const auto prior = texture.states[sub];
  State(texture, D3D12_RESOURCE_STATE_COPY_SOURCE, level, layer);
  D3D12_TEXTURE_COPY_LOCATION from{}, to{};
  from.pResource = texture.resource.Get();
  from.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  from.SubresourceIndex = sub;
  to.pResource = readback.Get();
  to.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  to.PlacedFootprint = layout;
  gpu.commands->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
  State(texture, prior, level, layer);
  Flush();
  void *data = nullptr;
  D3D12_RANGE range{0, static_cast<SIZE_T>(total)};
  Check(readback->Map(0, &range, &data), "Map scene test readback");
  std::vector<unsigned char> bytes(static_cast<size_t>(total));
  std::memcpy(bytes.data(), data, bytes.size());
  D3D12_RANGE empty{0, 0};
  readback->Unmap(0, &empty);
  return bytes;
}
namespace {
void Pixel(const unsigned char *source, DXGI_FORMAT format, float *result) {
  result[0] = result[1] = result[2] = 0;
  result[3] = 1;
  if (format == DXGI_FORMAT_R16G16B16A16_FLOAT)
    for (UINT c = 0; c < 4; ++c) {
      unsigned short value;
      std::memcpy(&value, source + c * 2, 2);
      result[c] = Unhalf(value);
    }
  else if (format == DXGI_FORMAT_R32G32B32A32_FLOAT)
    std::memcpy(result, source, 16);
  else if (format == DXGI_FORMAT_R32_TYPELESS)
    std::memcpy(result, source, 4);
  else
    for (UINT c = 0; c < 4; ++c)
      result[c] = source[c] / 255.f;
}
void StorePixel(unsigned char *destination, const float *values, UINT channels,
                GLenum type) {
  for (UINT c = 0; c < channels; ++c)
    if (type == GL_FLOAT)
      std::memcpy(destination + c * 4, values + c, 4);
    else
      destination[c] = static_cast<unsigned char>(
          std::clamp(values[c], 0.f, 1.f) * 255 + .5f);
}
} // namespace
void SceneBridge::GetTexture(GLenum target, GLint level, GLenum format,
                             GLenum type, void *output) {
  auto &texture = BoundTexture(target);
  UINT pitch = 0;
  const UINT layer = target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X &&
                             target < GL_TEXTURE_CUBE_MAP_POSITIVE_X + 6
                         ? target - GL_TEXTURE_CUBE_MAP_POSITIVE_X
                         : 0;
  const auto bytes = Read(texture, level, layer, pitch);
  const UINT channels = format == GL_DEPTH_COMPONENT ? 1
                        : format == GL_RGB           ? 3
                                                     : 4,
             component = type == GL_FLOAT ? 4 : 1,
             w = std::max(1u, texture.width >> level),
             h = std::max(1u, texture.height >> level),
             destinationPitch =
                 (w * channels * component + pack - 1) / pack * pack;
  for (UINT y = 0; y < h; ++y)
    for (UINT x = 0; x < w; ++x) {
      float values[4];
      Pixel(bytes.data() + static_cast<size_t>(y) * pitch +
                x * PixelBytes(texture.format),
            texture.format, values);
      StorePixel(static_cast<unsigned char *>(output) +
                     static_cast<size_t>(y) * destinationPitch +
                     x * channels * component,
                 values, channels, type);
    }
}
void SceneBridge::ReadPixels(GLint x, GLint y, GLsizei w, GLsizei h,
                             GLenum format, GLenum type, void *output) {
  auto &texture = format == GL_DEPTH_COMPONENT ? *Depth() : Color();
  const auto target = Target();
  UINT pitch = 0;
  const auto bytes =
      Read(texture, format == GL_DEPTH_COMPONENT ? 0 : target.level,
           format == GL_DEPTH_COMPONENT ? 0 : target.layer, pitch);
  const UINT channels = format == GL_DEPTH_COMPONENT ? 1
                        : format == GL_RGB           ? 3
                                                     : 4,
             component = type == GL_FLOAT ? 4 : 1,
             destinationPitch =
                 (w * channels * component + pack - 1) / pack * pack;
  for (int row = 0; row < h; ++row)
    for (int column = 0; column < w; ++column) {
      float values[4];
      Pixel(bytes.data() + static_cast<size_t>(row + y) * pitch +
                (column + x) * PixelBytes(texture.format),
            texture.format, values);
      StorePixel(static_cast<unsigned char *>(output) +
                     static_cast<size_t>(row) * destinationPitch +
                     column * channels * component,
                 values, channels, type);
    }
}

namespace {
void APIENTRY dglGenBuffers(GLsizei n, GLuint *ids) {
  for (int i = 0; i < n; ++i) {
    ids[i] = C().nextId++;
    C().buffers[ids[i]] = {};
  }
}
void APIENTRY dglBindBuffer(GLenum target, GLuint id) {
  if (target == GL_ELEMENT_ARRAY_BUFFER) {
    C().arrays[C().boundVao].elements = id;
    return;
  }
  if (target != GL_ARRAY_BUFFER)
    throw std::runtime_error("Unsupported scene buffer binding");
  C().boundBuffer = id;
}
void APIENTRY dglBufferData(GLenum target, GLsizeiptr size, const void *data, GLenum) {
  C().BufferData(target, size, data);
}
void APIENTRY dglDeleteBuffers(GLsizei n, const GLuint *ids) {
  C().DeleteBuffers(n, ids);
}
void APIENTRY dglGenVertexArrays(GLsizei n, GLuint *ids) {
  for (int i = 0; i < n; ++i) {
    ids[i] = C().nextId++;
    C().arrays[ids[i]] = {};
  }
}
void APIENTRY dglBindVertexArray(GLuint id) { C().boundVao = id; }
void APIENTRY dglDeleteVertexArrays(GLsizei n, const GLuint *ids) {
  for (int i = 0; i < n; ++i)
    C().arrays.erase(ids[i]);
}
void APIENTRY dglEnableVertexAttribArray(GLuint index) {
  C().arrays[C().boundVao].attributes.at(index).enabled = true;
}
void APIENTRY dglVertexAttribPointer(GLuint index, GLint components,
                                     GLenum type, GLboolean, GLsizei stride,
                                     const void *offset) {
  if (type != GL_FLOAT)
    throw std::runtime_error("Unsupported scene attribute type");
  auto &a = C().arrays[C().boundVao].attributes.at(index);
  a.buffer = C().boundBuffer;
  a.components = components;
  a.stride = stride;
  a.offset = reinterpret_cast<size_t>(offset);
}
void APIENTRY dglVertexAttribDivisor(GLuint index,GLuint divisor) {
  C().arrays[C().boundVao].attributes.at(index).divisor=divisor;
}
GLuint APIENTRY dglCreateShader(GLenum type) {
  const auto id = C().nextId++;
  C().shaders[id].type = type;
  return id;
}
void APIENTRY dglShaderSource(GLuint id, GLsizei count,
                              const GLchar *const *strings,
                              const GLint *lengths) {
  auto &source = C().shaders[id].source;
  source.clear();
  for (int i = 0; i < count; ++i)
    source.append(strings[i], lengths && lengths[i] >= 0
                                  ? lengths[i]
                                  : std::strlen(strings[i]));
}
void APIENTRY dglCompileShader(GLuint id) { C().shaders[id].compiled = true; }
void APIENTRY dglGetShaderiv(GLuint id, GLenum query, GLint *value) {
  *value = query == GL_COMPILE_STATUS
               ? C().shaders[id].compiled
               : static_cast<GLint>(C().shaders[id].log.size() + 1);
}
void Log(const std::string &text, GLsizei size, GLsizei *length,
         GLchar *output) {
  const auto count = std::min<size_t>(text.size(), size > 0 ? size - 1 : 0);
  if (size > 0) {
    std::memcpy(output, text.data(), count);
    output[count] = 0;
  }
  if (length)
    *length = static_cast<GLsizei>(count);
}
void APIENTRY dglGetShaderInfoLog(GLuint id, GLsizei size, GLsizei *length,
                                  GLchar *output) {
  Log(C().shaders[id].log, size, length, output);
}
void APIENTRY dglDeleteShader(GLuint id) { C().shaders.erase(id); }
GLuint APIENTRY dglCreateProgram() {
  const auto id = C().nextId++;
  C().programs[id] = {};
  return id;
}
void APIENTRY dglAttachShader(GLuint program, GLuint shader) {
  C().programs[program].shaders.push_back(shader);
}
void APIENTRY dglLinkProgram(GLuint program) {
  C().Link(C().programs[program]);
}
void APIENTRY dglGetProgramiv(GLuint id, GLenum query, GLint *value) {
  *value = query == GL_LINK_STATUS
               ? C().programs[id].linked
               : static_cast<GLint>(C().programs[id].log.size() + 1);
}
void APIENTRY dglGetProgramInfoLog(GLuint id, GLsizei size, GLsizei *length,
                                   GLchar *output) {
  Log(C().programs[id].log, size, length, output);
}
void APIENTRY dglDeleteProgram(GLuint id) {
  auto &scene = C();
  if (!id) return;
  scene.Finish();
  if (scene.boundProgram == id) {
    scene.boundProgram = 0;
    scene.activeProgram = nullptr;
  }
  scene.programs.erase(id);
}
void APIENTRY dglUseProgram(GLuint id) {
  auto &scene = C();
  if (scene.boundProgram == id) return;
  scene.activeProgram = id ? &scene.programs.at(id) : nullptr;
  scene.boundProgram = id;
}
GLint APIENTRY dglGetUniformLocation(GLuint id, const GLchar *name) {
  return C().programs[id].UniformLocation(name);
}
void APIENTRY dglUniform1i(GLint location, GLint x) {
  C().SetUniform(location, &x, 4);
}
void APIENTRY dglUniform1f(GLint location, GLfloat x) {
  C().SetUniform(location, &x, 4);
}
void APIENTRY dglUniform2f(GLint location, GLfloat x, GLfloat y) {
  const float v[] = {x, y};
  C().SetUniform(location, v, 8);
}
void APIENTRY dglUniform3f(GLint location, GLfloat x, GLfloat y, GLfloat z) {
  const float v[] = {x, y, z};
  C().SetUniform(location, v, 12);
}
void APIENTRY dglUniform4f(GLint location, GLfloat x, GLfloat y, GLfloat z,
                           GLfloat w) {
  const float v[] = {x, y, z, w};
  C().SetUniform(location, v, 16);
}
void APIENTRY dglUniform3fv(GLint location, GLsizei count,
                            const GLfloat *value) {
  C().SetUniform(location, value, count * 12);
}
void APIENTRY dglUniform4fv(GLint location, GLsizei count,
                            const GLfloat *value) {
  C().SetUniform(location, value, count * 16);
}
void APIENTRY dglUniformMatrix3fv(GLint location, GLsizei count,
                                  GLboolean transpose, const GLfloat *value) {
  if (transpose)
    throw std::runtime_error("Unexpected transposed scene matrix");
  C().SetUniform(location, value, count * 36);
}
void APIENTRY dglUniformMatrix4fv(GLint location, GLsizei count,
                                  GLboolean transpose, const GLfloat *value) {
  if (transpose)
    throw std::runtime_error("Unexpected transposed scene matrix");
  C().SetUniform(location, value, count * 64);
}
void APIENTRY dglGenTextures(GLsizei n, GLuint *ids) {
  for (int i = 0; i < n; ++i) {
    ids[i] = C().nextId++;
    C().textures[ids[i]] = {};
  }
}
void APIENTRY dglActiveTexture(GLenum unit) {
  C().activeUnit = unit - GL_TEXTURE0;
  if (C().activeUnit >= C().units.size())
    throw std::runtime_error("Texture unit exceeded scene budget");
}
void APIENTRY dglBindTexture(GLenum target, GLuint id) {
  if (target == GL_TEXTURE_CUBE_MAP)
    C().units[C().activeUnit].cube = id;
  else
    C().units[C().activeUnit].image = id;
}
void APIENTRY dglTexImage2D(GLenum target, GLint level, GLint internal,
                            GLsizei w, GLsizei h, GLint, GLenum format,
                            GLenum type, const void *data) {
  C().TexImage(target, level, internal, w, h, format, type, data);
}
void APIENTRY dglTexParameteri(GLenum target, GLenum key, GLint value) {
  auto &t = C().BoundTexture(target);
  if (key == GL_TEXTURE_MIN_FILTER)
    t.minFilter = value;
  else if (key == GL_TEXTURE_MAG_FILTER)
    t.magFilter = value;
  else if (key == GL_TEXTURE_WRAP_S)
    t.wrapS = value;
  else if (key == GL_TEXTURE_WRAP_T)
    t.wrapT = value;
}
void APIENTRY dglGenerateMipmap(GLenum target) {
  C().GenerateMips(C().BoundTexture(target));
}
void APIENTRY dglCopyTexSubImage2D(GLenum target, GLint level, GLint dx,
                                   GLint dy, GLint sx, GLint sy, GLsizei w,
                                   GLsizei h) {
  C().CopyTexture(target, level, dx, dy, sx, sy, w, h);
}
void APIENTRY dglGetTexImage(GLenum target, GLint level, GLenum format,
                             GLenum type, void *data) {
  C().GetTexture(target, level, format, type, data);
}
void APIENTRY dglGetTexLevelParameteriv(GLenum target, GLint level,
                                        GLenum query, GLint *value) {
  const auto &t = C().BoundTexture(target);
  *value = query == GL_TEXTURE_WIDTH    ? std::max(1u, t.width >> level)
           : query == GL_TEXTURE_HEIGHT ? std::max(1u, t.height >> level)
                                        : 0;
}
void APIENTRY dglDeleteTextures(GLsizei n, const GLuint *ids) {
  C().DeleteImages(C().textures,n,ids);
}
void APIENTRY dglGenFramebuffers(GLsizei n, GLuint *ids) {
  for (int i = 0; i < n; ++i) {
    ids[i] = C().nextId++;
    C().framebuffers[ids[i]] = {};
  }
}
void APIENTRY dglBindFramebuffer(GLenum, GLuint id) { C().boundFbo = id; }
void APIENTRY dglFramebufferTexture2D(GLenum, GLenum attachment, GLenum target, GLuint id,
                                      GLint level) {
  if (attachment == GL_DEPTH_ATTACHMENT) {
    auto& framebuffer = C().framebuffers[C().boundFbo];
    framebuffer.depth = id;
    framebuffer.depthIsTexture = id != 0;
    return;
  }
  C().framebuffers[C().boundFbo].color = {
      id, static_cast<UINT>(level),
      target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X &&
              target < GL_TEXTURE_CUBE_MAP_POSITIVE_X + 6
          ? target - GL_TEXTURE_CUBE_MAP_POSITIVE_X
          : 0};
}
GLenum APIENTRY dglCheckFramebufferStatus(GLenum) {
  return C().boundFbo && (!C().Color().resource)
             ? GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT
             : GL_FRAMEBUFFER_COMPLETE;
}
void APIENTRY dglDeleteFramebuffers(GLsizei n, const GLuint *ids) {
  for (int i = 0; i < n; ++i)
    C().framebuffers.erase(ids[i]);
}
void APIENTRY dglGenRenderbuffers(GLsizei n, GLuint *ids) {
  for (int i = 0; i < n; ++i) {
    ids[i] = C().nextId++;
    C().renderbuffers[ids[i]] = {};
  }
}
void APIENTRY dglBindRenderbuffer(GLenum, GLuint id) {
  C().boundRenderbuffer = id;
}
void APIENTRY dglRenderbufferStorage(GLenum, GLenum, GLsizei w, GLsizei h) {
  C().Allocate(C().renderbuffers[C().boundRenderbuffer], w, h,
               DXGI_FORMAT_R32_TYPELESS, true);
}
void APIENTRY dglFramebufferRenderbuffer(GLenum, GLenum, GLenum, GLuint id) {
  auto& framebuffer = C().framebuffers[C().boundFbo];
  framebuffer.depth = id;
  framebuffer.depthIsTexture = false;
}
void APIENTRY dglGetFramebufferAttachmentParameteriv(GLenum, GLenum attachment,
                                                     GLenum parameter, GLint* value) {
  const auto& framebuffer = C().framebuffers.at(C().boundFbo);
  if(attachment == GL_COLOR_ATTACHMENT0){
    if(parameter == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE)
      *value = framebuffer.color.texture ? GL_TEXTURE : GL_NONE;
    else if(parameter == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME)
      *value = framebuffer.color.texture;
    else
      throw std::runtime_error("Unsupported framebuffer attachment parameter");
    return;
  }
  if(attachment != GL_DEPTH_ATTACHMENT)
    throw std::runtime_error("Unsupported framebuffer attachment query");
  if(parameter == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE)
    *value = !framebuffer.depth ? GL_NONE : framebuffer.depthIsTexture ? GL_TEXTURE : GL_RENDERBUFFER;
  else if(parameter == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME)
    *value = framebuffer.depth;
  else
    throw std::runtime_error("Unsupported framebuffer attachment parameter");
}
void APIENTRY dglDeleteRenderbuffers(GLsizei n, const GLuint *ids) {
  C().DeleteImages(C().renderbuffers,n,ids);
}
void APIENTRY dglViewport(GLint x, GLint y, GLsizei w, GLsizei h) {
  auto &scene = C();
  if (scene.viewport[2] != w || scene.viewport[3] != h) scene.defaultExtentChecked = false;
  scene.viewport = {x, y, w, h};
}
void APIENTRY dglScissor(GLint x, GLint y, GLsizei w, GLsizei h) {
  C().scissor = {x, y, w, h};
}
void APIENTRY dglClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a) {
  C().clearColor = {r, g, b, a};
}
void APIENTRY dglClear(GLbitfield bits) { C().Clear(bits); }
void Enable(GLenum capability, bool enabled) {
  if (capability == GL_DEPTH_TEST)
    C().depthTest = enabled;
  else if (capability == GL_BLEND)
    C().blend = enabled;
  else if (capability == GL_CULL_FACE)
    C().cull = enabled;
  else if (capability == GL_SCISSOR_TEST)
    C().scissorTest = enabled;
  else
    throw std::runtime_error("Unsupported scene state");
}
void APIENTRY dglEnable(GLenum capability) { Enable(capability, true); }
void APIENTRY dglDisable(GLenum capability) { Enable(capability, false); }
GLboolean APIENTRY dglIsEnabled(GLenum capability) {
  return capability == GL_DEPTH_TEST     ? C().depthTest
         : capability == GL_BLEND        ? C().blend
         : capability == GL_CULL_FACE    ? C().cull
         : capability == GL_SCISSOR_TEST ? C().scissorTest
                                         : false;
}
void APIENTRY dglDepthMask(GLboolean value) { C().depthMask = value != 0; }
void APIENTRY dglDepthFunc(GLenum value) {
  if(value<GL_NEVER || value>GL_ALWAYS)throw std::runtime_error("Unsupported scene depth comparison");
  C().depthFunction=value;
}
void APIENTRY dglBlendFunc(GLenum source, GLenum destination) {
  C().sourceRgb = C().sourceAlpha = source;
  C().destRgb = C().destAlpha = destination;
}
void APIENTRY dglBlendFuncSeparate(GLenum source, GLenum destination,
                                   GLenum sourceAlpha,
                                   GLenum destinationAlpha) {
  C().sourceRgb = source;
  C().destRgb = destination;
  C().sourceAlpha = sourceAlpha;
  C().destAlpha = destinationAlpha;
}
void APIENTRY dglPolygonMode(GLenum, GLenum mode) { C().polygon = mode; }
void APIENTRY dglPointSize(GLfloat size) { C().pointSize = size; }
void APIENTRY dglDrawArrays(GLenum mode, GLint first, GLsizei count) {
  C().Draw(mode, first, count, 1);
}
void APIENTRY dglDrawElements(GLenum mode, GLsizei count, GLenum type, const void* offset) {
  const auto bytes=reinterpret_cast<uintptr_t>(offset);
  if(type!=GL_UNSIGNED_INT || bytes%sizeof(GLuint) || bytes>UINT_MAX)
    throw std::runtime_error("Expected aligned 32-bit scene indices");
  C().Draw(mode,static_cast<GLint>(bytes/sizeof(GLuint)),count,1,{},true);
}
void APIENTRY dglDrawArraysInstanced(GLenum mode, GLint first, GLsizei count,
                                     GLsizei instances) {
  C().Draw(mode, first, count, instances);
}
void APIENTRY dglPixelStorei(GLenum key, GLint value) {
  if (key == GL_PACK_ALIGNMENT)
    C().pack = value;
  else if (key == GL_UNPACK_ALIGNMENT)
    C().unpack = value;
}
void APIENTRY dglReadBuffer(GLenum value) { C().readBuffer = value; }
void APIENTRY dglReadPixels(GLint x, GLint y, GLsizei w, GLsizei h,
                            GLenum format, GLenum type, void *output) {
  C().ReadPixels(x, y, w, h, format, type, output);
}
void APIENTRY dglFinish() {
  C().Finish();
}
void APIENTRY dglGetIntegerv(GLenum query, GLint *value) {
  auto &c = C();
  switch (query) {
  case GL_VIEWPORT:
    std::copy(c.viewport.begin(), c.viewport.end(), value);
    break;
  case GL_SCISSOR_BOX:
    std::copy(c.scissor.begin(), c.scissor.end(), value);
    break;
  case GL_ACTIVE_TEXTURE:
    *value = GL_TEXTURE0 + c.activeUnit;
    break;
  case GL_CURRENT_PROGRAM:
    *value = c.boundProgram;
    break;
  case GL_VERTEX_ARRAY_BINDING:
    *value = c.boundVao;
    break;
  case GL_ARRAY_BUFFER_BINDING:
    *value = c.boundBuffer;
    break;
  case GL_FRAMEBUFFER_BINDING:
  case GL_READ_FRAMEBUFFER_BINDING:
    *value = c.boundFbo;
    break;
  case GL_RENDERBUFFER_BINDING:
    *value=c.boundRenderbuffer;
    break;
  case GL_DEPTH_FUNC:
    *value=c.depthFunction;
    break;
  case GL_POLYGON_MODE:
    value[0] = value[1] = c.polygon;
    break;
  case GL_TEXTURE_BINDING_2D:
    *value = c.units[c.activeUnit].image;
    break;
  case GL_TEXTURE_BINDING_CUBE_MAP:
    *value=c.units[c.activeUnit].cube;
    break;
  case GL_READ_BUFFER:
    *value = c.readBuffer;
    break;
  case GL_BLEND_SRC_RGB:
    *value = c.sourceRgb;
    break;
  case GL_BLEND_DST_RGB:
    *value = c.destRgb;
    break;
  case GL_BLEND_SRC_ALPHA:
    *value = c.sourceAlpha;
    break;
  case GL_BLEND_DST_ALPHA:
    *value = c.destAlpha;
    break;
  default:
    *value = 0;
    throw std::runtime_error("Unsupported scene state query " +
                             std::to_string(query));
  }
}
void APIENTRY dglGetBooleanv(GLenum query, GLboolean *value) {
  if (query == GL_DEPTH_WRITEMASK)
    *value = C().depthMask;
  else
    *value = dglIsEnabled(query);
}
void APIENTRY dglGetFloatv(GLenum query, GLfloat *value) {
  if (query == GL_COLOR_CLEAR_VALUE)
    std::copy(C().clearColor.begin(), C().clearColor.end(), value);
  else
    *value = 0;
}
GLenum APIENTRY dglGetError() {
  const auto error = C().error;
  C().error = GL_NO_ERROR;
  return error;
}
} // namespace
void ConfigureSceneBridge(bool validation, bool warp) {
  sceneValidation = validation;
  sceneWarp = warp;
}
bool UsingSoftwareRasterizer() { return sceneWarp; }
void InitializeSceneBridge(void *window) {
  bridge = std::make_unique<SceneBridge>();
  bridge->Initialize(static_cast<HWND>(window));
#define INSTALL(name) glad_##name = &d##name
  INSTALL(glGenBuffers);
  INSTALL(glBindBuffer);
  INSTALL(glBufferData);
  INSTALL(glDeleteBuffers);
  INSTALL(glGenVertexArrays);
  INSTALL(glBindVertexArray);
  INSTALL(glDeleteVertexArrays);
  INSTALL(glEnableVertexAttribArray);
  INSTALL(glVertexAttribPointer);
  INSTALL(glVertexAttribDivisor);
  INSTALL(glCreateShader);
  INSTALL(glShaderSource);
  INSTALL(glCompileShader);
  INSTALL(glGetShaderiv);
  INSTALL(glGetShaderInfoLog);
  INSTALL(glDeleteShader);
  INSTALL(glCreateProgram);
  INSTALL(glAttachShader);
  INSTALL(glLinkProgram);
  INSTALL(glGetProgramiv);
  INSTALL(glGetProgramInfoLog);
  INSTALL(glDeleteProgram);
  INSTALL(glUseProgram);
  INSTALL(glGetUniformLocation);
  INSTALL(glUniform1i);
  INSTALL(glUniform1f);
  INSTALL(glUniform2f);
  INSTALL(glUniform3f);
  INSTALL(glUniform4f);
  INSTALL(glUniform3fv);
  INSTALL(glUniform4fv);
  INSTALL(glUniformMatrix3fv);
  INSTALL(glUniformMatrix4fv);
  INSTALL(glGenTextures);
  INSTALL(glActiveTexture);
  INSTALL(glBindTexture);
  INSTALL(glTexImage2D);
  INSTALL(glTexParameteri);
  INSTALL(glGenerateMipmap);
  INSTALL(glCopyTexSubImage2D);
  INSTALL(glGetTexImage);
  INSTALL(glGetTexLevelParameteriv);
  INSTALL(glDeleteTextures);
  INSTALL(glGenFramebuffers);
  INSTALL(glBindFramebuffer);
  INSTALL(glFramebufferTexture2D);
  INSTALL(glGetFramebufferAttachmentParameteriv);
  INSTALL(glCheckFramebufferStatus);
  INSTALL(glDeleteFramebuffers);
  INSTALL(glGenRenderbuffers);
  INSTALL(glBindRenderbuffer);
  INSTALL(glRenderbufferStorage);
  INSTALL(glFramebufferRenderbuffer);
  INSTALL(glDeleteRenderbuffers);
  INSTALL(glViewport);
  INSTALL(glScissor);
  INSTALL(glClearColor);
  INSTALL(glClear);
  INSTALL(glEnable);
  INSTALL(glDisable);
  INSTALL(glIsEnabled);
  INSTALL(glDepthMask);
  INSTALL(glBlendFunc);
  INSTALL(glBlendFuncSeparate);
  INSTALL(glPolygonMode);
  INSTALL(glPointSize);
  INSTALL(glDrawArrays);
  INSTALL(glDrawElements);
  INSTALL(glDrawArraysInstanced);
  INSTALL(glPixelStorei);
  INSTALL(glReadBuffer);
  INSTALL(glReadPixels);
  INSTALL(glFinish);
  INSTALL(glGetIntegerv);
  INSTALL(glGetBooleanv);
  INSTALL(glGetFloatv);
  INSTALL(glDepthFunc);
  INSTALL(glGetError);
#undef INSTALL
  std::cout
      << "Native DX12 shared-scene backend initialized; no OpenGL context\n";
}
void PresentScene() { C().Present(); }
void PrepareOpaqueMesh(unsigned program) {
  auto& scene=C();
  auto& shader=scene.programs.at(program);
  const RasterState opaque{DXGI_FORMAT_R16G16B16A16_FLOAT,true,true,true,false,false,GL_FILL,GL_LESS};
  scene.Pipeline(shader,GL_TRIANGLES,false,-1,-1,opaque);
  if(HardwareRaysAvailable()){
    const int stream=scene.RayPositionSemantic(shader,RaySpace::RelativeMetres);
    if(stream>=0){
      scene.Pipeline(shader,GL_TRIANGLES,false,stream,-1,opaque);
      const int normal=scene.RayStreamSemantic(shader,shader.rayNormalSemantic," rayShipNormal ");
      if(normal>=0 && shader.writesWaterNormal)
        scene.Pipeline(shader,GL_TRIANGLES,true,stream,normal,opaque);
    }
  }
}
void PrepareOverlay(unsigned program) {
  auto& scene=C();
  const RasterState overlay{scene.defaultColor.format,true,false,false,true,false,GL_FILL,GL_LESS,
      GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA};
  scene.Pipeline(scene.programs.at(program),GL_TRIANGLES,false,-1,-1,overlay);
}
void DrawPointRanges(std::span<const VertexRange> ranges,int instances) {
  if(ranges.empty())return;
  const auto first=ranges.front();
  C().Draw(GL_POINTS,first.first,first.end-first.first,instances,ranges.subspan(1));
}
void SetSceneSwapInterval(int interval) { C().vsync = interval != 0; }
unsigned SceneValidationErrors() {
  C().Finish();
  return C().gpu.ErrorCount();
}
bool HardwareRaysAvailable() { return bridge && C().rays.Available(); }
bool HardwareRaysEnabled() { return bridge && C().rayEnabled; }
bool ScreenSpaceReflectionsEnabled() { return !HardwareRaysEnabled(); }
bool SetHardwareRays(bool enabled) {
  if (!HardwareRaysAvailable()) return false;
  auto& scene = C();
  scene.rayEnabled = enabled;
  if (enabled && scene.dlss.Available()) SetDlssMode(DlssMode::Balanced);
  return enabled;
}
bool BeginRayScene(const RayView& view) { return bridge && C().StartRays(view); }
bool CapturingRayScene() { return bridge && C().rays.Capturing(); }
void AddRayAreaLight(const RayAreaLight& light) {
  if(CapturingRayScene())C().rays.AddAreaLight(light);
}
void SetRayWeatherLight(const RayAreaLight& light) {
  if(CapturingRayScene())C().rays.SetWeatherLight(light);
}
void SetRayMaterial(RayMaterial material, bool only) {
  if (!CapturingRayScene()) return;
  C().rayMaterial = material;
  C().rayOnly = only;
}
bool ResolveRayScene(unsigned environment) { return bridge && C().FinishRays(environment); }
unsigned long long RayPassCount() { return C().rays.PassCount(); }
unsigned long long PackIceRayPassCount() { return C().rays.PackIcePassCount(); }
unsigned RayGeometryCount(RayKind kind) { return C().rays.GeometryCount(kind); }
RayCoverage InspectRayCoverage(std::vector<float>* environmentLuminance) {
  auto& scene = C();
  RayCoverage coverage;
  if (!scene.rayOutput.resource) return coverage;
  coverage.hasWaterNormalTarget=scene.rayNormalsReady;
  if (environmentLuminance)
    environmentLuminance->assign(static_cast<size_t>(scene.raySamples.width)*scene.raySamples.height,-1.f);
  UINT guidePitch = 0, samplePitch = 0, normalPitch = 0;
  const auto guide = scene.Read(scene.rayGuides, 0, 0, guidePitch);
  const auto samples = scene.Read(scene.raySamples, 0, 0, samplePitch);
  const auto normals = scene.rayNormalsReady ? scene.Read(scene.rayNormals, 0, 0, normalPitch) : std::vector<unsigned char>{};
  for (UINT y = 0; y < scene.rayGuides.height; ++y) {
    for (UINT x = 0; x < scene.rayGuides.width; ++x) {
      unsigned short g = 0, s = 0;
      std::memcpy(&g, guide.data() + y * guidePitch + x * 8 + 6, 2);
      std::memcpy(&s, samples.data() + y * samplePitch + x * 8 + 6, 2);
      if (Unhalf(g) == 0) continue;
      ++coverage.receivers;
      if (normalPitch) {
        unsigned short valid = 0;
        std::memcpy(&valid, normals.data() + y * normalPitch + x * 8 + 6, 2);
        if (Unhalf(valid) > 0) ++coverage.waterNormals;
      }
      const float distance = Unhalf(s);
      if (distance >= -1) ++coverage.sampled;
      if (distance >= 0) ++coverage.reflectedHits;
      if (distance == -1) {
        unsigned short rgb[3];
        std::memcpy(rgb, samples.data() + y * samplePitch + x * 8, sizeof(rgb));
        const float light=.2126f*Unhalf(rgb[0])+.7152f*Unhalf(rgb[1])+.0722f*Unhalf(rgb[2]);
        if (environmentLuminance)(*environmentLuminance)[static_cast<size_t>(y)*scene.raySamples.width+x]=light;
        coverage.meanEnvironmentLuminance+=light;
        coverage.brightestEnvironment=std::max(coverage.brightestEnvironment,light);
      }
    }
  }
  if (coverage.sampled > coverage.reflectedHits)
    coverage.meanEnvironmentLuminance/=coverage.sampled-coverage.reflectedHits;
  return coverage;
}
void SetDlssMode(DlssMode mode) { C().dlssMode=mode;C().stableFrames=0; }
DlssMode GetDlssMode() { return C().dlssMode; }
bool DlssAvailable() { return bridge && C().dlss.Available(); }
const char* DlssStatus() { return C().dlss.Status().c_str(); }
glm::uvec2 PrepareSceneReconstruction(unsigned w,unsigned h,bool unchanged) {return C().PrepareReconstruction(w,h,unchanged);}
bool ReconstructionNeedsFrame() {return C().dlssFrame;}
bool ResolveSceneReconstruction(unsigned color,unsigned depth,unsigned destination,float dt) {return C().ResolveReconstruction(color,depth,destination,dt);}
unsigned long long DlssEvaluationCount() {return C().dlss.Evaluations();}
unsigned long long DlssResetCount() {return C().dlss.Resets();}
void ReleaseSceneBridge() { bridge.reset(); }
} // namespace NativeDX12
