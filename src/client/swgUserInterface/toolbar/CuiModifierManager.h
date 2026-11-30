// CuiModifierManager.h -- the buff / debuff ("modifier") data of the client: the display data of every modifier (datatables/modifiers/modifiers.iff), the modifiers
// that are active on the avatar with their remaining time, the dotted-name modifier tree and the three change messages the buff window listens to.
//
// Original state: installed flag, current modifiers (std::map<uint, float>, remaining seconds), modifier infos (std::map<uint
// ModifierInfo *>), the modifier tree root (a node: std::string name, uint crc, bool valid, std::map<uint, node> children at +0x14), the
// flat result vector of getModifierList.  ModifierInfo is 0x54 bytes: +0 modId, +4 StringId name, +0x20 StringId description, +0x3c icon style, +0x48 internal name.
//
// The messages (Transceiver<const unsigned long &, Messages::ModifierAdded>, ...ModifierRemoved, Transceiver<bool
// Messages::AllModifiersRemoved>) are reachable through the accessors below; listeners connect with MessageDispatch::Callback::connect.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_CUIMODIFIERMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_CUIMODIFIERMANAGER_H

#include "StringId.h"
#include "Transceiver.h"

#include <cstdint>
#include <string>
#include <vector>

class CuiModifierManager
{
public:
    typedef uint32_t ModId;
    typedef std::vector<ModId> ModIdList;

    struct ModifierInfo                   // 0x54 bytes in the original
    {
        ModId m_modId;                    // +0x00
        StringId m_name;                  // +0x04
        StringId m_description;           // +0x20
        std::string m_iconStyle;          // +0x3c
        std::string m_internalName;       // +0x48
    };

    struct Messages
    {
        struct ModifierAdded { typedef ModId Payload; };       // Transceiver<const unsigned long &, ...>
        struct ModifierRemoved { typedef ModId Payload; };
        struct AllModifiersRemoved;                             // Transceiver<bool, ...>
    };

    typedef MessageDispatch::Transceiver<const Messages::ModifierAdded::Payload &, Messages::ModifierAdded> ModifierAddedTransceiver;
    typedef MessageDispatch::Transceiver<const Messages::ModifierRemoved::Payload &, Messages::ModifierRemoved> ModifierRemovedTransceiver;
    typedef MessageDispatch::Transceiver<bool, Messages::AllModifiersRemoved> AllModifiersRemovedTransceiver;

    static const char *const getTableName();                         // "datatables/modifiers/modifiers.iff"

    static void install();                                           // no-op when installed already
    static void remove();
    static bool isInstalled();
    static void update(float deltaTime);
    static void addModifier(ModId modId, float duration);
    static void removeModifier(ModId modId);
    static void removeAllModifiers();
    static const ModifierInfo *getModifierInfo(ModId modId);
    static float getRemainingDuration(ModId modId);                 // 0.0 when unknown
    static bool isActive(ModId modId);                               // find in the current map
    static ModId getModId(const std::string &internalName);          // Crc::calculate
    // the valid (leaf) modifiers at or below the tree node `modId`; false when there are none
    static bool getModifierList(ModId modId, ModIdList &modifierChildren);
    // the current modifier map (null when not installed); the buff window enumerates it on activation
    typedef std::vector<std::pair<ModId, float> > CurrentModifierList;
    static bool getCurrentModifiers(CurrentModifierList &out);

    static ModifierAddedTransceiver &getModifierAddedTransceiver();
    static ModifierRemovedTransceiver &getModifierRemovedTransceiver();
    static AllModifiersRemovedTransceiver &getAllModifiersRemovedTransceiver();

    // test support
    static size_t getInfoCountForTest();
    static size_t getTreeNodeCountForTest();

private:
    CuiModifierManager();
    static void loadData();
};

#endif
