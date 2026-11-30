// ShipObjectAttachments.cpp -- see ShipObjectAttachments.h.
//
#include "ShipObjectAttachments.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "CreatureObject.h"
#include "CrcStrings.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "Fatal.h"
#include "Hardpoint.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentAttachmentManager.h"
#include "ShipComponentType.h"
#include "ShipComponentWeaponManager.h"
#include "ShipObject.h"
#include "ShipObjectEffects.h"
#include "ShipObjectExternals.h"
#include "ShipTurretManager.h"
#include "SharedObjectTemplate.h"
#include "TangibleObject.h"
#include "X87Precision.h"

#include <cstring>

namespace
{
    double r(double v) { X87::Rounder rounder; return rounder(v); }

    const std::string s_muzzleHardpointName("muzzle");

    // the customization data of an object with its own reference (NULL when it has none)
    CustomizationData *fetchCustomizationData(Object &object)
    {
        Property *const property = object.getProperty(CustomizationDataProperty::getClassPropertyId());
        if (!property)
            return 0;
        return static_cast<CustomizationDataProperty *>(property)->getCustomizationData();
    }

    // vtable +0x44 / +0x70 chain used by the original: object -> ClientObject -> TangibleObject
    TangibleObject *asTangible(Object *object)
    {
        ClientObject *const client = object ? object->asClientObject() : 0;
        return client ? client->asTangibleObject() : 0;
    }

    // Transform::rotateTranslate_l2p as the x87 code evaluates it: every fmul / fadd is rounded by the precision control, the row is stored to a float.
    // the out of line copy
    //   x = ((m02*z + m01*y) + x*m00) + m03,  y = ((m12*z + m10*x) + m11*y) + m13,  z = ((m22*z + m20*x) + m21*y) + m23
    Vector rotateTranslateL2P_53dda0(const Transform &t, const Vector &v)
    {
        const Transform::matrix_t &m = t.getMatrix();
        const double x = v.x, y = v.y, z = v.z;
        Vector out;
        out.z = static_cast<float>(r(r(r(r(static_cast<double>(m[2][2]) * z) + r(static_cast<double>(m[2][0]) * x)) + r(static_cast<double>(m[2][1]) * y)) + m[2][3]));
        out.y = static_cast<float>(r(r(r(r(static_cast<double>(m[1][2]) * z) + r(static_cast<double>(m[1][0]) * x)) + r(static_cast<double>(m[1][1]) * y)) + m[1][3]));
        out.x = static_cast<float>(r(r(r(r(static_cast<double>(m[0][2]) * z) + r(static_cast<double>(m[0][1]) * y)) + r(x * m[0][0])) + m[0][3]));
        return out;
    }

    // the copy: every row is ((z*mi2 + y*mi1) + x*mi0) + mi3
    Vector rotateTranslateL2P_6eaa00(const Transform &t, const Vector &v)
    {
        const Transform::matrix_t &m = t.getMatrix();
        const double x = v.x, y = v.y, z = v.z;
        Vector out;
        out.x = static_cast<float>(r(r(r(r(z * m[0][2]) + r(y * m[0][1])) + r(x * m[0][0])) + m[0][3]));
        out.y = static_cast<float>(r(r(r(r(z * m[1][2]) + r(y * m[1][1])) + r(x * m[1][0])) + m[1][3]));
        out.z = static_cast<float>(r(r(r(r(z * m[2][2]) + r(y * m[2][1])) + r(x * m[2][0])) + m[2][3]));
        return out;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------

ShipObjectAttachments::ShipObjectAttachments(ShipObject &ship)
    : m_ship(&ship),
      m_componentAttachments(new WatcherVectorMap),
      m_componentDestroyedParticles(new WatcherVectorMap),
      m_averageProjectileMuzzlePosition_p(0.0f, 0.0f, 0.0f),
      m_averageProjectileRange(0.0f),
      m_averageProjectileDataDirty(true)
{
}

ShipObjectAttachments::~ShipObjectAttachments()
{
    m_ship = 0;
    delete m_componentAttachments;
    m_componentAttachments = 0;
    delete m_componentDestroyedParticles;
    m_componentDestroyedParticles = 0;
}

// every object of the tree (the ship and its non creature children) whose appearance has the hardpoint
void ShipObjectAttachments::findObjectsWithHardpoint(const CrcString &hardpointName, Object &object, std::vector<Object *> &out)
{
    Appearance *const appearance = object.getAppearance();
    if (!appearance)
        return;
    Transform t;
    if (appearance->findHardpoint(hardpointName, t))
        out.push_back(&object);
    const int count = object.getNumberOfChildObjects();
    for (int i = 0; i < count; ++i)
    {
        Object *const child = object.getChildObject(i);
        if (child)
        {
            ClientObject *const client = child->asClientObject();
            const bool isCreature = client && client->asCreatureObject();
            if (!isCreature)
                findObjectsWithHardpoint(hardpointName, *child, out);
        }
    }
}

// all hardpoints whose name starts with the prefix, as transforms relative to the parent transform
void ShipObjectAttachments::findHardpoints_o(const Object &object, const std::string &hardpointPrefix, const Transform &parentTransform_w, TransformList &transformList)
{
    const Appearance *const appearance = object.getAppearance();
    if (appearance)
    {
        const AppearanceTemplate *const appearanceTemplate = appearance->getAppearanceTemplate();
        if (appearanceTemplate)
        {
            const size_t length = hardpointPrefix.size();
            for (int i = 0; i < appearanceTemplate->getHardpointCount(); ++i)
            {
                const Hardpoint &hardpoint = appearanceTemplate->getHardpoint(i);
                if (std::strncmp(hardpoint.getName().getString(), hardpointPrefix.c_str(), length) == 0)
                    transformList.push_back(parentTransform_w.rotateTranslate_p2l(object.getTransform_o2w().rotateTranslate_l2p(hardpoint.getTransform())));
            }
        }
    }
    for (int i = 0; i < object.getNumberOfChildObjects(); ++i)
    {
        const Object *const child = object.getChildObject(i);
        if (child)
            findHardpoints_o(*child, hardpointPrefix, parentTransform_w, transformList);
    }
}

const ShipObjectAttachments::WatcherVector *ShipObjectAttachments::getComponentAttachments(int chassisSlot) const
{
    WatcherVectorMap::const_iterator const it = m_componentAttachments->find(chassisSlot);
    if (it != m_componentAttachments->end())
        return &it->second;
    return 0;
}

// switches the attached component objects on / off, mirrors the component hit points into them and tells the effects about engine damage
void ShipObjectAttachments::updateComponentStatesForSlot(int chassisSlot)
{
    if (chassisSlot == ShipChassisSlotType::SCST_engine)
    {
        if (m_ship->isComponentFunctional(chassisSlot))
            m_ship->setCondition(TangibleObject::C_onOff);
        else
            m_ship->clearCondition(TangibleObject::C_onOff);
    }

    WatcherVectorMap::iterator const it = m_componentAttachments->find(chassisSlot);
    if (it == m_componentAttachments->end())
        return;

    const float hpMax = m_ship->getComponentHitpointsMaximum(chassisSlot);
    const float hpCurrent = m_ship->getComponentHitpointsCurrent(chassisSlot);
    const int damageMax = static_cast<int>(r(static_cast<double>(m_ship->getComponentArmorHitpointsMaximum(chassisSlot)) + static_cast<double>(hpMax)));
    const int damageCurrent = static_cast<int>(r(static_cast<double>(m_ship->getComponentArmorHitpointsCurrent(chassisSlot)) + static_cast<double>(hpCurrent)));
    const int componentType = ShipChassisSlotType::getComponentTypeForSlot(static_cast<ShipChassisSlotType::Type>(chassisSlot));

    WatcherVector &watchers = it->second;
    for (WatcherVector::iterator wi = watchers.begin(); wi != watchers.end(); ++wi)
    {
        TangibleObject *const tangible = asTangible(wi->getPointer());
        if (!tangible)
            continue;

        if (componentType == ShipComponentType::SCT_booster)
        {
            if (m_ship->isComponentFunctional(chassisSlot) && m_ship->isBoosterActive())
                tangible->setCondition(TangibleObject::C_onOff);
            else
                tangible->clearCondition(TangibleObject::C_onOff);
        }
        else if (m_ship->isComponentFunctional(chassisSlot))
        {
            if (!tangible->hasCondition(TangibleObject::C_onOff))
            {
                if (componentType == ShipComponentType::SCT_weapon)
                    m_averageProjectileDataDirty = true;
                tangible->setCondition(TangibleObject::C_onOff);
            }
        }
        else if (tangible->hasCondition(TangibleObject::C_onOff))
        {
            if (componentType == ShipComponentType::SCT_weapon)
                m_averageProjectileDataDirty = true;
            tangible->clearCondition(TangibleObject::C_onOff);
        }

        const int oldDamageMax = tangible->getMaxHitPoints();
        const int oldDamageTaken = tangible->getDamageTaken();
        const int oldDamageCurrent = oldDamageMax - oldDamageTaken;
        if (oldDamageMax == damageMax && oldDamageCurrent == damageCurrent)
            continue;

        tangible->setMaxHitPoints(damageMax);
        tangible->setDamageTaken(damageMax - damageCurrent);

        if (damageMax > 0 && oldDamageMax > 0 && chassisSlot == ShipChassisSlotType::SCST_engine)
        {
            const float currentLevel = static_cast<float>(r(1.0 - r(static_cast<double>(damageCurrent) / static_cast<double>(damageMax))));
            const float oldLevel = static_cast<float>(r(1.0 - r(static_cast<double>(oldDamageCurrent) / static_cast<double>(oldDamageMax))));
            m_ship->getShipObjectEffects().updateComponentState(tangible, ShipChassisSlotType::SCST_engine, oldLevel, currentLevel);
        }
    }
}

// the first object attached for the weapon, when the attachment table names a hardpoint of the object it hangs from (the hardpoint
// transform is returned in hardpointTransform_o2p)
Object *ShipObjectAttachments::getFirstAttachedObjectForWeapon(int weaponIndex, Transform &hardpointTransform_o2p)
{
    const int chassisSlot = weaponIndex + ShipChassisSlotType::SCST_weapon_first;
    WatcherVectorMap::iterator const it = m_componentAttachments->find(chassisSlot);
    if (it != m_componentAttachments->end() && !it->second.empty())
    {
        Object *const turret = it->second.front().getPointer();
        if (turret)
        {
            const uint32_t componentCrc = m_ship->getComponentCrc(chassisSlot);
            const ShipComponentAttachmentManager::TemplateHardpointPairVector &thpv =
                ShipComponentAttachmentManager::getAttachmentsForShip(m_ship->getChassisType(), componentCrc, chassisSlot);
            if (!thpv.empty())
            {
                Object *const attachedTo = turret->getAttachedTo();
                Appearance *const appearance = attachedTo ? attachedTo->getAppearance() : 0;
                if (appearance && appearance->findHardpoint(thpv.front().second, hardpointTransform_o2p))
                    return turret;
            }
        }
    }
    return 0;
}

const Object *ShipObjectAttachments::getFirstAttachedObjectForWeapon(int weaponIndex, Transform &hardpointTransform_o2p) const
{
    return const_cast<ShipObjectAttachments *>(this)->getFirstAttachedObjectForWeapon(weaponIndex, hardpointTransform_o2p);
}

// the position of the first attached object of the component, else (capital ships) of its first extra hardpoint
bool ShipObjectAttachments::getFirstComponentPosition_w(int chassisSlot, Vector &componentPosition_w) const
{
    WatcherVectorMap::const_iterator const it = m_componentAttachments->find(chassisSlot);
    if (it != m_componentAttachments->end() && !it->second.empty())
    {
        Object *const component = it->second.front().getPointer();
        if (component)
        {
            const Transform &t = component->getTransform_o2w();
            componentPosition_w = Vector(t.getMatrix()[0][3], t.getMatrix()[1][3], t.getMatrix()[2][3]);
            return true;
        }
    }

    if (m_ship->isCapitalShip())
    {
        const ShipComponentAttachmentManager::HardpointVector &extra =
            ShipComponentAttachmentManager::getExtraHardpointsForComponent(m_ship->getChassisType(), m_ship->getComponentCrc(chassisSlot), chassisSlot);
        if (!extra.empty())
        {
            Transform hardpointTransform;
            Appearance *const appearance = m_ship->getAppearance();
            if (appearance && appearance->findHardpoint(extra.front(), hardpointTransform))
            {
                componentPosition_w = rotateTranslateL2P_6eaa00(m_ship->getTransform_o2w(), hardpointTransform.getPosition_p());
                return true;
            }
        }
    }
    return false;
}

// the same in the object space of the ship (the o2p transform of the ship is used: the ship's parent space equals the world for a ship)
bool ShipObjectAttachments::getFirstComponentPosition_o(int chassisSlot, Vector &componentPosition_o) const
{
    if (!getFirstComponentPosition_w(chassisSlot, componentPosition_o))
        return false;
    const Transform::matrix_t &m = m_ship->getTransform_o2p().getMatrix();
    // the three differences stay on the x87 stack (rounded by the precision control, never stored); every column is
    // ((dz * m2c + dy * m1c) + dx * m0c), stored to a float
    const double dx = r(static_cast<double>(componentPosition_o.x) - static_cast<double>(m[0][3]));
    const double dy = r(static_cast<double>(componentPosition_o.y) - static_cast<double>(m[1][3]));
    const double dz = r(static_cast<double>(componentPosition_o.z) - static_cast<double>(m[2][3]));
    const float x = static_cast<float>(r(r(r(dz * m[2][0]) + r(dy * m[1][0])) + r(dx * m[0][0])));
    const float y = static_cast<float>(r(r(r(dz * m[2][1]) + r(dy * m[1][1])) + r(dx * m[0][1])));
    const float z = static_cast<float>(r(r(r(dz * m[2][2]) + r(dy * m[1][2])) + r(dx * m[0][2])));
    componentPosition_o = Vector(x, y, z);
    return true;
}

// (re)creates the attachment objects of a component slot from the attachment table of the chassis / component / slot
void ShipObjectAttachments::updateComponentAttachment(int chassisSlot)
{
    if (ShipChassisSlotType::isWeaponIndex(chassisSlot))   // sic: the original tests the slot, not the weapon index
        m_averageProjectileDataDirty = true;

    CustomizationData *const rootCustomizationData = fetchCustomizationData(*m_ship);
    const ShipComponentAttachmentManager::TemplateHardpointPairVector &thpv =
        ShipComponentAttachmentManager::getAttachmentsForShip(m_ship->getChassisType(), m_ship->getComponentCrc(chassisSlot), chassisSlot);

    bool needPlayerShipTurretController = false;
    if (11 < chassisSlot && chassisSlot < ShipObject::cms_numChassisSlots)
        needPlayerShipTurretController = m_ship->isWeaponPlayerControlled(chassisSlot - ShipChassisSlotType::SCST_weapon_first);

    if (thpv.empty())
    {
        m_ship->getShipObjectEffects().resetEngineEffects(m_ship, chassisSlot);
    }
    else
    {
        // destroyed component particles of the slot are killed (the slot was rebuilt)
        WatcherVectorMap::iterator const particles = m_componentDestroyedParticles->find(chassisSlot);
        if (particles != m_componentDestroyedParticles->end())
        {
            for (WatcherVector::iterator wi = particles->second.begin(); wi != particles->second.end(); ++wi)
                if (wi->getPointer())
                    wi->getPointer()->kill();
            m_componentDestroyedParticles->erase(particles);
        }

        for (ShipComponentAttachmentManager::TemplateHardpointPairVector::const_iterator ti = thpv.begin(); ti != thpv.end(); ++ti)
        {
            const uint32_t objectTemplateCrc = ti->first;
            const PersistentCrcString &hardpointName = ti->second;
            if (objectTemplateCrc == 0)
                continue;

            const ObjectTemplate *const objectTemplate = ObjectTemplateList::fetch(objectTemplateCrc);
            if (!objectTemplate)
            {
                Warning("ShipObject failed to resolve object template crc [%u]", objectTemplateCrc);
                continue;
            }

            static std::vector<Object *> objects;
            objects.clear();
            if (!hardpointName.isEmpty())
                findObjectsWithHardpoint(hardpointName, *m_ship, objects);
            else
                objects.push_back(m_ship);

            Vector previousHardpointLocation_w(0.0f, 0.0f, 0.0f);
            bool previousHardpointLocationValid = false;

            for (std::vector<Object *>::const_iterator oi = objects.begin(); oi != objects.end(); ++oi)
            {
                Object *const object = *oi;
                if (!object || object->getKill())
                    continue;

                // ignore hardpoints of the same name that work out to the same world location
                Appearance *const objectAppearance = object->getAppearance();
                if (objectAppearance)
                {
                    Transform hardpointTransform_o;
                    if (objectAppearance->findHardpoint(hardpointName, hardpointTransform_o))
                    {
                        const Vector hardpointLocation_w = rotateTranslateL2P_53dda0(object->getTransform_o2w(), hardpointTransform_o.getPosition_p());
                        if (previousHardpointLocationValid && hardpointLocation_w == previousHardpointLocation_w)
                            continue;
                        previousHardpointLocation_w = hardpointLocation_w;
                        previousHardpointLocationValid = true;
                    }
                }

                Object *const created = objectTemplate->createObject();   // vtable slot 6
                if (!created)
                    continue;
                ClientObject *const child = created->asClientObject();
                if (!child || !child->asTangibleObject())
                {
                    // the original asks the created object itself for its TangibleObject (vtable +0x70) and deletes it when it has none
                    Warning("ShipObject attachment [%s] is non-tangible", objectTemplate->getName());
                    delete created;
                    continue;
                }

                child->setNetworkId(ClientObject::getNextFakeNetworkId());   // a client only effect gets a unique id

                if (needPlayerShipTurretController)
                {
                    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
                    if (h.createPlayerShipTurretController)
                        child->setController(h.createPlayerShipTurretController(*child));   // PlayerShipTurretController ctor (operator new 0x1c)
                    else
                        ShipObjectExternals::unimplemented("PlayerShipTurretController: the turret of a gunner station keeps its default controller");
                    needPlayerShipTurretController = false;
                }

                child->endBaselines();
                if (ShipObjectExternals::hooks().addRenderWorldNotifications)
                    ShipObjectExternals::hooks().addRenderWorldNotifications(*child);
                else
                    ShipObjectExternals::unimplemented("RenderWorld::addObjectNotifications for a ship attachment");
                object->addChildObject_o(child);

                // glows are applied after the object is a child, some glows attach to hardpoints of the parents
                if (ShipObjectExternals::hooks().hasClientDataFile && ShipObjectExternals::hooks().hasClientDataFile(*child))
                {
                    if (ShipObjectExternals::hooks().clientDataFileApplyGlows)
                        ShipObjectExternals::hooks().clientDataFileApplyGlows(*child->asTangibleObject(), true);
                    else
                        ShipObjectExternals::unimplemented("ClientDataFile::applyGlows");
                }

                Appearance *const parentAppearance = object->getAppearance();
                if (parentAppearance)
                {
                    Transform t;
                    if (parentAppearance->findHardpoint(hardpointName, t))
                        child->setTransform_o2p(t);
                }

                if (rootCustomizationData)
                {
                    TangibleObject *const tangible = child->asTangibleObject();
                    CustomizationData *const childCustomizationData = tangible ? fetchCustomizationData(*tangible) : 0;
                    if (childCustomizationData)
                    {
                        // a link from the child's /shared_owner directory to the owner's /shared_owner customization variable directory
                        childCustomizationData->mountRemoteCustomizationData(*rootCustomizationData, "/shared_owner/", "/shared_owner");
                        childCustomizationData->release();
                    }
                }

                (*m_componentAttachments)[chassisSlot].push_back(ObjectWatcher(child));
                m_ship->getShipObjectEffects().resetEngineEffects(child, chassisSlot);
            }

            objectTemplate->releaseReference();
        }
    }

    if (rootCustomizationData)
        rootCustomizationData->release();

    m_ship->getShipObjectEffects().resetContrails();
    m_ship->getShipObjectEffects().updateGlowLists();
}

// kills the attachment objects of a slot (unmounting their customization data) and the engine / booster effects that depended on them
void ShipObjectAttachments::removeComponentAttachments(int chassisSlot)
{
    WatcherVectorMap::iterator const it = m_componentAttachments->find(chassisSlot);
    if (it != m_componentAttachments->end())
    {
        for (WatcherVector::iterator wi = it->second.begin(); wi != it->second.end(); ++wi)
        {
            Object *const object = wi->getPointer();
            if (object && object->getParent())   // (state bit 4 of Object +0xc and the attached-to pointer at +0x34)
            {
                TangibleObject *const tangible = asTangible(object);
                CustomizationData *const customizationData = tangible ? fetchCustomizationData(*tangible) : 0;
                if (customizationData)
                {
                    customizationData->dismountRemoteCustomizationData("/shared_owner");
                    customizationData->release();
                }
                object->kill();
            }
        }
        m_componentAttachments->erase(it);
        if (ShipChassisSlotType::getComponentTypeForSlot(static_cast<ShipChassisSlotType::Type>(chassisSlot)) == ShipComponentType::SCT_engine)
            m_ship->getShipObjectEffects().removeThrusterEffects();
    }
    if (ShipChassisSlotType::getComponentTypeForSlot(static_cast<ShipChassisSlotType::Type>(chassisSlot)) == ShipComponentType::SCT_booster)
        m_ship->getShipObjectEffects().removeBoosterEffect();
    if (ShipChassisSlotType::getComponentTypeForSlot(static_cast<ShipChassisSlotType::Type>(chassisSlot)) == ShipComponentType::SCT_engine)
        m_ship->clearCondition(TangibleObject::C_onOff);
}

bool ShipObjectAttachments::findAttachmentHardpoints_o(int chassisSlot, const std::string &hardpointPrefix, const Transform &parentTransform_w, TransformList &transformList) const
{
    if (chassisSlot < 0)
    {
        findHardpoints_o(*m_ship, hardpointPrefix, parentTransform_w, transformList);
        return true;
    }
    if (!m_ship->isSlotInstalled(chassisSlot))
        return false;
    WatcherVectorMap::const_iterator const it = m_componentAttachments->find(chassisSlot);
    if (it != m_componentAttachments->end())
    {
        for (WatcherVector::const_iterator wi = it->second.begin(); wi != it->second.end(); ++wi)
            if (wi->getPointer())
                findHardpoints_o(*wi->getPointer(), hardpointPrefix, parentTransform_w, transformList);
    }
    return true;
}

// the attached objects of a destroyed component are split into debris and the effects of the slot released
void ShipObjectAttachments::handleComponentDestruction(int chassisSlot, float severity)
{
    WatcherVectorMap::iterator const it = m_componentAttachments->find(chassisSlot);
    if (it != m_componentAttachments->end())
    {
        for (WatcherVector::iterator wi = it->second.begin(); wi != it->second.end(); ++wi)
        {
            Object *const attached = wi->getPointer();
            if (!attached)
                continue;
            m_ship->splitShipComponent(*attached, 2, severity, 0);
            ClientObject *const client = attached->asClientObject();
            if (client && ShipObjectExternals::hooks().hasClientDataFile && ShipObjectExternals::hooks().hasClientDataFile(*client))
            {
                if (ShipObjectExternals::hooks().clientDataFilePlayDestructionEffect)
                    ShipObjectExternals::hooks().clientDataFilePlayDestructionEffect(*client);
                else
                    ShipObjectExternals::unimplemented("ClientDataFile::playDestructionEffect");
            }
        }
    }
    m_ship->getShipObjectEffects().releaseEffectsForSlot(chassisSlot);
}

// the mean muzzle position (ship space) and range of the ship's fixed guns
void ShipObjectAttachments::recalculateAverageProjectileData() const
{
    m_averageProjectileDataDirty = false;
    m_averageProjectileMuzzlePosition_p = Vector(0.0f, 0.0f, 0.0f);
    m_averageProjectileRange = 0.0f;
    if (!m_ship)
        return;

    int positionCount = 0;
    int rangeCount = 0;
    TransformList transforms;
    for (int weaponIndex = 0; weaponIndex < ShipChassisSlotType::SCST_num_explicit_types; ++weaponIndex)   // the 20 weapon slots 12 .. 31
    {
        const int slot = ShipChassisSlotType::SCST_weapon_first + weaponIndex;
        if (m_ship->getComponentCrc(slot) == 0)
            continue;
        if (ShipTurretManager::isTurret(m_ship->getChassisType(), weaponIndex))
            continue;
        if (ShipComponentWeaponManager::isCountermeasure(m_ship->getComponentCrc(slot)))
            continue;
        if (ShipComponentWeaponManager::isMissile(m_ship->getComponentCrc(slot)))
            continue;
        if (!m_ship->isComponentFunctional(slot))
            continue;

        const float weaponRange = m_ship->getWeaponRange(weaponIndex);
        if (0.0f < weaponRange)
        {
            m_averageProjectileRange = rangeCount ? static_cast<float>(r(static_cast<double>(weaponRange) + static_cast<double>(m_averageProjectileRange))) : weaponRange;
            ++rangeCount;
        }

        transforms.clear();
        if (findAttachmentHardpoints_o(slot, s_muzzleHardpointName, m_ship->getTransform_o2w(), transforms) ||
            findAttachmentHardpoints_o(-1, s_muzzleHardpointName, m_ship->getTransform_o2w(), transforms))
        {
            for (TransformList::const_iterator ti = transforms.begin(); ti != transforms.end(); ++ti)
            {
                const Vector position = ti->getPosition_p();
                m_averageProjectileMuzzlePosition_p.x = position.x + m_averageProjectileMuzzlePosition_p.x;
                m_averageProjectileMuzzlePosition_p.y = position.y + m_averageProjectileMuzzlePosition_p.y;
                m_averageProjectileMuzzlePosition_p.z = position.z + m_averageProjectileMuzzlePosition_p.z;
                ++positionCount;
            }
        }
    }

    if (1 < positionCount)
    {
        // fild count; fdivr 1.0 -- the reciprocal stays in the register for the three products
        const double scale = r(1.0 / static_cast<double>(positionCount));
        m_averageProjectileMuzzlePosition_p.x = static_cast<float>(r(scale * static_cast<double>(m_averageProjectileMuzzlePosition_p.x)));
        m_averageProjectileMuzzlePosition_p.y = static_cast<float>(r(scale * static_cast<double>(m_averageProjectileMuzzlePosition_p.y)));
        m_averageProjectileMuzzlePosition_p.z = static_cast<float>(r(scale * static_cast<double>(m_averageProjectileMuzzlePosition_p.z)));
    }
    if (1 < rangeCount)
        m_averageProjectileRange = static_cast<float>(r(static_cast<double>(m_averageProjectileRange) / static_cast<double>(rangeCount)));
}

const Vector &ShipObjectAttachments::getAverageProjectileMuzzlePosition_p() const
{
    if (m_averageProjectileDataDirty)
        recalculateAverageProjectileData();
    return m_averageProjectileMuzzlePosition_p;
}

float ShipObjectAttachments::getAverageProjectileRange() const
{
    if (m_averageProjectileDataDirty)
        recalculateAverageProjectileData();
    return m_averageProjectileRange;
}
