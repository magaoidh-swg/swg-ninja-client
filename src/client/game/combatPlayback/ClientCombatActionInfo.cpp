// ClientCombatActionInfo.cpp -- see ClientCombatActionInfo.h.
#include "ClientCombatActionInfo.h"

ClientCombatActionInfo::ClientCombatActionInfo(Object *attacker, Object *attackerWeapon, int attackerPostureEnd, int attackerTrailBits, int attackerClientEffectId,
                                               uint32_t attackerActionId, Object *defender, int defenderPostureEnd, DefenderDefense defenderDefense,
                                               int defenderClientEffectId) :
    m_attacker(attacker),
    m_attackerWeapon(attackerWeapon),
    m_attackerPostureEnd(attackerPostureEnd < 0 ? 0 : attackerPostureEnd),     // `if (-1 < x) use x else 0`
    m_attackerTrailBits(attackerTrailBits),
    m_attackerClientEffectId(attackerClientEffectId),
    m_attackerActionId(attackerActionId),
    m_defender(defender),
    m_defenderPostureEnd(defenderPostureEnd < 0 ? 0 : defenderPostureEnd),
    m_defenderDefense(defenderDefense),
    m_defenderClientEffectId(defenderClientEffectId)
{
}
