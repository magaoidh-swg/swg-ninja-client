// ShipHitEffectsManagerClient.cpp -- see ShipHitEffectsManagerClient.h.
// is the naming hint; the 2005 binary matches it).
#include "ShipHitEffectsManagerClient.h"

#include "Appearance.h"
#include "Audio.h"
#include "AudioObject.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ClientObject.h"
#include "CrcStrings.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "ObjectAudioAdapter.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "ShipChassis.h"
#include "ShipObject.h"
#include "SoundTemplate.h"
#include "SoundTemplateList.h"
#include "SpaceControlExternals.h"
#include "SpaceControlMessages.h"
#include "X87Precision.h"

#include <cmath>
#include <map>

namespace
{
    using namespace ShipHitEffects;

    const ClientEffectTemplate *s_effects[HT_numTypes][HE_numTypes];

    struct SoundGroup
    {
        const SoundTemplate *sounds[HT_numTypes];   // +0x1c .. +0x28 of the map node
        SoundGroup() { sounds[0] = sounds[1] = sounds[2] = sounds[3] = 0; }
    };
    typedef std::map<std::string, SoundGroup> SoundChassisMap;
    SoundChassisMap s_sounds;

    bool s_installed = false;

    double r(double v) { X87::Rounder rounder; return rounder(v); }

    void loadClientEffects()
    {
        for (int i = 0; i < HT_numTypes; ++i)
            for (int j = 0; j < HE_numTypes; ++j)
                s_effects[i][j] = 0;

        const std::string filename = "datatables/space/ship_hit_effects.iff";
        DataTable *const table = DataTableManager::getTable(filename, true);
        if (!table)
        {
            Warning("ShipHitEffectsManagerClient no such datatable [%s]", filename.c_str());
            return;
        }
        const int numRows = table->getNumRows();
        if (numRows != HT_numTypes)
        {
            Warning("ShipHitEffectsManagerClient invalid row count: [%d]", numRows);
        }
        else
        {
            for (int row = 0; row < numRows; ++row)
            {
                for (int type = 0; type < HE_numTypes; ++type)
                {
                    const int column = type + 1;
                    const std::string &cefName = table->getStringValue(column, row);
                    if (cefName.empty())
                    {
                        Warning("ShipHitEffectsManagerClient empty CEF name for row/col [%d,%d]", row, column);
                        continue;
                    }
                    s_effects[row][type] = ClientEffectTemplateList::fetch(CrcLowerString(cefName.c_str()));
                    if (!s_effects[row][type])
                        Warning("ShipHitEffectsManagerClient failed to load CEF [%s] for row/col [%d,%d]", cefName.c_str(), row, column);
                }
            }
        }
        DataTableManager::close(filename);
    }

    void loadSounds()
    {
        const std::string filename = "datatables/space/ship_hit_sounds.iff";
        DataTable *const table = DataTableManager::getTable(filename, true);
        if (!table)
        {
            Warning("ShipHitEffectsManagerClient no such datatable [%s]", filename.c_str());
            return;
        }
        const int numRows = table->getNumRows();
        for (int row = 0; row < numRows; ++row)
        {
            SoundGroup group;
            const std::string &chassisSoundName = table->getStringValue(0, row);
            for (int type = 0; type < HT_numTypes; ++type)
            {
                const int column = type + 1;
                const std::string &soundName = table->getStringValue(column, row);
                if (soundName.empty())
                {
                    Warning("ShipHitEffectsManagerClient empty SND name for row/col [%d,%d]", row, column);
                    continue;
                }
                group.sounds[type] = SoundTemplateList::fetch(soundName.c_str(), 0, 0);
                if (!group.sounds[type])
                    Warning("ShipHitEffectsManagerClient failed to load SND [%s] for row/col [%d,%d]", soundName.c_str(), row, column);
            }
            s_sounds[chassisSoundName] = group;   // an existing row is overwritten (the node values at +0x1c .. +0x28)
        }
        DataTableManager::close(filename);
    }

    void load()
    {
        if (s_installed)
            return;
        loadClientEffects();
        loadSounds();
    }
}

void ShipHitEffectsManagerClient::install()
{
    ExitChain::add(&ShipHitEffectsManagerClient::remove, "ShipHitEffectsManagerClient::remove");
    load();
    s_installed = true;
}

void ShipHitEffectsManagerClient::remove()
{
    for (int i = 0; i < HT_numTypes; ++i)
    {
        for (int j = 0; j < HE_numTypes; ++j)
        {
            if (s_effects[i][j])
            {
                s_effects[i][j]->release();
                s_effects[i][j] = 0;
            }
        }
    }
    for (SoundChassisMap::iterator it = s_sounds.begin(); it != s_sounds.end(); ++it)
    {
        for (int type = 0; type < HT_numTypes; ++type)
        {
            if (it->second.sounds[type])
            {
                SoundTemplateList::release(it->second.sounds[type]);
                it->second.sounds[type] = 0;
            }
        }
    }
    s_sounds.clear();
    s_installed = false;
}

bool ShipHitEffectsManagerClient::isInstalled()
{
    return s_installed;
}

int ShipHitEffectsManagerClient::getIntegrityPartition(float f)
{
    static const float integrityPartitions[3] = { 0.66f, 0.33f, 0.0f };
    for (int i = 0; i < 3; ++i)
    {
        if (f > integrityPartitions[i])
            return i;
    }
    return -1;
}

// a shot along -up through the tangible extent's radius
Vector ShipHitEffectsManagerClient::findPlayPoint_o(Object &object, const Vector &up_o)
{
    const Vector shotDirection(-up_o.x, -up_o.y, -up_o.z);
    const float radius = object.getTangibleExtent().getRadius();
    const float startScale = static_cast<float>(r(static_cast<double>(radius) * -2.0));
    const float endScale = static_cast<float>(r(static_cast<double>(radius) + radius));
    const Vector start_o(static_cast<float>(r(static_cast<double>(startScale) * shotDirection.x)), static_cast<float>(r(static_cast<double>(startScale) * shotDirection.y)),
                         static_cast<float>(r(static_cast<double>(startScale) * shotDirection.z)));
    const Vector end_o(static_cast<float>(r(static_cast<double>(endScale) * shotDirection.x)), static_cast<float>(r(static_cast<double>(endScale) * shotDirection.y)),
                       static_cast<float>(r(static_cast<double>(endScale) * shotDirection.z)));
    if (const Appearance *const appearance = object.getAppearance())
    {
        CollideParameters parameters(0, 0);   // CollideParameters::cms_default (quality 0, type 0)
        CollisionInfo info;
        if (appearance->collide(start_o, end_o, &parameters, &info))   // vtable +0xc
            return info.m_point;
    }
    return Vector::zero;
}

const SoundTemplate *ShipHitEffectsManagerClient::findSoundTemplateForShip(const ShipObject &ship, int hitType)
{
    const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(ship.getChassisType());
    const std::string shipSoundType = chassis ? chassis->getHitSoundGroup() : std::string();
    SoundChassisMap::const_iterator it = s_sounds.find(shipSoundType);
    if (it == s_sounds.end() && !shipSoundType.empty())
        it = s_sounds.find(std::string());
    if (it == s_sounds.end())
        return 0;
    return it->second.sounds[hitType];
}

const ClientEffectTemplate *ShipHitEffectsManagerClient::getEffectTemplate(int hitType, int hitEvent)
{
    return s_effects[hitType][hitEvent];
}

const SoundTemplate *ShipHitEffectsManagerClient::getSoundTemplate(const std::string &group, int hitType)
{
    const SoundChassisMap::const_iterator it = s_sounds.find(group);
    return it == s_sounds.end() ? 0 : it->second.sounds[hitType];
}

int ShipHitEffectsManagerClient::getSoundGroupCount()
{
    return static_cast<int>(s_sounds.size());
}

void ShipHitEffectsManagerClient::handleShipHit(ShipObject &ship, const MessageQueueShipHit &message)
{
    if (message.type < 0 || message.type >= HT_numTypes)
    {
        Warning("ShipHitEffectsManagerClient invalid hit type [%d] for ship [%s]", message.type, ship.getNetworkId().getValueString().c_str());
        return;
    }

    // bogus data from the server
    if (message.integrity > message.previousIntegrity)
        return;

    // which damage range the new integrity is in, and whether the hit crossed a partition
    int hitEvent = getIntegrityPartition(message.integrity);
    if (hitEvent == -1)
    {
        hitEvent = HE_hitEventHeavy;
    }
    else
    {
        const int previousPartition = getIntegrityPartition(message.previousIntegrity);
        if (previousPartition < hitEvent)
            hitEvent += 2;   // hitLight + p + 3 - 1: the event of the partition that was crossed
    }

    // the up vector of the hit in object space (the server sends it in world space)
    Vector up_o = message.up_w;
    if (0.001f <= static_cast<float>(r(r(r(static_cast<double>(up_o.x) * up_o.x) + r(static_cast<double>(up_o.y) * up_o.y)) + r(static_cast<double>(up_o.z) * up_o.z))))
    {
        up_o = ship.getTransform_o2w().rotate_p2l(up_o);
        up_o.normalize();
    }
    else
        up_o = Vector::unitY;

    const Vector playPoint_o = findPlayPoint_o(ship, up_o);

    // shield hits are rate limited by the ship's timers
    bool playEffect = true;
    if (message.type == HT_shield)
    {
        if (hitEvent == HE_hitEventLight || hitEvent == HE_hitEventMedium || hitEvent == HE_hitEventHeavy)
        {
            if (!ship.isTimerShieldEventServerExpired())
                playEffect = false;
            else
            {
                ship.resetTimerShieldEventServer();
                ship.resetTimerShieldHitServer();
            }
        }
        else
        {
            if (!ship.isTimerShieldHitServerExpired())
                playEffect = false;
            else
                ship.resetTimerShieldHitServer();
        }
    }

    if (playEffect)
    {
        if (const ClientEffectTemplate *const effectTemplate = s_effects[message.type][hitEvent])
        {
            Transform transform;
            transform.setPosition_p(playPoint_o);
            const Vector k = Vector::perpendicular(up_o);
            transform.setLocalFrameKJ_p(k, up_o);
            if (ClientEffect *const effect = effectTemplate->createClientEffect(&ship, transform))
            {
                if (message.type == HT_shield)
                {
                    float scale = ship.getTangibleExtent().getRadius();
                    if (scale >= 1.0f)
                        scale = scale > 50.0f ? 50.0f : scale;
                    else
                        scale = 1.0f;
                    effect->setUniformScale(scale);
                }
                else
                {
                    float scale = static_cast<float>(r(static_cast<double>(ship.getTangibleExtent().getRadius()) * 0.05));
                    if (scale >= 1.0f)
                        scale = scale > 20.0f ? 20.0f : scale;
                    else
                        scale = 1.0f;
                    effect->setUniformScale(scale);
                }
                effect->execute();   // vtable +4
                delete effect;       // vtable +0
            }
        }
    }

    // the sound
    if (const SoundTemplate *const soundTemplate = findSoundTemplateForShip(ship, message.type))
    {
        const int gameObjectType = ship.getGameObjectType();
        if (gameObjectType == 0x20000002 || gameObjectType == 0x20000003)   // GOT_ship_capital / GOT_ship_station
        {
            const Transform &t = ship.getTransform_o2w();
            const float (*const m)[4] = t.getMatrix();
            const Vector position_w(
                static_cast<float>(r(r(r(r(static_cast<double>(playPoint_o.x) * m[0][0]) + r(static_cast<double>(playPoint_o.y) * m[0][1])) + r(static_cast<double>(playPoint_o.z) * m[0][2])) + m[0][3])),
                static_cast<float>(r(r(r(r(static_cast<double>(playPoint_o.x) * m[1][0]) + r(static_cast<double>(playPoint_o.y) * m[1][1])) + r(static_cast<double>(playPoint_o.z) * m[1][2])) + m[1][3])),
                static_cast<float>(r(r(r(r(static_cast<double>(playPoint_o.x) * m[2][0]) + r(static_cast<double>(playPoint_o.y) * m[2][1])) + r(static_cast<double>(playPoint_o.z) * m[2][2])) + m[2][3])));
            Audio::playSound(soundTemplate->getName(), position_w, &AudioCell::world());
        }
        else
        {
            Audio::attachSound(soundTemplate->getName(), ObjectAudio::adapterFor(&ship), 0);
        }
    }
}
