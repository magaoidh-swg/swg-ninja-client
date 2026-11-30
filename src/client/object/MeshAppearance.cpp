// MeshAppearance.cpp -- see MeshAppearance.h.
#include "MeshAppearance.h"

#include "AlterResult.h"
#include "AxialBox.h"
#include "ClientObjectServices.h"
#include "Extent.h"
#include "MeshAppearanceTemplate.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "Shader.h"
#include "ShaderPrimitiveSet.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/RenderCpuStatistics.h"   // the breakdown (measurement only)

namespace
{
    bool s_fadeInEnabled = true;     // initialised to 1 in the image; written only
}

void MeshAppearance::install()
{
}

void MeshAppearance::setIgnoreCollideParameters(bool ignore)
{
    ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::setIgnoreCollideParameters(ignore);
}

void MeshAppearance::setFadeInEnabled(bool enabled) { s_fadeInEnabled = enabled; }
bool MeshAppearance::getFadeInEnabled() { return s_fadeInEnabled; }

MeshAppearance::MeshAppearance(const MeshAppearanceTemplate *appearanceTemplate)
: Appearance(appearanceTemplate),
  m_shaderPrimitiveSet(nullptr),
  m_dpvsObject(nullptr),
  m_textureSetPending(false),
  m_opaqueEnabled(false),
  m_alphaEnabled(false),
  m_textureTag(0),
  m_texture(nullptr),
  m_opaqueAlpha(1.0f),
  m_alphaAlpha(1.0f),
  m_customizationData(nullptr),
  m_shadowBlobRendered(false)
{
    DPVS::Model *const emptyModel = ClientObjectDpvs::getEmptyModel();
    m_dpvsObject = ClientObjectDpvs::createObject(this, emptyModel);
    ClientObjectDpvs::release(emptyModel);
    initializeShaderPrimitiveSet();
    const_cast<MeshAppearanceTemplate *>(appearanceTemplate)->incrementDataReference();
}

MeshAppearance::~MeshAppearance()
{
    if (m_customizationData)
    {
        ObjectExternals::hooks().releaseCustomizationData(m_customizationData);
        m_customizationData = nullptr;
    }
    MeshAppearanceTemplate *const appearanceTemplate = const_cast<MeshAppearanceTemplate *>(getMeshAppearanceTemplate());
    if (!m_shaderPrimitiveSet)
        appearanceTemplate->removeAppearance(this);
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
    if (m_shaderPrimitiveSet)
    {
        delete m_shaderPrimitiveSet;                                                      // free
        m_shaderPrimitiveSet = nullptr;
    }
    if (m_textureSetPending && m_texture)
    {
        m_texture->release();
        m_texture = nullptr;
    }
    appearanceTemplate->decrementDataReference();
}

const MeshAppearanceTemplate *MeshAppearance::getMeshAppearanceTemplate() const
{
    return static_cast<const MeshAppearanceTemplate *>(getAppearanceTemplate());
}

void MeshAppearance::initializeShaderPrimitiveSet()
{
    const MeshAppearanceTemplate *const appearanceTemplate = getMeshAppearanceTemplate();
    const ShaderPrimitiveSetTemplate *const shaderPrimitiveSetTemplate = appearanceTemplate->getShaderPrimitiveSetTemplate();
    if (shaderPrimitiveSetTemplate)
    {
        m_shaderPrimitiveSet = shaderPrimitiveSetTemplate->createShaderPrimitiveSet(this);
        ClientObjectDpvs::setTestModel(m_dpvsObject, appearanceTemplate->getTestModel());
        setExtent(ObjectExternals::hooks().extentFetch(appearanceTemplate->getExtent()));
        m_shaderPrimitiveSet->setCustomizationData(m_customizationData);
    }
}

bool MeshAppearance::isLoaded() const
{
    return m_shaderPrimitiveSet != nullptr;
}

const Sphere *MeshAppearance::getSphere() const
{
    return &getMeshAppearanceTemplate()->getSphere();
}

DPVS::Object *MeshAppearance::getDpvsObject() const
{
    return m_dpvsObject;
}

bool MeshAppearance::implementsCollide() const
{
    return true;
}

float MeshAppearance::alter(float time)
{
    float result;
    if (!m_shaderPrimitiveSet)
        result = 0.0f;
    else
    {
        result = m_shaderPrimitiveSet->alter(time);
        if (m_texture && m_textureSetPending)
        {
            m_textureSetPending = false;
            m_shaderPrimitiveSet->setTexture(m_textureTag, *m_texture);
            m_texture->release();
            m_texture = nullptr;
        }
    }

    // fade in after being added to the world: only while this is the appearance of the owner
    if (m_opaqueEnabled && m_alphaEnabled && getOwner() && getOwner()->getAppearance() == this)
    {
        if (isLoaded())
        {
            const float opaqueAlpha = m_opaqueAlpha;
            m_opaqueAlpha = time + opaqueAlpha;
            m_alphaAlpha = time + m_alphaAlpha;
            if (!s_fadeInEnabled || 1.0f <= time + opaqueAlpha)
            {
                m_opaqueEnabled = false;
                m_alphaEnabled = false;
                m_opaqueAlpha = 0.0f;
                m_alphaAlpha = 0.0f;
            }
        }
        result = 0.0f;
    }
    return result;
}

// the fade-in starts from fully transparent (when enabled)
void MeshAppearance::addToWorld()
{
    m_opaqueEnabled = s_fadeInEnabled;
    m_alphaEnabled = s_fadeInEnabled;
    m_opaqueAlpha = 0.0f;
    m_alphaAlpha = 0.0f;
    Appearance::addToWorld();
}

void MeshAppearance::removeFromWorld()
{
    Appearance::removeFromWorld();
    m_opaqueEnabled = false;
    m_alphaEnabled = false;
    m_opaqueAlpha = 0.0f;
    m_alphaAlpha = 0.0f;
}

void MeshAppearance::setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha)
{
    m_opaqueEnabled = opaqueEnabled;
    m_alphaEnabled = alphaEnabled;
    m_opaqueAlpha = opaqueAlpha;
    m_alphaAlpha = alphaAlpha;
}

void MeshAppearance::render() const
{
    if (!m_shaderPrimitiveSet)
        return;

    if (!m_opaqueEnabled && !m_alphaEnabled)
    {
        m_shaderPrimitiveSet->render();
        if (m_shaderPrimitiveSet->getNumberOfLocalShaderPrimitives() != 0 && getOwner())
        {
            const RenderCpuStatistics::PartScope part("mesh.prepareShadowVolume");
            const bool usesVertexShader = m_shaderPrimitiveSet->getShader(0)->usesVertexShader();
            const_cast<MeshAppearanceTemplate *>(getMeshAppearanceTemplate())->prepareShadowVolume(const_cast<MeshAppearance *>(this), usesVertexShader);
        }
    }
    else
        m_shaderPrimitiveSet->renderWithAlphaFadeOpacity(m_opaqueEnabled, m_opaqueAlpha, m_alphaEnabled, m_alphaAlpha);

    if (getShadowBlobAllowed())
    {
        const RenderCpuStatistics::PartScope part("mesh.shadowBlob");
        const ClientObjectHost &host = ClientObjectHost::get();
        MeshAppearance *const self = const_cast<MeshAppearance *>(this);
        if (host.shadowRenderShadows() && host.shadowManagerFlag() && host.shadowSkeletalShadowsIsOne())
        {
            if (m_opaqueAlpha == 0.0f)
                host.shadowBlobRender(self);
            self->m_shadowBlobRendered = true;
        }
        else if (m_shadowBlobRendered)
        {
            self->m_shadowBlobRendered = false;
            getMeshAppearanceTemplate()->deleteFloorTriangles();
        }
    }
}

void MeshAppearance::setCustomizationData(CustomizationData *customizationData)
{
    if (customizationData)
        ObjectExternals::hooks().customizationDataFetch(customizationData);               // adds a reference
    if (m_customizationData)
        ObjectExternals::hooks().releaseCustomizationData(m_customizationData);
    m_customizationData = customizationData;
    if (m_shaderPrimitiveSet)
        m_shaderPrimitiveSet->setCustomizationData(customizationData);
}

void MeshAppearance::addCustomizationVariables(CustomizationData &customizationData) const
{
    if (m_shaderPrimitiveSet)
        m_shaderPrimitiveSet->addCustomizationVariables(customizationData);
}

bool MeshAppearance::collide(const Vector &start_o, const Vector &end_o, const void *collideParametersPointer, void *collisionInfoPointer) const
{
    const CollideParameters &collideParameters = *static_cast<const CollideParameters *>(collideParametersPointer);
    CollisionInfo &result = *static_cast<CollisionInfo *>(collisionInfoPointer);

    if (collideParameters.getQuality() == CollideParameters::Q_low)       // the extent only
    {
        const Extent *const extent = getExtent();
        if (!extent)
            return false;
        Vector normal(0.0f, 0.0f, 0.0f);
        float time = 0.0f;
        if (!extent->intersect(start_o, end_o, &normal, &time))
            return false;
        result.m_point.x = (end_o.x - start_o.x) * time + start_o.x;
        result.m_point.y = (end_o.y - start_o.y) * time + start_o.y;
        result.m_point.z = (end_o.z - start_o.z) * time + start_o.z;
        result.m_normal = normal;
        result.m_time = time;
        return true;
    }

    if (!m_shaderPrimitiveSet)
        return false;
    const Extent *const extent = getExtent();
    if (!extent || !extent->intersect(start_o, end_o))
        return false;
    return m_shaderPrimitiveSet->collide(start_o, end_o, collideParameters, result);
}

// the previous pending texture (if any) keeps its reference, like the original
void MeshAppearance::setTexture(uint32_t tag, const Texture &texture)
{
    m_textureTag = tag;
    m_textureSetPending = true;
    m_texture = &texture;
    texture.fetch();
}

void MeshAppearance::renderShadowBlob(const Vector &position_o, float radius) const
{
    getMeshAppearanceTemplate()->renderShadowBlob(position_o, radius);
}

AxialBox MeshAppearance::getTangibleExtent() const
{
    if (m_shaderPrimitiveSet)
    {
        const Extent *const extent = getExtent();
        if (extent)
            return extent->getBoundingBox();
    }
    return AxialBox();
}
