// MessageQueueCombatSpam.h -- the controller message payload of one combat spam line (ObjController message 0x134): who hit / missed whom with which weapon, for how
// much, and the text to show (a StringId of the grammar tables, or a plain text when the StringId is empty).
//
#ifndef SWG_CLIENT_CUIGAME_COMBAT_MESSAGEQUEUECOMBATSPAM_H
#define SWG_CLIENT_CUIGAME_COMBAT_MESSAGEQUEUECOMBATSPAM_H

#include "MessageQueue.h"
#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"

#include <cstdint>

class MessageQueueCombatSpam : public MessageQueue::Data
{
public:
    enum Flags
    {
        F_miss = 0,
        F_hit = 1,
        F_outOfRange = 10,
        F_postureChange = 11
    };

    MessageQueueCombatSpam(const NetworkId &attacker, const NetworkId &defender, const NetworkId &weapon, int damage, const StringId &stringId, uint8_t flags)
        : m_attacker(attacker), m_defender(defender), m_weapon(weapon), m_damage(damage), m_extra(0), m_stringId(stringId), m_text(), m_flags(flags)
    {
    }
    MessageQueueCombatSpam(const NetworkId &attacker, const NetworkId &defender, const NetworkId &weapon, int damage, const Unicode::String &text, uint8_t flags)
        : m_attacker(attacker), m_defender(defender), m_weapon(weapon), m_damage(damage), m_extra(0), m_stringId(), m_text(text), m_flags(flags)
    {
    }
    // both the StringId and the text (no original counterpart; see the file header)
    MessageQueueCombatSpam(const NetworkId &attacker, const NetworkId &defender, const NetworkId &weapon, int damage, const StringId &stringId, const Unicode::String &text,
                           uint8_t flags)
        : m_attacker(attacker), m_defender(defender), m_weapon(weapon), m_damage(damage), m_extra(0), m_stringId(stringId), m_text(text), m_flags(flags)
    {
    }
    virtual ~MessageQueueCombatSpam() {}

    const NetworkId &getAttacker() const { return m_attacker; }
    const NetworkId &getDefender() const { return m_defender; }
    const NetworkId &getWeapon() const { return m_weapon; }
    int getDamage() const { return m_damage; }
    int getExtra() const { return m_extra; }
    void setExtra(int extra) { m_extra = extra; }
    const StringId &getStringId() const { return m_stringId; }
    const Unicode::String &getText() const { return m_text; }
    uint8_t getFlags() const { return m_flags; }

private:
    NetworkId m_attacker;       // +08
    NetworkId m_defender;       // +10
    NetworkId m_weapon;         // +18
    int m_damage;               // +20
    int m_extra;                // +24
    StringId m_stringId;        // +28
    Unicode::String m_text;     // +44
    uint8_t m_flags;            // +50
};

#endif
