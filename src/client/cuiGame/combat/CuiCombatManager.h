// CuiCombatManager.h -- the user interface side of combat: the combat spam lines, the consider (con) colour, the intended target and the peace / duel commands.
//
// Contents:
//   TargetFinder constructor, TargetFinder::consider(candidate), setLookAtTargetOfPlayer, getIntendedTargetAndCombat,
//   isCombatCommand(Command), isCombatCommand(name) (the CommandTable lookup half), addToCombatQueue,
//   enqueuePeaceCommand, enqueueDuelCommand(target), enqueuePeaceCommand(target),
//   receiveCombatSpam, getConText, getConColor.
//   The emit of the CombatSpam transceiver and the make_pair<Unicode::String, int> it receives are bound to
//   MessageDispatch::Transceiver / std::pair.
// CuiCombatActions.h adds the target selection (selectTargets and the two choosers are here, the
// predicates and the acquisition over the real classes there), install / remove, the dispatcher, the callbacks, the look-at history and the damage over head options.
//
// The world (the player, the creature facts, the object table, the command queue) is reached through Services; with no service installed each query answers neutrally
// and logs "UNIMPLEMENTED: <what>" once.
#ifndef SWG_CLIENT_CUIGAME_COMBAT_CUICOMBATMANAGER_H
#define SWG_CLIENT_CUIGAME_COMBAT_CUICOMBATMANAGER_H

#include "NetworkId.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UITypes.h"
#include "Unicode.h"

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

class Command;
class MessageQueueCombatSpam;

class CuiCombatManager
{
public:
    // The tag of the CombatSpam transceiver.  The payload is the formatted line and the ClientTextManager::TextType it is coloured with (1 .. 8).
    struct Messages
    {
        struct CombatSpam
        {
            typedef std::pair<Unicode::String, int> Payload;
        };
    };

    typedef const void *ObjectHandle;

    struct Services
    {
        // ---- Game ---------------------------------------------------------------------------------------------------------------------------------
        std::function<ObjectHandle()> getPlayerCreature;                                    // Game::getPlayerCreature
        std::function<ObjectHandle()> getClientPlayer;                                      // Game::getClientPlayer: the value compared with the attacker / defender
        std::function<ObjectHandle()> getPlayer;                                            // Game::getPlayer
        // ---- objects ------------------------------------------------------------------------------------------------------------------------------
        std::function<ObjectHandle(const NetworkId &id)> findObject;                        // NetworkIdManager lookup: null when unknown
        std::function<int(ObjectHandle creature)> getCreatureLevel;                         // CreatureObject level (a signed 16 bit value)
        std::function<Unicode::String(ObjectHandle object)> getLocalizedName;               // ClientObject::getLocalizedName
        // the first entry of the creature's defender list (+0x2fc .. +0x300); false when the list is empty
        std::function<bool(ObjectHandle creature, NetworkId &out)> getPrimaryDefender;
        std::function<bool(ObjectHandle creature, int state)> hasCreatureState;             // CreatureObject::hasState; state 1 is combat
        // look-at target
        std::function<ObjectHandle(const NetworkId &id)> asTangibleObject;                  // dynamic_cast<TangibleObject *>(object of id) (on(id))
        std::function<void(ObjectHandle creature, const NetworkId &id)> setLookAtTarget;
        std::function<void(ObjectHandle creature, ObjectHandle tangible)> setIntendedTarget;
        // ---- commands -----------------------------------------------------------------------------------------------------------------------------
        // ClientCommandQueue::enqueueCommand(commandHash, target, params, suppressServerMessage = false, sequenceId = 0)
        std::function<void(uint32_t commandHash, const NetworkId &target, const Unicode::String &params)> enqueueCommand;
        // CommandTable::getCommand(hash): the command of the hash; null for an unknown (null) command
        std::function<const Command *(uint32_t commandHash)> getCommand;
    };
    static Services &services();
    static void resetServices();                                                            // all callbacks off, the UNIMPLEMENTED log cleared
    static const std::set<std::string> &unimplementedReports();

    // ---- the intended target -----------------------------------------------------------------------------------------------------------------------
    // the creature (the player's creature when null) -> out = its primary defender; true when out is valid or the creature is in combat.
    // Without a creature out is invalid and the result false.
    static bool getIntendedTargetAndCombat(ObjectHandle creature, NetworkId &out);
    // the look-at target of the player's creature becomes the object of `id` (when it is a tangible object), the intended target follows
    static void setLookAtTargetOfPlayer(const NetworkId &id);

    // ---- commands ----------------------------------------------------------------------------------------------------------------------------------
    static void enqueuePeaceCommand();                                                       // crc("peace"), no target, no parameters
    static void enqueueDuelCommand(const NetworkId &target);                                 // crc("duel")
    static void enqueuePeaceCommand(const NetworkId &target);                                // crc("peace") at the target
    static bool isCombatCommand(const Command &command);
    static bool isCombatCommand(const std::string &commandName);
    static bool addToCombatQueue(const Command &command);

    // ---- consider colour ---------------------------------------------------------------------------------------------------------------------------
    // One row of the con table (0x24 bytes in the original: StringId 0x1c | colour bytes r g b a | float threshold)
    struct ConEntry
    {
        StringId stringId;
        uint8_t r, g, b, a;
        float threshold;
    };
    static const std::vector<ConEntry> &getConTable();                                       // the six rows con_1 .. con_6 (built on first use)
    static const StringId &getConSelfStringId();                                             // "client":"con_self"
    static UIColor getSelfColor();                                                           // opaque white
    // getConColor returns false without a player creature.  The colour is that of the first row (from the top) whose threshold is below
    // level(creature) / level(player), row 0 otherwise; for the player's own creature it is white.  When `text` is not null it receives the colour code plus the
    // capitalised localized string of the row (with the creature's name), e.g. "\#00FF00You are ..." ("#%02X%02X%02X" of the bytes r, g, b) plus the closing "\#.", plus " (%.1f) %d/%d" in the difficulty debug mode.
    static bool getConColor(ObjectHandle creature, UIColor *color, Unicode::String *text);
    static bool getConText(ObjectHandle creature, Unicode::String &text);
    static void setDifficultyDebug(bool on);                                                 // the debug flag ClientUserInterface/difficulty
    static bool &difficultyDebugVariable();                                                  // DebugFlags::registerFlag(.., "ClientUserInterface", "difficulty")

    // damage over head preferences
    // Statics of the original (zero until install copies the ConfigClientUserInterface values and registers them as local machine
    // options "CuiCombatManager" / showDamageOverHeadOthers, showDamageOverHeadSelf, damageOverHeadSizeModifer).  CuiDamageManager
    // and the fly text code read them.
    static bool getShowDamageOverHeadOthers();
    static bool getShowDamageOverHeadSelf();
    static float getDamageOverHeadSizeModifier();
    static void setShowDamageOverHeadOthers(bool on);
    static void setShowDamageOverHeadSelf(bool on);
    static void setDamageOverHeadSizeModifier(float modifier);
    static bool &showDamageOverHeadOthersVariable();
    static bool &showDamageOverHeadSelfVariable();
    static float &damageOverHeadSizeModifierVariable();
    // CuiCombatManager::reset, the Game::SCENE_CHANGED handler (the body is a single `ret`)
    static void reset();

    // ---- combat spam -------------------------------------------------------------------------------------------------------------------------------
    // expands the line of one MessageQueueCombatSpam and emits (line, text type) on the CombatSpam transceiver.  A StringId without grammar data warns and
    // emits "NO GRAMMAR DATA FOR: [<id>] result [<flags>]" with the type 0 first.
    static void receiveCombatSpam(const MessageQueueCombatSpam &message);
    // the text type of a line (the switch): the flags, who attacked, who was attacked
    static int getCombatSpamTextType(uint8_t flags, bool attackerIsPlayer, bool defenderIsPlayer);
    static const MessageDispatch::Transceiver<const Messages::CombatSpam::Payload &, Messages::CombatSpam> &getCombatSpamTransceiver();

    // target selection -
    // The accumulator of the nearest / farthest candidates (0x28 bytes): `player` (+0) is the viewer, `reference` (+4) the optional second centre (the look-at target).
    // Positions are world positions of the objects.
    struct TargetFinder
    {
        TargetFinder(ObjectHandle playerObject, ObjectHandle referenceObject);
        // `candidate` at candidatePosition; playerPosition / referencePosition are the world positions of the player and of the reference object
        void consider(ObjectHandle candidate, const float candidatePosition[3], const float playerPosition[3], const float referencePosition[3]);

        ObjectHandle player;               // +00
        ObjectHandle reference;            // +04
        float nearestDistance;             // +08 (squared, FLT_MAX at the start)
        ObjectHandle nearest;              // +0c
        float farthestDistance;            // +10 (squared, 0)
        ObjectHandle farthest;             // +14
        float nearestBehindDistance;       // +18 (squared distance to the reference, FLT_MAX)
        ObjectHandle nearestBehind;        // +1c
        float nearestAheadDistance;        // +20
        ObjectHandle nearestAhead;         // +24
    };

    // target selection -
    // What reads of the world: Object::getRootParent of the player and the world position of an object (Object::getTransform_o2w +0xc / +0x1c / +0x2c)
    struct SelectionAccess
    {
        std::function<ObjectHandle(ObjectHandle object)> getRootParent;
        std::function<void(ObjectHandle object, float out[3])> getWorldPosition;
    };
    // the predicate of (cdecl (player, candidate) -> char)
    typedef std::function<bool(ObjectHandle actor, ObjectHandle target)> TargetPredicate;
    // nothing without a player or a predicate; every non null object that is not the player's root parent and passes the
    // predicate is considered (which takes the positions of the candidate, finder.player and finder.reference itself)
    static void selectTargets(ObjectHandle player, const TargetPredicate &predicate, const std::vector<ObjectHandle> &objects, TargetFinder &finder, const SelectionAccess &access);
    // the nearest object ahead of the reference (+0x24), else the nearest (+0x0c): the nearest behind (+0x1c), else the farthest (+0x14)
    static ObjectHandle chooseForward(const TargetFinder &finder);
    static ObjectHandle chooseBackward(const TargetFinder &finder);
};

#endif
