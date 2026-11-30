// CuiGameColorManager.h -- the name / radar colour categories of game objects (overhead names, radar blips) and their range modifiers.
//
#ifndef SWG_CLIENT_CUIGAME_TEXT_CUIGAMECOLORMANAGER_H
#define SWG_CLIENT_CUIGAME_TEXT_CUIGAMECOLORMANAGER_H

#include "NetworkId.h"
#include "UITypes.h"

#include <map>
#include <string>

class CuiGameColorManager
{
public:
    enum Type
    {
        T_default,
        T_player,
        T_group,
        T_groupLeader,
        T_npc,
        T_attackable,
        T_canAttackYou,
        T_willBeDeclared,
        T_wasDeclared,
        T_faction,
        T_factionNpc,
        T_target,
        T_combatTarget,
        T_corpse,
        T_yourCorpse,
        T_turretTarget,
        T_miningAsteroidStatic,
        T_miningAsteroidDynamic,
        T_numTypes   // 0x12
    };

    static void install();
    static bool isInstalled();

    static const UIColor &getColorForType(Type type);
    static float getRangeModForType(Type type);
    static const std::string &getNameForType(Type type);   // the names[] array (installs on first use like the getters)

    // The blink bookkeeping of will-be-declared / was-declared names.
    class NameBlinkManager
    {
    public:
        NameBlinkManager();
        void registerObjectToBlink(const NetworkId &id);   // an already registered id keeps its remaining time
        bool shouldObjectNameBlink(const NetworkId &id) const;
        void update(float deltaTimeSeconds);
        size_t size() const { return m_registeredObjects.size(); }
        // the remaining blink time of an id, negative when it is not registered (test access)
        float getSecondsLeft(const NetworkId &id) const;

        static const float secondsToBlink;                 // 5.0f (0x40A00000, stored)

    private:
        typedef std::map<NetworkId, float> ObjectToTime;
        ObjectToTime m_registeredObjects;
    };

    static NameBlinkManager &getNameBlinkManager();
    static void update(float deltaTimeSeconds);            // forwards to the blink manager
};

#endif
