// SoftwareBlendSkeletalShaderPrimitive.cpp -- see SoftwareBlendSkeletalShaderPrimitive.h.
#include "SoftwareBlendSkeletalShaderPrimitive.h"

#include "AppearanceTemplate.h"
#include "AxialBox.h"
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
#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/SystemVertexBuffer.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/VertexBufferVector.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    bool s_installed = false;
    bool s_useMultiStreamVertexBuffers = false;
    bool s_useSse = false;
    int  s_numberOfDraws = 0;                       // test support

    // SkeletalAppearance2::Services: the draw side the appearance logic reaches (creation)

    // the creation loop of SkeletalMeshGeneratorTemplate::addShaderPrimitives (after fillMeshConstructionHelper): one primitive per shader of the mesh
    // the customization data handed to each (vtable slot 9), then the texture renderers of the mesh
    void serviceCreateShaderPrimitives(SkeletalAppearance2 &appearance, int lodIndex, CustomizationDataAccess *customizationData, const MeshConstructionHelper &mesh,
                                SkeletalAppearance2::ShaderPrimitiveVector &primitives)
    {
        CustomizationData *const data = customizationData ? &static_cast<CustomizationDataAdapter *>(customizationData)->getCustomizationData() : nullptr;
        const size_t firstPrimitiveIndex = primitives.size();                           // local_14: the vector size before this mesh's primitives
        const int shaderCount = mesh.getShaderCount();
        for (int shaderIndex = 0; shaderIndex < shaderCount; ++shaderIndex)
        {
            SoftwareBlendSkeletalShaderPrimitive *const primitive = new SoftwareBlendSkeletalShaderPrimitive(appearance, lodIndex, mesh, shaderIndex);
            primitive->setCustomizationData(data);                                      // vtable +0x24
            primitives.push_back(primitive);
        }

        // the texture renderers of the mesh.  TextureRendererList::fetch is reached through
        // MeshAssetServices, which SoftwareBlendSkeletalShaderPrimitive::bindTextureRenderers binds to the clientTextureRenderer library once
        // SetupClientTextureRenderer::install has run (unbound -- hermetic tests -- every template resolves to null and no renderer is made)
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
                //   place in the vector; later renderers of the same shader are added to that wrapper (vtable +0x48: asTextureRendererShaderPrimitive)
                TextureRendererShaderPrimitive *wrapper = primitive->asTextureRendererShaderPrimitive();
                const Shader *shader = nullptr;
                if (!wrapper)
                {
                    shader = &primitive->asSoftwareBlendSkeletalShaderPrimitive()->getShader();                                        // vtable +0x40, +4
                    wrapper = new TextureRendererShaderPrimitive(primitive);
                    primitives[primitiveIndex] = wrapper;
                }
                else
                    shader = &wrapper->asSoftwareBlendSkeletalShaderPrimitive()->getShader();                                          // vtable +0x40 (forwards), +4

                TextureRenderer *const textureRenderer = textureRendererTemplate->createTextureRenderer();                             // slot 1
                textureRenderer->setCustomizationData(data);                                                                          // slot 1 (param_3)
                const Texture *const texture = textureRenderer->fetchTexture();                                                       // slot 3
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

    // MeshAssetServices bound to the clientTextureRenderer package (the original calls TextureRendererList / TextureRendererTemplate
    //      directly, and the .mgn load)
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
    // trTemplate->addCustomizationVariables(customizationData) (slot 2); the mesh package hands the appearance's CustomizationData behind its adapter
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

// binds MeshAssetServices (the texture renderer cache of the .mgn templates and) to TextureRendererList / TextureRendererTemplate.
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
    SkeletalAppearance2::clearServices();
    s_installed = false;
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
  m_skinningMode(SM_softSkinning),                 // +0x40 = 2
  m_hasBeenSkinned(false),
  m_everyOtherFrameSkinningEnabled(false),
  m_representativeColorValid(false),               // +0x4e = 0
  m_representativeColor(),
  m_extent()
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

    // the constant data format (local_1c, multi-stream only): colour, every set except the 4d dot3 set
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

    // the skinned (dynamic) data format (local_14): position | normal (5); the single stream format adds colour and every set; the multi-stream format adds only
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

    const int vertexCount = m_mesh.vertexCount;                                         // +0x28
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
        m_staticVertexBuffer->lock();                                                   // +0x20 = 0; graphics data lock(false)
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
    delete m_indexBuffer;                          // +0x24
    delete m_staticVertexBuffer;                   // +0x18
    delete m_systemVertexBuffer;                   // +0x1c
    delete m_dynamicVertexBuffer;                  // +0x14
    delete m_vertexBufferVector;                   // +0x20
    // the render commands (+0x10) and the source data are members of m_mesh; the shadow volume
    if (m_shadowVolume)
        ClientObjectHost::get().shadowVolumeDestroy(m_shadowVolume);
    m_shadowVolume = nullptr;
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

// the dynamic vertex buffer's sort key (vtable +0xc)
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

void SoftwareBlendSkeletalShaderPrimitive::prepareToDraw() const
{
    Graphics::setObjectToWorldTransformAndScale(m_appearance.getTransform_w(), Vector(1.0f, 1.0f, 1.0f));
    const PoseModelTransform *const transforms = getSkinningTransforms();

    // the system copy is skinned, then copied into the dynamic buffer as a whole: dynamic vertex size * vertex count bytes (both formats have the same layout)
    skinData(transforms, *m_systemVertexBuffer);
    m_dynamicVertexBuffer->lock(m_mesh.vertexCount, false);                             // +0x1c = count; graphics data vtable +4 (count, false)
    {
        VertexBufferWriteIterator destination = m_dynamicVertexBuffer->begin();
        const VertexBufferReadIterator source = m_systemVertexBuffer->beginReadOnly();
        const size_t bytes = static_cast<size_t>(destination.getDescriptor()->vertexSize) * static_cast<size_t>(m_systemVertexBuffer->getNumberOfVertices());
        std::memcpy(destination.rawData(), source.rawData(), bytes);
    }
    m_dynamicVertexBuffer->unlock();                                                    // graphics data vtable +0xc, +0x18 = 0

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

// every render command
void SoftwareBlendSkeletalShaderPrimitive::draw() const
{
    ++s_numberOfDraws;
    for (size_t i = 0; i < m_mesh.renderCommands.size(); ++i)
        executeRenderCommand(m_mesh.renderCommands[i]);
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
    result.m_point = end_o;
    if (!m_shader->getShaderTemplate().isCollidable())                                  // Shader +8 (the template) vtable slot 5
        return false;
    if (!m_extent.intersect(start_o, result.m_point))                                   // BoxExtent slot 17 realIntersect(start, end, 0, 0) on +0x54
        return false;
    if (!m_systemVertexBuffer || !m_hasBeenSkinned)                                     // +0x1c == 0 -> false (not skinned yet: the buffer holds no geometry to test)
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
        // ((z*z + y*y) + x*x) of the scaled normal against the square of 1e-5f (squared in a register): fcompp, C0 -> go on
        const double lengthSquared = rd(rd(rd(static_cast<double>(normal.z) * normal.z) + rd(static_cast<double>(normal.y) * normal.y)) + rd(static_cast<double>(normal.x) * normal.x));
        const double minimum = rd(static_cast<double>(1e-5f) * static_cast<double>(1e-5f));
        if (!(minimum < lengthSquared))
            continue;
        // ((dir.z*n.z + dir.y*n.y) + dir.x*n.x) < 0 (fcomp 0.0, test ah 5, jp: neither >= 0 nor unordered)
        const double facing = rd(rd(rd(static_cast<double>(direction.z) * normal.z) + rd(static_cast<double>(direction.y) * normal.y)) + rd(static_cast<double>(direction.x) * normal.x));
        if (!(facing < 0.0))
            continue;

        // Vector::dot: ((v0.z*n.z + v0.y*n.y) + v0.x*n.x), negated (fchs) and stored as the plane's d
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
        // start.magnitudeBetweenSquared(point): the same register evaluation, returned in st0
        const double fx = rd(static_cast<double>(start_o.x) - result.m_point.x);
        const double fy = rd(static_cast<double>(start_o.y) - result.m_point.y);
        const double fz = rd(static_cast<double>(start_o.z) - result.m_point.z);
        const double current = rd(rd(rd(fz * fz) + rd(fy * fy)) + rd(fx * fx));
        // fcomp [nearer]; test ah 0x41; jne -> skip: go on only while current > nearer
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
        const Object *const owner = m_appearance.getOwner();                            // appearance +0xc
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
        box.setMin(bounds.min);                                                         // +0x70
        box.setMax(bounds.max);                                                         // +0x7c
        m_extent.setBoxKeepSphere(box);
        m_extent.setSphere(Sphere(bounds.center, bounds.radius));                       // +0x5c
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
// the side of FullGeometrySkeletalAppearanceBatchRenderer (asks every primitive of a batched appearance for these three)
// ======================================================================================================================================================

namespace
{
    const std::string                    s_indexColor0("index_color_0");
    CustomizableShader::StringVector     s_hueVariableNames;               // reused by every call
    CustomizableShader::PackedArgbVector s_hueColors;
    const float                          cs_darkenFraction = 0.09f;
    const Tag                            TAG_MAIN = TAG_STR("MAIN");       // 0x4d41494e
}

const SystemVertexBuffer *SoftwareBlendSkeletalShaderPrimitive::skinIntoSystemVertexBufferForBatch() const
{
    if (s_useMultiStreamVertexBuffers)
        return nullptr;
    // a write iterator over the system vertex buffer, skinData (the skeleton's +4 is its unused second argument)
    skinData(getSkinningTransforms(), *m_systemVertexBuffer);
    return m_systemVertexBuffer;                                                        // +0x1c
}

const StaticIndexBuffer *SoftwareBlendSkeletalShaderPrimitive::getIndexBufferForBatch() const
{
    if (s_useMultiStreamVertexBuffers)
        return nullptr;
    return m_indexBuffer;                                                               // +0x24
}

PackedArgb SoftwareBlendSkeletalShaderPrimitive::getRepresentativeColor() const
{
    if (!m_representativeColorValid)                                                    // +0x4e
    {
        m_representativeColor = computeRepresentativeColor(*m_shader);
        m_representativeColorValid = true;
    }
    return m_representativeColor;                                                       // +0x50
}

// the part after getHueInfo succeeded: a leading "index_color_0" is skipped (size compare, then repe cmpsb); the first remaining variable's colour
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
        if (name.empty())                                                               // size < 1
            continue;
        const std::string::size_type underscore = name.rfind('_');                       // reverse find_if over [begin, begin + min(npos, size - 1) + 1)
        if (underscore == std::string::npos)
            continue;
        int number = 0;
        if (std::sscanf(name.c_str() + underscore + 1, "%d", &number) == 1 && number > 0 && number < lowestNumber)   // format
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
