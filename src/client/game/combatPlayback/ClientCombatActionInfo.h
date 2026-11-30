// ClientCombatActionInfo.h -- everything the client combat playback needs to know about one combat action (who, with what, which action, what happened).
//
#ifndef SWG_CLIENT_GAME_COMBATPLAYBACK_CLIENTCOMBATACTIONINFO_H
#define SWG_CLIENT_GAME_COMBATPLAYBACK_CLIENTCOMBATACTIONINFO_H

#include <cstdint>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Object;

class ClientCombatActionInfo
{
public:
    enum DefenderDefense
    {
        DD_none = 0,
        DD_hit,
        DD_block,
        DD_evade,
        DD_redirect,
        DD_counterAttack,
        DD_fumble,
        DD_lightsaberBlock,
        DD_lightsaberCounter,
        DD_lightsaberCounterTarget,
        //---
        DD_count
    };

    enum TrailLocation
    {
        TL_lfoot  = 0x01,
        TL_rfoot  = 0x02,
        TL_lhand  = 0x04,
        TL_rhand  = 0x08,
        TL_weapon = 0x10
    };

    static int getPostureCount() { return 0xf; }

    ClientCombatActionInfo(Object *attacker, Object *attackerWeapon, int attackerPostureEnd, int attackerTrailBits, int attackerClientEffectId, uint32_t attackerActionId,
                           Object *defender, int defenderPostureEnd, DefenderDefense defenderDefense, int defenderClientEffectId);

    Object *getAttacker() const { return m_attacker; }
    Object *getAttackerWeapon() const { return m_attackerWeapon; }
    int getAttackerPostureEnd() const { return m_attackerPostureEnd; }
    int getAttackerTrailBits() const { return m_attackerTrailBits; }
    int getAttackerClientEffectId() const { return m_attackerClientEffectId; }
    uint32_t getAttackerActionId() const { return m_attackerActionId; }
    Object *getDefender() const { return m_defender; }
    int getDefenderPostureEnd() const { return m_defenderPostureEnd; }
    DefenderDefense getDefenderDefense() const { return m_defenderDefense; }
    int getDefenderClientEffectId() const { return m_defenderClientEffectId; }

private:
    Object         *m_attacker;                 // +0x00
    Object         *m_attackerWeapon;           // +0x04
    int             m_attackerPostureEnd;       // +0x08
    int             m_attackerTrailBits;        // +0x0c
    int             m_attackerClientEffectId;   // +0x10
    uint32_t        m_attackerActionId;         // +0x14
    Object         *m_defender;                 // +0x18
    int             m_defenderPostureEnd;       // +0x1c
    DefenderDefense m_defenderDefense;          // +0x20
    int             m_defenderClientEffectId;   // +0x24
};

SWG_ORIGINAL_LAYOUT(sizeof(ClientCombatActionInfo) == 0x28, "ClientCombatActionInfo is 0x28 bytes (the binary's local at is local_34[10])");

#endif
