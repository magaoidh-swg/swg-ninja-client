// see ClientDataFile.h
// ClientDataFileApply.cpp -- ClientDataFile::apply and everything it runs: transform / hardpoint / initial hardpoint child objects, lights (createLight),
// sun tracking and turret objects, the damage property, damage levels, on/off objects, glows, ambient sounds, customization overrides, flags / banners /
// wearables.
//
// Floating point follows the x87 operation order of the original; every intermediate that stays on the x87 stack is modelled in
// double (the PC_53 convention).
#include "ClientDataFile.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "BasicRangedIntCustomizationVariable.h"
#include "ClientDataFileExternals.h"
#include "ClientDataFileMath.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientWeaponObjectTemplate.h"
#include "ClientObject.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "Fatal.h"
#include "GameLight.h"
#include "HardpointObject.h"
#include "Iff.h"
#include "Object.h"
#include "ObjectNotification.h"
#include "ObjectTemplate.h"
#include "RangedIntCustomizationVariable.h"
#include "RenderWorld.h"
#include "RotationDynamics.h"
#include "SeesawDynamics.h"
#include "ShipWeaponBarrelDynamics.h"
#include "SpringDynamics.h"
#include "StateDynamics.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "Watcher.h"
#include "WingDynamics.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#ifdef _MSC_VER
#  define SWG_STRICMP _stricmp
#else
#  define SWG_STRICMP strcasecmp
#endif

namespace
{
    // the ambient sounds that are playing on objects (std::map<ConstWatcher<Object>, SoundId>)
    // The map of the original is ordered by the watched pointer and is purged of entries whose object is gone before it is searched; a vector searched by
    // pointer has the same observable behaviour.
    struct AmbientSoundEntry
    {
        explicit AmbientSoundEntry(const Object *object) : m_watcher(object) {}
        ConstWatcher<Object> m_watcher;
        SoundId m_soundId;
    };
    std::vector<std::unique_ptr<AmbientSoundEntry> > s_ambientSounds;

    SoundId *findAmbientSoundEntry(const Object &object)
    {
        for (size_t i = 0; i < s_ambientSounds.size(); ++i)
            if (s_ambientSounds[i]->m_watcher.getPointer() == &object)
                return &s_ambientSounds[i]->m_soundId;
        return nullptr;
    }

    void purgeAmbientSounds()
    {
        for (size_t i = 0; i < s_ambientSounds.size();)
        {
            if (s_ambientSounds[i]->m_watcher.getPointer() == nullptr)
                s_ambientSounds.erase(s_ambientSounds.begin() + static_cast<ptrdiff_t>(i));
            else
                ++i;
        }
    }

    void setAmbientSoundForObject(const Object &object, const SoundId &soundId)
    {
        if (!soundId.isValid())
        {
            for (size_t i = 0; i < s_ambientSounds.size(); ++i)
                if (s_ambientSounds[i]->m_watcher.getPointer() == &object)
                {
                    s_ambientSounds.erase(s_ambientSounds.begin() + static_cast<ptrdiff_t>(i));
                    break;
                }
            return;
        }
        if (SoundId *const existing = findAmbientSoundEntry(object))
        {
            *existing = soundId;
            return;
        }
        s_ambientSounds.push_back(std::unique_ptr<AmbientSoundEntry>(new AmbientSoundEntry(&object)));
        s_ambientSounds.back()->m_soundId = soundId;
    }

    // the three setPosition / rotate steps shared by the child object loops: Object::setPosition_p and the three object-space rotations (each only when not zero)
    void placeObject(Object &object, const Vector &position, const Vector &orientation)
    {
        object.setPosition_p(position);
        object.yaw_o(orientation.x);
        object.pitch_o(orientation.y);
        object.roll_o(orientation.z);
    }

    // v| as the compiler inlined it: sqrt((y*y + x*x) + z*z) on the x87 stack
    double magnitudeX87(const Vector &v)
    {
        return std::sqrt((static_cast<double>(v.y) * v.y + static_cast<double>(v.x) * v.x) + static_cast<double>(v.z) * v.z);
    }

    // the Transform of a hardpoint of an appearance, identity when it does not exist
    bool findHardpoint(const Appearance *appearance, const char *name, Transform &transform)
    {
        return appearance && appearance->findHardpoint(ConstCharCrcString(name), transform);
    }
}

// ======================================================================
// the namespace helpers (ClientDataFileNamespace)

Object *ClientDataFile::findHardpointParent(Object &root, const CrcString &hardpointName, Transform &hardpointTransform)
{
    Appearance *const appearance = root.getAppearance();
    if (appearance && appearance->findHardpoint(hardpointName, hardpointTransform))
        return &root;

    const int numberOfChildObjects = root.getNumberOfChildObjects();
    for (int i = 0; i < numberOfChildObjects; ++i)
    {
        Object *const child = root.getChildObject(i);
        if (child)
        {
            Object *const result = findHardpointParent(*child, hardpointName, hardpointTransform);
            if (result)
                return result;
        }
    }
    return nullptr;
}

bool ClientDataFile::addHardpointObjectToFirstAppropriateParent(HardpointObject &objectToAdd, Object &potentialParent)
{
    Object *parent = &potentialParent;
    for (;;)
    {
        if (objectToAdd.getHardpointName().isEmpty())
        {
            parent->addChildObject_o(&objectToAdd);
            return true;
        }

        if (Appearance *const appearance = parent->getAppearance())
        {
            Transform transform;
            if (appearance->findHardpoint(objectToAdd.getHardpointName(), transform))
            {
                parent->addChildObject_o(&objectToAdd);
                return true;
            }
        }

        // ascend through the parents (the flag bit 0x10 of the binary is "is a child object")
        if (!parent->isChildObject() || !parent->getAttachedTo())
            return false;
        parent = parent->getAttachedTo();
    }
}

void ClientDataFile::removeChildObjects(Object *object, const char *debugName)
{
    int n = object->getNumberOfChildObjects();
    int i = 0;
    while (i < n)
    {
        Object *const childObject = object->getChildObject(i);
        if (childObject->getDebugName() == nullptr || SWG_STRICMP(debugName, childObject->getDebugName()) != 0)
            ++i;
        else
        {
            childObject->detachFromObjectKeepCell();                    // vtable slot 14
            delete childObject;
            --n;
        }
    }
}

// ======================================================================
// lights

Light *ClientDataFile::createLight(const LightObject &lightObject)
{
    GameLight *light = nullptr;

    if (lightObject.m_type == 1)
    {
        light = new GameLight;
        light->setFlicker(false);
        light->setDiffuseColor(lightObject.m_color1);
        light->setRange(lightObject.m_range1);
    }
    else if (lightObject.m_type == 2)
    {
        light = new GameLight;
        light->setFlicker(true);
        light->setColor(lightObject.m_color1, lightObject.m_color2);
        light->setFlickerRange(lightObject.m_range1, lightObject.m_range2);
        light->setTime(lightObject.m_time1, lightObject.m_time2);
    }
    else
        return nullptr;

    if (lightObject.m_appearanceTemplate)
        light->setAppearance(lightObject.m_appearanceTemplate->createAppearance());
    light->setAttenuation(lightObject.m_constantAttenuation, lightObject.m_linearAttenuation, lightObject.m_quadraticAttenuation);
    light->setDayNightAware(lightObject.m_dayNightAware);
    return light;
}

// ======================================================================
// ambient sounds

void ClientDataFile::attachSound(const Object *object, const std::string &soundTemplateName) const
{
    if (!object || soundTemplateName.empty())
        return;
    if (!ClientDataFileExternals::hooks().fileExists(soundTemplateName.c_str()))         // TreeFile::exists
        return;
    const SoundId soundId = ClientDataFileExternals::hooks().attachSound(soundTemplateName.c_str(), *const_cast<Object *>(object));   // Audio::attachSound
    setAmbientSoundForObject(*object, soundId);
}

void ClientDataFile::applyAmbientSounds(Object *object, bool on) const
{
    purgeAmbientSounds();

    if (object)
    {
        if (SoundId *const soundId = findAmbientSoundEntry(*object))
        {
            if (soundId->isValid())
            {
                ClientDataFileExternals::hooks().stopSound(*soundId, 1.0f);              // Audio::stopSound(soundId, 1.0)
                setAmbientSoundForObject(*object, SoundId());
            }
        }
    }

    if (m_damageLevelList.empty())
    {
        // no damage levels: the ambient sound plays when there are no on/off objects, or when the object is on
        if ((m_onOffObjectList.empty() || on) && m_hasAmbientSoundFileName)
            attachSound(object, m_ambientSoundFileName);
    }
    else if (on && object)
    {
        // damage levels: the ambient sound of the current damage level, when the object is on
        if (Property *const property = object->getProperty(DamageProperty::getClassPropertyId()))
        {
            const int index = static_cast<DamageProperty *>(property)->getCurrentDamageLevelIndex();
            attachSound(object, m_damageLevelList[static_cast<size_t>(index)]->m_ambientSoundTemplateName);
        }
    }
}

// ======================================================================
// apply

void ClientDataFile::apply(Object *object) const
{
    if (!object)
        return;

    applyCustomizationVariableOverrides(*object);

    // ---- transform child objects ---------------------------------------------------------------------------------------------------
    for (size_t i = 0; i < m_transformChildObjectList.size(); ++i)
    {
        const TransformChildObject *const child = m_transformChildObjectList[i];

        Object *objectToAdd = nullptr;
        if (!child->m_objectTemplate)
        {
            objectToAdd = new Object();
            if (child->m_appearanceTemplate)
                objectToAdd->setAppearance(child->m_appearanceTemplate->createAppearance());
        }
        else
        {
            objectToAdd = child->m_objectTemplate->createObject();
            if (ClientObject *const clientObject = objectToAdd->asClientObject())
                clientObject->endBaselines();                           // vtable slot 31
        }

        if (!child->m_useHardpoint)
            placeObject(*objectToAdd, child->m_position, child->m_orientation);
        else if (object->getAppearance())
        {
            Transform hardpointTransform;
            if (findHardpoint(object->getAppearance(), child->m_hardpointName.c_str(), hardpointTransform))
                objectToAdd->setTransform_o2p(hardpointTransform);
        }

        RenderWorld::addObjectNotifications(*objectToAdd);

        if (magnitudeX87(child->m_rotationsPerSecond) > 0.0)
        {
            objectToAdd->setDynamics(new RotationDynamics(objectToAdd, child->m_rotationsPerSecond));
        }
        else if (magnitudeX87(child->m_seesawsPerSecond) > 0.0)
        {
            SeesawDynamics::Type type = SeesawDynamics::T_roll;
            if (child->m_seesawsPerSecond.x > 0.0f)
                type = SeesawDynamics::T_yaw;
            else if (child->m_seesawsPerSecond.y > 0.0f)
                type = SeesawDynamics::T_pitch;
            objectToAdd->setDynamics(new SeesawDynamics(objectToAdd, type, static_cast<float>(magnitudeX87(child->m_seesawsPerSecond)), child->m_seesawMagnitude));
        }
        else if (magnitudeX87(child->m_springOffset) > 0.0)
        {
            Vector direction = child->m_springOffset;
            direction.normalize();
            objectToAdd->setDynamics(new SpringDynamics(objectToAdd, child->m_position, direction, static_cast<float>(magnitudeX87(child->m_springOffset)), child->m_springsPerSecond));
        }
        else if (child->m_rotation != 0.0f)
        {
            objectToAdd->setDynamics(new WingDynamics(objectToAdd, child->m_rotation, child->m_rotationTime, child->m_soundTemplate));
        }

        object->addChildObject_o(objectToAdd);
    }

    // ---- hardpoint child objects ---------------------------------------------------------------------------------------------------
    for (size_t i = 0; i < m_hardpointChildObjectList.size(); ++i)
    {
        const HardpointChildObject *const child = m_hardpointChildObjectList[i];
        HardpointObject *const objectToAdd = new HardpointObject(CrcLowerString(child->m_hardpointName.c_str()));
        if (child->m_appearanceTemplate)
            objectToAdd->setAppearance(child->m_appearanceTemplate->createAppearance());
        RenderWorld::addObjectNotifications(*objectToAdd);
        object->addChildObject_o(objectToAdd);
    }

    // ---- initial hardpoint child objects: attached to the first object of the hierarchy whose appearance has the hardpoint ---------------------------
    for (size_t i = 0; i < m_initialHardpointChildObjectList.size(); ++i)
    {
        const InitialHardpointChildObject *const child = m_initialHardpointChildObjectList[i];
        const CrcLowerString hardpointName(child->m_hardpointName.c_str());
        Transform hardpointTransform;
        Object *const hardpointParent = findHardpointParent(*object, hardpointName, hardpointTransform);
        if (hardpointParent)
        {
            Object *const objectToAdd = new Object();
            if (child->m_appearanceTemplate)
                objectToAdd->setAppearance(child->m_appearanceTemplate->createAppearance());
            if (child->m_recoilDistance != 0.0f)
                objectToAdd->setDynamics(new ShipWeaponBarrelDynamics(objectToAdd, hardpointTransform, child->m_recoilDistance, child->m_recoilRate, child->m_recoilReturnRate));
            RenderWorld::addObjectNotifications(*objectToAdd);
            objectToAdd->setTransform_o2p(hardpointTransform);
            hardpointParent->addChildObject_o(objectToAdd);
        }
    }

    // ---- transform lights ----------------------------------------------------------------------------------------------------------
    for (size_t i = 0; i < m_transformLightObjectList.size(); ++i)
    {
        const TransformLightObject *const lightObject = m_transformLightObjectList[i];
        Light *const light = createLight(*lightObject);
        if (light)
        {
            light->setPosition_p(lightObject->m_position);
            light->yaw_o(lightObject->m_orientation.x);
            light->pitch_o(lightObject->m_orientation.y);
            light->roll_o(lightObject->m_orientation.z);
            object->addChildObject_o(light);
        }
    }

    // ---- hardpoint lights ----------------------------------------------------------------------------------------------------------
    for (size_t i = 0; i < m_hardpointLightObjectList.size(); ++i)
    {
        const HardpointLightObject *const lightObject = m_hardpointLightObjectList[i];
        Light *const light = createLight(*lightObject);
        if (light)
        {
            HardpointObject *const hardpointObject = new HardpointObject(CrcLowerString(lightObject->m_hardpointName.c_str()));
            hardpointObject->addChildObject_o(light);
            object->addChildObject_o(hardpointObject);
        }
    }

    // ---- sun tracking object -------------------------------------------------------------------------------------------------------
    if (m_sunTrackingObjectData && m_sunTrackingObjectData->m_valid && object->getAppearance())
    {
        const SunTrackingObjectData &data = *m_sunTrackingObjectData;
        if (Object *const sunTrackingObject = ClientDataFileExternals::hooks().createSunTrackingObject(data.m_sunTrackingYawMaximumRadiansPerSecond))
        {
            sunTrackingObject->setAppearance(data.m_sunTrackingAppearanceTemplate->createAppearance());
            RenderWorld::addObjectNotifications(*sunTrackingObject);

            Transform hardpointTransform;
            object->getAppearance()->findHardpoint(data.m_sunTrackingHardpointName, hardpointTransform);   // the result is not checked in the retail code
            sunTrackingObject->setTransform_o2p(hardpointTransform);
            object->addChildObject_o(sunTrackingObject);

            Object *const barrelObject = new Object();
            barrelObject->setAppearance(data.m_barrelAppearanceTemplate->createAppearance());
            RenderWorld::addObjectNotifications(*barrelObject);

            sunTrackingObject->getAppearance()->findHardpoint(data.m_barrelHardpointName, hardpointTransform);
            barrelObject->setTransform_o2p(hardpointTransform);
            ClientDataFileExternals::hooks().sunTrackingObjectSetBarrel(*sunTrackingObject, *barrelObject, data.m_barrelPitchMinimumRadians,
                                                                       data.m_barrelPitchMaximumRadians, data.m_barrelPitchMaximumRadiansPerSecond);
            sunTrackingObject->addChildObject_o(barrelObject);
        }
    }

    // ---- turret object -------------------------------------------------------------------------------------------------------------
    if (m_turretObjectData && m_turretObjectData->m_valid && object->getAppearance())
    {
        const TurretObjectData &data = *m_turretObjectData;
        if (Object *const turretObject = ClientDataFileExternals::hooks().createTurretObject(data.m_turretYawMaximumRadiansPerSecond))
        {
            turretObject->setAppearance(data.m_turretAppearanceTemplate->createAppearance());
            RenderWorld::addObjectNotifications(*turretObject);

            Transform hardpointTransform;
            object->getAppearance()->findHardpoint(data.m_turretHardpointName, hardpointTransform);
            turretObject->setTransform_o2p(hardpointTransform);
            object->addChildObject_o(turretObject);

            Object *const barrelObject = new Object();
            barrelObject->setAppearance(data.m_barrelAppearanceTemplate->createAppearance());
            RenderWorld::addObjectNotifications(*barrelObject);

            turretObject->getAppearance()->findHardpoint(data.m_barrelHardpointName, hardpointTransform);
            barrelObject->setTransform_o2p(hardpointTransform);
            ClientDataFileExternals::hooks().turretObjectSetBarrel(*turretObject, *barrelObject, data.m_barrelPitchMinimumRadians,
                                                                  data.m_barrelPitchMaximumRadians, data.m_barrelPitchMaximumRadiansPerSecond);
            turretObject->addChildObject_o(barrelObject);

            barrelObject->getAppearance()->findHardpoint(data.m_muzzleHardpointName, hardpointTransform);
            ClientDataFileExternals::hooks().turretObjectSetWeapon(*turretObject, data.m_weaponObjectTemplate, hardpointTransform, data.m_speed, data.m_expirationTime);
        }
    }

    // ---- clear flora notification --------------------------------------------------------------------------------------------------
    if (!m_clearFloraEntryList.empty())
    {
        if (const ObjectNotification *const notification = ClientDataFileExternals::hooks().getClearNonCollidableFloraNotification())
            object->addNotification(*notification);
    }

    // ---- damage ----------------------------------------------------------------------------------------------------------------------
    if (!m_damageLevelList.empty())
    {
        if (!object->getProperty(DamageProperty::getClassPropertyId()))
        {
            const bool wasInWorld = object->isInWorld();
            if (wasInWorld)
                object->removeFromWorld();
            object->addProperty(*new DamageProperty(*object));
            if (wasInWorld)
                object->addToWorld();
        }
    }
    applyDamage(object, 0);

    // ---- on / off -----------------------------------------------------------------------------------------------------------------
    bool on = false;
    if (ClientObject *const clientObject = object->asClientObject())
        if (TangibleObject *const tangibleObject = clientObject->asTangibleObject())
            on = tangibleObject->hasCondition(TangibleObject::C_onOff);
    applyOnOff(object, on);

    // ---- baked wearables, flags, banners -------------------------------------------------------------------------------------------
    if (hasWearables() && object->getAppearance() && object->getAppearance()->asSkeletalAppearance2())
    {
        for (size_t i = 0; i < m_wearableList.size(); ++i)
            if (m_wearableList[i])
                m_wearableList[i]->apply(object);
        if (!m_wearableList.empty())
            Wearable::concludeApply(object);                            // locks the wearables of the appearance
    }
    for (size_t i = 0; i < m_flagList.size(); ++i)
        m_flagList[i]->apply(object);
    for (size_t i = 0; i < m_bannerList.size(); ++i)
        m_bannerList[i]->apply(object);

    applyGlows(*object, false);
}

void ClientDataFile::applyGlows(Object &object, bool skipSelfGlows) const
{
    if (m_glowDataVector.empty())
        return;

    Appearance *const baseAppearance = object.getAppearance();
    Object *const parent = object.isChildObject() ? object.getAttachedTo() : nullptr;

    for (size_t i = 0; i < m_glowDataVector.size(); ++i)
    {
        const GlowData *const glowData = m_glowDataVector[i];

        if (glowData->m_hardpointName.empty())
        {
            if (skipSelfGlows)
                continue;

            Appearance *const glowAppearance = glowData->createAppearance();
            if (!glowAppearance)
            {
                Warning("ClientDataFile [%s] failed to create glow appearance", getName());
                continue;
            }
            Object *const nonHardpointObject = new Object();
            if (!glowData->m_name.empty())
                nonHardpointObject->setDebugName(glowData->m_name.c_str());
            nonHardpointObject->setAppearance(glowAppearance);
            RenderWorld::addObjectNotifications(*nonHardpointObject);
            object.addChildObject_o(nonHardpointObject);
            nonHardpointObject->move_p(glowData->m_position);
            const double theta = std::atan2(static_cast<double>(glowData->m_position.x), static_cast<double>(glowData->m_position.z));   // fpatan(x, z)
            if (theta != 0.0)
                nonHardpointObject->yaw_o(static_cast<float>(theta));
        }
        else
        {
            const TemporaryCrcString hardpointCrcName(glowData->m_hardpointName.c_str(), true);
            Transform hardpointTransform;
            const bool found = baseAppearance && baseAppearance->findHardpoint(hardpointCrcName, hardpointTransform);
            if (!found)
            {
                // no appearance and / or no hardpoint on it: skip this glow when there is no parent to ascend to
                if (!parent)
                    continue;
            }
            else if (skipSelfGlows)
                continue;

            Appearance *const glowAppearance = glowData->createAppearance();
            if (!glowAppearance)
            {
                Warning("ClientDataFile [%s] failed to create glow appearance", getName());
                continue;
            }
            HardpointObject *const hardpointObject = new HardpointObject(hardpointCrcName);
            hardpointObject->setDebugName(glowData->m_name.empty() ? "unnamed_glow" : glowData->m_name.c_str());
            hardpointObject->setAppearance(glowAppearance);
            RenderWorld::addObjectNotifications(*hardpointObject);
            if (!addHardpointObjectToFirstAppropriateParent(*hardpointObject, object))
            {
                Warning("ClientDataFile [%s] invalid glow hardpoint [%s]", getName(), glowData->m_hardpointName.c_str());
                object.addChildObject_o(hardpointObject);
            }
        }
    }
}

void ClientDataFile::applyOnOff(Object *object, bool on) const
{
    applyAmbientSounds(object, on);

    // scan all child objects and turn them on / off
    const int numberOfChildObjects = object->getNumberOfChildObjects();
    for (int i = 0; i < numberOfChildObjects; ++i)
    {
        Object *const childObject = object->getChildObject(i);
        ClientDataFileExternals::hooks().sunTrackingObjectSetState(*childObject, on);          // SunTrackingObject::setState
        if (StateDynamics *const stateDynamics = dynamic_cast<StateDynamics *>(childObject->getDynamics()))
            stateDynamics->setState(on);
    }

    if (m_onOffObjectList.empty())
        return;

    removeChildObjects(object, "off");
    removeChildObjects(object, "on");

    for (size_t i = 0; i < m_onOffObjectList.size(); ++i)
    {
        const OnOffObject *const onOffObject = m_onOffObjectList[i];
        if (onOffObject->m_on != on)
            continue;

        Object *objectToAdd = nullptr;
        if (onOffObject->m_useHardpoint)
            objectToAdd = new HardpointObject(CrcLowerString(onOffObject->m_hardpointName.c_str()));
        else
        {
            objectToAdd = new Object();
            placeObject(*objectToAdd, onOffObject->m_position, onOffObject->m_orientation);
        }

        if (onOffObject->m_appearanceTemplate)
            objectToAdd->setAppearance(onOffObject->m_appearanceTemplate->createAppearance());

        RenderWorld::addObjectNotifications(*objectToAdd);
        objectToAdd->setDebugName(on ? "on" : "off");
        object->addChildObject_o(objectToAdd);
    }
}

void ClientDataFile::playDestructionEffect(const Object &object) const
{
    if (!m_destructionEffect)
        return;
    ClientEffect *const clientEffect = m_destructionEffect->createClientEffect(object.getParentCell(), object.getTransform_o2c().getPosition_p(), Vector::unitY);
    clientEffect->execute();                                            // vtable slot 1
    delete clientEffect;
}

void ClientDataFile::applyDamage(Object *object, bool on, float currentDamageLevel, float desiredDamageLevel) const
{
    // clamp both to [0, 1]
    if (0.0f <= currentDamageLevel) { if (1.0f < currentDamageLevel) currentDamageLevel = 1.0f; } else currentDamageLevel = 0.0f;
    if (0.0f <= desiredDamageLevel) { if (1.0f < desiredDamageLevel) desiredDamageLevel = 1.0f; } else desiredDamageLevel = 0.0f;

    if (m_damageLevelList.empty())
        return;

    // the current and the desired damage level: the last level whose minimum is not above the value (-1 when there is none)
    int currentDamageLevelIndex = static_cast<int>(m_damageLevelList.size()) - 1;
    for (; currentDamageLevelIndex >= 0; --currentDamageLevelIndex)
        if (m_damageLevelList[static_cast<size_t>(currentDamageLevelIndex)]->m_minimumDamageLevel <= currentDamageLevel)
            break;

    int desiredDamageLevelIndex = static_cast<int>(m_damageLevelList.size()) - 1;
    for (; desiredDamageLevelIndex >= 0; --desiredDamageLevelIndex)
        if (m_damageLevelList[static_cast<size_t>(desiredDamageLevelIndex)]->m_minimumDamageLevel <= desiredDamageLevel)
            break;

    if (desiredDamageLevelIndex != currentDamageLevelIndex)
    {
        const int direction = (-1 < desiredDamageLevelIndex - currentDamageLevelIndex) ? 1 : -1;
        do
        {
            if (direction < 1)
            {
                char buffer[16];
                std::snprintf(buffer, sizeof(buffer), "damage%i", currentDamageLevelIndex);
                removeChildObjects(object, buffer);
            }
            else
                applyDamage(object, currentDamageLevelIndex + direction);
            currentDamageLevelIndex += direction;
        } while (currentDamageLevelIndex != desiredDamageLevelIndex);

        if (Property *const property = object->getProperty(DamageProperty::getClassPropertyId()))
            static_cast<DamageProperty *>(property)->setCurrentDamageLevelIndex(desiredDamageLevelIndex);
        applyAmbientSounds(object, on);
    }
}

void ClientDataFile::applyDamage(Object *object, int index) const
{
    if (m_damageLevelList.empty())
        return;

    const DamageLevel *const damageLevel = m_damageLevelList[static_cast<size_t>(index)];

    // the position the client effect is created at: the object, or the child object that was added for the level
    Vector clientEffectPosition_c = object->getTransform_o2c().getPosition_p();

    if (!damageLevel->m_appearanceTemplateName.empty())
    {
        Object *objectToAdd = nullptr;
        if (damageLevel->m_useHardpoint)
        {
            objectToAdd = new HardpointObject(CrcLowerString(damageLevel->m_hardpointName.c_str()));
            if (damageLevel->m_appearanceTemplate)
            {
                Appearance *const newAppearance = damageLevel->m_appearanceTemplate->createAppearance();
                if (newAppearance)
                    newAppearance->useRenderEffectsFlag(true);
                objectToAdd->setAppearance(newAppearance);
            }
            RenderWorld::addObjectNotifications(*objectToAdd);
        }
        else
        {
            objectToAdd = new Object();
            if (damageLevel->m_appearanceTemplate)
            {
                Appearance *const newAppearance = damageLevel->m_appearanceTemplate->createAppearance();
                if (newAppearance)
                    newAppearance->useRenderEffectsFlag(true);
                objectToAdd->setAppearance(newAppearance);
            }
            placeObject(*objectToAdd, damageLevel->m_position, damageLevel->m_orientation);
            RenderWorld::addObjectNotifications(*objectToAdd);
        }

        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "damage%i", index);
        objectToAdd->setDebugName(buffer);
        object->addChildObject_o(objectToAdd);

        if (damageLevel->m_useHardpoint)
            static_cast<HardpointObject *>(objectToAdd)->snapToPosition();

        clientEffectPosition_c = objectToAdd->getTransform_o2c().getPosition_p();
    }

    if (damageLevel->m_clientEffectTemplate)
    {
        ClientEffect *const clientEffect = damageLevel->m_clientEffectTemplate->createClientEffect(object->getParentCell(), clientEffectPosition_c, Vector::unitY);
        clientEffect->execute();
        delete clientEffect;
    }
}

void ClientDataFile::applyCustomizationVariableOverrides(Object &object) const
{
    if (m_customizationIntList.empty())
        return;

    CustomizationDataProperty *customizationDataProperty = static_cast<CustomizationDataProperty *>(object.getProperty(CustomizationDataProperty::getClassPropertyId()));
    if (!customizationDataProperty)
    {
        customizationDataProperty = new CustomizationDataProperty(object);
        object.addProperty(*customizationDataProperty);
    }

    CustomizationData *const customizationData = customizationDataProperty->getCustomizationData();   // the caller gets its own reference
    if (!customizationData)
        return;

    for (size_t i = 0; i < m_customizationIntList.size(); ++i)
    {
        const CustomizationInt *const customizationInt = m_customizationIntList[i];
        if (!customizationInt)
            continue;

        CustomizationVariable *const baseVariable = customizationData->findVariable(customizationInt->m_variableName);
        RangedIntCustomizationVariable *variable = dynamic_cast<RangedIntCustomizationVariable *>(baseVariable);
        if (!variable)
        {
            if (baseVariable)
                continue;                                               // declared, but not as an int variable: cannot create / replace

            // not declared: create it, the range cannot be known: [min(0, value), value + 1)
            variable = new BasicRangedIntCustomizationVariable((std::min)(0, customizationInt->m_value), customizationInt->m_value, customizationInt->m_value + 1);
            customizationData->addVariableTakeOwnership(customizationInt->m_variableName, variable);
        }
        variable->setValue(customizationInt->m_value);                  // vtable slot 8
    }

    if (Appearance *const appearance = object.getAppearance())
        appearance->setCustomizationData(customizationData);            // vtable slot 11

    customizationData->release();
}
