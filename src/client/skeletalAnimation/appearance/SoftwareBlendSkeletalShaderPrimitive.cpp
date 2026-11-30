// SoftwareBlendSkeletalShaderPrimitive.cpp -- see SoftwareBlendSkeletalShaderPrimitive.h.
#include "SoftwareBlendSkeletalShaderPrimitive.h"

#include "AppearanceTemplate.h"
#include "AxialBox.h"
#include "ClientImprovements.h"   // final (improved): [ClientImprovements] gpuSkinning
#include "CollisionInfo.h"
#include "ClientObjectServices.h"
#include "CustomizableShader.h"
#include "CustomizationDataAdapter.h"
#include "ExitChain.h"
#include "MeshConstructionHelper.h"
#include "NetworkId.h"
#include "Object.h"
#include "Os.h"
#include "OwnerProxyShader.h"
#include "Plane.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "SkeletalAppearance2.h"
#include "SkeletalMeshGeneratorTemplate.h"
#include "StaticShader.h"
#include "Tag.h"
#include "TextureRenderer.h"
#include "TextureRendererList.h"
#include "TextureRendererShaderPrimitive.h"
#include "TextureRendererTemplate.h"
#include "Fatal.h"
#include "CrcStrings.h"
#include "Skeleton.h"
#include "Sphere.h"
#include "UtilityDiag.h"
#include "X87Precision.h"
#include "clientGraphics/ConfigClientGraphics.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/RenderCpuStatistics.h"   // the breakdown (measurement only)
#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/SystemVertexBuffer.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/VertexBufferVector.h"
#include "ConfigFile.h"
#include "GpuSkinningApi.h"
#include "Log.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace
{
    bool s_installed = false;
    bool s_useMultiStreamVertexBuffers = false;
    bool s_useSse = false;
    int  s_numberOfDraws = 0;                       // test support

    // ---- GPU skinning (improvement, no original counterpart) ---------------------------------------------------------------------------------------
    bool s_gpuSkinningRequested = false;            // [ClientImprovements] enabled && gpuSkinning
    bool s_gpuSkinningEnabled = false;              // requested, the plugin extension is there and the device can do it
    const GpuSkinningApi *s_gpuApi = nullptr;
    int  s_gpuMaximumBones = 0;
    bool s_gpuTiming = false;                       // SWG_W31_02_TIMING=1: QueryPerformanceCounter time of prepareToDraw
    bool s_gpuFirstDrawLogged = false;
    SoftwareBlendSkeletalShaderPrimitive::GpuSkinningStatistics s_gpuStatistics;
    SoftwareBlendSkeletalShaderPrimitive::GpuSkinningStatistics s_gpuLogged;   // the values at the last statistics log line
    int  s_gpuLastFrame = -1;
    unsigned s_gpuSerial = 0;                       // the serial of the last GpuSkinning made
    const unsigned cs_gpuLogFrames = 500;           // a statistics line every 500 frames with skinned primitives ...
    const double cs_gpuLogMinimumMs = 5000.0;       // ... and at most one every 5 s (an uncapped frame rate would otherwise write several lines a second)
    double s_gpuLastLogMs = 0.0;

    const int cs_maximumInfluences = 8;             // two pairs of weight / palette offset sets with four components each
    const std::string cs_emptyString;
    const std::vector<int> cs_noBones;
    const std::vector<float> cs_noRows;

    double performanceMilliseconds()
    {
        static LARGE_INTEGER frequency = {};
        if (frequency.QuadPart == 0)
            QueryPerformanceFrequency(&frequency);
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return 1000.0 * static_cast<double>(now.QuadPart) / static_cast<double>(frequency.QuadPart);
    }

    // one line of the statistics since the previous line
    void logGpuStatistics(const char *when)
    {
        const SoftwareBlendSkeletalShaderPrimitive::GpuSkinningStatistics &current = s_gpuStatistics;
        const SoftwareBlendSkeletalShaderPrimitive::GpuSkinningStatistics &logged = s_gpuLogged;
        const unsigned frames = current.framesCounted - logged.framesCounted;
        const double perFrame = frames ? 1.0 / static_cast<double>(frames) : 0.0;
        Log::write("%s: %u frames, per frame %.1f GPU / %.1f CPU skinned primitives (CPU: %.1f no skinning, %.1f shadow, %.1f mesh, %.1f shader, %.1f kept), "
                   "skinning %.3f ms per frame%s; %u / %u primitives fit the GPU path, %u replays, %u pass misses",
                   when, frames, perFrame * (current.gpuDraws - logged.gpuDraws), perFrame * (current.cpuDraws - logged.cpuDraws), perFrame * (current.cpuNoSkinning - logged.cpuNoSkinning),
                   perFrame * (current.cpuShadow - logged.cpuShadow), perFrame * (current.cpuIneligible - logged.cpuIneligible), perFrame * (current.cpuShaderRefused - logged.cpuShaderRefused),
                   perFrame * (current.cpuKeepFrame - logged.cpuKeepFrame), perFrame * (current.skinningMilliseconds - logged.skinningMilliseconds), s_gpuTiming ? "" : " (timing off)",
                   current.eligiblePrimitives, current.eligiblePrimitives + current.ineligiblePrimitives, current.materializations, current.passMisses);
        s_gpuLogged = s_gpuStatistics;
    }

    // the frame bookkeeping of the statistics (Graphics' frame number changes once per frame)
    void countGpuStatisticsFrame()
    {
        const int frame = Graphics::getFrameNumber();
        if (frame == s_gpuLastFrame)
            return;
        s_gpuLastFrame = frame;
        ++s_gpuStatistics.framesCounted;
        if (s_gpuStatistics.framesCounted - s_gpuLogged.framesCounted >= cs_gpuLogFrames)
        {
            const double now = performanceMilliseconds();
            if (now - s_gpuLastLogMs >= cs_gpuLogMinimumMs)
            {
                s_gpuLastLogMs = now;
                logGpuStatistics("statistics");
            }
        }
    }

    // the (16 byte aligned) PoseModelTransform array of a recorded palette: transform index -> matrix, identity where the mesh uses no transform
    class ReplayTransforms
    {
    public:
        const PoseModelTransform *build(const std::vector<int> &bones, int maximumIndex, const std::vector<float> &palette)
        {
            const size_t count = static_cast<size_t>(maximumIndex + 1);
            m_storage.assign(count * 16 + 4, 0.0f);
            float *base = m_storage.data();
            while ((reinterpret_cast<uintptr_t>(base) & 15u) != 0)
                ++base;
            PoseModelTransform *const transforms = reinterpret_cast<PoseModelTransform *>(base);
            for (size_t i = 0; i < count; ++i)
                transforms[i].makeIdentity();
            for (size_t j = 0; j < bones.size(); ++j)
                std::memcpy(&transforms[bones[j]].matrix[0][0], &palette[j * 16], 16 * sizeof(float));
            return transforms;
        }
    private:
        std::vector<float> m_storage;
    };
}

// The GPU skinning side of one primitive (created on first use by the GPU path; never with the key off)
struct SoftwareBlendSkeletalShaderPrimitive::GpuSkinning
{
    struct Skinning                                 // one skinning of the GPU path: what the CPU path would have done on that frame
    {
        bool valid = false;
        bool hard = false;                          // SM_hardSkinning (the first transform at full weight) instead of SM_softSkinning
        bool updatesExtent = false;                 // the CPU path would have rebuilt m_extent (hard: always; soft: on odd rendered frames)
        std::vector<float> palette;                 // 16 floats (PoseModelTransform) per local bone
    };

    GpuSkinning() {}
    ~GpuSkinning() { delete vertexBuffer; }

    bool eligible = false;                          // the GPU skinning vertex buffer exists (the mesh fits and the system format has room for the blend sets)
    std::string ineligibleReason;
    unsigned serial = 0;                            // unique per GpuSkinning (the batch renderer's cache tells primitives apart by it)
    bool meshFits = false;                          // at most 8 influences, valid transform indices, at most the palette's bones (the first stage)
    std::string meshReason;
    int influences = 0;                             // the most influences of a vertex
    bool bufferEvaluated = false;                   // the second stage (the GPU skinning vertex buffer) ran
    std::vector<int> bones;                         // local palette index -> transform index
    int maximumIndex = -1;
    StaticVertexBuffer *vertexBuffer = nullptr;     // bind pose position / normal / dot3, the constant data, the weight set and the palette offset set
    unsigned layoutKeySoft = 0;
    unsigned layoutKeyHard = 0;
    Skinning last;                                  // the latest skinning
    Skinning extent;                                // the latest one that rebuilt the extent, while `last` did not and the CPU copy lags behind
    bool cpuStale = false;                          // the system vertex buffer / m_extent lag behind `last`
    std::vector<float> rows;                        // the palette of `last` as vertex shader constants (12 floats per bone)
    bool lastDrawGpu = false;                       // prepareToDraw skinned on the GPU: draw() brackets its draw calls with resume / end
    unsigned drawLayoutKey = 0;                     // the layout of that draw

private:
    GpuSkinning(const GpuSkinning &);
    GpuSkinning &operator=(const GpuSkinning &);
};

namespace
{

    // SkeletalAppearance2::Services: the draw side the appearance logic reaches (creation)

    // the creation loop of SkeletalMeshGeneratorTemplate::addShaderPrimitives (after fillMeshConstructionHelper): one primitive per shader of the mesh
    // the customization data handed to each (vtable slot 9), then the texture renderers of the mesh
    void serviceCreateShaderPrimitives(SkeletalAppearance2 &appearance, int lodIndex, CustomizationDataAccess *customizationData, const MeshConstructionHelper &mesh,
                                SkeletalAppearance2::ShaderPrimitiveVector &primitives)
    {
        CustomizationData *const data = customizationData ? &static_cast<CustomizationDataAdapter *>(customizationData)->getCustomizationData() : nullptr;
        const size_t firstPrimitiveIndex = primitives.size();                           // the vector size before this mesh's primitives
        const int shaderCount = mesh.getShaderCount();
        for (int shaderIndex = 0; shaderIndex < shaderCount; ++shaderIndex)
        {
            SoftwareBlendSkeletalShaderPrimitive *const primitive = new SoftwareBlendSkeletalShaderPrimitive(appearance, lodIndex, mesh, shaderIndex);
            primitive->setCustomizationData(data);
            primitives.push_back(primitive);
        }

        // the texture renderers of the mesh.  TextureRendererList::fetch is reached through
        // MeshAssetServices, which SoftwareBlendSkeletalShaderPrimitive::bindTextureRenderers binds to the clientTextureRenderer library once
        // SetupClientTextureRenderer::install has run (unbound, as in hermetic tests, every template resolves to null and no renderer is made)
        const int textureRendererCount = mesh.getTextureRendererCount();
        for (int i = 0; i < textureRendererCount; ++i)
        {
            const MeshConstructionHelper::PerTextureRendererData *const perTextureRendererData = mesh.getPerTextureRendererData(i);
            const void *const fetched = MeshAssetServices::fetchTextureRendererTemplate
                ? MeshAssetServices::fetchTextureRendererTemplate(mesh.getTextureRendererTemplateName(perTextureRendererData)) : nullptr;
            if (!fetched)
                continue;
            const TextureRendererTemplate *const textureRendererTemplate = static_cast<const TextureRendererTemplate *>(fetched);
            const int affectedShaderCount = mesh.getAffectedShaderCount(perTextureRendererData);
            for (int j = 0; j < affectedShaderCount; ++j)
            {
                int shaderIndex = -1;
                Tag shaderTextureTag = TAG_STR("NONE");                                                                               // 0x4e4f4e45
                mesh.getAffectedShaderData(perTextureRendererData, j, &shaderIndex, &shaderTextureTag);
                const size_t primitiveIndex = firstPrimitiveIndex + static_cast<size_t>(shaderIndex);
                ShaderPrimitive *const primitive = primitives[primitiveIndex];

                // the first renderer of a shader wraps its primitive in a TextureRendererShaderPrimitive that takes the primitive's
                //   place in the vector; later renderers of the same shader are added to that wrapper
                TextureRendererShaderPrimitive *wrapper = primitive->asTextureRendererShaderPrimitive();
                const Shader *shader = nullptr;
                if (!wrapper)
                {
                    shader = &primitive->asSoftwareBlendSkeletalShaderPrimitive()->getShader();
                    wrapper = new TextureRendererShaderPrimitive(primitive);
                    primitives[primitiveIndex] = wrapper;
                }
                else
                    shader = &wrapper->asSoftwareBlendSkeletalShaderPrimitive()->getShader();

                TextureRenderer *const textureRenderer = textureRendererTemplate->createTextureRenderer();
                textureRenderer->setCustomizationData(data);
                const Texture *const texture = textureRenderer->fetchTexture();
                wrapper->addTextureRenderer(*textureRenderer, shaderTextureTag);
                textureRenderer->release();

                // the baked texture goes into the shader's slot right away (Shader slot 7 getStaticShader, StaticShader::getTexture
                //   setTexture); a tag the shader does not have only builds a printable copy of the tag for a debug warning compiled out of the retail build
                StaticShader *const staticShader = const_cast<StaticShader *>(shader->getStaticShader());
                const Texture *existing = nullptr;
                if (staticShader && staticShader->getTexture(shaderTextureTag, existing))
                    staticShader->setTexture(shaderTextureTag, *texture);
                texture->release();                                                                                                    // Texture::release
            }
            textureRendererTemplate->release();
        }
    }

    // ---- MeshAssetServices bound to the clientTextureRenderer library (the original calls TextureRendererList / TextureRendererTemplate
    //      directly from the mesh generator template code and the .mgn load) ----
    const void *fetchTextureRendererTemplate(const CrcLowerString &name) { return TextureRendererList::fetch(name); }
    // Exit order: the exit chain removes TextureRendererList (installed after SetupClientSkeletalAnimation) before the timed appearance template list
    // releases the cached .sat / .mgn templates.  The retail remove deletes the map without clearing, so a later last release runs removeFromList
    // on freed memory; the list here clears its pointer.  After the list is gone the release is skipped (the template stays allocated until
    // the process ends, as the retail list leaks the templates it still holds).
    void releaseTextureRendererTemplate(const void *textureRendererTemplate)
    {
        if (textureRendererTemplate && TextureRendererList::isInstalled())
            static_cast<const TextureRendererTemplate *>(textureRendererTemplate)->release();
    }
    // trTemplate->addCustomizationVariables(customizationData) (slot 2); the mesh library hands the appearance's CustomizationData behind its adapter
    void addTextureRendererCustomizationVariables(const void *textureRendererTemplate, CustomizationDataAccess &customizationData)
    {
        static_cast<const TextureRendererTemplate *>(textureRendererTemplate)->addCustomizationVariables(
            static_cast<CustomizationDataAdapter &>(customizationData).getCustomizationData());
    }

    void serviceSetEveryOtherFrameSkinningEnabled(ShaderPrimitive &primitive, bool enabled)
    {
        if (SoftwareBlendSkeletalShaderPrimitive *const p = primitive.asSoftwareBlendSkeletalShaderPrimitive())
            p->setEveryOtherFrameSkinningEnabled(enabled);
    }

    bool serviceCalculatePrimitiveBoundingBox(const ShaderPrimitive &primitive, Vector &minimum, Vector &maximum)
    {
        const SoftwareBlendSkeletalShaderPrimitive *const p = primitive.asSoftwareBlendSkeletalShaderPrimitive();
        return p && p->calculateBoundingBox(minimum, maximum);
    }

    // RenderCommand::execute: Graphics::setCullMode((flip == 0) + 1), then the stored draw function (0, minimum vertex index, vertex count, first index
    // primitive count)
    void executeRenderCommand(const SoftwareBlend::RenderCommand &command)
    {
        Graphics::setCullMode(static_cast<GlCullMode>((command.flipCullMode ? 0 : 1) + 1));
        if (command.isTriStrip)
            Graphics::drawIndexedTriangleStrip(0, command.minimumVertexIndex, command.vertexCount, command.firstIndex, command.primitiveCount);
        else
            Graphics::drawIndexedTriangleList(0, command.minimumVertexIndex, command.vertexCount, command.firstIndex, command.primitiveCount);
    }
}

void SoftwareBlendSkeletalShaderPrimitive::install()
{
    // the MemoryBlockManagers of the primitive (0x88 bytes) and of the render commands (0x18 bytes): plain new / delete here
    s_useMultiStreamVertexBuffers = Graphics::getMaximumVertexBufferStreamCount() > 1 && Graphics::supportsStreamOffsets() &&
                                    !ConfigClientGraphics::getDisableMultiStreamVertexBuffers();
    s_useSse = SoftwareBlend::canDoSse();
    s_installed = true;
    ExitChain::add(&SoftwareBlendSkeletalShaderPrimitive::remove, "SoftwareBlendSkeletalShaderPrimitive", 0, false);

    // glue: the SkeletalAppearance2 logic reaches the primitive through its Services (the original calls the class directly)
    SkeletalAppearance2::Services services;
    services.createShaderPrimitives = &serviceCreateShaderPrimitives;
    services.setEveryOtherFrameSkinningEnabled = &serviceSetEveryOtherFrameSkinningEnabled;
    services.calculatePrimitiveBoundingBox = &serviceCalculatePrimitiveBoundingBox;
    // destroyShaderPrimitive: the default (virtual deleting destructor) is the original's; addToBatchRenderer is bound by FullGeometrySkeletalAppearanceBatchRenderer::install
    // which SetupClientSkeletalAnimation runs after this install
    SkeletalAppearance2::setServices(services);
}

// Binds MeshAssetServices (the texture renderer cache of the .mgn templates) to TextureRendererList / TextureRendererTemplate.
// SwgClient calls it right after SetupClientTextureRenderer::install, which installs TextureRendererList and TextureRendererShaderPrimitive.
void SoftwareBlendSkeletalShaderPrimitive::bindTextureRenderers()
{
    if (!TextureRendererList::isInstalled() || !TextureRendererShaderPrimitive::isInstalled())
        Fatal("SoftwareBlendSkeletalShaderPrimitive::bindTextureRenderers: SetupClientTextureRenderer::install has not run");
    MeshAssetServices::fetchTextureRendererTemplate = &fetchTextureRendererTemplate;
    MeshAssetServices::releaseTextureRendererTemplate = &releaseTextureRendererTemplate;
    MeshAssetServices::addTextureRendererCustomizationVariables = &addTextureRendererCustomizationVariables;
}

void SoftwareBlendSkeletalShaderPrimitive::remove()
{
    if (!s_installed)
        return;
    if (s_gpuSkinningRequested && s_gpuStatistics.framesCounted > s_gpuLogged.framesCounted)
        logGpuStatistics("at exit");                                                    // GPU skinning statistics (improvement)
    SkeletalAppearance2::clearServices();
    s_installed = false;
}

// ---- GPU skinning (improvement, no original counterpart) ---------------------------------------------------------------------------------------------------------

// [ClientImprovements] enabled (all improvements) and gpuSkinning (this one), both default on; the extension of the loaded plugin (GpuSkinningApi.h).  The plugin
// is the module of the Gl_api's slot functions; the original s207_r.dll and the tests' recording APIs have no Recon_GetSkinningApi export.
void SoftwareBlendSkeletalShaderPrimitive::configureGpuSkinning(const ConfigFile *config)
{
    // the shared reader of [ClientImprovements] (ClientImprovements.h; no ConfigFile: on)
    const bool improvements = config ? ClientImprovements::isEnabled(*config) : true;
    s_gpuSkinningRequested = config ? ClientImprovements::isOn(*config, "gpuSkinning") : true;
    s_gpuApi = nullptr;
    s_gpuMaximumBones = 0;
    const char *reason = "";
    if (s_gpuSkinningRequested)
    {
        const Gl_api *const api = Graphics::getApi();
        HMODULE module = nullptr;
        if (api && api->verify &&
            GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(api->verify), &module))
        {
            const GetGpuSkinningApiFunction get = reinterpret_cast<GetGpuSkinningApiFunction>(GetProcAddress(module, SWG_GPU_SKINNING_API_EXPORT));
            const GpuSkinningApi *const extension = get ? get() : nullptr;
            if (extension && extension->version == GpuSkinningApi::cms_version)
                s_gpuApi = extension;
        }
        if (!s_gpuApi)
            reason = " (the graphics plugin has no GPU skinning extension)";
        else
        {
            s_gpuMaximumBones = s_gpuApi->getMaximumBones();
            if (s_gpuMaximumBones <= 0)
                reason = " (the device has no vs_2_0 with 256 constants)";
            else if (s_useMultiStreamVertexBuffers)
                reason = " (multi-stream vertex buffers: [ClientGraphics] disableMultiStreamVertexBuffers=0)";
        }
    }
    else
        reason = improvements ? " ([ClientImprovements] gpuSkinning=0)" : " ([ClientImprovements] enabled=0)";
    s_gpuSkinningEnabled = s_gpuSkinningRequested && s_gpuApi && s_gpuMaximumBones > 0 && !s_useMultiStreamVertexBuffers;
    const char *const timing = std::getenv("SWG_W31_02_TIMING");
    s_gpuTiming = timing && timing[0] == '1';
    s_gpuFirstDrawLogged = false;
    resetGpuSkinningStatistics();
    Log::write("GPU skinning %s%s; palette of %d bones", s_gpuSkinningEnabled ? "on" : "off", reason, s_gpuMaximumBones);
}

bool SoftwareBlendSkeletalShaderPrimitive::isGpuSkinningEnabled() { return s_gpuSkinningEnabled; }
const GpuSkinningApi *SoftwareBlendSkeletalShaderPrimitive::getGpuSkinningApi() { return s_gpuApi; }

void SoftwareBlendSkeletalShaderPrimitive::setGpuSkinningForTesting(const GpuSkinningApi *api, bool enabled)
{
    s_gpuApi = api;
    s_gpuMaximumBones = api ? api->getMaximumBones() : 0;
    s_gpuSkinningRequested = enabled;
    s_gpuSkinningEnabled = enabled && api && s_gpuMaximumBones > 0 && !s_useMultiStreamVertexBuffers;
}

SoftwareBlendSkeletalShaderPrimitive::GpuSkinningStatistics SoftwareBlendSkeletalShaderPrimitive::getGpuSkinningStatistics() { return s_gpuStatistics; }

void SoftwareBlendSkeletalShaderPrimitive::resetGpuSkinningStatistics()
{
    s_gpuStatistics = GpuSkinningStatistics();
    s_gpuLogged = GpuSkinningStatistics();
    s_gpuLastFrame = -1;
    s_gpuLastLogMs = 0.0;
}

bool SoftwareBlendSkeletalShaderPrimitive::isInstalled() { return s_installed; }
bool SoftwareBlendSkeletalShaderPrimitive::getUseMultiStreamVertexBuffers() { return s_useMultiStreamVertexBuffers; }
bool SoftwareBlendSkeletalShaderPrimitive::getUseSse() { return s_useSse; }
int SoftwareBlendSkeletalShaderPrimitive::getNumberOfDraws() { return s_numberOfDraws; }

SoftwareBlendSkeletalShaderPrimitive::SoftwareBlendSkeletalShaderPrimitive(SkeletalAppearance2 &appearance, int lodIndex, const MeshConstructionHelper &mesh, int shaderIndex)
: ShaderPrimitive(),
  m_shader(nullptr),
  m_appearance(appearance),
  m_lodIndex(lodIndex),
  m_dynamicVertexBuffer(nullptr),
  m_staticVertexBuffer(nullptr),
  m_systemVertexBuffer(nullptr),
  m_vertexBufferVector(nullptr),
  m_indexBuffer(nullptr),
  m_shadowVolume(nullptr),
  m_mesh(),
  m_skinningMode(SM_softSkinning),
  m_hasBeenSkinned(false),
  m_everyOtherFrameSkinningEnabled(false),
  m_representativeColorValid(false),
  m_representativeColor(),
  m_extent(),
  m_gpu(nullptr)                                   // GPU skinning (improvement)
{
    initialize(mesh, shaderIndex, s_useMultiStreamVertexBuffers);
}

void SoftwareBlendSkeletalShaderPrimitive::initialize(const MeshConstructionHelper &mesh, int shaderIndex, bool useMultiStreamVertexBuffers)
{
    // the source data, the sorted index data and the render commands
    m_mesh.build(mesh, shaderIndex, useMultiStreamVertexBuffers);

    // the StaticIndexBuffer holding every index of the render commands
    m_indexBuffer = new StaticIndexBuffer(static_cast<int>(m_mesh.indices.size()));
    m_indexBuffer->lock();
    if (!m_mesh.indices.empty())
        std::memcpy(m_indexBuffer->begin(), m_mesh.indices.data(), m_mesh.indices.size() * sizeof(Index));
    m_indexBuffer->unlock();

    const MeshConstructionHelper::PerShaderData *const perShaderData = mesh.getPerShaderData(shaderIndex);
    const unsigned vertexFormat = mesh.getVertexFormat(perShaderData);
    const int textureCoordinateSetCount = mesh.getTextureCoordinateSets(perShaderData);
    m_shader = ShaderTemplateList::fetchModifiableShader(mesh.getShaderTemplateName(perShaderData));
    const bool hasArgb = (vertexFormat & MeshConstructionHelper::SVF_argb) != 0;       // (format >> 2) & 1

    // the constant data format (multi-stream only): colour, every set except the 4d dot3 set
    uint32_t constantFormat = 0;
    if (useMultiStreamVertexBuffers && hasArgb)
        constantFormat = VertexBufferFormat::F_color0;
    int constantSetCount = 0;
    for (int i = 0; i < textureCoordinateSetCount; ++i)
        if (mesh.getTextureCoordinateDimensionality(perShaderData, i) != 4)
            ++constantSetCount;
    if (constantSetCount > 0)
    {
        constantFormat = (constantFormat & 0xfffff0ffu) | (static_cast<uint32_t>(constantSetCount) << 8);
        unsigned shift = 12;
        for (int i = 0; i < textureCoordinateSetCount; ++i)
        {
            const int dimensionality = mesh.getTextureCoordinateDimensionality(perShaderData, i);
            if (dimensionality != 4)
            {
                constantFormat = (~(3u << shift) & constantFormat) | (static_cast<uint32_t>(dimensionality - 1) << shift);
                shift += 2;
            }
        }
    }

    // the skinned (dynamic) data format: position | normal (5); the single stream format adds colour and every set; the multi-stream format adds only
    // the dot3 set (0x3105)
    uint32_t dynamicFormat = VertexBufferFormat::F_position | VertexBufferFormat::F_normal;
    if (!useMultiStreamVertexBuffers)
    {
        dynamicFormat = (hasArgb ? 8u : 0u) + 5u | (static_cast<uint32_t>(textureCoordinateSetCount) << 8);
        unsigned shift = 12;
        for (int i = 0; i < textureCoordinateSetCount; ++i, shift += 2)
            dynamicFormat = (~(3u << shift) & dynamicFormat) | (static_cast<uint32_t>(mesh.getTextureCoordinateDimensionality(perShaderData, i) - 1) << shift);
    }
    else if (m_mesh.hasDot3Vector)
        dynamicFormat = 0x3105;

    VertexBufferFormat dynamicVertexFormat;
    dynamicVertexFormat.setFlags(dynamicFormat);
    m_dynamicVertexBuffer = new DynamicVertexBuffer(dynamicVertexFormat);

    const int vertexCount = m_mesh.vertexCount;
    if (!useMultiStreamVertexBuffers)
    {
        // one stream: the system copy holds every component; the constant ones are written once here, the skinned ones every frame
        m_systemVertexBuffer = new SystemVertexBuffer(dynamicVertexFormat, vertexCount);
        VertexBufferWriteIterator it = m_systemVertexBuffer->beginWriteOnly();
        fillConstantVertexBufferData(mesh, shaderIndex, it.rawData(), *it.getDescriptor());
        m_vertexBufferVector = new VertexBufferVector(*m_dynamicVertexBuffer);
    }
    else
    {
        // two streams: the constant data in a static buffer (stream 0), the skinned data in the dynamic buffer (stream 1) through a system copy
        VertexBufferFormat staticVertexFormat;
        staticVertexFormat.setFlags(constantFormat);
        m_staticVertexBuffer = new StaticVertexBuffer(staticVertexFormat, vertexCount);
        m_staticVertexBuffer->lock();
        VertexBufferReadWriteIterator it = m_staticVertexBuffer->begin();
        fillConstantVertexBufferData(mesh, shaderIndex, it.rawData(), *it.getDescriptor());
        m_staticVertexBuffer->unlock();
        m_systemVertexBuffer = new SystemVertexBuffer(dynamicVertexFormat, vertexCount);
        m_vertexBufferVector = new VertexBufferVector(*m_staticVertexBuffer, *m_dynamicVertexBuffer);
    }
}

// per vertex the colour (when the mesh has argb) and every 2d texture coordinate set at the descriptor offset of the set's ORIGINAL index (the 4d dot3 set
// goes to the source dot3 vectors, written by SoftwareBlend::Mesh::build); other dimensionalities are not written
void SoftwareBlendSkeletalShaderPrimitive::fillConstantVertexBufferData(const MeshConstructionHelper &mesh, int shaderIndex, uint8_t *data, const VertexBufferDescriptor &descriptor) const
{
    const MeshConstructionHelper::PerShaderData *const perShaderData = mesh.getPerShaderData(shaderIndex);
    const unsigned vertexFormat = mesh.getVertexFormat(perShaderData);
    const int textureCoordinateSetCount = mesh.getTextureCoordinateSets(perShaderData);
    int dimensionality[8] = {};
    for (int i = 0; i < textureCoordinateSetCount && i < 8; ++i)
        dimensionality[i] = mesh.getTextureCoordinateDimensionality(perShaderData, i);

    for (int vertexIndex = 0; vertexIndex < m_mesh.vertexCount; ++vertexIndex, data += descriptor.vertexSize)
    {
        const MeshConstructionHelper::VertexData &vertexData = mesh.getVertexData(perShaderData, vertexIndex);
        if ((vertexFormat & MeshConstructionHelper::SVF_argb) != 0)
        {
            const uint32_t argb = mesh.getDiffuseColor(vertexData).getArgb();
            std::memcpy(data + descriptor.offsetColor0, &argb, sizeof(argb));
        }
        for (int i = 0; i < textureCoordinateSetCount && i < 8; ++i)
        {
            if (dimensionality[i] != 2)
                continue;
            // The original indexes the descriptor with the shader's set index; in the multi-stream format that index is only right while the 4d set is the last one.
            // A set without an offset in the descriptor (offset -1: the original would write one byte before the vertex) is skipped here.
            const int offset = descriptor.offsetTextureCoordinateSet[i];
            if (offset < 0)
                continue;
            float uv[2];
            mesh.getTextureCoordinates(perShaderData, vertexData, i, uv[0], uv[1]);
            std::memcpy(data + offset, uv, sizeof(uv));
        }
    }
}

SoftwareBlendSkeletalShaderPrimitive::~SoftwareBlendSkeletalShaderPrimitive()
{
    if (m_shader)
        m_shader->release();
    m_shader = nullptr;
    delete m_indexBuffer;
    delete m_staticVertexBuffer;
    delete m_systemVertexBuffer;
    delete m_dynamicVertexBuffer;
    delete m_vertexBufferVector;
    // the render commands (+0x10) and the source data are members of m_mesh; the shadow volume
    if (m_shadowVolume)
        ClientObjectHost::get().shadowVolumeDestroy(m_shadowVolume);
    m_shadowVolume = nullptr;
    delete m_gpu;                                  // GPU skinning (NULL unless the GPU path looked at this primitive)
    m_gpu = nullptr;
}

float SoftwareBlendSkeletalShaderPrimitive::alter(float time)
{
    return m_shader->alter(time);
}

const StaticShader &SoftwareBlendSkeletalShaderPrimitive::prepareToView() const
{
    return m_shader->prepareToView();
}

// the appearance's translation (appearance +0x30 / +0x40 / +0x50)
const Vector SoftwareBlendSkeletalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = m_appearance.getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

// dx stored as a float, dy / dz kept on the x87 stack, (dz * dz + dy * dy) + dx * dx
float SoftwareBlendSkeletalShaderPrimitive::getDepthSquaredSortKey() const
{
    const Transform &transform = m_appearance.getTransform_w();
    const Vector &camera = ShaderPrimitiveSorter::getCurrentCameraPosition();
    const X87::Rounder rd;
    const float dx = transform.matrix[0][3] - camera.x;
    const double dy = rd(static_cast<double>(transform.matrix[1][3]) - camera.y);
    const double dz = rd(static_cast<double>(transform.matrix[2][3]) - camera.z);
    return static_cast<float>(rd(rd(rd(dz * dz) + rd(dy * dy)) + rd(static_cast<double>(dx) * dx)));
}

// the dynamic vertex buffer's sort key
int SoftwareBlendSkeletalShaderPrimitive::getVertexBufferSortKey() const
{
    return m_dynamicVertexBuffer->getSortKey();
}

// the transforms the vertices are skinned with: the lod's skeleton, evaluated on demand
const PoseModelTransform *SoftwareBlendSkeletalShaderPrimitive::getSkinningTransforms() const
{
    const Skeleton &skeleton = static_cast<const SkeletalAppearance2 &>(m_appearance).getSkeleton(m_lodIndex);
    return skeleton.getBindPoseModelToRootTransforms();
}

// improvement: the GPU path first when GPU skinning is on; the original body is prepareToDrawOnCpu
void SoftwareBlendSkeletalShaderPrimitive::prepareToDraw() const
{
    if (!s_gpuSkinningEnabled && !s_gpuTiming)
    {
        prepareToDrawOnCpu();                                                           // the key off: the original code path
        return;
    }
    const double start = s_gpuTiming ? performanceMilliseconds() : 0.0;
    if (!(s_gpuSkinningEnabled && prepareToDrawOnGpu()))
    {
        if (s_gpuSkinningEnabled)
            ++s_gpuStatistics.cpuDraws;
        prepareToDrawOnCpu();
    }
    if (s_gpuTiming)
        s_gpuStatistics.skinningMilliseconds += performanceMilliseconds() - start;
    countGpuStatisticsFrame();
}

// The GPU skinning path; false (nothing done) when this primitive must skin on the CPU this frame
bool SoftwareBlendSkeletalShaderPrimitive::prepareToDrawOnGpu() const
{
    if (m_gpu)
    {
        m_gpu->lastDrawGpu = false;
    }
    if (m_skinningMode == SM_noSkinning)
    {
        ++s_gpuStatistics.cpuNoSkinning;                                                // skinned once, then never again: nothing to gain
        return false;
    }
    RenderCpuStatistics::PartScope checksPart("gpu.checks");
    // the volumetric shadow of the primitive needs the skinned vertices on the CPU (the condition of prepareToDrawOnCpu, pure queries)
    const ClientObjectHost &host = ClientObjectHost::get();
    if (host.shadowRenderShadows() && host.shadowManagerFlag() && host.shadowSkeletalShadowsIsVolumetric() && host.shadowVolumetricUsable() &&
        m_shader->getShaderTemplate().isOpaqueSolid() && !m_appearance.isFading())
    {
        ++s_gpuStatistics.cpuShadow;
        return false;
    }
    // the UI's object viewers replace the static shader a node is drawn with (ShaderPrimitiveSorter::setPrepareToViewOverrideFunction): the check below would
    // look at another shader than the one drawn
    if (ShaderPrimitiveSorter::hasPrepareToViewOverride())
    {
        ++s_gpuStatistics.cpuShaderRefused;
        return false;
    }
    GpuSkinning &gpu = gpuSkinning(true);
    if (!gpu.eligible)
    {
        ++s_gpuStatistics.cpuIneligible;
        return false;
    }
    // the skinning decision of skinData: every other frame skinning skips the frames whose parity does not match the owner's network id
    bool skin = true;
    if (m_hasBeenSkinned && m_everyOtherFrameSkinningEnabled)
    {
        const Object *const owner = m_appearance.getOwner();
        if (owner)
        {
            const uint8_t idLow = static_cast<uint8_t>(owner->getNetworkId().getValue());
            const uint8_t frame = static_cast<uint8_t>(Os::getNumberOfUpdates());
            if (((~frame ^ idLow) & 1) == 0)
                skin = false;
        }
    }
    if (!skin && !gpu.last.valid)
    {
        ++s_gpuStatistics.cpuKeepFrame;                                                 // the CPU skinned last: its vertices stay for this frame
        return false;
    }
    // the mode of this frame's skinning, or on a skipped frame the mode of the kept one (the CPU path shows the vertices that skinning made)
    const bool hard = skin ? m_skinningMode == SM_hardSkinning : gpu.last.hard;
    const unsigned layoutKey = hard ? gpu.layoutKeyHard : gpu.layoutKeySoft;
    // every pass of the static shader the sorter draws this primitive with (Shader slot 5, as the sorter's add asked) must have a skinned vertex program
    if (!s_gpuApi->isStaticShaderSkinnable(m_shader->prepareToView(), layoutKey))
    {
        ++s_gpuStatistics.cpuShaderRefused;
        return false;
    }

    checksPart.finish();
    {
        const RenderCpuStatistics::PartScope part("gpu.setObjectToWorld");
        Graphics::setObjectToWorldTransformAndScale(m_appearance.getTransform_w(), Vector(1.0f, 1.0f, 1.0f));
    }
    const PoseModelTransform *const transforms = getSkinningTransforms();                // evaluated as prepareToDrawOnCpu does, skinned or not
    RenderCpuStatistics::PartScope palettePart("gpu.palette");
    if (skin)
    {
        // the extent: the CPU path rebuilds it on hard skinning and on the odd rendered frames of soft skinning; a skinning that does not
        // rebuild it leaves the previous one's due until a consumer replays them (materializeCpuSkinning)
        const bool updatesExtent = hard || (m_appearance.getRenderedFrameNumber() & 1) != 0;
        if (!updatesExtent && gpu.cpuStale && gpu.last.valid && gpu.last.updatesExtent)
            std::swap(gpu.extent, gpu.last);
        if (updatesExtent)
            gpu.extent.valid = false;
        GpuSkinning::Skinning &record = gpu.last;
        record.valid = true;
        record.hard = hard;
        record.updatesExtent = updatesExtent;
        const size_t bones = gpu.bones.size();
        record.palette.resize(bones * 16);
        gpu.rows.resize(bones * 12);
        for (size_t j = 0; j < bones; ++j)
        {
            const PoseModelTransform &t = transforms[gpu.bones[j]];
            std::memcpy(&record.palette[j * 16], &t.matrix[0][0], 16 * sizeof(float));
            float *const row = &gpu.rows[j * 12];
            for (int r = 0; r < 3; ++r)
            {
                row[r * 4 + 0] = t.matrix[0][r];
                row[r * 4 + 1] = t.matrix[1][r];
                row[r * 4 + 2] = t.matrix[2][r];
                row[r * 4 + 3] = t.matrix[3][r];
            }
        }
        gpu.cpuStale = true;
        m_hasBeenSkinned = true;
    }

    palettePart.finish();
    const RenderCpuStatistics::PartScope bindPart("gpu.bind");
    // no volumetric shadow on this path: the volume of an earlier frame goes (the else branch)
    if (m_shadowVolume)
    {
        host.shadowVolumeDestroy(m_shadowVolume);
        m_shadowVolume = nullptr;
    }

    Graphics::setVertexBuffer(*gpu.vertexBuffer);
    Graphics::setIndexBuffer(*m_indexBuffer);
    s_gpuApi->beginSkinnedDraw(layoutKey, gpu.rows.data(), static_cast<int>(gpu.bones.size()));
    gpu.drawLayoutKey = layoutKey;
    gpu.lastDrawGpu = true;                                                              // draw() brackets every pass with resume / end
    ++s_gpuStatistics.gpuDraws;
    if (!s_gpuFirstDrawLogged)
    {
        s_gpuFirstDrawLogged = true;
        Log::write("GPU skinning: first GPU skinned draw (%s, %d vertices, %d bones, layout %03x)", m_mesh.shaderTemplateName.c_str(), m_mesh.vertexCount,
                   static_cast<int>(gpu.bones.size()), layoutKey);
    }
    return true;
}

// The GPU data of the primitive, made and evaluated once: the palette (every transform the mesh's vertices use), the layout of the extra sets and the
// static buffer.  A mesh that does not fit stays on the CPU for good (the reason is kept for the tests and the statistics).
// Two stages: the mesh (influences, palette; all the batch renderer's GPU path needs) on first use, the GPU skinning vertex buffer (the system copy's format plus
// the blend sets) only when `buildBuffer` asks for it, so a primitive that is only ever drawn batched gets no buffer it never uses.
SoftwareBlendSkeletalShaderPrimitive::GpuSkinning &SoftwareBlendSkeletalShaderPrimitive::gpuSkinning(bool buildBuffer) const
{
    if (!m_gpu)
    {
        m_gpu = new GpuSkinning;
        GpuSkinning &gpu = *m_gpu;
        gpu.serial = ++s_gpuSerial;
        const int vertexCount = m_mesh.vertexCount;
        std::string &reason = gpu.meshReason;
        if (s_useMultiStreamVertexBuffers || !m_systemVertexBuffer)
            reason = "multi-stream vertex buffers";
        else if (vertexCount <= 0)
            reason = "no vertices";
        int influences = 0;                                                             // the most influences of a vertex: up to 4 two extra sets, up to 8 four
        if (reason.empty())
        {
            // the transforms of the vertices: the first one of every vertex (hard skinning uses it even at weight 0) and the extra ones
            const SoftwareBlend::TransformData *extra = m_mesh.extraTransformData.data();
            std::vector<int> used;
            for (int i = 0; i < vertexCount && reason.empty(); ++i)
            {
                const SoftwareBlend::SourceVertex &v = m_mesh.sourceVectors[static_cast<size_t>(i)];
                if (1 + v.m_extraTransformDataCount > cs_maximumInfluences)
                {
                    char text[64];
                    std::snprintf(text, sizeof(text), "a vertex with %d influences", 1 + v.m_extraTransformDataCount);
                    reason = text;
                    break;
                }
                influences = std::max(influences, 1 + v.m_extraTransformDataCount);
                used.push_back(v.m_firstTransformData.m_transformIndex);
                for (int k = 0; k < v.m_extraTransformDataCount; ++k)
                    used.push_back(extra++->m_transformIndex);
            }
            if (reason.empty())
            {
                std::sort(used.begin(), used.end());
                used.erase(std::unique(used.begin(), used.end()), used.end());
                if (used.empty() || used.front() < 0)
                    reason = "bad transform index";
                else if (static_cast<int>(used.size()) > s_gpuMaximumBones)
                {
                    char text[64];
                    std::snprintf(text, sizeof(text), "%d bones (the palette holds %d)", static_cast<int>(used.size()), s_gpuMaximumBones);
                    reason = text;
                }
                else
                {
                    gpu.bones = used;
                    gpu.maximumIndex = used.back();
                }
            }
        }
        gpu.influences = influences;
        gpu.meshFits = reason.empty();
    }
    GpuSkinning &gpu = *m_gpu;
    if (!buildBuffer || gpu.bufferEvaluated)
        return gpu;
    gpu.bufferEvaluated = true;

    const int vertexCount = m_mesh.vertexCount;
    std::string &reason = gpu.ineligibleReason;
    reason = gpu.meshReason;
    const VertexBufferFormat systemFormat = m_systemVertexBuffer ? m_systemVertexBuffer->getFormat() : VertexBufferFormat();
    const int sets = systemFormat.getNumberOfTextureCoordinateSets();
    const bool eight = gpu.influences > 4;
    const int blendSets = eight ? 4 : 2;                                                // (weights, offsets) or (weights, offsets, weights 5-8, offsets 5-8)
    VertexBufferFormat gpuFormat = systemFormat;
    if (reason.empty() && sets + blendSets > VertexBufferDescriptor::MAX_TEXTURE_COORDINATE_SETS)
        reason = "no texture coordinate sets left for the blend data";
    if (reason.empty())
    {
        gpuFormat.setNumberOfTextureCoordinateSets(sets + blendSets);
        for (int k = 0; k < blendSets; ++k)
            gpuFormat.setTextureCoordinateSetDimension(sets + k, 4);
        if (SystemVertexBuffer::getDescriptorVertexSize(gpuFormat) > 127 || SystemVertexBuffer::getDescriptorVertexSize(gpuFormat) <= 0)
            reason = "the vertex would be larger than 127 bytes";
    }
    if (!reason.empty())
    {
        ++s_gpuStatistics.ineligiblePrimitives;
        return gpu;
    }

    // the static buffer: the system copy's vertex (colour and texture coordinates as fillConstantVertexBufferData wrote them), the bind pose position / normal /
    // dot3 vector instead of the skinned ones, then the weights and the palette offsets of influences 1-4 (3 * local index; unused influences: weight 0) and, for
    // a mesh with more than four influences on a vertex, those of influences 5-8
    std::vector<int> localOf(static_cast<size_t>(gpu.maximumIndex + 1), -1);
    for (size_t j = 0; j < gpu.bones.size(); ++j)
        localOf[static_cast<size_t>(gpu.bones[j])] = static_cast<int>(j);
    gpu.vertexBuffer = new StaticVertexBuffer(gpuFormat, vertexCount);
    gpu.vertexBuffer->lock();
    {
        VertexBufferReadWriteIterator destination = gpu.vertexBuffer->begin();
        const VertexBufferDescriptor &destinationDescriptor = *destination.getDescriptor();
        const VertexBufferReadIterator source = m_systemVertexBuffer->beginReadOnly();
        const VertexBufferDescriptor &sourceDescriptor = *source.getDescriptor();
        const uint8_t *from = source.rawData();
        uint8_t *to = destination.rawData();
        const SoftwareBlend::TransformData *extra = m_mesh.extraTransformData.data();
        for (int i = 0; i < vertexCount; ++i, from += sourceDescriptor.vertexSize, to += destinationDescriptor.vertexSize)
        {
            std::memcpy(to, from, static_cast<size_t>(sourceDescriptor.vertexSize));
            const SoftwareBlend::SourceVertex &v = m_mesh.sourceVectors[static_cast<size_t>(i)];
            std::memcpy(to + destinationDescriptor.offsetPosition, &v.m_position, sizeof(Vector));
            if (destinationDescriptor.offsetNormal >= 0)
                std::memcpy(to + destinationDescriptor.offsetNormal, &v.m_normal, sizeof(Vector));
            if (m_mesh.hasDot3Vector)
            {
                const SoftwareBlend::Dot3Vector &dot3 = m_mesh.sourceDot3Vectors[static_cast<size_t>(i)];
                const float value[4] = { dot3.m_dot3Vector.x, dot3.m_dot3Vector.y, dot3.m_dot3Vector.z, dot3.m_flipState };
                std::memcpy(to + destinationDescriptor.offsetTextureCoordinateSet[m_mesh.dot3TextureCoordinateSetIndex], value, sizeof(value));
            }
            float weights[8] = { v.m_firstTransformData.m_transformWeight, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
            const float first = static_cast<float>(3 * localOf[static_cast<size_t>(v.m_firstTransformData.m_transformIndex)]);
            float offsets[8] = { first, first, first, first, first, first, first, first };
            for (int k = 0; k < v.m_extraTransformDataCount; ++k, ++extra)
            {
                weights[k + 1] = extra->m_transformWeight;
                offsets[k + 1] = static_cast<float>(3 * localOf[static_cast<size_t>(extra->m_transformIndex)]);
            }
            std::memcpy(to + destinationDescriptor.offsetTextureCoordinateSet[sets], weights, 4 * sizeof(float));
            std::memcpy(to + destinationDescriptor.offsetTextureCoordinateSet[sets + 1], offsets, 4 * sizeof(float));
            if (eight)
            {
                std::memcpy(to + destinationDescriptor.offsetTextureCoordinateSet[sets + 2], weights + 4, 4 * sizeof(float));
                std::memcpy(to + destinationDescriptor.offsetTextureCoordinateSet[sets + 3], offsets + 4, 4 * sizeof(float));
            }
        }
    }
    gpu.vertexBuffer->unlock();
    const int dot3Set = m_mesh.hasDot3Vector ? m_mesh.dot3TextureCoordinateSetIndex : -1;
    gpu.layoutKeySoft = gpuSkinningLayoutKey(sets, sets + 1, dot3Set, false, eight);
    gpu.layoutKeyHard = gpuSkinningLayoutKey(sets, sets + 1, dot3Set, true, eight);
    gpu.eligible = true;
    ++s_gpuStatistics.eligiblePrimitives;
    return gpu;
}

// ---- the batch renderer's side of its GPU path (improvement, no original counterpart) ---------------------------------------------------------------------

unsigned SoftwareBlendSkeletalShaderPrimitive::getBatchSerial() const { return gpuSkinning(false).serial; }

bool SoftwareBlendSkeletalShaderPrimitive::getBatchGpuMesh(const std::vector<int> *&bones, int &influences) const
{
    const GpuSkinning &gpu = gpuSkinning(false);
    bones = &gpu.bones;
    influences = gpu.influences;
    return gpu.meshFits;
}

// what skinIntoSystemVertexBufferForBatch (through skinData) would do this frame: skin (with which branch) or keep the last skinning
bool SoftwareBlendSkeletalShaderPrimitive::decideBatchSkinning(BatchSkinningDecision &decision) const
{
    if (s_useMultiStreamVertexBuffers || !m_systemVertexBuffer || !m_indexBuffer)
        return false;
    if (m_skinningMode != SM_noSkinning && m_skinningMode != SM_hardSkinning && m_skinningMode != SM_softSkinning)
        return false;
    const GpuSkinning &gpu = gpuSkinning(false);
    if (!gpu.meshFits)
        return false;
    bool skin = true;
    if (m_hasBeenSkinned && m_everyOtherFrameSkinningEnabled)
    {
        const Object *const owner = m_appearance.getOwner();
        if (owner)
        {
            const uint8_t idLow = static_cast<uint8_t>(owner->getNetworkId().getValue());
            const uint8_t frame = static_cast<uint8_t>(Os::getNumberOfUpdates());
            if (((~frame ^ idLow) & 1) == 0)
                skin = false;
        }
    }
    if (skin && m_skinningMode == SM_noSkinning && m_hasBeenSkinned)
        skin = false;
    if (!skin && !gpu.last.valid)
        return false;                                                                   // the CPU skinned last: its vertices are only on the CPU
    decision.skin = skin;
    decision.hard = skin ? (m_skinningMode == SM_noSkinning || m_skinningMode == SM_hardSkinning) : gpu.last.hard;
    return true;
}

// the skinning of this frame recorded as the GPU path records it (prepareToDrawOnGpu): the CPU copy follows on demand (materializeCpuSkinning); the skeleton is
// evaluated as skinIntoSystemVertexBufferForBatch evaluates it, skinned or not
void SoftwareBlendSkeletalShaderPrimitive::recordBatchSkinning(const BatchSkinningDecision &decision) const
{
    GpuSkinning &gpu = gpuSkinning(false);
    const PoseModelTransform *const transforms = getSkinningTransforms();
    gpu.lastDrawGpu = false;
    if (!decision.skin)
        return;
    const bool hard = decision.hard;
    const bool updatesExtent = hard || (m_appearance.getRenderedFrameNumber() & 1) != 0;
    if (!updatesExtent && gpu.cpuStale && gpu.last.valid && gpu.last.updatesExtent)
        std::swap(gpu.extent, gpu.last);
    if (updatesExtent)
        gpu.extent.valid = false;
    GpuSkinning::Skinning &record = gpu.last;
    record.valid = true;
    record.hard = hard;
    record.updatesExtent = updatesExtent;
    const size_t bones = gpu.bones.size();
    record.palette.resize(bones * 16);
    gpu.rows.resize(bones * 12);
    for (size_t j = 0; j < bones; ++j)
    {
        const PoseModelTransform &t = transforms[gpu.bones[j]];
        std::memcpy(&record.palette[j * 16], &t.matrix[0][0], 16 * sizeof(float));
        float *const row = &gpu.rows[j * 12];                                           // as prepareToDrawOnGpu: a later unbatched kept frame draws with them
        for (int r = 0; r < 3; ++r)
        {
            row[r * 4 + 0] = t.matrix[0][r];
            row[r * 4 + 1] = t.matrix[1][r];
            row[r * 4 + 2] = t.matrix[2][r];
            row[r * 4 + 3] = t.matrix[3][r];
        }
    }
    gpu.cpuStale = true;
    m_hasBeenSkinned = true;
    ++s_gpuStatistics.batchRecords;
}

const float *SoftwareBlendSkeletalShaderPrimitive::getRecordedBone(size_t localBone) const
{
    return (m_gpu && m_gpu->last.valid && localBone * 16 + 16 <= m_gpu->last.palette.size()) ? &m_gpu->last.palette[localBone * 16] : nullptr;
}

// the batch's GPU vertices: the bind pose position and normal (after the blend targets, as the CPU skinning starts from them), the colour, the weights and
// the palette offsets (3 * the group palette index of the transform; unused influences weight 0 at the first one's offset)
void SoftwareBlendSkeletalShaderPrimitive::writeBatchVertices(uint8_t *data, const VertexBufferDescriptor &d, const std::vector<int> &groupIndexOfTransform,
                                                              PackedArgb color, bool eight) const
{
    const uint32_t argb = color.getArgb();
    const SoftwareBlend::TransformData *extra = m_mesh.extraTransformData.data();
    for (int i = 0; i < m_mesh.vertexCount; ++i, data += d.vertexSize)
    {
        const SoftwareBlend::SourceVertex &v = m_mesh.sourceVectors[static_cast<size_t>(i)];
        std::memcpy(data + d.offsetPosition, &v.m_position, sizeof(Vector));
        std::memcpy(data + d.offsetNormal, &v.m_normal, sizeof(Vector));
        std::memcpy(data + d.offsetColor0, &argb, sizeof(argb));
        float weights[8] = { v.m_firstTransformData.m_transformWeight, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
        const float first = static_cast<float>(3 * groupIndexOfTransform[static_cast<size_t>(v.m_firstTransformData.m_transformIndex)]);
        float offsets[8] = { first, first, first, first, first, first, first, first };
        for (int k = 0; k < v.m_extraTransformDataCount; ++k, ++extra)
        {
            weights[k + 1] = extra->m_transformWeight;
            offsets[k + 1] = static_cast<float>(3 * groupIndexOfTransform[static_cast<size_t>(extra->m_transformIndex)]);
        }
        std::memcpy(data + d.offsetTextureCoordinateSet[0], weights, 4 * sizeof(float));
        std::memcpy(data + d.offsetTextureCoordinateSet[1], offsets, 4 * sizeof(float));
        if (eight)
        {
            std::memcpy(data + d.offsetTextureCoordinateSet[2], weights + 4, 4 * sizeof(float));
            std::memcpy(data + d.offsetTextureCoordinateSet[3], offsets + 4, 4 * sizeof(float));
        }
    }
}

// The system vertex buffer and m_extent as the CPU path would hold them after the GPU path's skinnings (the one that last rebuilt the extent, then the last)
void SoftwareBlendSkeletalShaderPrimitive::materializeCpuSkinning() const
{
    if (!m_gpu || !m_gpu->cpuStale)
        return;
    if (m_gpu->extent.valid)
        replayGpuSkinning(m_gpu->extent.hard, m_gpu->extent.updatesExtent, m_gpu->extent.palette);
    if (m_gpu->last.valid)
        replayGpuSkinning(m_gpu->last.hard, m_gpu->last.updatesExtent, m_gpu->last.palette);
    m_gpu->extent.valid = false;
    m_gpu->cpuStale = false;
    ++s_gpuStatistics.materializations;
}

// One skinning of skinData (its hard or soft branch) with a recorded palette
void SoftwareBlendSkeletalShaderPrimitive::replayGpuSkinning(bool hard, bool updatesExtent, const std::vector<float> &palette) const
{
    ReplayTransforms storage;
    const PoseModelTransform *const transformArray = storage.build(m_gpu->bones, m_gpu->maximumIndex, palette);
    VertexBufferWriteIterator it = m_systemVertexBuffer->beginWriteOnly();
    const VertexBufferDescriptor &descriptor = *it.getDescriptor();
    if (hard)
    {
        uint8_t *const viter = it.rawData();
        uint8_t *const dot3viter = m_mesh.hasDot3Vector ? viter + descriptor.offsetTextureCoordinateSet[m_mesh.dot3TextureCoordinateSetIndex] : nullptr;
        const SoftwareBlend::Bounds bounds = m_mesh.skinHard(transformArray, descriptor.vertexSize, viter, dot3viter, s_useSse);
        AxialBox box;
        box.setMin(bounds.min);
        box.setMax(bounds.max);
        m_extent.setBoxKeepSphere(box);
        m_extent.setSphere(Sphere(bounds.center, bounds.radius));
    }
    else
        m_mesh.skinSoft(transformArray, it, updatesExtent ? &m_extent : nullptr);
}

bool SoftwareBlendSkeletalShaderPrimitive::wasLastDrawGpuSkinned() const { return m_gpu && m_gpu->lastDrawGpu; }
bool SoftwareBlendSkeletalShaderPrimitive::isGpuSkinningEligible() const { return gpuSkinning(true).eligible; }
const std::string &SoftwareBlendSkeletalShaderPrimitive::getGpuIneligibleReason() const { return m_gpu ? m_gpu->ineligibleReason : cs_emptyString; }
const StaticVertexBuffer *SoftwareBlendSkeletalShaderPrimitive::getGpuVertexBuffer() const { return m_gpu ? m_gpu->vertexBuffer : nullptr; }
const std::vector<int> &SoftwareBlendSkeletalShaderPrimitive::getGpuBones() const { return m_gpu ? m_gpu->bones : cs_noBones; }
const std::vector<float> &SoftwareBlendSkeletalShaderPrimitive::getGpuPaletteRows() const { return m_gpu ? m_gpu->rows : cs_noRows; }
unsigned SoftwareBlendSkeletalShaderPrimitive::getGpuLayoutKey(bool hard) const { return m_gpu ? (hard ? m_gpu->layoutKeyHard : m_gpu->layoutKeySoft) : 0u; }

// the original body (improvement: a GPU skinning that a consumer has not replayed yet is replayed first, and the CPU skinning below supersedes it)
void SoftwareBlendSkeletalShaderPrimitive::prepareToDrawOnCpu() const
{
    if (m_gpu)
    {
        materializeCpuSkinning();
        m_gpu->last.valid = false;
        m_gpu->lastDrawGpu = false;                 // draw() must not bracket this CPU draw (e.g. after the GPU path was switched off at run time)
    }
    Graphics::setObjectToWorldTransformAndScale(m_appearance.getTransform_w(), Vector(1.0f, 1.0f, 1.0f));   // the original passes Vector::xyz111
    const PoseModelTransform *const transforms = getSkinningTransforms();

    // the system copy is skinned, then copied into the dynamic buffer as a whole: dynamic vertex size * vertex count bytes (both formats have the same layout)
    skinData(transforms, *m_systemVertexBuffer);
    m_dynamicVertexBuffer->lock(m_mesh.vertexCount, false);
    {
        VertexBufferWriteIterator destination = m_dynamicVertexBuffer->begin();
        const VertexBufferReadIterator source = m_systemVertexBuffer->beginReadOnly();
        const size_t bytes = static_cast<size_t>(destination.getDescriptor()->vertexSize) * static_cast<size_t>(m_systemVertexBuffer->getNumberOfVertices());
        std::memcpy(destination.rawData(), source.rawData(), bytes);
    }
    m_dynamicVertexBuffer->unlock();

    // the volumetric shadow of the primitive: ShadowManager enabled, allowed and skeletal shadows == 2, the volumes usable
    // the shader template opaque solid (vtable slot 4 of the template, 0x10) and the appearance not fading.  The volume is created on first use
    // (with the primitive type 1 = animating, the shader type from Shader slot 6 usesVertexShader, the name of the appearance template), refilled with the skinned
    // system vertex buffer and the index buffer every frame and rendered; when any condition fails the volume is deleted.
    const ClientObjectHost &host = ClientObjectHost::get();
    if (host.shadowRenderShadows() && host.shadowManagerFlag() && host.shadowSkeletalShadowsIsVolumetric() && host.shadowVolumetricUsable() &&
        m_shader->getShaderTemplate().isOpaqueSolid() && !m_appearance.isFading())
    {
        if (!m_shadowVolume)
            m_shadowVolume = host.shadowVolumeCreateAnimating(m_shader->usesVertexShader(), m_appearance.getAppearanceTemplate()->getName());
        if (m_shadowVolume)
        {
            host.shadowVolumeAddSystemPrimitive(m_shadowVolume, m_systemVertexBuffer, m_indexBuffer);
            host.shadowVolumeRenderAppearance(m_shadowVolume, m_appearance.getOwner(), &m_appearance);
        }
    }
    else if (m_shadowVolume)
    {
        host.shadowVolumeDestroy(m_shadowVolume);                                       // operator delete
        m_shadowVolume = nullptr;
    }

    Graphics::setVertexBuffer(*m_vertexBufferVector);
    Graphics::setIndexBuffer(*m_indexBuffer);
}

// every render command (improvement: a primitive whose prepareToDraw skinned on the GPU draws through drawGpuSkinned; NULL m_gpu with the key off)
void SoftwareBlendSkeletalShaderPrimitive::draw() const
{
    if (m_gpu && m_gpu->lastDrawGpu)
    {
        drawGpuSkinned();
        return;
    }
    ++s_numberOfDraws;
    for (size_t i = 0; i < m_mesh.renderCommands.size(); ++i)
        executeRenderCommand(m_mesh.renderCommands[i]);
}

// draw() of a GPU skinned primitive: the render commands with the skinned variant of the selected pass's vertex program, the plain one again afterwards
void SoftwareBlendSkeletalShaderPrimitive::drawGpuSkinned() const
{
    if (!s_gpuApi->resumeSkinnedDraw(m_gpu->drawLayoutKey))
        ++s_gpuStatistics.passMisses;                                                   // the pass has no skinned program (the plugin reports it once)
    ++s_numberOfDraws;
    for (size_t i = 0; i < m_mesh.renderCommands.size(); ++i)
        executeRenderCommand(m_mesh.renderCommands[i]);
    s_gpuApi->endSkinnedDraw();
}

// Shader slot 2, on the modifiable shader
void SoftwareBlendSkeletalShaderPrimitive::setCustomizationData(CustomizationData *customizationData)
{
    m_shader->setCustomizationData(customizationData);
}

void SoftwareBlendSkeletalShaderPrimitive::addCustomizationVariables(CustomizationData &customizationData) const
{
    m_shader->addCustomizationVariables(customizationData);
}

// evaluates the skeleton of the lod; the per-vertex loops after it are empty in the release build
void SoftwareBlendSkeletalShaderPrimitive::calculateSkinnedGeometryNow()
{
    (void)getSkinningTransforms();
}

void SoftwareBlendSkeletalShaderPrimitive::setSkinningMode(SkinningMode skinningMode)
{
    m_skinningMode = skinningMode;
}

// the pick of a creature under the mouse tests its skinned mesh: the segment against the triangles of the index buffer, the vertices read from the
// system copy that prepareToDraw skinned for the last frame (the original reads them from the same buffer).  A collidable shader template and the primitive's box extent come
// first; the nearest front-facing triangle wins (`result.m_point` moves to it, the normal is the triangle's).  The index buffer is read as a triangle list of
// getNumberOfIndices() / 3 triangles, exactly as the original does for the whole buffer (the strip render commands share it).
// x87 evaluation: the differences are stored floats; the cross product's products and difference stay in registers (rounded to the precision control) and the components
// are stored; the scaled normal is the stored float times 100; the dot products are sums of register products.  The "front facing" test is dot(direction, normal) < 0 with the
// direction end - start of the call (not the shortened segment).
bool SoftwareBlendSkeletalShaderPrimitive::collide(const Vector &start_o, const Vector &end_o, CollisionInfo &result) const
{
    materializeCpuSkinning();                                                           // improvement: the vertices / extent of the last GPU skinning (nothing with the key off)
    result.m_point = end_o;
    if (!m_shader->getShaderTemplate().isCollidable())
        return false;
    if (!m_extent.intersect(start_o, result.m_point))                                   // the original calls BoxExtent::realIntersect(start, end, 0, 0)
        return false;
    if (!m_systemVertexBuffer || !m_hasBeenSkinned)                                     // not skinned yet: the buffer holds no geometry to test
        return false;

    const X87::Rounder rd;
    bool collided = false;
    const Vector direction(end_o.x - start_o.x, end_o.y - start_o.y, end_o.z - start_o.z);

    m_indexBuffer->lock();
    const Index *indices = m_indexBuffer->beginReadOnly();
    const int triangleCount = m_indexBuffer->getNumberOfIndices() / 3;
    const VertexBufferReadIterator vertices = m_systemVertexBuffer->beginReadOnly();
    for (int triangle = 0; triangle < triangleCount; ++triangle, indices += 3)
    {
        VertexBufferReadIterator i0(vertices);
        i0 += indices[0];
        VertexBufferReadIterator i1(vertices);
        i1 += indices[1];
        VertexBufferReadIterator i2(vertices);
        i2 += indices[2];
        const Vector &v0 = i0.getPosition();
        const Vector &v1 = i1.getPosition();
        const Vector &v2 = i2.getPosition();

        const Vector e1(v1.x - v0.x, v1.y - v0.y, v1.z - v0.z);
        const Vector e2(v0.x - v2.x, v0.y - v2.y, v0.z - v2.z);
        const Vector cross(static_cast<float>(rd(rd(static_cast<double>(e1.z) * e2.y) - rd(static_cast<double>(e1.y) * e2.z))),
                           static_cast<float>(rd(rd(static_cast<double>(e2.z) * e1.x) - rd(static_cast<double>(e1.z) * e2.x))),
                           static_cast<float>(rd(rd(static_cast<double>(e1.y) * e2.x) - rd(static_cast<double>(e2.y) * e1.x))));
        const Vector normal(static_cast<float>(rd(static_cast<double>(cross.x) * 100.0)), static_cast<float>(rd(static_cast<double>(cross.y) * 100.0)),
                            static_cast<float>(rd(static_cast<double>(cross.z) * 100.0)));
        // the squared length of the scaled normal, summed as (z*z + y*y) + x*x, must exceed the square of 1e-5f (a NaN skips the triangle as well)
        const double lengthSquared = rd(rd(rd(static_cast<double>(normal.z) * normal.z) + rd(static_cast<double>(normal.y) * normal.y)) + rd(static_cast<double>(normal.x) * normal.x));
        const double minimum = rd(static_cast<double>(1e-5f) * static_cast<double>(1e-5f));
        if (!(minimum < lengthSquared))
            continue;
        // front facing only: (dir.z*n.z + dir.y*n.y) + dir.x*n.x must be below zero (a NaN skips the triangle as well)
        const double facing = rd(rd(rd(static_cast<double>(direction.z) * normal.z) + rd(static_cast<double>(direction.y) * normal.y)) + rd(static_cast<double>(direction.x) * normal.x));
        if (!(facing < 0.0))
            continue;

        // Vector::dot: ((v0.z*n.z + v0.y*n.y) + v0.x*n.x), negated and stored as the plane's d
        const double planeDot = rd(rd(rd(static_cast<double>(v0.z) * normal.z) + rd(static_cast<double>(v0.y) * normal.y)) + rd(static_cast<double>(v0.x) * normal.x));
        const Plane plane(normal, static_cast<float>(-planeDot));
        Vector hit;
        if (!plane.findIntersection(start_o, result.m_point, hit))
            continue;
        // the differences stay in registers, ((dz*dz + dy*dy) + dx*dx) stored as a float
        const double hx = rd(static_cast<double>(start_o.x) - hit.x);
        const double hy = rd(static_cast<double>(start_o.y) - hit.y);
        const double hz = rd(static_cast<double>(start_o.z) - hit.z);
        const float nearer = static_cast<float>(rd(rd(rd(hz * hz) + rd(hy * hy)) + rd(hx * hx)));
        // start.magnitudeBetweenSquared(point): the same register evaluation, not stored as a float
        const double fx = rd(static_cast<double>(start_o.x) - result.m_point.x);
        const double fy = rd(static_cast<double>(start_o.y) - result.m_point.y);
        const double fz = rd(static_cast<double>(start_o.z) - result.m_point.z);
        const double current = rd(rd(rd(fz * fz) + rd(fy * fy)) + rd(fx * fx));
        // go on only while current > nearer
        if (static_cast<double>(nearer) < current && hit.inPolygon(v0, v1, v2))
        {
            collided = true;
            Vector unit = normal;
            unit.normalize();
            result.m_point = hit;
            result.m_normal = unit;
        }
    }
    m_indexBuffer->unlock();
    return collided;
}

SoftwareBlendSkeletalShaderPrimitive *SoftwareBlendSkeletalShaderPrimitive::asSoftwareBlendSkeletalShaderPrimitive() { return this; }
const SoftwareBlendSkeletalShaderPrimitive *SoftwareBlendSkeletalShaderPrimitive::asSoftwareBlendSkeletalShaderPrimitive() const { return this; }

bool SoftwareBlendSkeletalShaderPrimitive::calculateBoundingBox(Vector &minimum, Vector &maximum) const
{
    SoftwareBlend::calculateBoundingBox(m_mesh.vertexCount, m_mesh.sourceVectors.data(), m_mesh.extraTransformData.data(), getSkinningTransforms(), minimum, maximum);
    return true;
}

void SoftwareBlendSkeletalShaderPrimitive::skinData(const PoseModelTransform *transformArray, SystemVertexBuffer &destination) const
{
    // every other frame skinning: after the first skinning, only the frames whose parity matches the owner's network id are skinned
    if (m_hasBeenSkinned && m_everyOtherFrameSkinningEnabled)
    {
        const Object *const owner = m_appearance.getOwner();
        if (owner)
        {
            const uint8_t idLow = static_cast<uint8_t>(owner->getNetworkId().getValue());   // the low byte of the id
            const uint8_t frame = static_cast<uint8_t>(Os::getNumberOfUpdates());
            if (((~frame ^ idLow) & 1) == 0)
                return;
        }
    }

    if (m_skinningMode == SM_noSkinning && m_hasBeenSkinned)
        return;

    VertexBufferWriteIterator it = destination.beginWriteOnly();
    const VertexBufferDescriptor &descriptor = *it.getDescriptor();
    if (m_skinningMode == SM_noSkinning || m_skinningMode == SM_hardSkinning)
    {
        uint8_t *const viter = it.rawData();
        uint8_t *const dot3viter = m_mesh.hasDot3Vector ? viter + descriptor.offsetTextureCoordinateSet[m_mesh.dot3TextureCoordinateSetIndex] : nullptr;
        const SoftwareBlend::Bounds bounds = m_mesh.skinHard(transformArray, descriptor.vertexSize, viter, dot3viter, s_useSse);
        AxialBox box;
        box.setMin(bounds.min);
        box.setMax(bounds.max);
        m_extent.setBoxKeepSphere(box);
        m_extent.setSphere(Sphere(bounds.center, bounds.radius));
    }
    else if (m_skinningMode == SM_softSkinning)
    {
        // the extent is rebuilt on the frames whose rendered frame number is odd (bit 0 of the appearance byte +0x10)
        BoxExtent *const extent = (m_appearance.getRenderedFrameNumber() & 1) ? &m_extent : nullptr;
        m_mesh.skinSoft(transformArray, it, extent);
    }
    m_hasBeenSkinned = true;
}

// ======================================================================================================================================================
// The side of FullGeometrySkeletalAppearanceBatchRenderer (asks every primitive of a batched appearance for these three)
// ======================================================================================================================================================

namespace
{
    const std::string                    s_indexColor0("index_color_0");
    CustomizableShader::StringVector     s_hueVariableNames;               // filled by getHueInfo; reused by every call
    CustomizableShader::PackedArgbVector s_hueColors;
    const float                          cs_darkenFraction = 0.09f;
    const Tag                            TAG_MAIN = TAG_STR("MAIN");       // 0x4d41494e
}

const SystemVertexBuffer *SoftwareBlendSkeletalShaderPrimitive::skinIntoSystemVertexBufferForBatch() const
{
    if (s_useMultiStreamVertexBuffers)
        return nullptr;
    if (m_gpu)
    {
        materializeCpuSkinning();                                                       // improvement: as prepareToDrawOnCpu
        m_gpu->last.valid = false;
        m_gpu->lastDrawGpu = false;
    }
    // a write iterator over the system vertex buffer, skinData (the skeleton's +4 is its unused second argument)
    skinData(getSkinningTransforms(), *m_systemVertexBuffer);
    return m_systemVertexBuffer;
}

const StaticIndexBuffer *SoftwareBlendSkeletalShaderPrimitive::getIndexBufferForBatch() const
{
    if (s_useMultiStreamVertexBuffers)
        return nullptr;
    return m_indexBuffer;
}

PackedArgb SoftwareBlendSkeletalShaderPrimitive::getRepresentativeColor() const
{
    if (!m_representativeColorValid)
    {
        m_representativeColor = computeRepresentativeColor(*m_shader);
        m_representativeColorValid = true;
    }
    return m_representativeColor;
}

// the part after getHueInfo succeeded: a leading "index_color_0" is skipped; the first remaining variable's colour is taken, then
// replaced by the colour of the variable with the lowest positive number after its last '_' (sscanf "%d"); false when no variable remains
bool SoftwareBlendSkeletalShaderPrimitive::selectHueColor(const CustomizableShader::StringVector &names, const CustomizableShader::PackedArgbVector &colors, PackedArgb &color)
{
    const int count = static_cast<int>(names.size());
    int index = (*names[0] == s_indexColor0) ? 1 : 0;
    if (!(index < count))
        return false;

    color = colors[static_cast<size_t>(index)];
    int lowestNumber = 0x7fffffff;
    for (; index < count; ++index)
    {
        const std::string &name = *names[static_cast<size_t>(index)];
        if (name.empty())
            continue;
        const std::string::size_type underscore = name.rfind('_');
        if (underscore == std::string::npos)
            continue;
        int number = 0;
        if (std::sscanf(name.c_str() + underscore + 1, "%d", &number) == 1 && number > 0 && number < lowestNumber)
        {
            lowestNumber = number;
            color = colors[static_cast<size_t>(index)];
        }
    }
    return true;
}

// the end: 9 percent of the way towards VectorArgb::solidBlack: ((black - c) * 0.09) + c per component in a register, stored as floats
// then packed
PackedArgb SoftwareBlendSkeletalShaderPrimitive::darkenRepresentativeColor(const PackedArgb &color)
{
    const VectorArgb source(color);
    const VectorArgb &black = VectorArgb::solidBlack;
    const X87::Rounder rd;
    const double k = static_cast<double>(cs_darkenFraction);
    const VectorArgb darkened(static_cast<float>(rd(rd(rd(static_cast<double>(black.a) - source.a) * k) + source.a)),
                              static_cast<float>(rd(rd(rd(static_cast<double>(black.r) - source.r) * k) + source.r)),
                              static_cast<float>(rd(rd(rd(static_cast<double>(black.g) - source.g) * k) + source.g)),
                              static_cast<float>(rd(rd(rd(static_cast<double>(black.b) - source.b) * k) + source.b)));
    return PackedArgb(darkened);
}

PackedArgb SoftwareBlendSkeletalShaderPrimitive::computeRepresentativeColor(const Shader &shader)
{
    PackedArgb color = PackedArgb::solidGray;

    // the customizable shader: the primitive's own, else the one behind an owner proxy shader; both casts are __RTDynamicCast
    const CustomizableShader *customizableShader = dynamic_cast<const CustomizableShader *>(&shader);
    if (!customizableShader)
    {
        const OwnerProxyShader *const proxy = dynamic_cast<const OwnerProxyShader *>(&shader);
        if (proxy)
            customizableShader = dynamic_cast<const CustomizableShader *>(proxy->getRealShader());
    }

    // the palette colour (getHueInfo fills the two static vectors)
    bool haveColor = false;
    if (customizableShader && customizableShader->getHueInfo(s_hueVariableNames, s_hueColors))
        haveColor = selectHueColor(s_hueVariableNames, s_hueColors, color);

    // no palette colour: the representative colour of the MAIN texture of the static shader (Shader slot 5)
    if (!haveColor)
    {
        const StaticShader &staticShader = shader.prepareToView();
        if (staticShader.hasTexture(TAG_MAIN))
        {
            const Texture *texture = nullptr;
            if (staticShader.getTexture(TAG_MAIN, texture) && texture)
                color = texture->getRepresentativeColor();
        }
    }

    return darkenRepresentativeColor(color);
}
