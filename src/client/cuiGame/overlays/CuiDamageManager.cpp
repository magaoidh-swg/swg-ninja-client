// CuiDamageManager.cpp -- see CuiDamageManager.h.
#include "CuiDamageManager.h"

#include "CreatureObject.h"
#include "GameObjectTypes.h"
#include "TangibleObject.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <cstdio>
#include <vector>

using CuiOverlay::CuiOverlayHost;

namespace
{
    bool s_installed = false;

    // the damage of one frame of one creature, shown after a delay (vtable = Watcher<Object>)
    class DeferredDamage
    {
    public:
        DeferredDamage(CuiOverlay::ObjectHandle object, int64_t id, float deferredTime, const int damage[3]) : m_object(object), m_id(id), m_timeRemaining(deferredTime)
        {
            for (int i = 0; i < 3; ++i)
                m_damage[i] = damage[i];
        }

        // true while the waiting time has not expired; when it expires the damage is shown (unless the creature is gone)
        bool update(float deltaTime)
        {
            X87::Rounder q;
            m_timeRemaining = (q.e(m_timeRemaining) - deltaTime).toFloat();
            if (m_timeRemaining > 0.0f)
                return true;
            const CuiOverlay::ObjectHandle object = CuiOverlayHost::get().findObject(m_id);
            if (!object)
                return false;
            float color[4];
            CuiDamageManager::findHamColor(color, m_damage[0], m_damage[1], m_damage[2]);
            int total = 0;
            for (int i = 0; i < 3; ++i)
                total += m_damage[i];
            CuiDamageManager::displayDamage(object, total, color);
            return false;
        }

    private:
        CuiOverlay::ObjectHandle m_object;
        int64_t m_id;
        float m_timeRemaining;
        int m_damage[3];
    };

    std::vector<DeferredDamage *> *s_damageVector = nullptr;

    // the receivers of install: are the callbacks of the two OwnedTransceivers
    typedef MessageDispatch::Transceiver<CreatureObject &, CreatureObject::Messages::DamageTaken> CreatureDamageTransceiver;
    typedef MessageDispatch::Transceiver<const TangibleObject::Messages::DamageMsg &, TangibleObject::Messages::DamageTaken> TangibleDamageTransceiver;

    class CreatureDamageReceiver : public CreatureDamageTransceiver
    {
    public:
        CreatureDamageReceiver() { listenForAny(); }
        virtual void receiveMessage(CreatureObject &creature)
        {
            const int damage[3] = { creature.getDamageTakenOfFrame(0), creature.getDamageTakenOfFrame(1), creature.getDamageTakenOfFrame(2) };
            CuiDamageManager::onCreatureDamageTaken(static_cast<const Object *>(&creature), damage);
        }
    };

    class TangibleDamageReceiver : public TangibleDamageTransceiver
    {
    public:
        TangibleDamageReceiver() { listenForAny(); }
        virtual void receiveMessage(const TangibleObject::Messages::DamageMsg &message)
        {
            CuiDamageManager::onTangibleDamageTaken(static_cast<const Object *>(message.first), message.second);
        }
    };

    CreatureDamageReceiver *s_creatureReceiver = nullptr;
    TangibleDamageReceiver *s_tangibleReceiver = nullptr;
}

CuiDamageManager::ShipDamageTransceiver &CuiDamageManager::getShipDamageTransceiver()
{
    static ShipDamageTransceiver s_transceiver;
    return s_transceiver;
}

bool CuiDamageManager::isInstalled() { return s_installed; }
size_t CuiDamageManager::getDeferredCount() { return s_damageVector ? s_damageVector->size() : 0; }

void CuiDamageManager::handleShipDamage(const ShipDamageMessage &message)
{
    getShipDamageTransceiver().emitMessage(message);
}

void CuiDamageManager::findHamColor(float argb[4], int health, int action, int mind)
{
    X87::Rounder q;
    int maxValue;
    int maxIndex;
    if (!(health < action || health < mind))
    {
        maxValue = health;
        maxIndex = 0;
        argb[0] = 1.0f; argb[1] = 1.0f; argb[2] = 0.0f; argb[3] = 0.0f;         // VectorArgb::solidRed
    }
    else if (!(action < health || action < mind))
    {
        maxValue = action;
        maxIndex = 1;
        argb[0] = 1.0f; argb[1] = 0.0f; argb[2] = 1.0f; argb[3] = 0.0f;         // solidGreen
    }
    else
    {
        maxValue = mind;
        maxIndex = 2;
        argb[0] = 1.0f; argb[1] = 0.0f; argb[2] = 0.0f; argb[3] = 1.0f;         // solidBlue
    }
    if (maxIndex != 0 && health != 0)
        argb[1] = (q.e(health) / maxValue + argb[1]).toFloat();
    if (maxIndex != 1 && action != 0)
        argb[2] = (q.e(action) / maxValue + argb[2]).toFloat();
    if (maxIndex != 2 && mind != 0)
        argb[3] = (q.e(mind) / maxValue + argb[3]).toFloat();
}

void CuiDamageManager::displayDamage(CuiOverlay::ObjectHandle object, int damage, const float argb[4])
{
    if (!object)
        return;
    CuiOverlayHost &host = CuiOverlayHost::get();
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "-%d", damage);
    const CuiOverlay::DamageDisplaySettings settings = host.getDamageDisplaySettings();
    host.addFlyText(object, Unicode::narrowToWide(buffer), 3.0f, argb, settings.flyTextScale, object == host.getPlayer(), true, true);
}

void CuiDamageManager::install()
{
    s_creatureReceiver = new CreatureDamageReceiver;
    s_tangibleReceiver = new TangibleDamageReceiver;
    s_damageVector = new std::vector<DeferredDamage *>;
    s_installed = true;
}

void CuiDamageManager::remove()
{
    if (s_damageVector)
    {
        for (size_t i = 0; i < s_damageVector->size(); ++i)
            delete (*s_damageVector)[i];
        delete s_damageVector;
        s_damageVector = nullptr;
    }
    delete s_creatureReceiver;
    s_creatureReceiver = nullptr;
    delete s_tangibleReceiver;
    s_tangibleReceiver = nullptr;
    s_installed = false;
}

// Without a player the list is dropped; else every entry counts down and the expired ones show their number and go.
void CuiDamageManager::update(float deltaTime)
{
    if (!s_damageVector)
        return;
    if (!CuiOverlayHost::get().getPlayer())
    {
        for (size_t i = 0; i < s_damageVector->size(); ++i)
            delete (*s_damageVector)[i];       // the original forgets to delete them
        s_damageVector->clear();
        return;
    }
    for (std::vector<DeferredDamage *>::iterator it = s_damageVector->begin(); it != s_damageVector->end();)
    {
        DeferredDamage *const damage = *it;
        if (!damage->update(deltaTime))
        {
            delete damage;
            it = s_damageVector->erase(it);
        }
        else
            ++it;
    }
}

void CuiDamageManager::onCreatureDamageTaken(CuiOverlay::ObjectHandle creature, const int damageOfFrame[3])
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    if (!s_damageVector || !host.hasScene())
        return;
    CuiOverlay::ObjectInfo info;
    host.describe(creature, info);
    if (info.isChildObject)
        return;
    if (!(damageOfFrame[0] > 0 || damageOfFrame[1] > 0 || damageOfFrame[2] > 0))
        return;
    const CuiOverlay::DamageDisplaySettings settings = host.getDamageDisplaySettings();
    const bool show = (creature == host.getPlayer()) ? settings.showForSelf : settings.showForOthers;
    if (show)
        s_damageVector->push_back(new DeferredDamage(creature, info.id, settings.deferTime, damageOfFrame));
}

// Damage of a tangible object that is not a creature: only for objects that are not hidden, and that are free standing or inside a ship.
void CuiDamageManager::onTangibleDamageTaken(CuiOverlay::ObjectHandle tangible, int damage)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    CuiOverlay::ObjectInfo info;
    host.describe(tangible, info);
    if (((info.condition >> 8) & 1) != 0 || info.isChildObject)
        return;
    if (info.hasContainerProperty)
    {
        if (!info.containerOwnerIsClientObject)
            return;
        const uint32_t type = info.containerOwnerGameObjectType;
        if (!(type == GameObjectTypes::GOT_vehicle || (type & 0xffffff00u) == GameObjectTypes::GOT_vehicle))         // isTypeOf written out
            return;
    }
    const float white[4] = { 1.0f, 1.0f, 1.0f, 1.0f };                      // VectorArgb::solidWhite
    displayDamage(tangible, damage, white);
}
