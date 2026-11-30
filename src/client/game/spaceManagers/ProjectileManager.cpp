// ProjectileManager.cpp -- see ProjectileManager.h.
#include "ProjectileManager.h"

#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "CrcStrings.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "Game.h"
#include "Iff.h"
#include "IffSource.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentWeaponManager.h"
#include "ShipObject.h"
#include "ShipObjectAttachments.h"
#include "SpaceManagersExternals.h"
#include "UtilityDiag.h"
#include "X87Precision.h"

#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace
{
    const char *const cs_projectileFileName = "datatables/projectile/projectile.iff";
    const char *const cs_muzzleHardpointName = "muzzle";

    struct ProjectileData   // 0xc8 bytes
    {
        enum { NUM_NAMES = 12 };
        int m_index;                                                          // +0
        std::string m_names[NUM_NAMES];   // appearance, fire, hitOther, hitMetal, hitStone, hitAcid, hitIce, hitMolten, hitObsidian, hitShield, hitShieldShell, hitFriendlyFire
        const AppearanceTemplate *m_appearanceTemplate;                       // +0x94
        const ClientEffectTemplate *m_fireClientEffectTemplate;               // +0x98
        const ClientEffectTemplate *m_hitClientEffectTemplates[10];           // +0x9c .. +0xc0 (other, metal, stone, acid, ice, molten, obsidian, shield, shield shell, friendly fire)
        bool m_preloaded;                                                     // +0xc4

        ProjectileData() : m_index(0), m_appearanceTemplate(0), m_fireClientEffectTemplate(0), m_preloaded(false)
        {
            for (int i = 0; i < 10; ++i)
                m_hitClientEffectTemplates[i] = 0;
        }

        ~ProjectileData()
        {
            if (m_appearanceTemplate)
            {
                AppearanceTemplateList::release(m_appearanceTemplate);
                m_appearanceTemplate = 0;
            }
            if (m_fireClientEffectTemplate)
            {
                m_fireClientEffectTemplate->release();
                m_fireClientEffectTemplate = 0;
            }
            for (int i = 0; i < 10; ++i)
            {
                if (m_hitClientEffectTemplates[i])
                {
                    m_hitClientEffectTemplates[i]->release();
                    m_hitClientEffectTemplates[i] = 0;
                }
            }
        }

        void preload()
        {
            if (m_preloaded)
                return;
            m_preloaded = true;

            if (!m_names[0].empty())
                m_appearanceTemplate = AppearanceTemplateList::fetch(m_names[0].c_str());

            static const char *const s_warnings[11] = {
                "ProjectileManager::preload for [%d] failed to load FIRE CEF [%s]",
                "ProjectileManager::preload for [%d] failed to load HIT OTHER CEF [%s]",
                "ProjectileManager::preload for [%d] failed to load HIT METAL CEF [%s]",
                "ProjectileManager::preload for [%d] failed to load HIT STONE CEF [%s]",
                "ProjectileManager::preload for [%d] failed to load HIT ACID CEF [%s]",
                "ProjectileManager::preload for [%d] failed to load HIT ICE CEF [%s]",
                "ProjectileManager::preload for [%d] failed to load HIT MOLTEN CEF [%s]",
                "ProjectileManager::preload for [%d] failed to load HIT OBSIDIAN CEF [%s]",
                "ProjectileManager::preload for [%d] failed to load HIT SHIELD CEF [%s]",
                "ProjectileManager::preload for [%d] failed to load HIT SHIELD SHELL CEF [%s]",
                "ProjectileManager::preload for [%d] failed to load HIT FRIENDLY FIRE CEF [%s]"
            };

            for (int i = 0; i < 11; ++i)
            {
                const std::string &name = m_names[i + 1];
                if (name.empty())
                    continue;
                const ClientEffectTemplate *const effect = ClientEffectTemplateList::fetch(CrcLowerString(name.c_str()));
                if (i == 0)
                    m_fireClientEffectTemplate = effect;
                else
                    m_hitClientEffectTemplates[i - 1] = effect;
                if (!effect)
                    UtilityDiag::warning(s_warnings[i], m_index, name.c_str());
            }
        }
    };

    typedef std::map<int, ProjectileData *> ProjectileDataMap;
    ProjectileDataMap s_projectileDataMap;
    ProjectileData *s_defaultProjectileData = 0;

    ProjectileData *findProjectileData(int projectileIndex)
    {
        ProjectileData *projectileData = s_defaultProjectileData;
        ProjectileDataMap::const_iterator iter = s_projectileDataMap.find(projectileIndex);
        if (iter != s_projectileDataMap.end())
            projectileData = iter->second;
        return projectileData;
    }

    // one projectile at the transform, plus the fire effect attached to the owner
    void createProjectile(ShipObject *ownerShip, int weaponIndex, const ProjectileData *projectileData, const Transform &transform_p, float speed, float expireTime)
    {
        SpaceManagersExternals::ShipProjectileSpec spec;
        spec.appearance = projectileData->m_appearanceTemplate;
        for (int i = 0; i < SpaceManagersExternals::ShipProjectileSpec::NUM_MISS_HIT_EFFECTS; ++i)
            spec.missHitEffects[i] = projectileData->m_hitClientEffectTemplates[i];
        spec.ownerShip = ownerShip;
        spec.weaponIndex = weaponIndex;
        spec.transform_p = transform_p;
        spec.speed = speed;
        spec.expirationTime = expireTime;
        const X87::Rounder r;
        spec.travelDistance = static_cast<float>(r(static_cast<double>(speed) * static_cast<double>(expireTime)));
        SpaceManagersExternals::hooks().createShipProjectile(spec);

        // rather than handing the fire effect to the projectile it is created here so the sound is attached to the owner
        if (projectileData->m_fireClientEffectTemplate && ownerShip)
        {
            const Transform muzzleTransform_o = ownerShip->getTransform_o2w().rotateTranslate_p2l(transform_p);
            ClientEffect *const clientEffect = projectileData->m_fireClientEffectTemplate->createClientEffect(ownerShip, muzzleTransform_o);
            if (clientEffect)
            {
                clientEffect->execute();
                delete clientEffect;
            }
        }
    }

    // the hardpoint position of the Transform list entry
    Vector hardpointPosition(const Transform &t) { return Vector(t.matrix[0][3], t.matrix[1][3], t.matrix[2][3]); }
}

void ProjectileManager::remove()
{
    for (ProjectileDataMap::iterator it = s_projectileDataMap.begin(); it != s_projectileDataMap.end(); ++it)
        delete it->second;
    s_projectileDataMap.clear();
}

int ProjectileManager::getProjectileDataCount() { return static_cast<int>(s_projectileDataMap.size()); }
bool ProjectileManager::hasProjectileData(int projectileIndex) { return s_projectileDataMap.find(projectileIndex) != s_projectileDataMap.end(); }
bool ProjectileManager::isDefaultProjectileDataSet() { return s_defaultProjectileData != 0; }

bool ProjectileManager::getProjectileDataNames(int projectileIndex, std::string names[12], bool &preloaded)
{
    ProjectileDataMap::const_iterator it = s_projectileDataMap.find(projectileIndex);
    if (it == s_projectileDataMap.end())
        return false;
    for (int i = 0; i < 12; ++i)
        names[i] = it->second->m_names[i];
    preloaded = it->second->m_preloaded;
    return true;
}

void ProjectileManager::install()
{
    ExitChain::add(ProjectileManager::remove, "ProjectileManagerNamespace::remove");
    s_projectileDataMap.clear();

    Iff iff;
    if (!IffSource::open(cs_projectileFileName, iff, true))
        return;

    DataTable dataTable;
    dataTable.load(iff);

    const int numberOfRows = dataTable.getNumRows();
    for (int row = 0; row < numberOfRows; ++row)
    {
        const int index = dataTable.getIntValue(0, row);
        if (s_projectileDataMap.find(index) != s_projectileDataMap.end())
            continue;   // a duplicate index keeps the first row

        ProjectileData *const projectileData = new ProjectileData;
        projectileData->m_index = index;
        for (int column = 1; column <= ProjectileData::NUM_NAMES; ++column)
            projectileData->m_names[column - 1] = dataTable.getStringValue(column, row);
        s_projectileDataMap.insert(std::make_pair(index, projectileData));
        // preloading is deferred to the first time a projectile of this type is created
    }

    ProjectileDataMap::const_iterator iter = s_projectileDataMap.find(0);
    if (iter != s_projectileDataMap.end())
        s_defaultProjectileData = iter->second;
}

void ProjectileManager::createClientProjectile(Object *object, int weaponIndex, int projectileIndex, float speed, float expireTime)
{
    if (!object)
        return;

    ProjectileData *const projectileData = findProjectileData(projectileIndex);
    if (!projectileData)
        return;   // the original dereferences NULL when the table has no type 0
    projectileData->preload();

    const Transform &objectTransform_p = object->getTransform_o2p();

    ClientObject *const clientObject = object->asClientObject();
    if (!clientObject)
        return;
    ShipObject *const shipObject = clientObject->asShipObject();
    if (!shipObject)
        return;

    if (shipObject->hasCondition(ShipObject::C_docking))
        return;   // TangibleObject condition 0x10000

    ShipObjectAttachments::TransformList transformList;
    bool isMissile = false;
    bool isCountermeasure = false;

    const int chassisSlot = static_cast<int>(ShipChassisSlotType::SCST_weapon_first) + weaponIndex;
    const uint32_t componentCrc = shipObject->getComponentCrc(chassisSlot);
    if (ShipComponentWeaponManager::isMissile(componentCrc))
        isMissile = true;
    else if (ShipComponentWeaponManager::isCountermeasure(componentCrc))
        isCountermeasure = true;
    else
    {
        shipObject->onLocalProjectileFired(weaponIndex);
        if (!shipObject->getShipObjectAttachments().findAttachmentHardpoints_o(chassisSlot, std::string(cs_muzzleHardpointName), object->getTransform_o2w(), transformList))
            UtilityDiag::warning("ProjectileManager::createClientProjectile tried to create projectile for weapon [%d] which doesnt exist", weaponIndex);

        // if no points were returned use every muzzle of the ship
        if (transformList.empty())
            shipObject->getShipObjectAttachments().findAttachmentHardpoints_o(-1, std::string(cs_muzzleHardpointName), object->getTransform_o2w(), transformList);
    }

    const X87::Rounder r;
    Vector serverShotPosition_p(0.0f, 0.0f, 0.0f);
    if (transformList.empty())
    {
        // at least one transform and the centerpoint of a single projectile that represents all the shots
        transformList.push_back(objectTransform_p);
        serverShotPosition_p = hardpointPosition(objectTransform_p);
    }
    else
    {
        // the hardpoints go to parent space; the server shot is at their average
        for (ShipObjectAttachments::TransformList::iterator it = transformList.begin(); it != transformList.end(); ++it)
        {
            it->multiply(objectTransform_p, *it);
            serverShotPosition_p.x = static_cast<float>(r(static_cast<double>(serverShotPosition_p.x) + static_cast<double>(it->matrix[0][3])));
            serverShotPosition_p.y = static_cast<float>(r(static_cast<double>(serverShotPosition_p.y) + static_cast<double>(it->matrix[1][3])));
            serverShotPosition_p.z = static_cast<float>(r(static_cast<double>(serverShotPosition_p.z) + static_cast<double>(it->matrix[2][3])));
        }
        const double inverseCount = r(1.0 / static_cast<double>(static_cast<unsigned int>(transformList.size())));
        serverShotPosition_p.x = static_cast<float>(r(static_cast<double>(serverShotPosition_p.x) * inverseCount));
        serverShotPosition_p.y = static_cast<float>(r(static_cast<double>(serverShotPosition_p.y) * inverseCount));
        serverShotPosition_p.z = static_cast<float>(r(static_cast<double>(serverShotPosition_p.z) * inverseCount));
    }

    // missiles and countermeasures do not generate projectiles
    if (!isMissile && !isCountermeasure)
    {
        for (ShipObjectAttachments::TransformList::const_iterator it = transformList.begin(); it != transformList.end(); ++it)
            createProjectile(shipObject, weaponIndex, projectileData, *it, speed, expireTime);
    }

    // the message that makes the server create the projectile: from the average muzzle position, at the orientation of the first muzzle
    CreatureObject *const playerCreature = SpaceManagersExternals::hooks().getPlayerCreature();
    if (!playerCreature)
        return;   // the original reads the look-at slot of NULL here
    const int lookAtTargetSlot = playerCreature->getLookAtTargetFlags();
    Transform serverProjectileTransform_p(transformList.front());
    serverProjectileTransform_p.setPosition_p(serverShotPosition_p);
    SpaceManagersExternals::hooks().sendCreateProjectile(weaponIndex, projectileIndex, lookAtTargetSlot, serverProjectileTransform_p,
                                                         SpaceManagersExternals::hooks().getServerSyncStampLong());
}

void ProjectileManager::createServerProjectile(Object *object, int weaponIndex, int projectileIndex, const Transform &transform_p, float speed, float expireTime)
{
    if (!object)
        return;
    ClientObject *const clientObject = object->asClientObject();
    if (!clientObject)
        return;
    ShipObject *const shipObject = clientObject->asShipObject();

    const Transform &objectTransform_p = object->getTransform_o2p();

    ProjectileData *const projectileData = findProjectileData(projectileIndex);
    if (!projectileData)
        return;   // the original dereferences NULL when the table has no type 0
    projectileData->preload();

    const X87::Rounder r;
    auto fl = [&r](double v) { return static_cast<float>(r(v)); };

    // start and end of the shot (parent space).  A turret's transform already contains its hardpoint offset.
    Vector startPosition_p;
    Vector endPosition_p;
    const Vector k = transform_p.getLocalFrameK_p();
    const Vector tp = transform_p.getPosition_p();
    if (shipObject && shipObject->isTurret(weaponIndex))
    {
        startPosition_p = tp;
        const Vector ks(fl(static_cast<double>(k.x) * speed), fl(static_cast<double>(k.y) * speed), fl(static_cast<double>(k.z) * speed));
        const Vector ke(fl(static_cast<double>(ks.x) * expireTime), fl(static_cast<double>(ks.y) * expireTime), fl(static_cast<double>(ks.z) * expireTime));
        endPosition_p = Vector(fl(static_cast<double>(ke.x) + startPosition_p.x), fl(static_cast<double>(ke.y) + startPosition_p.y), fl(static_cast<double>(ke.z) + startPosition_p.z));
    }
    else
    {
        startPosition_p = hardpointPosition(objectTransform_p);
        const Vector ks(fl(static_cast<double>(k.x) * speed), fl(static_cast<double>(k.y) * speed), fl(static_cast<double>(k.z) * speed));
        const Vector ke(fl(static_cast<double>(ks.x) * expireTime), fl(static_cast<double>(ks.y) * expireTime), fl(static_cast<double>(ks.z) * expireTime));
        endPosition_p = Vector(fl(static_cast<double>(ke.x) + tp.x), fl(static_cast<double>(ke.y) + tp.y), fl(static_cast<double>(ke.z) + tp.z));
    }

    // projectile speed = |end - start| / expireTime: magnitudeSquared (z*z + x*x) + y*y in x87 registers, the square root, divided by the expire time
    const Vector delta(fl(static_cast<double>(endPosition_p.x) - startPosition_p.x), fl(static_cast<double>(endPosition_p.y) - startPosition_p.y),
                       fl(static_cast<double>(endPosition_p.z) - startPosition_p.z));
    const double magnitudeSquared = r(r(r(static_cast<double>(delta.z) * delta.z) + r(static_cast<double>(delta.x) * delta.x)) + r(static_cast<double>(delta.y) * delta.y));
    const float projectileSpeed = fl(r(std::sqrt(magnitudeSquared)) / static_cast<double>(expireTime));

    // hardpoints that emit the projectiles
    ShipObjectAttachments::TransformList transformList;
    if (shipObject)
    {
        shipObject->onRemoteProjectileFired(weaponIndex, endPosition_p);
        const int chassisSlot = static_cast<int>(ShipChassisSlotType::SCST_weapon_first) + weaponIndex;
        if (!shipObject->getShipObjectAttachments().findAttachmentHardpoints_o(chassisSlot, std::string(cs_muzzleHardpointName), object->getTransform_o2w(), transformList))
            UtilityDiag::warning("ProjectileManager::createServerProjectile tried to create projectile for weapon [%d] which doesnt exist", weaponIndex);
        if (transformList.empty())
            shipObject->getShipObjectAttachments().findAttachmentHardpoints_o(-1, std::string(cs_muzzleHardpointName), object->getTransform_o2w(), transformList);
    }
    else
    {
        // every "muzzle" hardpoint of the object tree
        ShipObjectAttachments::findHardpoints_o(*object, std::string(cs_muzzleHardpointName), object->getTransform_o2w(), transformList);
    }

    // if the transform list is still empty, just use the centerpoint
    if (transformList.empty())
        transformList.push_back(Transform::identity);

    for (ShipObjectAttachments::TransformList::const_iterator it = transformList.begin(); it != transformList.end(); ++it)
    {
        Transform projectileTransform_p(objectTransform_p);
        projectileTransform_p.move_l(hardpointPosition(*it));

        // the end point in the projectile's frame: dx, dy, dz stay in registers; each row is (m2c * dz + m1c * dy) + m0c * dx
        const double dx = r(static_cast<double>(endPosition_p.x) - projectileTransform_p.matrix[0][3]);
        const double dy = r(static_cast<double>(endPosition_p.y) - projectileTransform_p.matrix[1][3]);
        const double dz = r(static_cast<double>(endPosition_p.z) - projectileTransform_p.matrix[2][3]);
        const Transform::matrix_t &m = projectileTransform_p.matrix;
        const Vector endPosition_o(fl(r(r(r(static_cast<double>(m[2][0]) * dz) + r(static_cast<double>(m[1][0]) * dy)) + r(static_cast<double>(m[0][0]) * dx))),
                                   fl(r(r(r(static_cast<double>(m[2][1]) * dz) + r(static_cast<double>(m[1][1]) * dy)) + r(static_cast<double>(m[0][1]) * dx))),
                                   fl(r(r(r(static_cast<double>(m[2][2]) * dz) + r(static_cast<double>(m[1][2]) * dy)) + r(static_cast<double>(m[0][2]) * dx))));

        projectileTransform_p.yaw_l(endPosition_o.theta());
        // pitch = atan2(-y, sqrt(z*z + x*x)) with the square root taken in an x87 register
        const double xzLength = r(std::sqrt(r(r(static_cast<double>(endPosition_o.z) * endPosition_o.z) + r(static_cast<double>(endPosition_o.x) * endPosition_o.x))));
        projectileTransform_p.pitch_l(static_cast<float>(std::atan2(-static_cast<double>(endPosition_o.y), xzLength)));

        createProjectile(shipObject, weaponIndex, projectileData, projectileTransform_p, projectileSpeed, expireTime);
    }
}
