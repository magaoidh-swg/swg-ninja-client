// Appearance.cpp -- see Appearance.h.
#include "Appearance.h"

#include "AlterResult.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "Hardpoint.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "Property.h"
#include "Sphere.h"

#include <cstddef>

namespace
{
    int s_frameNumber;
    Appearance::RenderHardpointFunction s_renderHardpointFunction;
    bool s_canRenderEffects = true;                             // initial value 1 in .data
}

void Appearance::install() {}
void Appearance::beginNewFrame() { ++s_frameNumber; }
void Appearance::setRenderHardpointFunction(RenderHardpointFunction function) { s_renderHardpointFunction = function; }
bool Appearance::canRenderEffects() { return s_canRenderEffects; }
void Appearance::enableRenderEffects(bool enable) { s_canRenderEffects = enable; }
int Appearance::getFrameNumber() { return s_frameNumber; }
void Appearance::useRenderEffectsFlag(bool yesno) { m_useRenderEffectsFlag = yesno; }
bool Appearance::usesRenderEffectsFlag() const { return m_useRenderEffectsFlag; }

Appearance::Appearance(const AppearanceTemplate *newAppearanceTemplate)
: m_appearanceTemplate(AppearanceTemplateList::fetch(newAppearanceTemplate)),
  m_extent(nullptr),
  m_owner(nullptr),
  m_renderedFrameNumber(0),
  m_scale(Vector::xyz111),
  m_keepAlive(false),
  m_useRenderEffectsFlag(false),
  m_shadowBlobAllowed(false),
  m_appearanceToWorld()
{
    static_assert(offsetof(Appearance, m_appearanceTemplate) == 0x04 && offsetof(Appearance, m_extent) == 0x08 && offsetof(Appearance, m_owner) == 0x0c &&
                      offsetof(Appearance, m_renderedFrameNumber) == 0x10 && offsetof(Appearance, m_scale) == 0x14 && offsetof(Appearance, m_keepAlive) == 0x20 &&
                      offsetof(Appearance, m_useRenderEffectsFlag) == 0x21 && offsetof(Appearance, m_shadowBlobAllowed) == 0x22 &&
                      offsetof(Appearance, m_appearanceToWorld) == 0x24,
                  "Appearance layout recovered");
    if (m_appearanceTemplate)
        m_extent = ObjectExternals::hooks().extentFetch(m_appearanceTemplate->getExtent());
}

Appearance::~Appearance()
{
    ObjectExternals::hooks().extentRelease(m_extent);
    m_extent = nullptr;
    if (m_appearanceTemplate)
    {
        AppearanceTemplateList::release(m_appearanceTemplate);
        m_appearanceTemplate = nullptr;
    }
    m_owner = nullptr;
}

// m_appearanceTemplate->getName
const char *Appearance::getAppearanceTemplateName() const
{
    return m_appearanceTemplate ? m_appearanceTemplate->getName() : nullptr;
}

const char *Appearance::getFloorName() const
{
    return m_appearanceTemplate ? m_appearanceTemplate->getFloorName() : nullptr;
}

bool Appearance::isLoaded() const { return true; }

const Sphere *Appearance::getSphere() const
{
    const Extent *const extent = getExtent();   // vtable +0x14
    return extent ? ObjectExternals::hooks().extentGetSphere(extent) : nullptr;
}

bool Appearance::collide(const Vector &, const Vector &, const void *, void *) const { return false; }
bool Appearance::implementsCollide() const { return false; }
const Extent *Appearance::getExtent() const { return m_extent; }

void Appearance::setExtent(const Extent *newExtent)
{
    ObjectExternals::hooks().extentRelease(m_extent);
    m_extent = newExtent;
    extentChanged();
}

AxialBox Appearance::getTangibleExtent() const { return AxialBox(); }

// slot 8: isAlive ? keepNoAlter : kill
float Appearance::alter(float)
{
    return isAlive() ? AlterResult::cms_keepNoAlter : AlterResult::cms_kill;
}

void Appearance::setAlpha(bool, float, bool, float) {}

void Appearance::setOwner(Object *newOwner)
{
    m_owner = newOwner;
    if (newOwner)
    {
        Appearance *const ownerAppearance = newOwner->getAppearance();
        if (!ownerAppearance)
            setTransform_w(newOwner->getTransform_o2w());
        else if (ownerAppearance != this)
            setTransform_w(ownerAppearance->getTransform_w());
    }

    CustomizationData *customizationData = nullptr;
    if (newOwner)
    {
        Property *const property = newOwner->getProperty(PropertyIds::customizationDataProperty);
        if (property)
            customizationData = ObjectExternals::hooks().fetchCustomizationDataFromProperty(property);
    }
    setCustomizationData(customizationData);   // vtable +0x2c
    if (customizationData)
        ObjectExternals::hooks().releaseCustomizationData(customizationData);
    m_renderedFrameNumber = 0;
}

void Appearance::setCustomizationData(CustomizationData *) {}
void Appearance::addCustomizationVariables(CustomizationData &) const {}
void Appearance::setKeepAlive(bool keepAlive) { m_keepAlive = keepAlive; }

bool Appearance::findHardpoint(const CrcString &hardpointName, Transform &hardpointTransform) const
{
    if (!m_appearanceTemplate)
        return false;
    const int index = getHardpointIndex(hardpointName, true);   // vtable +0x40
    if (index < 0)
        return false;
    Transform scaleTransform;
    scaleTransform.setToScale(m_scale);
    hardpointTransform.multiply(scaleTransform, getHardpoint(index).getTransform());   // vtable +0x44
    return true;
}

int Appearance::getHardpointCount() const
{
    return m_appearanceTemplate ? m_appearanceTemplate->getHardpointCount() : 0;
}

int Appearance::getHardpointIndex(const CrcString &hardpointName, bool optional) const
{
    return m_appearanceTemplate ? m_appearanceTemplate->getHardpointIndex(hardpointName, optional) : -1;
}

const Hardpoint &Appearance::getHardpoint(int index) const
{
    return m_appearanceTemplate->getHardpoint(index);
}

void Appearance::setScale(const Vector &scale)
{
    const Vector oldScale = m_scale;
    m_scale = scale;
    onScaleModified(oldScale, m_scale);   // vtable +0xac
}

const Vector &Appearance::getScale() const { return m_scale; }

void Appearance::addToWorld()
{
    DPVS::Object *const dpvsObject = getDpvsObject();   // vtable +0xb0
    if (dpvsObject && m_owner)
        m_owner->addDpvsObject(dpvsObject);
}

void Appearance::removeFromWorld()
{
    DPVS::Object *const dpvsObject = getDpvsObject();
    if (dpvsObject && m_owner)
        m_owner->removeDpvsObject(dpvsObject);
}

void Appearance::preRender() const {}
void Appearance::render() const {}

void Appearance::objectListCameraRender() const
{
    if (!usesRenderEffectsFlag() || canRenderEffects())
    {
        render();   // vtable +0x5c
        if (m_owner)
        {
            const int count = m_owner->getNumberOfChildObjects();
            for (int i = 0; i < count; ++i)
            {
                Object *const child = m_owner->getChildObject(i);
                if (child && child->isActive())
                {
                    Appearance *const childAppearance = child->getAppearance();
                    if (childAppearance)
                    {
                        childAppearance->setTransform_w(child->getTransform_o2w());
                        childAppearance->objectListCameraRender();                    // vtable +0x60
                    }
                }
            }
        }
    }
}

void Appearance::setTexture(uint32_t, const Texture &) {}
void Appearance::setShadowBlobAllowed() { m_shadowBlobAllowed = true; }
void Appearance::renderShadowBlob(const Vector &, float) const {}
const IndexedTriangleList *Appearance::getRadarShape() const { return nullptr; }
void *Appearance::asSkeletalAppearance2() { return nullptr; }
const void *Appearance::asSkeletalAppearance2() const { return nullptr; }
void *Appearance::asComponentAppearance() { return nullptr; }
const void *Appearance::asComponentAppearance() const { return nullptr; }
void *Appearance::asDetailAppearance() { return nullptr; }
const void *Appearance::asDetailAppearance() const { return nullptr; }
void *Appearance::asParticleEffectAppearance() { return nullptr; }
const void *Appearance::asParticleEffectAppearance() const { return nullptr; }
void *Appearance::asSwooshAppearance() { return nullptr; }
const void *Appearance::asSwooshAppearance() const { return nullptr; }
void *Appearance::asLightningAppearance() { return nullptr; }
const void *Appearance::asLightningAppearance() const { return nullptr; }
void Appearance::onEvent(uint32_t) {}

// copies the 12 floats
void Appearance::setTransform_w(const Transform &t) const
{
    m_appearanceToWorld = t;
}

bool Appearance::isAlive() const
{
    if (m_keepAlive)
        return true;
    return realIsAlive();   // vtable +0xa8
}

bool Appearance::getShadowBlobAllowed() const { return m_shadowBlobAllowed; }
void Appearance::setRenderedThisFrame() const { m_renderedFrameNumber = s_frameNumber; }
bool Appearance::getRenderedThisFrame() const { return m_renderedFrameNumber == s_frameNumber; }
bool Appearance::getRenderedLastFrame() const { return m_renderedFrameNumber == s_frameNumber - 1; }

void Appearance::extentChanged() const
{
    if (m_owner)
        m_owner->extentChanged();
}

bool Appearance::realIsAlive() const { return true; }
void Appearance::onScaleModified(const Vector &, const Vector &) {}
DPVS::Object *Appearance::getDpvsObject() const { return nullptr; }
