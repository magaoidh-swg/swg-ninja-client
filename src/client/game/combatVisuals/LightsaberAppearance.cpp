// LightsaberAppearance.cpp -- see LightsaberAppearance.h.
#include "LightsaberAppearance.h"

#include "AlterResult.h"
#include "AppearanceAccess.h"
#include "Audio.h"
#include "Colors.h"
#include "ClientGameAppearanceEvents.h"
#include "ClientObjectServices.h"
#include "ConfigFile.h"
#include "ContainedByProperty.h"
#include "CrcStrings.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "GameLight.h"
#include "HardpointObject.h"
#include "LightsaberAppearanceTemplate.h"
#include "LightsaberCollisionManager.h"
#include "LightsaberExternals.h"
#include "MemoryBlockManagedObject.h"
#include "Object.h"
#include "PaletteColorCustomizationVariable.h"
#include "RenderWorld.h"
#include "X87Precision.h"

#include <cstring>

namespace
{
    bool s_installed = false;   // the original keeps the MemoryBlockManager pointer only

    // the hardpoint names, as static CrcLowerStrings
    const CrcLowerString *const *startHardpoints()
    {
        static const ConstCharCrcLowerString a("tr1s"), b("tr2s"), c("tr3s");
        static const CrcLowerString *const names[3] = { &a, &b, &c };
        return names;
    }
    const CrcLowerString *const *middleHardpoints()
    {
        static const ConstCharCrcLowerString a("tr1m"), b("tr2m"), c("tr3m");
        static const CrcLowerString *const names[3] = { &a, &b, &c };
        return names;
    }
    const CrcLowerString *const *endHardpoints()
    {
        static const ConstCharCrcLowerString a("tr1e"), b("tr2e"), c("tr3e");
        static const CrcLowerString *const names[3] = { &a, &b, &c };
        return names;
    }

    // the world position of a hardpoint (x, y, z in the local frame of the transform), evaluated on the x87 stack the way the original does it: the three products are
    // added in the order z, then the term of the second row entry written first in the code (see the two variants), then the translation
    Vector transformStartImpl(const Transform &t, const Vector &h)
    {
        const X87::Rounder rd;
        const float *const m = &t.matrix[0][0];
        const double x = rd(rd(rd(rd(static_cast<double>(h.z) * m[2]) + rd(static_cast<double>(h.y) * m[1])) + rd(static_cast<double>(h.x) * m[0])) + m[3]);
        const double y = rd(rd(rd(rd(static_cast<double>(h.z) * m[6]) + rd(static_cast<double>(h.x) * m[4])) + rd(static_cast<double>(h.y) * m[5])) + m[7]);
        const double z = rd(rd(rd(rd(static_cast<double>(h.z) * m[10]) + rd(static_cast<double>(h.x) * m[8])) + rd(static_cast<double>(h.y) * m[9])) + m[11]);
        return Vector(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
    }
    Vector transformEndImpl(const Transform &t, const Vector &h)
    {
        const X87::Rounder rd;
        const float *const m = &t.matrix[0][0];
        const double x = rd(rd(rd(rd(static_cast<double>(h.z) * m[2]) + rd(static_cast<double>(h.y) * m[1])) + rd(static_cast<double>(h.x) * m[0])) + m[3]);
        const double y = rd(rd(rd(rd(static_cast<double>(h.z) * m[6]) + rd(static_cast<double>(h.y) * m[5])) + rd(static_cast<double>(h.x) * m[4])) + m[7]);
        const double z = rd(rd(rd(rd(static_cast<double>(h.z) * m[10]) + rd(static_cast<double>(h.y) * m[9])) + rd(static_cast<double>(h.x) * m[8])) + m[11]);
        return Vector(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// statics

void LightsaberAppearance::install()
{
    s_installed = true;
    ExitChain::add(&LightsaberAppearance::remove, "LightsaberAppearance::remove", 0, false);
}

void LightsaberAppearance::remove() { s_installed = false; }
bool LightsaberAppearance::isInstalled() { return s_installed; }

const CrcString &LightsaberAppearance::getStartHardpoint(int bladeIndex) { return *startHardpoints()[bladeIndex]; }
const CrcString &LightsaberAppearance::getMiddleHardpoint(int bladeIndex) { return *middleHardpoints()[bladeIndex]; }
const CrcString &LightsaberAppearance::getEndHardpoint(int bladeIndex) { return *endHardpoints()[bladeIndex]; }

const CrcString &LightsaberAppearance::getHiltHardpoint()
{
    static const ConstCharCrcLowerString s("hold_r");
    return s;
}
const CrcString &LightsaberAppearance::getBladeOnEvent()
{
    static const ConstCharCrcLowerString s("bladeon");
    return s;
}
const CrcString &LightsaberAppearance::getBladeOffEvent()
{
    static const ConstCharCrcLowerString s("bladeoff");
    return s;
}
const char *LightsaberAppearance::getBladeColorVariable() { return "/private/index_color_blade"; }

// ---------------------------------------------------------------------------------------------------------------------------------
// construction

LightsaberAppearance::LightsaberAppearance(const LightsaberAppearanceTemplate *appearanceTemplate)
: Appearance(appearanceTemplate),
  m_coreObject(new MemoryBlockManagedObject()),
  m_coreAppearance(appearanceTemplate->createCoreAppearance()),
  m_ambientSound(),
  m_ambientSoundPlaying(false),
  m_bladeObjects(static_cast<size_t>(appearanceTemplate->getBladeCount()), nullptr),
  m_bladeAppearances(static_cast<size_t>(appearanceTemplate->getBladeCount()), nullptr),
  m_bladeLength(static_cast<size_t>(appearanceTemplate->getBladeCount()), 0.0f),
  m_bladeState(static_cast<size_t>(appearanceTemplate->getBladeCount()), 0),
  m_extent(),
  m_extentDirty(true),
  m_hardpointsDirty(true),
  m_dpvsObject(nullptr),
  m_wielder(),
  m_glowHolder()
{
    DPVS::Model *const model = ClientObjectDpvs::getEmptyModel();
    m_dpvsObject = ClientObjectDpvs::createObject(this, model);
    ClientObjectDpvs::release(model);

    m_coreObject->setAppearance(m_coreAppearance);
    if (m_coreAppearance)
        ClientObjectDpvs::setVisibilityParent(AppearanceDpvsAccess::get(m_coreAppearance), m_dpvsObject);
    RenderWorld::addObjectNotifications(*m_coreObject);

    const int bladeCount = appearanceTemplate->getBladeCount();
    for (int i = 0; i < bladeCount; ++i)
    {
        Object *const bladeObject = new MemoryBlockManagedObject();
        Appearance *const bladeAppearance = appearanceTemplate->createBladeAppearance(i);
        bladeObject->setAppearance(bladeAppearance);
        RenderWorld::addObjectNotifications(*bladeObject);
        if (bladeAppearance)
            ClientObjectDpvs::setVisibilityParent(AppearanceDpvsAccess::get(bladeAppearance), m_dpvsObject);
        m_bladeObjects[static_cast<size_t>(i)] = bladeObject;
        m_bladeAppearances[static_cast<size_t>(i)] = bladeAppearance;
    }
    getExtent();
}

LightsaberAppearance::~LightsaberAppearance()
{
    const int bladeCount = getBladeCount();
    for (int i = 0; i < bladeCount; ++i)
        LightsaberCollisionManager::removeBlade(this, i);
    delete m_coreObject;                                    // owns the hilt appearance
    m_coreObject = nullptr;
    m_coreAppearance = nullptr;
    m_bladeObjects.clear();                                 // the blade objects belong to the owner they were attached to
    m_bladeAppearances.clear();
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
    m_glowHolder = nullptr;
    m_wielder = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// accessors

const LightsaberAppearanceTemplate *LightsaberAppearance::getLightsaberAppearanceTemplate() const
{
    return static_cast<const LightsaberAppearanceTemplate *>(getAppearanceTemplate());
}
int LightsaberAppearance::getBladeCount() const { return getLightsaberAppearanceTemplate()->getBladeCount(); }
int LightsaberAppearance::getBladeState(int bladeIndex) const { return m_bladeState[static_cast<size_t>(bladeIndex)]; }
DPVS::Object *LightsaberAppearance::getDpvsObject() const { return m_dpvsObject; }

void LightsaberAppearance::setWatchedCreature(const Object *creature) { m_wielder = creature; }

// the object that holds the saber (its container), else the saber's own owner
Object *LightsaberAppearance::getWielder() const
{
    Object *const owner = const_cast<Appearance *>(static_cast<const Appearance *>(this))->getOwner();
    if (!owner)
        return nullptr;
    const ContainedByProperty *const containedBy = owner->getContainedByProperty();   // vtable slot 8, then ContainedByProperty::getContainedBy
    Object *const container = containedBy ? containedBy->getContainedBy() : nullptr;
    return container ? container : owner;
}

void LightsaberAppearance::getBladeEndpoints(int bladeIndex, float *segment) const
{
    Object *const wielder = getWielder();
    Appearance *const wielderAppearance = wielder ? wielder->getAppearance() : nullptr;   // *(wielder + 0x28)
    if (!wielder || !wielderAppearance)
    {
        for (int k = 0; k < 6; ++k)
            segment[k] = 0.0f;
        return;
    }
    const Transform &objectToWorld = wielder->getTransform_o2w();
    Transform hardpoint;                                                                  // a static scratch Transform in the original
    Vector start = Vector::zero;
    if (wielderAppearance->findHardpoint(getStartHardpoint(bladeIndex), hardpoint))
        start = transformStartPoint(objectToWorld, Vector(hardpoint.matrix[0][3], hardpoint.matrix[1][3], hardpoint.matrix[2][3]));
    segment[0] = start.x;
    segment[1] = start.y;
    segment[2] = start.z;
    Vector end = Vector::zero;
    if (wielderAppearance->findHardpoint(getEndHardpoint(bladeIndex), hardpoint))
        end = transformEndPoint(objectToWorld, Vector(hardpoint.matrix[0][3], hardpoint.matrix[1][3], hardpoint.matrix[2][3]));
    segment[3] = end.x;
    segment[4] = end.y;
    segment[5] = end.z;
}

Vector LightsaberAppearance::transformStartPoint(const Transform &objectToWorld, const Vector &hardpointPosition) { return transformStartImpl(objectToWorld, hardpointPosition); }
Vector LightsaberAppearance::transformEndPoint(const Transform &objectToWorld, const Vector &hardpointPosition) { return transformEndImpl(objectToWorld, hardpointPosition); }

// the length of the blade after elapsedTime and the state it is in then
float LightsaberAppearance::computeBladeLength(int bladeIndex, float elapsedTime, int *newState) const
{
    return computeBladeLength(*getLightsaberAppearanceTemplate(), bladeIndex, m_bladeState[static_cast<size_t>(bladeIndex)], m_bladeLength[static_cast<size_t>(bladeIndex)], elapsedTime, newState);
}

float LightsaberAppearance::computeBladeLength(const LightsaberAppearanceTemplate &templateReference, int bladeIndex, int state, float current, float elapsedTime, int *newState)
{
    const LightsaberAppearanceTemplate *const appearanceTemplate = &templateReference;
    const X87::Rounder rd;
    switch (state)
    {
        case BS_on:
            *newState = BS_on;
            return appearanceTemplate->getBladeLength(bladeIndex);

        case BS_retracting:
        {
            const float retracted = static_cast<float>(static_cast<double>(current) - rd(static_cast<double>(appearanceTemplate->getBladeRetractRate(bladeIndex)) * static_cast<double>(elapsedTime)));
            const float length = 0.0f < retracted ? retracted : 0.0f;
            if (length > 0.0f)
            {
                *newState = BS_retracting;
                return length;
            }
            *newState = BS_off;
            return length;
        }

        case BS_extending:
        {
            const float full = appearanceTemplate->getBladeLength(bladeIndex);
            const double extended = rd(rd(static_cast<double>(appearanceTemplate->getBladeExtendRate(bladeIndex)) * static_cast<double>(elapsedTime)) + static_cast<double>(current));
            const float stored = static_cast<float>(extended);
            const float length = extended < static_cast<double>(full) ? stored : full;
            *newState = length < full ? BS_extending : BS_on;
            return length;
        }

        default:
            *newState = BS_off;
            return 0.0f;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Appearance virtuals

bool LightsaberAppearance::collide(const Vector &start_o, const Vector &end_o, const void *collideParameters, void *collisionInfo) const
{
    return m_coreAppearance->collide(start_o, end_o, collideParameters, collisionInfo);
}

// the extent of the hilt grown by the lit blades; the extent is recomputed while any blade changes length (or the hilt has no extent)
const Extent *LightsaberAppearance::getExtent() const
{
    if (!m_extentDirty)
        return &m_extent;
    const Extent *const coreExtent = m_coreAppearance ? m_coreAppearance->getExtent() : nullptr;
    if (!coreExtent)
    {
        const Vector &unit = Vector::xyz111;
        m_extent.setBoxKeepSphere(AxialBox(Vector(unit.x * -0.1f, unit.y * -0.1f, unit.z * -0.1f), Vector(unit.x * 0.1f, unit.y * 0.1f, unit.z * 0.1f)));   // +0x2b8 / +0x2c4
    }
    else
        m_extent.copy(coreExtent);   // BoxExtent vtable slot 10

    const LightsaberAppearanceTemplate *const appearanceTemplate = getLightsaberAppearanceTemplate();
    const int bladeCount = appearanceTemplate->getBladeCount();
    for (int i = 0; i < bladeCount; ++i)
    {
        const float length = m_bladeLength[static_cast<size_t>(i)];
        if (!(length > 0.0f))
            continue;
        Vector points[4];
        computeExtentPoints(m_bladeObjects[static_cast<size_t>(i)]->getTransform_o2p(), appearanceTemplate->getBladeWidth(i), length, points);
        for (int p = 0; p < 4; ++p)
            m_extent.updateMinAndMax(points[p]);
    }
    m_extent.calculateCenterAndRadius();
    if (coreExtent)
        m_extentDirty = false;
    if (Object *const owner = const_cast<Appearance *>(static_cast<const Appearance *>(this))->getOwner())
        owner->extentChanged();
    DPVS::Model *const model = ClientObjectDpvs::createBoxModel(m_extent.getBox());
    ClientObjectDpvs::setTestModel(m_dpvsObject, model);
    ClientObjectDpvs::release(model);
    return &m_extent;
}

// the four points of a lit blade that grow the extent, in the order the original adds them: the root corner (-w, -w, 0), (w, w, 0), the tip corner
// (-w, -w, length) and (w, w, length) through the transform
void LightsaberAppearance::computeExtentPoints(const Transform &t, float w, float length, Vector *points)
{
    const X87::Rounder rd;
    const float *const m = &t.matrix[0][0];
    const float nw = -w;
    const double zero = 0.0;
    {
        const double x = rd(rd(rd(rd(static_cast<double>(nw) * m[1]) + rd(static_cast<double>(nw) * m[0])) + rd(static_cast<double>(m[2]) * zero)) + m[3]);
        const double y = rd(rd(rd(rd(static_cast<double>(nw) * m[4]) + rd(static_cast<double>(nw) * m[5])) + rd(static_cast<double>(m[6]) * zero)) + m[7]);
        const double z = rd(rd(rd(rd(static_cast<double>(nw) * m[8]) + rd(static_cast<double>(nw) * m[9])) + rd(static_cast<double>(m[10]) * zero)) + m[11]);
        points[0] = Vector(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
    }
    {
        const double z = rd(rd(rd(rd(static_cast<double>(m[9]) + m[8]) * w) + rd(static_cast<double>(m[10]) * zero)) + m[11]);
        const double y = rd(rd(rd(rd(static_cast<double>(m[4]) + m[5]) * w) + rd(static_cast<double>(m[6]) * zero)) + m[7]);
        const double x = rd(rd(rd(rd(static_cast<double>(m[1]) + m[0]) * w) + rd(static_cast<double>(m[2]) * zero)) + m[3]);
        points[1] = Vector(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
    }
    {
        const double z = rd(rd(rd(rd(static_cast<double>(length) * m[10]) + rd(static_cast<double>(nw) * m[8])) + rd(static_cast<double>(nw) * m[9])) + m[11]);
        const double y = rd(rd(rd(rd(static_cast<double>(nw) * m[4]) + rd(static_cast<double>(nw) * m[5])) + rd(static_cast<double>(length) * m[6])) + m[7]);
        const double x = rd(rd(rd(rd(static_cast<double>(nw) * m[1]) + rd(static_cast<double>(length) * m[2])) + rd(static_cast<double>(nw) * m[0])) + m[3]);
        points[2] = Vector(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
    }
    points[3] = t.rotateTranslate_l2p(Vector(w, w, length));
}

float LightsaberAppearance::alter(float time)
{
    float result = Appearance::alter(time);
    AlterResult::incorporateAlterResult(result, 0.0f);       // a lightsaber asks to be altered again on the next frame (a kill still wins)
    const LightsaberAppearanceTemplate *const appearanceTemplate = getLightsaberAppearanceTemplate();
    const int bladeCount = appearanceTemplate->getBladeCount();
    int hardpointsMissing = 0;
    for (int i = 0; i < bladeCount; ++i)
    {
        if (m_hardpointsDirty)
        {
            Transform hardpoint;
            if (!m_coreAppearance->findHardpoint(getStartHardpoint(i), hardpoint))   // vtable slot 14 of the hilt
                ++hardpointsMissing;
            else
                m_bladeObjects[static_cast<size_t>(i)]->setTransform_o2p(hardpoint);   // copies the 12 floats and calls positionAndRotationChanged(false, oldPosition)
        }
        int state = BS_off;
        const float length = computeBladeLength(i, time, &state);
        m_bladeLength[static_cast<size_t>(i)] = length;
        const int previousState = m_bladeState[static_cast<size_t>(i)];
        m_bladeState[static_cast<size_t>(i)] = state;
        if (previousState != state || state == BS_extending || state == BS_retracting)
            m_extentDirty = true;
        if (m_bladeAppearances[static_cast<size_t>(i)])
            LightsaberExternals::hooks().setBladeLength(*m_bladeAppearances[static_cast<size_t>(i)], length);
    }
    m_hardpointsDirty = hardpointsMissing > 0;
    return result;
}

void LightsaberAppearance::setOwner(Object *newOwner)
{
    m_coreObject->attachToObject_p(newOwner, true);
    for (size_t i = 0; i < m_bladeObjects.size(); ++i)
        m_bladeObjects[i]->attachToObject_p(newOwner, true);
    Appearance::setOwner(newOwner);
}

void LightsaberAppearance::setCustomizationData(CustomizationData *customizationData)
{
    m_coreAppearance->setCustomizationData(customizationData);
    for (size_t i = 0; i < m_bladeAppearances.size(); ++i)
        if (m_bladeAppearances[i])
            m_bladeAppearances[i]->setCustomizationData(customizationData);
}

void LightsaberAppearance::addCustomizationVariables(CustomizationData &customizationData) const
{
    m_coreAppearance->addCustomizationVariables(customizationData);
    for (size_t i = 0; i < m_bladeAppearances.size(); ++i)
        if (m_bladeAppearances[i])
            m_bladeAppearances[i]->addCustomizationVariables(customizationData);
}

// the middle and end hardpoints of a blade are computed from the blade's length; everything else is asked of the hilt, then of the blades
bool LightsaberAppearance::findHardpoint(const CrcString &hardpointName, Transform &hardpointTransform) const
{
    const int bladeCount = getBladeCount();
    bool middle = false;
    for (int i = 0; i < bladeCount; ++i)
    {
        bool match = hardpointName == getEndHardpoint(i);
        if (!match && hardpointName == getMiddleHardpoint(i))
        {
            match = true;
            middle = true;
        }
        if (match)
        {
            // a translation along the blade's z axis: the tip for the end hardpoint, half way for the middle one
            Transform local;
            local.resetRotate_l2p();
            local.matrix[0][3] = 0.0f;
            local.matrix[1][3] = 0.0f;
            local.matrix[2][3] = (middle ? 0.5f : 1.0f) * m_bladeLength[static_cast<size_t>(i)];
            hardpointTransform.multiply(m_bladeObjects[static_cast<size_t>(i)]->getTransform_o2p(), local);
            return true;
        }
        middle = false;
    }
    if (m_coreAppearance->findHardpoint(hardpointName, hardpointTransform))
        return true;
    for (int i = 0; i < bladeCount; ++i)
        if (m_bladeAppearances[static_cast<size_t>(i)] && m_bladeAppearances[static_cast<size_t>(i)]->findHardpoint(hardpointName, hardpointTransform))
            return true;
    return false;
}

void LightsaberAppearance::onEvent(uint32_t eventId)
{
    const int bladeCount = getBladeCount();
    Object *const owner = getOwner();
    if (eventId == ClientGameAppearanceEvents::getOnEquippedEnteredCombatEventId())
    {
        const ContainedByProperty *const containedBy = owner ? owner->getContainedByProperty() : nullptr;
        setWatchedCreature(containedBy ? containedBy->getContainedBy() : nullptr);
        for (int i = 0; i < bladeCount; ++i)
            setBladeOn(i, true, false);
    }
    else if (eventId == ClientGameAppearanceEvents::getOnEquippedExitedCombatEventId() ||
             eventId == ClientGameAppearanceEvents::getOnUnequippedEventId())
    {
        for (int i = 0; i < bladeCount; ++i)
            setBladeOn(i, false, false);
        setWatchedCreature(nullptr);
    }
    else if (eventId == ClientGameAppearanceEvents::getOnInitializeCopyEquippedInCombatStateEventId())
    {
        for (int i = 0; i < bladeCount; ++i)
            setBladeOn(i, true, true);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// blades on and off

void LightsaberAppearance::setBladeOn(int bladeIndex, bool on, bool instant)
{
    const LightsaberAppearanceTemplate *const appearanceTemplate = getLightsaberAppearanceTemplate();
    const int state = m_bladeState[static_cast<size_t>(bladeIndex)];
    Object *const owner = getOwner();

    if (!on)
    {
        if (state == BS_off || state == BS_retracting)
            return;
        LightsaberCollisionManager::removeBlade(this, bladeIndex);
        m_bladeState[static_cast<size_t>(bladeIndex)] = instant ? BS_off : BS_retracting;
        if (bladeIndex == 0)
        {
            if (m_glowHolder.getPointer())
            {
                m_glowHolder->kill();
                m_glowHolder = nullptr;
            }
            if (m_ambientSoundPlaying)
            {
                LightsaberExternals::hooks().stopSound(m_ambientSound, 0.0f);
                m_ambientSoundPlaying = false;
            }
            if (!instant && owner)
                LightsaberExternals::hooks().playEventOnObject(static_cast<const CrcLowerString &>(getBladeOffEvent()), owner, static_cast<const CrcLowerString &>(getStartHardpoint(0)));
        }
        return;
    }

    if (state == BS_on || state == BS_extending)
        return;
    LightsaberCollisionManager::addBlade(this, bladeIndex);
    m_bladeState[static_cast<size_t>(bladeIndex)] = instant ? BS_on : BS_extending;
    if (bladeIndex != 0)
        return;

    if (!instant)
    {
        if (owner)
            LightsaberExternals::hooks().playEventOnObject(static_cast<const CrcLowerString &>(getBladeOnEvent()), owner, static_cast<const CrcLowerString &>(getStartHardpoint(0)));
        if (Audio::isEnabled() && m_wielder.getPointer())
        {
            m_ambientSound = LightsaberExternals::hooks().attachSound(appearanceTemplate->getAmbientSoundName().getString(), *const_cast<Object *>(m_wielder.getPointer()),
                                                                      getEndHardpoint(0).getString());
            m_ambientSoundPlaying = true;
        }
    }

    // the glow light: white unless the owner's customization data has a blade colour
    VectorArgb glowColor = VectorArgb::solidWhite;
    if (m_glowHolder.getPointer())
    {
        m_glowHolder->kill();
        m_glowHolder = nullptr;
    }
    if (owner)
    {
        const CustomizationDataProperty *const property = dynamic_cast<const CustomizationDataProperty *>(owner->getProperty(CustomizationDataProperty::getClassPropertyId()));
        if (property)
        {
            CustomizationData *const customizationData = property->getCustomizationData();
            if (customizationData)
            {
                PaletteColorCustomizationVariable *const variable = dynamic_cast<PaletteColorCustomizationVariable *>(customizationData->findVariable(getBladeColorVariable()));
                if (variable)
                    glowColor = VectorArgb(variable->getValueAsColor());
                customizationData->release();
            }
        }
    }
    const Object *const wielder = m_wielder.getPointer();
    if (!wielder)
    {
        Warning("lightsaber: object template [%s]: no creature target set.", owner ? owner->getObjectTemplateName() : "<null owner>");
        return;
    }

    GameLight *const light = new GameLight();
    light->setDiffuseColor(glowColor);
    light->setRange(2.0f);
    light->setAttenuation(0.0f, 1.0f, 0.0f);
    const bool hasLight = appearanceTemplate->getHasLight();
    light->setFlicker(hasLight);
    if (hasLight)
    {
        float rangeMinimum, rangeMaximum, fadeIn, fadeOut;
        appearanceTemplate->getLightRange(rangeMinimum, rangeMaximum);
        appearanceTemplate->getLightFadeTimes(fadeIn, fadeOut);
        PackedArgb packedTemplateColor;
        const uint32_t color = appearanceTemplate->getLightColor();
        std::memcpy(&packedTemplateColor, &color, sizeof(color));
        light->setColor(VectorArgb(packedTemplateColor), glowColor);
        light->setFlickerRange(rangeMinimum, rangeMaximum);
        light->setTime(fadeIn, fadeOut);
        light->setDayNightAware(appearanceTemplate->getLightOnlyAtDay());
    }

    const CrcString &carrier = appearanceTemplate->getBladeCount() == 1 ? getStartHardpoint(0) : getHiltHardpoint();
    HardpointObject *const holder = new HardpointObject(carrier);
    holder->addChildObject_o(light);
    const_cast<Object *>(wielder)->addChildObject_o(holder);
    m_glowHolder = holder;
}
