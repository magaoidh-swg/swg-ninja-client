// CuiCombatManager.cpp -- see CuiCombatManager.h.
#include "CuiCombatManager.h"

#include "Command.h"
#include "CrcString.h"
#include "CuiStringGrammarManager.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "MessageQueueCombatSpam.h"

#include <cfloat>
#include <cstdio>
#include <cstring>
#include <cwctype>

namespace
{
    CuiCombatManager::Services s_services;
    std::set<std::string> s_unimplemented;
    bool s_difficultyDebug = false;

    MessageDispatch::Transceiver<const CuiCombatManager::Messages::CombatSpam::Payload &, CuiCombatManager::Messages::CombatSpam> s_combatSpam;

    void unimplemented(const char *what)
    {
        if (s_unimplemented.insert(what).second)
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
    }

    CuiCombatManager::ObjectHandle playerCreature()
    {
        if (s_services.getPlayerCreature)
            return s_services.getPlayerCreature();
        unimplemented("CuiCombatManager: Game::getPlayerCreature is not bound; there is no player creature");
        return nullptr;
    }

    CuiCombatManager::ObjectHandle clientPlayer()
    {
        if (s_services.getClientPlayer)
            return s_services.getClientPlayer();
        unimplemented("CuiCombatManager: Game::getClientPlayer is not bound; there is no client player");
        return nullptr;
    }

    CuiCombatManager::ObjectHandle findObject(const NetworkId &id)
    {
        if (s_services.findObject)
            return s_services.findObject(id);
        unimplemented("CuiCombatManager: the NetworkId object lookup is not bound; no object is found");
        return nullptr;
    }

    int creatureLevel(CuiCombatManager::ObjectHandle creature)
    {
        if (s_services.getCreatureLevel)
            return s_services.getCreatureLevel(creature);
        unimplemented("CuiCombatManager: CreatureObject level is not bound; the level is 0");
        return 0;
    }

    Unicode::String localizedName(CuiCombatManager::ObjectHandle object)
    {
        if (s_services.getLocalizedName)
            return s_services.getLocalizedName(object);
        unimplemented("CuiCombatManager: ClientObject::getLocalizedName is not bound; the name is empty");
        return Unicode::String();
    }

    void enqueue(uint32_t hash, const NetworkId &target)
    {
        if (s_services.enqueueCommand)
            s_services.enqueueCommand(hash, target, Unicode::String());
        else
            unimplemented("CuiCombatManager: ClientCommandQueue::enqueueCommand is not bound; the command is dropped");
    }

    // the six rows, built the first time a colour is asked for; the colour bytes are the r, g, b, a bytes the function stores at ebp-0x10 .. ebp-0xd
    std::vector<CuiCombatManager::ConEntry> &conTable()
    {
        static std::vector<CuiCombatManager::ConEntry> table;
        if (table.empty())
        {
            struct Row { const char *name; uint8_t r, g, b; float threshold; };
            static const Row rows[] = {
                { "con_1", 0x00, 0xff, 0x00, 0.0f },           // bytes 0, ff, 0, ff
                { "con_2", 0x00, 0x88, 0xff, 0.2f },
                { "con_3", 0x00, 0x00, 0xff, 0.5f },
                { "con_4", 0xff, 0xff, 0xff, 0.8f },
                { "con_5", 0xff, 0xff, 0x00, 1.2f },
                { "con_6", 0xff, 0x00, 0x00, 1.5f }
            };
            for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
            {
                CuiCombatManager::ConEntry entry;
                entry.stringId = StringId("client", rows[i].name);       // "client", the row name
                entry.r = rows[i].r;
                entry.g = rows[i].g;
                entry.b = rows[i].b;
                entry.a = 0xff;
                entry.threshold = rows[i].threshold;
                table.push_back(entry);
            }
        }
        return table;
    }

    StringId &conSelf()
    {
        static StringId id("client", "con_self");
        return id;
    }

    // the colour code "#RRGGBB" the text manager understands, with the three colour bytes in the order r, g, b
    Unicode::String colorCodeOf(uint8_t r, uint8_t g, uint8_t b)
    {
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "#%02X%02X%02X", static_cast<unsigned>(r), static_cast<unsigned>(g), static_cast<unsigned>(b));
        Unicode::String result;
        for (const char *c = buffer; *c; ++c)
            result.push_back(static_cast<Unicode::unicode_char_t>(static_cast<unsigned char>(*c)));
        return result;
    }

    Unicode::String wide(const char *s)
    {
        Unicode::String result;
        for (; *s; ++s)
            result.push_back(static_cast<Unicode::unicode_char_t>(static_cast<unsigned char>(*s)));
        return result;
    }
}

CuiCombatManager::Services &CuiCombatManager::services() { return s_services; }

void CuiCombatManager::resetServices()
{
    s_services = Services();
    s_unimplemented.clear();
    s_difficultyDebug = false;
}

const std::set<std::string> &CuiCombatManager::unimplementedReports() { return s_unimplemented; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the intended target

bool CuiCombatManager::getIntendedTargetAndCombat(ObjectHandle creature, NetworkId &out)
{
    if (!creature)
    {
        creature = playerCreature();
        if (!creature)
        {
            out = NetworkId::cms_invalid;
            return false;
        }
    }

    NetworkId defender = NetworkId::cms_invalid;                                // while the list is empty
    if (s_services.getPrimaryDefender)
    {
        NetworkId first;
        if (s_services.getPrimaryDefender(creature, first))
            defender = first;
    }
    else
        unimplemented("CuiCombatManager::getIntendedTargetAndCombat: the creature's defender list (+0x2fc / +0x300) is not bound; the intended target is invalid");
    out = defender;
    if (out.isValid())
        return true;

    if (s_services.hasCreatureState)
        return s_services.hasCreatureState(creature, 1);                        // the combat state
    unimplemented("CuiCombatManager::getIntendedTargetAndCombat: CreatureObject::hasState is not bound; the creature is not in combat");
    return false;
}

void CuiCombatManager::setLookAtTargetOfPlayer(const NetworkId &id)
{
    const ObjectHandle creature = playerCreature();
    if (!creature)
        return;
    ObjectHandle tangible = nullptr;
    if (s_services.asTangibleObject)
        tangible = s_services.asTangibleObject(id);                             // the object of the id through dynamic_cast<TangibleObject *> (Object -> TangibleObject)
    else
        unimplemented("CuiCombatManager::setLookAtTargetOfPlayer: the tangible object of an id is not bound");
    if (tangible)
    {
        if (s_services.setLookAtTarget)
            s_services.setLookAtTarget(creature, id);
        else
            unimplemented("CuiCombatManager::setLookAtTargetOfPlayer: CreatureObject::setLookAtTarget is not bound");
    }
    if (s_services.setIntendedTarget)
        s_services.setIntendedTarget(creature, tangible);                       // also with a null object
    else
        unimplemented("CuiCombatManager::setLookAtTargetOfPlayer: the intended target setter is not bound");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// commands

// The command and group hashes are CrcString::normalizeAndCalculate (TemporaryCrcString(name, true), i.e. CrcString::normalize -- lower case,
// '\' -> '/', leading '.' / '/' of a component dropped -- then the crc).

// ClientCommandQueue::enqueueCommand(crc("peace"), NetworkId::cms_invalid, "", false, 0)
void CuiCombatManager::enqueuePeaceCommand()
{
    static const uint32_t peace = CrcString::normalizeAndCalculate("peace");
    enqueue(peace, NetworkId::cms_invalid);
}

void CuiCombatManager::enqueueDuelCommand(const NetworkId &target)
{
    static const uint32_t duel = CrcString::normalizeAndCalculate("duel");
    enqueue(duel, target);
}

void CuiCombatManager::enqueuePeaceCommand(const NetworkId &target)
{
    static const uint32_t peace = CrcString::normalizeAndCalculate("peace");
    enqueue(peace, target);
}

// a null command is not a combat command; otherwise the command group is one of four crc values
bool CuiCombatManager::isCombatCommand(const Command &command)
{
    if (command.isNull())
        return false;
    static const uint32_t ranged = CrcString::normalizeAndCalculate("combat_ranged");
    static const uint32_t melee = CrcString::normalizeAndCalculate("combat_melee");
    static const uint32_t general = CrcString::normalizeAndCalculate("combat_general");
    static const uint32_t nonLoop = CrcString::normalizeAndCalculate("combat_non_loop");
    const uint32_t group = command.m_commandGroup;                              // +0x74
    return group == ranged || group == melee || group == general || group == nonLoop;
}

// The crc of the name, then CommandTable::getCommand and the test of the command above.
bool CuiCombatManager::isCombatCommand(const std::string &commandName)
{
    const uint32_t hash = CrcString::normalizeAndCalculate(commandName.c_str());
    if (!s_services.getCommand)
    {
        unimplemented("CuiCombatManager::isCombatCommand: CommandTable::getCommand is not bound; no command is a combat command");
        return false;
    }
    const Command *const command = s_services.getCommand(hash);
    return command && isCombatCommand(*command);
}

// the byte at Command +0x84
bool CuiCombatManager::addToCombatQueue(const Command &command) { return command.m_addToCombatQueue; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// consider colour

const std::vector<CuiCombatManager::ConEntry> &CuiCombatManager::getConTable() { return conTable(); }
const StringId &CuiCombatManager::getConSelfStringId() { return conSelf(); }
UIColor CuiCombatManager::getSelfColor() { return UIColor(255, 255, 255, 255); }   // al = 0xff stored in all four bytes
void CuiCombatManager::setDifficultyDebug(bool on) { s_difficultyDebug = on; }
bool &CuiCombatManager::difficultyDebugVariable() { return s_difficultyDebug; }

namespace
{
    bool s_showDamageOverHeadOthers = false;
    bool s_showDamageOverHeadSelf = false;
    float s_damageOverHeadSizeModifier = 0.0f;
}

bool CuiCombatManager::getShowDamageOverHeadOthers() { return s_showDamageOverHeadOthers; }
bool CuiCombatManager::getShowDamageOverHeadSelf() { return s_showDamageOverHeadSelf; }
float CuiCombatManager::getDamageOverHeadSizeModifier() { return s_damageOverHeadSizeModifier; }
void CuiCombatManager::setShowDamageOverHeadOthers(bool on) { s_showDamageOverHeadOthers = on; }
void CuiCombatManager::setShowDamageOverHeadSelf(bool on) { s_showDamageOverHeadSelf = on; }
void CuiCombatManager::setDamageOverHeadSizeModifier(float modifier) { s_damageOverHeadSizeModifier = modifier; }
bool &CuiCombatManager::showDamageOverHeadOthersVariable() { return s_showDamageOverHeadOthers; }
bool &CuiCombatManager::showDamageOverHeadSelfVariable() { return s_showDamageOverHeadSelf; }
float &CuiCombatManager::damageOverHeadSizeModifierVariable() { return s_damageOverHeadSizeModifier; }
void CuiCombatManager::reset() {}                                                                                  // a single `ret`

bool CuiCombatManager::getConColor(ObjectHandle creature, UIColor *color, Unicode::String *text)
{
    const std::vector<ConEntry> &table = conTable();
    conSelf();

    const ObjectHandle player = playerCreature();
    if (!player)
        return false;

    const int targetLevel = creatureLevel(creature);                            // a signed 16 bit value
    const int playerLevel = creatureLevel(player);
    float ratio;
    if (playerLevel < 1)
        ratio = 0.0f;
    else
        ratio = static_cast<float>(targetLevel) / static_cast<float>(playerLevel);   // fild / fidiv / fstp at 24 bit precision

    UIColor chosen;
    const StringId *row;
    if (creature == player)
    {
        chosen = getSelfColor();
        row = &conSelf();
    }
    else
    {
        // from the top row down: the first row whose threshold lies strictly below the ratio (fcomp / test ah, 0x41); row 0 when none does
        size_t i = table.size();
        row = &table[0].stringId;
        chosen = UIColor(table[0].r, table[0].g, table[0].b, table[0].a);
        while (i > 0)
        {
            --i;
            if (ratio > table[i].threshold)
            {
                chosen = UIColor(table[i].r, table[i].g, table[i].b, table[i].a);
                row = &table[i].stringId;
                break;
            }
        }
    }
    if (color)
        *color = chosen;

    if (text)
    {
        // row, empty, name, empty, text
        Unicode::String expanded;
        CuiStringVariablesManager::process(*row, Unicode::String(), localizedName(creature), Unicode::String(), expanded);
        if (!expanded.empty())
            expanded[0] = static_cast<Unicode::unicode_char_t>(std::towupper(static_cast<wint_t>(expanded[0])));
        // "\" + "#RRGGBB" + text + "\#."
        Unicode::String coded;
        coded.push_back(static_cast<Unicode::unicode_char_t>(0x5c));
        coded += colorCodeOf(chosen.r, chosen.g, chosen.b);
        coded += expanded;
        coded += wide("\\#.");
        *text = coded;
        if (s_difficultyDebug)
        {
            char buffer[256];
            std::snprintf(buffer, sizeof(buffer), " (%.1f) %d/%d", static_cast<double>(ratio), playerLevel, targetLevel);   // s____1f___d__d_0189cae8
            *text += wide(buffer);
        }
    }
    return true;
}

// the text only
bool CuiCombatManager::getConText(ObjectHandle creature, Unicode::String &text)
{
    UIColor ignored;
    return getConColor(creature, &ignored, &text);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// combat spam

const MessageDispatch::Transceiver<const CuiCombatManager::Messages::CombatSpam::Payload &, CuiCombatManager::Messages::CombatSpam> &CuiCombatManager::getCombatSpamTransceiver()
{
    return s_combatSpam;
}

// the switch: flags 0 (miss) 4 / 6 / 8, flags 1 (hit) 3 / 5 / 7, 10 -> 1, 11 -> 2, anything else 0
int CuiCombatManager::getCombatSpamTextType(uint8_t flags, bool attackerIsPlayer, bool defenderIsPlayer)
{
    switch (flags)
    {
    case 0:
        return attackerIsPlayer ? 4 : (defenderIsPlayer ? 6 : 8);
    case 1:
        return attackerIsPlayer ? 3 : (defenderIsPlayer ? 5 : 7);
    case 10:
        return 1;
    case 11:
        return 2;
    default:
        return 0;
    }
}

void CuiCombatManager::receiveCombatSpam(const MessageQueueCombatSpam &message)
{
    const ObjectHandle attacker = findObject(message.getAttacker());
    const ObjectHandle defender = findObject(message.getDefender());            // +0x10
    const ObjectHandle weapon = findObject(message.getWeapon());                // +0x18

    Unicode::String text;
    if (!message.getStringId().isInvalid())                                     // 0: a string table reference
    {
        if (!CuiStringGrammarManager::getRawMessage(message.getStringId(), attacker, defender, text))
        {
            // the format is filled with the id's debug string and the flags (the original pushes the 12 byte string object for the %s, so its %d prints
            // the second word of that object, a heap pointer; the flags are printed here)
            char buffer[256];
            const std::string debug = message.getStringId().getDebugString();
            std::snprintf(buffer, sizeof(buffer), "NO GRAMMAR DATA FOR: [%s] result [%d]", debug.c_str(), static_cast<int>(message.getFlags()));
            Warning("%s", buffer);
            const Messages::CombatSpam::Payload payload(wide(buffer), 0);
            s_combatSpam.emitMessage(payload);
        }
    }
    else
        text = message.getText();                                               // the text at +0x44

    CuiStringVariablesData data;
    data.source = const_cast<void *>(attacker);
    data.target = const_cast<void *>(defender);
    data.other = const_cast<void *>(weapon);
    data.digit_i = message.getDamage();                                         // +0x20
    const int extra = message.getExtra();                                       // +0x24 is copied as a raw word
    std::memcpy(&data.digit_f, &extra, sizeof(extra));

    Unicode::String result;
    CuiStringVariablesManager::process(text, data, result);                     // &text, &data, &result

    const ObjectHandle player = clientPlayer();
    const int type = getCombatSpamTextType(message.getFlags(), attacker == player, defender == player);
    const Messages::CombatSpam::Payload payload(result, type);
    s_combatSpam.emitMessage(payload);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// target selection

CuiCombatManager::TargetFinder::TargetFinder(ObjectHandle playerObject, ObjectHandle referenceObject)
: player(playerObject),
  reference(referenceObject),
  nearestDistance(FLT_MAX),              // 0x7f7fffff
  nearest(nullptr),
  farthestDistance(0.0f),
  farthest(nullptr),
  nearestBehindDistance(FLT_MAX),
  nearestBehind(nullptr),
  nearestAheadDistance(FLT_MAX),
  nearestAhead(nullptr)
{
}

namespace
{
    // (dz*dz + dy*dy) + dx*dx with d = a - b: the order of the x87 sequence at (the z product first), single precision products
    float distanceSquared(const float a[3], const float b[3])
    {
        const float dx = a[0] - b[0];
        const float dy = a[1] - b[1];
        const float dz = a[2] - b[2];
        return dz * dz + dy * dy + dx * dx;
    }
}

void CuiCombatManager::TargetFinder::consider(ObjectHandle candidate, const float candidatePosition[3], const float playerPosition[3], const float referencePosition[3])
{
    if (!candidate || !player)
        return;

    const float *const centre = reference ? referencePosition : playerPosition;           // pfVar4
    const float fromPlayer = distanceSquared(candidatePosition, playerPosition);          // fVar1
    const float fromReference = distanceSquared(candidatePosition, centre);                // fVar2
    const float playerFromReference = distanceSquared(playerPosition, centre);

    if (fromPlayer < nearestDistance)
    {
        nearest = candidate;
        nearestDistance = fromPlayer;
    }
    if (farthestDistance < fromPlayer)
    {
        farthest = candidate;
        farthestDistance = fromPlayer;
    }
    if (reference)
    {
        // fcomp of fromPlayer with playerFromReference, test ah, 5 / jp: "ahead" unless fromPlayer is strictly below (so also when unordered)
        if (!(fromPlayer < playerFromReference))
        {
            if (fromReference < nearestAheadDistance)
            {
                nearestAhead = candidate;
                nearestAheadDistance = fromReference;
            }
        }
        else if (fromReference < nearestBehindDistance)
        {
            nearestBehind = candidate;
            nearestBehindDistance = fromReference;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// target selection

void CuiCombatManager::selectTargets(ObjectHandle player, const TargetPredicate &predicate, const std::vector<ObjectHandle> &objects, TargetFinder &finder, const SelectionAccess &access)
{
    if (!player || !predicate)
        return;
    const ObjectHandle root = access.getRootParent ? access.getRootParent(player) : player;                   // evaluated per candidate in the original
    for (std::vector<ObjectHandle>::const_iterator i = objects.begin(); i != objects.end(); ++i)
    {
        const ObjectHandle candidate = *i;
        if (!candidate || candidate == root)
            continue;
        if (!predicate(player, candidate))
            continue;
        // the finder's own player (+0) and reference (+4) objects, not the `player` argument
        if (!candidate || !finder.player || !access.getWorldPosition)
            continue;
        float candidatePosition[3], playerPosition[3], referencePosition[3] = { 0.0f, 0.0f, 0.0f };
        access.getWorldPosition(candidate, candidatePosition);
        access.getWorldPosition(finder.player, playerPosition);
        if (finder.reference)
            access.getWorldPosition(finder.reference, referencePosition);
        finder.consider(candidate, candidatePosition, playerPosition, referencePosition);
    }
}

CuiCombatManager::ObjectHandle CuiCombatManager::chooseForward(const TargetFinder &finder) { return finder.nearestAhead ? finder.nearestAhead : finder.nearest; }

CuiCombatManager::ObjectHandle CuiCombatManager::chooseBackward(const TargetFinder &finder) { return finder.nearestBehind ? finder.nearestBehind : finder.farthest; }
