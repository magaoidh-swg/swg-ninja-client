// see ClientDataFile.h
// ClientDataFileBlocks.cpp -- the blocks nested in ClientDataFile: child objects, lights (readLightObject), sun tracking / turret data, DamageProperty,
// DamageLevel, OnOffObject, VehicleThrusterData, Wearable, Flag and Banner.
#include "ClientDataFile.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "AssetCustomizationManager.h"
#include "ClientDataFileExternals.h"
#include "ClientDataFileMath.h"
#include "ClientWeaponObjectTemplate.h"
#include "Controller.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "Fatal.h"
#include "HardpointObject.h"
#include "Iff.h"
#include "MemoryBlockManagedObject.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "RangedIntCustomizationVariable.h"
#include "RenderWorld.h"
#include "SkeletalAppearance2.h"
#include "SkeletalAppearanceTemplate.h"
#include "Tag.h"

#include <algorithm>
#include <cstring>

namespace
{
    const Tag TAG_APPR = TAG(A,P,P,R);
    const Tag TAG_HPNT = TAG(H,P,N,T);
    const Tag TAG_LIFT = TAG(L,I,F,T);
    const Tag TAG_MASP = TAG(M,A,S,P);
    const Tag TAG_WSCL = TAG(W,S,C,L);
    const Tag TAG_BANR = TAG(B,A,N,R);
    const Tag TAG_FLAG = TAG(F,L,A,G);
    const Tag TAG_WEAR = TAG(W,E,A,R);
    const Tag TAG_MESH = TAG(M,E,S,H);
    const Tag TAG_WCSI = TAG(W,C,S,I);
    const Tag TAG_INFO = TAG(I,N,F,O);
    const Tag TAG_HOBJ = TAG(H,O,B,J);
    const Tag TAG_VSND = TAG(V,S,N,D);

    Vector readVector(Iff &iff)
    {
        const float x = iff.read_float();
        const float y = iff.read_float();
        const float z = iff.read_float();
        return Vector(x, y, z);
    }

    void releaseAppearanceTemplate(const AppearanceTemplate *&appearanceTemplate)
    {
        if (appearanceTemplate)
        {
            ClientDataFileExternals::hooks().releaseAppearanceTemplate(appearanceTemplate);
            appearanceTemplate = nullptr;
        }
    }

    // the unknown block of a Flag / Banner / ClientDataFile: enterForm / enterChunk with the "any name" flag and leave it again (the children are skipped)
    void skipCurrentBlock(Iff &iff)
    {
        if (iff.isCurrentForm())
        {
            iff.enterForm();
            iff.exitForm();
        }
        else
        {
            iff.enterChunk();
            iff.exitChunk();
        }
    }

    void requireChunk(Iff &iff, Tag tag, const char *where)
    {
        if (!iff.enterChunk(tag))
            Fatal("ClientDataFile: %s: expected chunk %s", where, tagToString(tag).c_str());
    }
}

// ======================================================================
// TransformChildObject

ClientDataFile::TransformChildObject::TransformChildObject()
: m_useHardpoint(false),
  m_position(0.0f, 0.0f, 0.0f),
  m_orientation(0.0f, 0.0f, 0.0f),
  m_hardpointName(),
  m_objectTemplateName(),
  m_appearanceTemplateName(),
  m_rotationsPerSecond(0.0f, 0.0f, 0.0f),
  m_seesawsPerSecond(0.0f, 0.0f, 0.0f),
  m_seesawMagnitude(0.0f),
  m_springOffset(0.0f, 0.0f, 0.0f),
  m_springsPerSecond(0.0f),
  m_rotation(0.0f),
  m_rotationTime(0.0f),
  m_soundTemplateName(),
  m_appearanceTemplate(nullptr),
  m_objectTemplate(nullptr),
  m_soundTemplate(nullptr)
{
}

ClientDataFile::TransformChildObject::~TransformChildObject()
{
    releaseAppearanceTemplate(m_appearanceTemplate);
    if (m_objectTemplate)
    {
        ClientDataFileExternals::hooks().releaseObjectTemplate(m_objectTemplate);
        m_objectTemplate = nullptr;
    }
    if (m_soundTemplate)
    {
        ClientDataFileExternals::hooks().releaseSoundTemplate(m_soundTemplate);
        m_soundTemplate = nullptr;
    }
}

// ======================================================================
// HardpointChildObject / InitialHardpointChildObject

ClientDataFile::HardpointChildObject::HardpointChildObject()
: m_appearanceTemplateName(),
  m_hardpointName(),
  m_appearanceTemplate(nullptr)
{
}

ClientDataFile::HardpointChildObject::~HardpointChildObject()
{
    releaseAppearanceTemplate(m_appearanceTemplate);
}

void ClientDataFile::HardpointChildObject::load(Iff &iff)
{
    m_appearanceTemplateName = iff.read_string();
    if (!m_appearanceTemplateName.empty())
        m_appearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(m_appearanceTemplateName.c_str());
    m_hardpointName = iff.read_string();
}

ClientDataFile::InitialHardpointChildObject::InitialHardpointChildObject()
: m_appearanceTemplateName(),
  m_hardpointName(),
  m_recoilDistance(0.0f),
  m_recoilRate(0.0f),
  m_recoilReturnRate(0.0f),
  m_appearanceTemplate(nullptr)
{
}

ClientDataFile::InitialHardpointChildObject::~InitialHardpointChildObject()
{
    releaseAppearanceTemplate(m_appearanceTemplate);
}

void ClientDataFile::InitialHardpointChildObject::load(Iff &iff)
{
    m_appearanceTemplateName = iff.read_string();
    if (!m_appearanceTemplateName.empty())
        m_appearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(m_appearanceTemplateName.c_str());
    m_hardpointName = iff.read_string();
    m_recoilDistance = iff.read_float();
    m_recoilRate = iff.read_float();
    m_recoilReturnRate = iff.read_float();
}

// ======================================================================
// LightObject and its two derived blocks

ClientDataFile::LightObject::LightObject()
: m_type(0),
  m_appearanceTemplateName(),
  m_color1(1.0f, 0.0f, 0.0f, 0.0f),
  m_color2(1.0f, 0.0f, 0.0f, 0.0f),
  m_range1(0.0f),
  m_range2(0.0f),
  m_time1(0.0f),
  m_time2(0.0f),
  m_constantAttenuation(0.0f),
  m_linearAttenuation(0.0f),
  m_quadraticAttenuation(0.0f),
  m_dayNightAware(false),
  m_appearanceTemplate(nullptr)
{
}

ClientDataFile::LightObject::~LightObject()
{
    releaseAppearanceTemplate(m_appearanceTemplate);
}

ClientDataFile::HardpointLightObject::HardpointLightObject()
: LightObject(),
  m_hardpointName()
{
}

ClientDataFile::TransformLightObject::TransformLightObject()
: LightObject(),
  m_position(0.0f, 0.0f, 0.0f),
  m_orientation(0.0f, 0.0f, 0.0f)
{
}

void ClientDataFile::LightObject::read(Iff &iff)
{
    m_type = iff.read_int32();
    m_appearanceTemplateName = iff.read_string();
    if (!m_appearanceTemplateName.empty())
        m_appearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(m_appearanceTemplateName.c_str());

    m_color1.a = 1.0f;
    m_color1.r = iff.read_float();
    m_color1.g = iff.read_float();
    m_color1.b = iff.read_float();
    m_color2.a = 1.0f;
    m_color2.r = iff.read_float();
    m_color2.g = iff.read_float();
    m_color2.b = iff.read_float();
    m_range1 = iff.read_float();
    m_range2 = iff.read_float();
    m_time1 = iff.read_float();
    m_time2 = iff.read_float();
    m_constantAttenuation = iff.read_float();
    m_linearAttenuation = iff.read_float();
    m_quadraticAttenuation = iff.read_float();
    m_dayNightAware = iff.read_int32() != 0;
}

// ======================================================================
// SunTrackingObjectData / TurretObjectData

ClientDataFile::SunTrackingObjectData::SunTrackingObjectData()
: m_sunTrackingAppearanceTemplateName(),
  m_sunTrackingHardpointName(),
  m_sunTrackingYawMaximumRadiansPerSecond(0.0f),
  m_barrelAppearanceTemplateName(),
  m_barrelHardpointName(),
  m_barrelPitchMinimumRadians(0.0f),
  m_barrelPitchMaximumRadians(0.0f),
  m_barrelPitchMaximumRadiansPerSecond(0.0f),
  m_valid(false),
  m_sunTrackingAppearanceTemplate(nullptr),
  m_barrelAppearanceTemplate(nullptr)
{
}

ClientDataFile::SunTrackingObjectData::~SunTrackingObjectData()
{
    releaseAppearanceTemplate(m_sunTrackingAppearanceTemplate);
    releaseAppearanceTemplate(m_barrelAppearanceTemplate);
}

ClientDataFile::TurretObjectData::TurretObjectData()
: m_turretAppearanceTemplateName(),
  m_turretHardpointName(),
  m_turretYawMaximumRadiansPerSecond(0.0f),
  m_barrelAppearanceTemplateName(),
  m_barrelHardpointName(),
  m_barrelPitchMinimumRadians(0.0f),
  m_barrelPitchMaximumRadians(0.0f),
  m_barrelPitchMaximumRadiansPerSecond(0.0f),
  m_weaponObjectTemplateName(),
  m_muzzleHardpointName(),
  m_speed(0.0f),
  m_expirationTime(0.0f),
  m_valid(false),
  m_turretAppearanceTemplate(nullptr),
  m_barrelAppearanceTemplate(nullptr),
  m_weaponObjectTemplate(nullptr)
{
}

ClientDataFile::TurretObjectData::~TurretObjectData()
{
    releaseAppearanceTemplate(m_turretAppearanceTemplate);
    releaseAppearanceTemplate(m_barrelAppearanceTemplate);
    if (m_weaponObjectTemplate)
    {
        ClientDataFileExternals::hooks().releaseObjectTemplate(m_weaponObjectTemplate);
        m_weaponObjectTemplate = nullptr;
    }
}

// ======================================================================
// DamageProperty / DamageLevel / OnOffObject

ClientDataFile::DamageProperty::DamageProperty(Object &owner)
: Property(getClassPropertyId(), owner),
  m_currentDamageLevelIndex(0)
{
}

ClientDataFile::DamageProperty::~DamageProperty()
{
}

ClientDataFile::DamageLevel::DamageLevel()
: m_minimumDamageLevel(0.0f),
  m_maximumDamageLevel(0.0f),
  m_clientEffectTemplateName(),
  m_appearanceTemplateName(),
  m_useHardpoint(false),
  m_position(0.0f, 0.0f, 0.0f),
  m_orientation(0.0f, 0.0f, 0.0f),
  m_hardpointName(),
  m_ambientSoundTemplateName(),
  m_appearanceTemplate(nullptr),
  m_clientEffectTemplate(nullptr)
{
}

ClientDataFile::DamageLevel::~DamageLevel()
{
    releaseAppearanceTemplate(m_appearanceTemplate);
    if (m_clientEffectTemplate)
    {
        ClientDataFileExternals::hooks().releaseClientEffectTemplate(m_clientEffectTemplate);
        m_clientEffectTemplate = nullptr;
    }
}

ClientDataFile::OnOffObject::OnOffObject()
: m_on(false),
  m_appearanceTemplateName(),
  m_useHardpoint(false),
  m_position(0.0f, 0.0f, 0.0f),
  m_orientation(0.0f, 0.0f, 0.0f),
  m_hardpointName(),
  m_ambientSoundTemplateName(),
  m_appearanceTemplate(nullptr)
{
}

ClientDataFile::OnOffObject::~OnOffObject()
{
    releaseAppearanceTemplate(m_appearanceTemplate);
}

// ======================================================================
// VehicleThrusterData

ClientDataFile::VehicleThrusterData::VehicleThrusterData()
: m_hardpointEffects(),
  m_damageLevelMin(1.0f),
  m_soundData()
{
}

ClientDataFile::VehicleThrusterData::~VehicleThrusterData()
{
    for (size_t i = 0; i < m_hardpointEffects.size(); ++i)
        delete m_hardpointEffects[i];
    m_hardpointEffects.clear();
}

void ClientDataFile::VehicleThrusterData::load(Iff &iff)
{
    requireChunk(iff, TAG_INFO, "VehicleThrusterData");
    m_damageLevelMin = iff.read_float();
    iff.exitChunk();

    while (iff.enterChunk(TAG_HOBJ))
    {
        HardpointChildObject *const hardpointChildObject = new HardpointChildObject;
        hardpointChildObject->load(iff);
        m_hardpointEffects.push_back(hardpointChildObject);
        iff.exitChunk();
    }

    if (iff.enterChunk(TAG_VSND))
    {
        m_soundData.load(iff);
        iff.exitChunk();
    }
}

// ======================================================================
// Wearable

ClientDataFile::Wearable *ClientDataFile::Wearable::load_0000(Iff &iff)
{
    return new Wearable(iff);
}

ClientDataFile::Wearable::Wearable(Iff &iff)
: m_appearanceTemplate(new SkeletalAppearanceTemplate),          // registered anonymously right away
  m_variableSettings()
{
    AppearanceTemplateList::fetchNew(m_appearanceTemplate);

    iff.enterForm(TAG_WEAR);
    while (iff.getNumberOfBlocksLeft())
    {
        const Tag current = iff.getCurrentName();
        if (current == TAG_MESH && !iff.isCurrentForm())
        {
            iff.enterChunk(TAG_MESH);
            const std::string meshPathName = iff.read_string();
            m_appearanceTemplate->addMeshGenerator(meshPathName.c_str());
            iff.exitChunk();
        }
        else if (current == TAG_WCSI && !iff.isCurrentForm())
        {
            iff.enterChunk(TAG_WCSI);
            std::string variableName = iff.read_string();
            if (variableName.size() > 255)
                variableName.resize(255);                                          // read_string(char[256]) keeps at most 255 characters + the terminator
            const int value = iff.read_int32();
            m_variableSettings.push_back(new VariableSetting(variableName.c_str(), value));
            iff.exitChunk();
        }
        else
        {
            // allowNonlinearFunctions; goForward: skip the next block untouched
            skipCurrentBlock(iff);
        }
    }
    iff.exitForm();
}

// the body of the destructor; added the address: every variable setting is freed, then the appearance template is released
ClientDataFile::Wearable::~Wearable()
{
    for (size_t i = 0; i < m_variableSettings.size(); ++i)
        delete m_variableSettings[i];
    m_variableSettings.clear();
    if (m_appearanceTemplate)
    {
        AppearanceTemplateList::release(m_appearanceTemplate);
        m_appearanceTemplate = nullptr;
    }
}

// vtable slot 3 of the appearance template
void ClientDataFile::Wearable::preloadAssets() const
{
    m_appearanceTemplate->preloadAssets();
}

void ClientDataFile::Wearable::concludeApply(Object *wearerObject)
{
    Appearance *const baseAppearance = wearerObject->getAppearance();
    SkeletalAppearance2 *const wearerAppearance = baseAppearance ? static_cast<SkeletalAppearance2 *>(baseAppearance->asSkeletalAppearance2()) : nullptr;
    if (wearerAppearance)
        wearerAppearance->lockWearables();
}

void ClientDataFile::Wearable::apply(Object *wearerObject) const
{
    Appearance *const baseAppearance = wearerObject->getAppearance();
    SkeletalAppearance2 *const wearerAppearance = baseAppearance ? static_cast<SkeletalAppearance2 *>(baseAppearance->asSkeletalAppearance2()) : nullptr;

    CustomizationData *wearerCustomizationData = nullptr;
    if (Property *const property = wearerObject->getProperty(CustomizationDataProperty::getClassPropertyId()))
        wearerCustomizationData = static_cast<CustomizationDataProperty *>(property)->getCustomizationData();

    Object *const wearableObject = new MemoryBlockManagedObject;
    wearerObject->addChildObject_p(wearableObject);

    CustomizationDataProperty *const wearableCdProperty = new CustomizationDataProperty(*wearableObject);
    wearableObject->addProperty(*wearableCdProperty);
    CustomizationData *const wearableCustomizationData = wearableCdProperty->getCustomizationData();

    const int meshGeneratorCount = m_appearanceTemplate->getMeshGeneratorCount();
    for (int i = 0; i < meshGeneratorCount; ++i)
    {
        const CrcString &meshGeneratorName = m_appearanceTemplate->getMeshGeneratorName(i);
        AssetCustomizationManager::addCustomizationVariablesForAsset(meshGeneratorName, *wearableCustomizationData, true);
    }

    if (wearerCustomizationData)
        wearableCustomizationData->mountRemoteCustomizationData(*wearerCustomizationData, std::string("/shared_owner/"), std::string("/shared_owner"));

    for (size_t i = 0; i < m_variableSettings.size(); ++i)
    {
        const VariableSetting *const variableSetting = m_variableSettings[i];
        CustomizationVariable *const base = wearableCustomizationData->findVariable(variableSetting->m_variableName);
        RangedIntCustomizationVariable *const variable = dynamic_cast<RangedIntCustomizationVariable *>(base);
        if (variable)
            variable->setValue(variableSetting->m_value);                          // vtable slot 8
    }

    Appearance *const wearableAppearance = m_appearanceTemplate->createAppearance();   // vtable slot 1
    wearableObject->setAppearance(wearableAppearance);
    wearableAppearance->setCustomizationData(wearableCustomizationData);           // vtable slot 11
    if (wearerAppearance)
        wearerAppearance->wear(wearableObject);
    wearableCustomizationData->release();
    if (wearerCustomizationData)
        wearerCustomizationData->release();
}

// ======================================================================
// Flag

ClientDataFile::Flag *ClientDataFile::Flag::load_0000(Iff &iff)
{
    return new Flag(iff);
}

ClientDataFile::Flag::Flag(Iff &iff)
: m_appearanceTemplateName(),
  m_appearanceTemplate(nullptr),
  m_hardpointName("flag", false),
  m_windSpeedScale(1.0f),
  m_maxAnimationSpeed(10.0f)
{
    iff.enterForm(TAG_FLAG);
    while (!iff.atEndOfForm())
    {
        const Tag current = iff.getCurrentName();
        if (current == TAG_MASP && !iff.isCurrentForm())
        {
            iff.enterChunk(TAG_MASP);
            m_maxAnimationSpeed = iff.read_float();
            iff.exitChunk();
        }
        else if (current == TAG_APPR && !iff.isCurrentForm())
        {
            iff.enterChunk(TAG_APPR);
            m_appearanceTemplateName.set(iff.read_string().c_str(), true);         // vtable slot 4
            iff.exitChunk();
        }
        else if (current == TAG_HPNT && !iff.isCurrentForm())
        {
            iff.enterChunk(TAG_HPNT);
            m_hardpointName.set(iff.read_string().c_str(), true);
            iff.exitChunk();
        }
        else if (current == TAG_WSCL && !iff.isCurrentForm())
        {
            iff.enterChunk(TAG_WSCL);
            m_windSpeedScale = iff.read_float();
            iff.exitChunk();
        }
        else
            skipCurrentBlock(iff);
    }
    iff.exitForm();
}

// the body of the destructor; added the address: the appearance template (+0x10) is released, then the two PersistentCrcStrings
ClientDataFile::Flag::~Flag()
{
    releaseAppearanceTemplate(m_appearanceTemplate);
}

void ClientDataFile::Flag::preloadAssets() const
{
    const AppearanceTemplate *const oldTemplate = m_appearanceTemplate;
    m_appearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(m_appearanceTemplateName.getString());
    if (oldTemplate)
        ClientDataFileExternals::hooks().releaseAppearanceTemplate(oldTemplate);
}

// only the object construction; the controller is injected
void ClientDataFile::Flag::apply(Object *parentObject) const
{
    if (!parentObject)
        return;

    CustomizationData *customizationData = nullptr;
    if (Property *const property = parentObject->getProperty(CustomizationDataProperty::getClassPropertyId()))
        customizationData = static_cast<CustomizationDataProperty *>(property)->getCustomizationData();

    HardpointObject *const flagParentObject = new HardpointObject(m_hardpointName);
    parentObject->addChildObject_o(flagParentObject);

    Object *const flagObject = new MemoryBlockManagedObject;
    Appearance *flagAppearance = nullptr;
    if (m_appearanceTemplate)
        flagAppearance = m_appearanceTemplate->createAppearance();
    else
        flagAppearance = ClientDataFileExternals::hooks().createAppearanceFromFile(m_appearanceTemplateName.getString());
    flagObject->setAppearance(flagAppearance);
    if (customizationData)
    {
        if (flagAppearance)
            flagAppearance->setCustomizationData(customizationData);
        customizationData->release();
    }
    if (Controller *const controller = ClientDataFileExternals::hooks().createFlagController(*flagObject, m_windSpeedScale, m_maxAnimationSpeed))
        flagObject->setController(controller);
    RenderWorld::addObjectNotifications(*flagObject);
    flagParentObject->addChildObject_o(flagObject);
}

// ======================================================================
// Banner

ClientDataFile::Banner *ClientDataFile::Banner::load_0000(Iff &iff)
{
    return new Banner(iff);
}

ClientDataFile::Banner::Banner(Iff &iff)
: m_appearanceTemplateName(),
  m_appearanceTemplate(nullptr),
  m_hardpointName("banner", false),
  m_windSpeedScale(1.0f),
  // set by the static initializer: fld [pi = 3.1415927f]; fmul [0.05f]; fstp (90 degrees of yaw for 10 m/s of wind)
  m_liftRadiansPerUnitSpeed(static_cast<float>(static_cast<double>(3.1415927f) * static_cast<double>(0.05f))),
  m_maxAnimationSpeed(10.0f)
{
    iff.enterForm(TAG_BANR);
    while (!iff.atEndOfForm())
    {
        const Tag current = iff.getCurrentName();
        if (current == TAG_LIFT && !iff.isCurrentForm())
        {
            iff.enterChunk(TAG_LIFT);
            m_liftRadiansPerUnitSpeed = ClientDataFileMath::degreesToRadians(iff.read_float());
            iff.exitChunk();
        }
        else if (current == TAG_APPR && !iff.isCurrentForm())
        {
            iff.enterChunk(TAG_APPR);
            m_appearanceTemplateName.set(iff.read_string().c_str(), true);
            iff.exitChunk();
        }
        else if (current == TAG_HPNT && !iff.isCurrentForm())
        {
            iff.enterChunk(TAG_HPNT);
            m_hardpointName.set(iff.read_string().c_str(), true);
            iff.exitChunk();
        }
        else if (current == TAG_MASP && !iff.isCurrentForm())
        {
            iff.enterChunk(TAG_MASP);
            m_maxAnimationSpeed = iff.read_float();
            iff.exitChunk();
        }
        else if (current == TAG_WSCL && !iff.isCurrentForm())
        {
            iff.enterChunk(TAG_WSCL);
            m_windSpeedScale = iff.read_float();
            iff.exitChunk();
        }
        else
            skipCurrentBlock(iff);
    }
    iff.exitForm();
}

ClientDataFile::Banner::~Banner()
{
    releaseAppearanceTemplate(m_appearanceTemplate);
}

void ClientDataFile::Banner::preloadAssets() const
{
    const AppearanceTemplate *const oldTemplate = m_appearanceTemplate;
    m_appearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(m_appearanceTemplateName.getString());
    if (oldTemplate)
        ClientDataFileExternals::hooks().releaseAppearanceTemplate(oldTemplate);
}

void ClientDataFile::Banner::apply(Object *parentObject) const
{
    if (!parentObject)
        return;

    CustomizationData *customizationData = nullptr;
    if (Property *const property = parentObject->getProperty(CustomizationDataProperty::getClassPropertyId()))
        customizationData = static_cast<CustomizationDataProperty *>(property)->getCustomizationData();

    HardpointObject *const bannerParentObject = new HardpointObject(m_hardpointName);
    parentObject->addChildObject_o(bannerParentObject);

    Object *const bannerObject = new MemoryBlockManagedObject;
    Appearance *bannerAppearance = nullptr;
    if (m_appearanceTemplate)
        bannerAppearance = m_appearanceTemplate->createAppearance();
    else
        bannerAppearance = ClientDataFileExternals::hooks().createAppearanceFromFile(m_appearanceTemplateName.getString());
    bannerObject->setAppearance(bannerAppearance);
    if (customizationData)
    {
        if (bannerAppearance)
            bannerAppearance->setCustomizationData(customizationData);
        customizationData->release();
    }
    if (Controller *const controller = ClientDataFileExternals::hooks().createBannerController(*bannerObject, m_windSpeedScale, m_liftRadiansPerUnitSpeed, m_maxAnimationSpeed))
        bannerObject->setController(controller);
    RenderWorld::addObjectNotifications(*bannerObject);
    bannerParentObject->addChildObject_o(bannerObject);
}
