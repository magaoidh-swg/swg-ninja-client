// MissileManager.cpp -- see MissileManager.h.
#include "MissileManager.h"

#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ClientObject.h"
#include "CrcStrings.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "GameMusicManager.h"
#include "NetworkIdManager.h"
#include "Random.h"
#include "ShipChassisSlotType.h"
#include "ShipObject.h"
#include "ShipObjectAttachments.h"
#include "SpaceManagersExternals.h"
#include "TangibleObject.h"
#include "UtilityDiag.h"
#include "X87Precision.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace
{
    const char *const cs_missileHardpointName = "missile";        // static std::string
    const char *const cs_missileTable = "datatables/space/missiles.iff";
    const char *const cs_countermeasureTable = "datatables/space/countermeasures.iff";
    const float cs_defaultTargetAcquisitionTime = 2.0f;           // record +0x1c, 0x40000000
    const float cs_defaultTargetAcquisitionAngle = 10.0f;         // record +0x20, 0x41200000
    const std::size_t cs_maxCountermeasures = 50;
    const float cs_randomScale = 4.656612873077393e-10f;

    // 2 * (float)PI
    float piTimes2() { return 2.0f * 3.14159274101257324f; }

    struct MissileTypeDataRecord   // 0x68 bytes
    {
        int m_typeId;                                     // +0
        const AppearanceTemplate *m_missileAppearance;    // +4
        const AppearanceTemplate *m_trailAppearance;      // +8
        const ClientEffectTemplate *m_fireEffect;         // +0xc
        const ClientEffectTemplate *m_hitEffect;          // +0x10
        const ClientEffectTemplate *m_countermeasureEffect;   // +0x14
        float m_speed;                                    // +0x18
        float m_targetAcquisitionSeconds;                 // +0x1c
        float m_targetAcquisitionAngle;                   // +0x20
        float m_time;                                     // +0x24
        std::string m_missileAppearanceName;              // +0x28
        std::string m_trailAppearanceName;                // +0x34
        std::string m_fireEffectName;                     // +0x40
        std::string m_hitEffectName;                      // +0x4c
        std::string m_countermeasureEffectName;           // +0x58
        bool m_preloaded;                                 // +0x64

        MissileTypeDataRecord()
        : m_typeId(0), m_missileAppearance(0), m_trailAppearance(0), m_fireEffect(0), m_hitEffect(0), m_countermeasureEffect(0), m_speed(0.0f),
          m_targetAcquisitionSeconds(cs_defaultTargetAcquisitionTime), m_targetAcquisitionAngle(cs_defaultTargetAcquisitionAngle), m_time(0.0f), m_preloaded(false)
        {
        }

        void preloadResources()
        {
            if (m_preloaded)
                return;
            m_preloaded = true;
            if (!m_missileAppearanceName.empty())
                m_missileAppearance = AppearanceTemplateList::fetch(m_missileAppearanceName.c_str());
            if (!m_trailAppearanceName.empty())
                m_trailAppearance = AppearanceTemplateList::fetch(m_trailAppearanceName.c_str());
            if (!m_fireEffectName.empty())
                m_fireEffect = ClientEffectTemplateList::fetch(CrcLowerString(m_fireEffectName.c_str()));
            if (!m_hitEffectName.empty())
                m_hitEffect = ClientEffectTemplateList::fetch(CrcLowerString(m_hitEffectName.c_str()));
            if (!m_countermeasureEffectName.empty())
                m_countermeasureEffect = ClientEffectTemplateList::fetch(CrcLowerString(m_countermeasureEffectName.c_str()));
        }

        void releaseResources()
        {
            if (m_missileAppearance) AppearanceTemplateList::release(m_missileAppearance);
            if (m_trailAppearance) AppearanceTemplateList::release(m_trailAppearance);
            if (m_fireEffect) m_fireEffect->release();
            if (m_hitEffect) m_hitEffect->release();
            if (m_countermeasureEffect) m_countermeasureEffect->release();
            m_missileAppearance = 0;
            m_trailAppearance = 0;
            m_fireEffect = 0;
            m_hitEffect = 0;
            m_countermeasureEffect = 0;
        }
    };

    struct CountermeasureTypeDataRecord   // 0x30 bytes
    {
        int m_typeId;                                  // +0
        const AppearanceTemplate *m_appearance;        // +4
        std::string m_appearanceName;                  // +8
        int m_minNumber;                               // +0x14
        int m_maxNumber;                               // +0x18
        float m_minSpeed;                              // +0x1c
        float m_maxSpeed;                              // +0x20
        float m_maxScatterAngle;                       // +0x24
        bool m_preloaded;                              // +0x28

        CountermeasureTypeDataRecord()
        : m_typeId(0), m_appearance(0), m_minNumber(0), m_maxNumber(0), m_minSpeed(0.0f), m_maxSpeed(0.0f), m_maxScatterAngle(0.0f), m_preloaded(false)
        {
        }

        void preloadResources()
        {
            if (m_preloaded)
                return;
            m_preloaded = true;
            if (!m_appearanceName.empty())
                m_appearance = AppearanceTemplateList::fetch(m_appearanceName.c_str());
        }

        void releaseResources()
        {
            if (m_appearance)
                AppearanceTemplateList::release(m_appearance);
            m_appearance = 0;
        }
    };

    typedef std::map<int, Missile *> MissilesType;
    typedef std::map<int, MissileTypeDataRecord> MissileTypeDataType;
    typedef std::vector<Countermeasure *> CountermeasuresType;
    typedef std::map<int, CountermeasureTypeDataRecord> CountermeasureTypeDataType;

    bool s_installed = false;
    MissilesType *s_missiles = 0;
    MissileTypeDataType *s_missileTypeData = 0;
    CountermeasuresType *s_countermeasures = 0;
    CountermeasureTypeDataType *s_countermeasureTypeData = 0;
}

void MissileManager::install()
{
    s_missiles = new MissilesType;
    s_missileTypeData = new MissileTypeDataType;
    s_countermeasures = new CountermeasuresType;
    s_countermeasureTypeData = new CountermeasureTypeDataType;
    s_installed = true;
    ExitChain::add(&MissileManager::remove, "MissileManager::remove");

    {
        const DataTable *const missileDataTable = DataTableManager::getTable(cs_missileTable, true);
        if (!missileDataTable)
            UtilityDiag::fatal("Missile data table could not be opened.");

        const int numRows = missileDataTable->getNumRows();
        for (int row = 0; row < numRows; ++row)
        {
            MissileTypeDataRecord data;
            data.m_typeId = missileDataTable->getIntValue(std::string("missile_type_id"), row);
            data.m_speed = missileDataTable->getFloatValue(std::string("client_speed"), row);
            data.m_targetAcquisitionSeconds = missileDataTable->getFloatValue(std::string("target_acquisition_seconds"), row);
            data.m_targetAcquisitionAngle = missileDataTable->getFloatValue(std::string("target_acquisition_angle"), row);
            data.m_time = missileDataTable->getFloatValue(std::string("max_time"), row);
            data.m_missileAppearanceName = missileDataTable->getStringValue(std::string("appearance"), row);
            data.m_trailAppearanceName = missileDataTable->getStringValue(std::string("trail_appearance"), row);
            data.m_fireEffectName = missileDataTable->getStringValue(std::string("fire_effect"), row);
            data.m_hitEffectName = missileDataTable->getStringValue(std::string("hit_effect"), row);
            data.m_countermeasureEffectName = missileDataTable->getStringValue(std::string("countermeasure_effect"), row);

            (*s_missileTypeData)[data.m_typeId] = data;   // a later row of the same type replaces the earlier one
        }
        DataTableManager::close(cs_missileTable);
    }

    {
        const DataTable *const countermeasureDataTable = DataTableManager::getTable(cs_countermeasureTable, true);
        if (!countermeasureDataTable)
            UtilityDiag::fatal("MissileManager::install: the countermeasure data table could not be opened.");   // the original dereferences NULL here

        const X87::Rounder r;
        const int numRows = countermeasureDataTable->getNumRows();
        for (int row = 0; row < numRows; ++row)
        {
            CountermeasureTypeDataRecord data;
            data.m_typeId = countermeasureDataTable->getIntValue(std::string("countermeasure_type_id"), row);
            data.m_appearanceName = countermeasureDataTable->getStringValue(std::string("appearance"), row);
            data.m_minNumber = countermeasureDataTable->getIntValue(std::string("min_number"), row);
            data.m_maxNumber = countermeasureDataTable->getIntValue(std::string("max_number"), row);
            data.m_minSpeed = countermeasureDataTable->getFloatValue(std::string("min_speed"), row);
            data.m_maxSpeed = countermeasureDataTable->getFloatValue(std::string("max_speed"), row);
            // fld PI_TIMES_2; fmul 0.0027777778f; <getFloatValue>; fmulp; fstp: both products stay in x87 registers
            const double degrees = static_cast<double>(countermeasureDataTable->getFloatValue(std::string("scatter_angle_degrees"), row));
            data.m_maxScatterAngle = static_cast<float>(r(r(static_cast<double>(piTimes2()) * static_cast<double>(0.0027777778f)) * degrees));
            s_countermeasureTypeData->insert(std::make_pair(data.m_typeId, data));   // std::map::insert: the first row of a type wins
        }
        DataTableManager::close(cs_countermeasureTable);
    }
}

void MissileManager::installEmptyForTest()
{
    s_missiles = new MissilesType;
    s_missileTypeData = new MissileTypeDataType;
    s_countermeasures = new CountermeasuresType;
    s_countermeasureTypeData = new CountermeasureTypeDataType;
    s_installed = true;
}

void MissileManager::setMissileTypeForTest(int typeId, float speed, float acquisitionSeconds, float acquisitionAngle, float time)
{
    MissileTypeDataRecord data;
    data.m_typeId = typeId;
    data.m_speed = speed;
    data.m_targetAcquisitionSeconds = acquisitionSeconds;
    data.m_targetAcquisitionAngle = acquisitionAngle;
    data.m_time = time;
    (*s_missileTypeData)[typeId] = data;
}

void MissileManager::remove()
{
    if (s_missiles)
    {
        delete s_missiles;   // the missile objects are owned by the world
        s_missiles = 0;
    }
    if (s_missileTypeData)
    {
        for (MissileTypeDataType::iterator it = s_missileTypeData->begin(); it != s_missileTypeData->end(); ++it)
            it->second.releaseResources();
    }
    if (s_countermeasureTypeData)
    {
        for (CountermeasureTypeDataType::iterator it = s_countermeasureTypeData->begin(); it != s_countermeasureTypeData->end(); ++it)
            it->second.releaseResources();
    }
    delete s_missileTypeData;
    s_missileTypeData = 0;
    delete s_countermeasures;
    s_countermeasures = 0;
    delete s_countermeasureTypeData;
    s_countermeasureTypeData = 0;
    s_installed = false;
}

bool MissileManager::isInstalled() { return s_installed; }
int MissileManager::getMissileTypeCount() { return s_missileTypeData ? static_cast<int>(s_missileTypeData->size()) : 0; }
int MissileManager::getCountermeasureTypeCount() { return s_countermeasureTypeData ? static_cast<int>(s_countermeasureTypeData->size()) : 0; }
std::size_t MissileManager::getCountermeasureCount() { return s_countermeasures ? s_countermeasures->size() : 0; }

bool MissileManager::getMissileTypeData(int typeId, float &speed, float &acquisitionSeconds, float &acquisitionAngle, float &time, std::string names[5])
{
    if (!s_missileTypeData)
        return false;
    MissileTypeDataType::const_iterator it = s_missileTypeData->find(typeId);
    if (it == s_missileTypeData->end())
        return false;
    const MissileTypeDataRecord &d = it->second;
    speed = d.m_speed;
    acquisitionSeconds = d.m_targetAcquisitionSeconds;
    acquisitionAngle = d.m_targetAcquisitionAngle;
    time = d.m_time;
    names[0] = d.m_missileAppearanceName;
    names[1] = d.m_trailAppearanceName;
    names[2] = d.m_fireEffectName;
    names[3] = d.m_hitEffectName;
    names[4] = d.m_countermeasureEffectName;
    return true;
}

bool MissileManager::getCountermeasureTypeData(int typeId, std::string &appearanceName, int &minNumber, int &maxNumber, float &minSpeed, float &maxSpeed, float &maxScatterAngle)
{
    if (!s_countermeasureTypeData)
        return false;
    CountermeasureTypeDataType::const_iterator it = s_countermeasureTypeData->find(typeId);
    if (it == s_countermeasureTypeData->end())
        return false;
    const CountermeasureTypeDataRecord &d = it->second;
    appearanceName = d.m_appearanceName;
    minNumber = d.m_minNumber;
    maxNumber = d.m_maxNumber;
    minSpeed = d.m_minSpeed;
    maxSpeed = d.m_maxSpeed;
    maxScatterAngle = d.m_maxScatterAngle;
    return true;
}

void MissileManager::addMissile(int missileId, const NetworkId &source, const NetworkId &target, const Vector &sourceLocation, const Vector &targetLocation,
                                int impactTime, int missileTypeId, int weaponIndex, int targetComponent)
{
    Object *const targetObject = NetworkIdManager::getObjectById(target);
    ClientObject *const targetClient = targetObject ? targetObject->asClientObject() : 0;
    TangibleObject *const targetTangibleObject = targetClient ? targetClient->asTangibleObject() : 0;
    Object *const sourceObject = NetworkIdManager::getObjectById(source);
    ClientObject *const sourceClient = sourceObject ? sourceObject->asClientObject() : 0;
    ShipObject *const sourceShipObject = sourceClient ? sourceClient->asShipObject() : 0;

    Transform clientSourceLocation;   // identity
    clientSourceLocation.setPosition_p(sourceLocation);
    bool foundLauncher = false;

    if (sourceObject)
    {
        if (sourceShipObject)
        {
            // use the client's idea of where the source object is, if the object can be found
            ShipObjectAttachments::TransformList transformList;
            const int chassisSlot = static_cast<int>(ShipChassisSlotType::SCST_weapon_first) + weaponIndex;
            if (!sourceShipObject->getShipObjectAttachments().findAttachmentHardpoints_o(chassisSlot, std::string(cs_missileHardpointName), Transform::identity, transformList))
                UtilityDiag::warning("MissileManager::addMissile tried to create missile for weapon [%d] which doesnt exist", weaponIndex);

            // if no points were returned use all the missile hardpoints of the entire ship
            if (transformList.empty())
                sourceShipObject->getShipObjectAttachments().findAttachmentHardpoints_o(-1, std::string(cs_missileHardpointName), Transform::identity, transformList);

            if (transformList.size() > 1)
            {
                std::size_t launcherIndex = static_cast<std::size_t>(sourceShipObject->getNextMissileLauncher());
                if (launcherIndex >= transformList.size())
                    launcherIndex = 0;
                clientSourceLocation = transformList[launcherIndex];
                sourceShipObject->setNextMissileLauncher(static_cast<int>(launcherIndex + 1));
                foundLauncher = true;
            }
            else if (transformList.size() == 1)
            {
                clientSourceLocation = transformList[0];
                foundLauncher = true;
            }
        }

        if (!foundLauncher)
            clientSourceLocation = sourceObject->getTransform_o2w();
    }

    // the information about this type of missile
    MissileTypeDataType::iterator const i = s_missileTypeData->find(missileTypeId);
    if (i == s_missileTypeData->end())
    {
        UtilityDiag::warning("MissileManager::addMissile:  Received request to add missile with type id %i (launched from object %s), which isn't in the data table.",
                             missileTypeId, source.getValueString().c_str());
        return;
    }
    MissileTypeDataRecord &data = i->second;
    data.preloadResources();

    SpaceManagersExternals::MissileCreateParams params;
    params.missileId = missileId;
    params.missileTypeId = missileTypeId;
    params.targetObject = targetObject;
    params.source = source;
    params.sourceLocation = clientSourceLocation;
    params.targetLocation = targetLocation;
    params.impactTime = impactTime;
    params.speed = data.m_speed;
    params.missileAppearance = data.m_missileAppearance;
    params.trailAppearance = data.m_trailAppearance;
    params.fireEffect = data.m_fireEffect;
    params.hitEffect = data.m_hitEffect;
    params.countermeasureEffect = data.m_countermeasureEffect;
    params.foundLauncher = foundLauncher;
    params.targetComponent = targetComponent;
    Missile *const missile = SpaceManagersExternals::hooks().createMissile(params);
    (*s_missiles)[missileId] = missile;

    // combat music when the player is shot at, or shoots at an enemy
    const ShipObject *const playerShip = ShipObject::getPlayerContainingShip();
    if (static_cast<const TangibleObject *>(playerShip) == targetTangibleObject && sourceShipObject && sourceShipObject->isEnemyFlagSet())
        GameMusicManager::startCombatMusic(sourceShipObject->getNetworkId());
    if (sourceShipObject == playerShip && targetTangibleObject && targetTangibleObject->isEnemyFlagSet())
        GameMusicManager::startCombatMusic(targetTangibleObject->getNetworkId());

    if (missile)
        SpaceManagersExternals::hooks().missileAddNotificationsAndAddToWorld(*missile);
}

void MissileManager::removeMissile(int missileId)
{
    s_missiles->erase(missileId);
}

Missile *MissileManager::getMissile(int missileId)
{
    MissilesType::const_iterator const i = s_missiles->find(missileId);
    return i != s_missiles->end() ? i->second : 0;
}

void MissileManager::addCountermeasure(Countermeasure *countermeasure)
{
    s_countermeasures->push_back(countermeasure);
}

void MissileManager::removeCountermeasure(const Countermeasure *countermeasure)
{
    s_countermeasures->erase(std::remove(s_countermeasures->begin(), s_countermeasures->end(), countermeasure), s_countermeasures->end());
}

void MissileManager::onServerMissileHitTarget(int missileId)
{
    Missile *const missile = getMissile(missileId);
    if (missile)
        SpaceManagersExternals::hooks().missileHitTarget(*missile);
}

void MissileManager::onServerMissileMissedTarget(int missileId)
{
    Missile *const missile = getMissile(missileId);
    if (missile)
        SpaceManagersExternals::hooks().missileMissTarget(*missile);
}

void MissileManager::onServerMissileCountermeasured(int missileId, int countermeasureVisualType)
{
    Missile *const missile = getMissile(missileId);
    if (!missile)
        return;

    Object *const targetShip = SpaceManagersExternals::hooks().missileGetTargetObject(*missile);
    if (targetShip)
    {
        Countermeasure *const newCountermeasure = launchCountermeasure(*targetShip, countermeasureVisualType);
        SpaceManagersExternals::hooks().missileCountermeasured(*missile, newCountermeasure);
    }
    else
        SpaceManagersExternals::hooks().missileCountermeasuredWithoutTarget(*missile);
}

void MissileManager::onServerMissileCountermeasureFailed(const NetworkId &shipId, int countermeasureVisualType)
{
    Object *const sourceObject = NetworkIdManager::getObjectById(shipId);
    if (sourceObject)
        launchCountermeasure(*sourceObject, countermeasureVisualType);
}

Countermeasure *MissileManager::launchCountermeasure(Object &sourceObject, int countermeasureType)
{
    if (cs_maxCountermeasures < s_countermeasures->size())
    {
        Countermeasure *const oldest = (*s_countermeasures)[0];
        if (oldest)
            SpaceManagersExternals::hooks().deleteCountermeasure(oldest);   // its destructor removes it from the vector
    }

    CountermeasureTypeDataType::iterator const typeData = s_countermeasureTypeData->find(countermeasureType);
    if (typeData == s_countermeasureTypeData->end())
        return 0;

    CountermeasureTypeDataRecord &record = typeData->second;
    record.preloadResources();

    const int numberToCreate = Random::random(record.m_minNumber, record.m_maxNumber);
    Countermeasure *newCountermeasure = 0;
    const X87::Rounder r;
    for (int i = numberToCreate; i > 0; --i)
    {
        // speed = ((max - min) * (float)rand) * 2^-31 + min, evaluated in x87 registers and stored as a float
        const double minSpeed = static_cast<double>(record.m_minSpeed);
        const double maxSpeed = static_cast<double>(record.m_maxSpeed);
        const double rawRandom = static_cast<double>(Random::random());
        const float speed = static_cast<float>(r(r(r(rawRandom * r(maxSpeed - minSpeed)) * static_cast<double>(cs_randomScale)) + minSpeed));

        // the countermeasure leaves the back of the source object: direction = -K, position = appearance sphere center + (-K * radius)
        const Transform &o2w = sourceObject.getTransform_o2w();
        const Vector k = o2w.getLocalFrameK_p();
        const Vector direction(k.x * -1.0f, k.y * -1.0f, k.z * -1.0f);
        const float radius = sourceObject.getAppearanceSphereRadius();
        const Vector scaled(direction.x * radius, direction.y * radius, direction.z * radius);
        const Vector center = sourceObject.getAppearanceSphereCenter_w();
        const Vector position(scaled.x + center.x, scaled.y + center.y, scaled.z + center.z);

        newCountermeasure = SpaceManagersExternals::hooks().createCountermeasure(position, direction, record.m_appearance, speed, record.m_maxScatterAngle);
        if (newCountermeasure)
            SpaceManagersExternals::hooks().countermeasureAddToWorld(*newCountermeasure);
    }

    // only the last countermeasure of the group is returned: it is the one missiles home in on
    return newCountermeasure;
}

float MissileManager::getTargetAcquisitionSeconds(int missileTypeId)
{
    MissileTypeDataType::const_iterator const i = s_missileTypeData->find(missileTypeId);
    if (i == s_missileTypeData->end())
    {
        UtilityDiag::warning("MissileManager::getTargetAcquisitionSeconds:  Received request with type id %i, which isn't in the data table.", missileTypeId);
        return cs_defaultTargetAcquisitionTime;
    }
    return i->second.m_targetAcquisitionSeconds;
}

float MissileManager::getTargetAcquisitionAngle(int missileTypeId)
{
    MissileTypeDataType::const_iterator const i = s_missileTypeData->find(missileTypeId);
    if (i == s_missileTypeData->end())
    {
        UtilityDiag::warning("MissileManager::getTargetAcquisitionData:  Received request with type id %i, which isn't in the data table.", missileTypeId);
        return cs_defaultTargetAcquisitionAngle;
    }
    return i->second.m_targetAcquisitionAngle;
}

float MissileManager::getTime(int missileTypeId)
{
    MissileTypeDataType::const_iterator const i = s_missileTypeData->find(missileTypeId);
    if (i == s_missileTypeData->end())
    {
        UtilityDiag::warning("MissileManager::getTime:  Received request with type id %i, which isn't in the data table.", missileTypeId);
        return 0.0f;
    }
    return i->second.m_time;
}

float MissileManager::getRange(int missileTypeId)
{
    MissileTypeDataType::const_iterator const i = s_missileTypeData->find(missileTypeId);
    if (i == s_missileTypeData->end())
    {
        UtilityDiag::warning("MissileManager::getRange:  Received request with type id %i, which isn't in the data table.", missileTypeId);
        return 0.0f;
    }
    // fld [time]; fmul [speed]: returned in st0 and stored as a float by the caller
    const X87::Rounder r;
    return static_cast<float>(r(static_cast<double>(i->second.m_time) * static_cast<double>(i->second.m_speed)));
}

float MissileManager::getSpeed(int missileTypeId)
{
    MissileTypeDataType::const_iterator const i = s_missileTypeData->find(missileTypeId);
    if (i == s_missileTypeData->end())
    {
        UtilityDiag::warning("MissileManager::getSpeed:  Received request with type id %i, which isn't in the data table.", missileTypeId);
        return 0.0f;
    }
    return i->second.m_speed;
}
