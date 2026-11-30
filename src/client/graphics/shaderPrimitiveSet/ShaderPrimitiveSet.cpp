// ShaderPrimitiveSet.cpp -- see ShaderPrimitiveSet.h.
#include "ShaderPrimitiveSet.h"

#include "MemoryBlockManager.h"
#include "ExitChain.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "Transform.h"
#include "X87Precision.h"
#include "Appearance.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/StaticVertexBuffer.h"

namespace
{
    MemoryBlockManager *s_memoryBlockManager = nullptr;
    bool s_removed = false;                                  // reconstruction: the exit chain has run (see LocalShaderPrimitive::operator delete)
    const Tag TAG_DOT3 = TAG_STR("DOT3");                    // 0x444f5433
}

// =================================================================================================================================
// LocalShaderPrimitive
// =================================================================================================================================

// MemoryBlockManager("ShaderPrimitiveSet::LocalShaderPrimitive::mbm", shared, element size 0x18, 0, 0, 0) + ExitChain "...::remove"
void ShaderPrimitiveSet::LocalShaderPrimitive::install()
{
    if (!s_memoryBlockManager)
    {
        s_removed = false;
        s_memoryBlockManager = new MemoryBlockManager("ShaderPrimitiveSet::LocalShaderPrimitive::mbm", true, memoryBlockElementSize<ShaderPrimitiveSet::LocalShaderPrimitive>(0x18), 0, 0, 0);
#if !defined(_DEBUG)
        SWG_ORIGINAL_LAYOUT(sizeof(ShaderPrimitiveSet::LocalShaderPrimitive) <= 0x18, "pool element 0x18 holds a LocalShaderPrimitive");
#endif
        ExitChain::add(&ShaderPrimitiveSet::LocalShaderPrimitive::remove, "ShaderPrimitiveSet::LocalShaderPrimitive::remove");
    }
}

void ShaderPrimitiveSet::LocalShaderPrimitive::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
    s_removed = true;
}

// MemoryBlockManager::allocate / free on the shared block manager (heap fallback before install)
void *ShaderPrimitiveSet::LocalShaderPrimitive::operator new(size_t size)
{
    if (s_memoryBlockManager)
        return s_memoryBlockManager->allocate(false);
    return ::operator new(size);
}

void ShaderPrimitiveSet::LocalShaderPrimitive::operator delete(void *pointer)
{
    if (s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
    else if (!s_removed)
        ::operator delete(pointer);
    // after the exit chain removed the block manager the memory belongs to its (deleted) blocks: leaked on purpose (a replay keeps its object world alive)
}

ShaderPrimitiveSet::LocalShaderPrimitive::LocalShaderPrimitive(const Appearance *appearance, const ShaderPrimitiveSet *shaderPrimitiveSet,
                                                               const ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate *localShaderPrimitiveTemplate)
: ShaderPrimitive(), m_appearance(appearance), m_template(localShaderPrimitiveTemplate), m_shader(nullptr), m_modifiableShader(nullptr),
  m_shaderPrimitiveSet(shaderPrimitiveSet)
{
    m_shader = m_template->getShaderTemplate()->fetchShader();                  // ShaderTemplate vtable slot 8

    const StaticShader *staticShader = dynamic_cast<const StaticShader *>(m_shader);
    if (staticShader && staticShader->addedDot3Placeholder())
    {
        StaticShader *modifiable = staticShader->fetchModifiable();            // copy constructor, users + 1

        // texture coordinate set count / dimension of the last set come straight from the vertex format flags (>> 8 & 0xf, >> (2n + 10) & 3)
        const VertexBufferFormat &format = m_template->getVertexBuffer()->getFormat();
        const int sets = format.getNumberOfTextureCoordinateSets();
        if ((sets == 1 || sets > 2) && format.getTextureCoordinateSetDimension(sets - 1) > 2)
            modifiable->setTextureCoordinateSet(TAG_DOT3, static_cast<uint8_t>(sets - 1));

        m_modifiableShader = modifiable;
        m_shader->release();                                                     // drop the template's reference
        m_shader = m_modifiableShader;
    }
}

ShaderPrimitiveSet::LocalShaderPrimitive::~LocalShaderPrimitive()
{
    m_shader->release();
    m_modifiableShader = nullptr;
    m_shaderPrimitiveSet = nullptr;
}

const ShaderTemplate *ShaderPrimitiveSet::LocalShaderPrimitive::getShaderTemplate() const
{
    return &m_shader->getShaderTemplate();                                       // *(m_shader + 8)
}

void ShaderPrimitiveSet::LocalShaderPrimitive::getCostEstimate(int &numberOfVertices, int &numberOfTriangles, float &complexity) const
{
    m_template->getCostEstimate(numberOfVertices, numberOfTriangles, complexity);
}

// tail call into Shader slot 4
float ShaderPrimitiveSet::LocalShaderPrimitive::alter(float time)
{
    return m_shader->alter(time);
}

// tail call into Shader slot 5
const StaticShader &ShaderPrimitiveSet::LocalShaderPrimitive::prepareToView() const
{
    return m_shader->prepareToView();
}

// the appearance's translation
const Vector ShaderPrimitiveSet::LocalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = m_appearance->getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

// squared distance from the sorter's camera position (the original sums in x87 extended precision)
float ShaderPrimitiveSet::LocalShaderPrimitive::getDepthSquaredSortKey() const
{
    const Transform &transform = m_appearance->getTransform_w();
    const Vector &camera = ShaderPrimitiveSorter::getCurrentCameraPosition();
    // x87 order: dx is stored as a float, dy / dz stay in registers, (dz*dz + dy*dy) + dx*dx (X87Precision.h)
    const X87::Rounder rd;
    const float dx = transform.matrix[0][3] - camera.x;
    const double dy = rd(static_cast<double>(transform.matrix[1][3]) - camera.y);
    const double dz = rd(static_cast<double>(transform.matrix[2][3]) - camera.z);
    return static_cast<float>(rd(rd(rd(dz * dz) + rd(dy * dy)) + rd(static_cast<double>(dx) * dx)));
}

int ShaderPrimitiveSet::LocalShaderPrimitive::getVertexBufferSortKey() const
{
    return m_template->getVertexBufferSortKey();
}

// object-to-world transform and scale, then the template's buffers
void ShaderPrimitiveSet::LocalShaderPrimitive::prepareToDraw() const
{
    Graphics::setObjectToWorldTransformAndScale(m_appearance->getTransform_w(), m_appearance->getScale());      // scale: Appearance slot 19
    m_template->prepareToDraw(m_appearance->getTransform_w());
}

void ShaderPrimitiveSet::LocalShaderPrimitive::draw() const
{
    m_template->draw();
}

void ShaderPrimitiveSet::LocalShaderPrimitive::makeShaderModifiable()
{
    if (!m_modifiableShader)
    {
        m_modifiableShader = m_shader->convertToModifiableShader();              // Shader slot 0 (also releases the old reference)
        m_shader = m_modifiableShader;
    }
}

void ShaderPrimitiveSet::LocalShaderPrimitive::setCustomizationData(CustomizationData *customizationData)
{
    if (m_shader->obeysCustomizationData())                                      // Shader slot 1
    {
        makeShaderModifiable();
        m_modifiableShader->setCustomizationData(customizationData);             // Shader slot 2
    }
}

void ShaderPrimitiveSet::LocalShaderPrimitive::addCustomizationVariables(CustomizationData &customizationData) const
{
    m_shader->addCustomizationVariables(customizationData);                      // Shader slot 3
}

void ShaderPrimitiveSet::LocalShaderPrimitive::setTexture(uint32_t tag, const Texture &texture)
{
    StaticShader *staticShader = const_cast<Shader *>(m_shader)->getStaticShader();      // Shader slot 8
    if (staticShader && staticShader->hasTexture(tag))
    {
        makeShaderModifiable();
        StaticShader *target = const_cast<StaticShader *>(static_cast<const Shader *>(m_modifiableShader)->getStaticShader());   // Shader slot 7
        target->setTexture(tag, texture);
    }
}

bool ShaderPrimitiveSet::LocalShaderPrimitive::collide(const Vector &start, const Vector &end, const CollideParameters &collideParameters, CollisionInfo &result) const
{
    return m_template->collide(start, end, collideParameters, result);
}

// =================================================================================================================================
// ShaderPrimitiveSet
// =================================================================================================================================

ShaderPrimitiveSet::ShaderPrimitiveSet(const Appearance *appearance, const ShaderPrimitiveSetTemplate *shaderPrimitiveSetTemplate)
: m_localShaderPrimitives(new std::vector<LocalShaderPrimitive *>)
{
    m_reserved[0] = m_reserved[1] = m_reserved[2] = 0;
    const int count = shaderPrimitiveSetTemplate->getNumberOfLocalShaderPrimitiveTemplates();
    m_localShaderPrimitives->reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i)
        m_localShaderPrimitives->push_back(new LocalShaderPrimitive(appearance, this, shaderPrimitiveSetTemplate->getLocalShaderPrimitiveTemplate(i)));
}

ShaderPrimitiveSet::~ShaderPrimitiveSet()
{
    for (size_t i = 0; i < m_localShaderPrimitives->size(); ++i)
        delete (*m_localShaderPrimitives)[i];
    delete m_localShaderPrimitives;
}

// the smallest alter result (AlterResult::cms_keepNoAlter = 3.4e38 when there is nothing to alter)
float ShaderPrimitiveSet::alter(float time)
{
    float result = 3.4e+38f;
    for (size_t i = 0; i < m_localShaderPrimitives->size(); ++i)
    {
        const float value = (*m_localShaderPrimitives)[i]->alter(time);
        result = (value <= result) ? value : result;
    }
    return result;
}

void ShaderPrimitiveSet::render() const
{
    for (size_t i = 0; i < m_localShaderPrimitives->size(); ++i)
        ShaderPrimitiveSorter::add(*(*m_localShaderPrimitives)[i]);
}

void ShaderPrimitiveSet::renderWithAlphaFadeOpacity(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha) const
{
    for (size_t i = 0; i < m_localShaderPrimitives->size(); ++i)
        ShaderPrimitiveSorter::addWithAlphaFadeOpacity(*(*m_localShaderPrimitives)[i], opaqueEnabled, opaqueAlpha, alphaEnabled, alphaAlpha);
}

void ShaderPrimitiveSet::setCustomizationData(CustomizationData *customizationData)
{
    for (size_t i = 0; i < m_localShaderPrimitives->size(); ++i)
        (*m_localShaderPrimitives)[i]->setCustomizationData(customizationData);
}

void ShaderPrimitiveSet::addCustomizationVariables(CustomizationData &customizationData) const
{
    for (size_t i = 0; i < m_localShaderPrimitives->size(); ++i)
        (*m_localShaderPrimitives)[i]->addCustomizationVariables(customizationData);
}

int ShaderPrimitiveSet::getNumberOfLocalShaderPrimitives() const { return static_cast<int>(m_localShaderPrimitives->size()); }
const Shader *ShaderPrimitiveSet::getShader(int index) const { return (*m_localShaderPrimitives)[static_cast<size_t>(index)]->getShader(); }
const ShaderTemplate *ShaderPrimitiveSet::getShaderTemplate(int index) const { return (*m_localShaderPrimitives)[static_cast<size_t>(index)]->getShaderTemplate(); }
const StaticVertexBuffer *ShaderPrimitiveSet::getVertexBuffer(int index) const
{
    return (*m_localShaderPrimitives)[static_cast<size_t>(index)]->getLocalShaderPrimitiveTemplate()->getVertexBuffer();
}
const StaticIndexBuffer *ShaderPrimitiveSet::getIndexBuffer(int index) const
{
    return (*m_localShaderPrimitives)[static_cast<size_t>(index)]->getLocalShaderPrimitiveTemplate()->getIndexBuffer();
}
ShaderPrimitiveSet::LocalShaderPrimitive *ShaderPrimitiveSet::getLocalShaderPrimitive(int index) const
{
    return (*m_localShaderPrimitives)[static_cast<size_t>(index)];
}

// vtable slot 1 of every primitive
void ShaderPrimitiveSet::getCostEstimate(int &numberOfVertices, int &numberOfTriangles, float &complexity) const
{
    for (size_t i = 0; i < m_localShaderPrimitives->size(); ++i)
        (*m_localShaderPrimitives)[i]->getCostEstimate(numberOfVertices, numberOfTriangles, complexity);
}

void ShaderPrimitiveSet::setTexture(uint32_t tag, const Texture &texture)
{
    for (size_t i = 0; i < m_localShaderPrimitives->size(); ++i)
        (*m_localShaderPrimitives)[i]->setTexture(tag, texture);
}

// every primitive tests against the nearest hit found so far (result.m_point starts at `end`)
bool ShaderPrimitiveSet::collide(const Vector &start, const Vector &end, const CollideParameters &collideParameters, CollisionInfo &result) const
{
    result.m_point = end;
    bool hit = false;
    for (size_t i = 0; i < m_localShaderPrimitives->size(); ++i)
        if ((*m_localShaderPrimitives)[i]->collide(start, result.m_point, collideParameters, result))
            hit = true;
    return hit;
}
