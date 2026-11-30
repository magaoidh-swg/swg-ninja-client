// GameMessageAudit.cpp -- see GameMessageAudit.h.
#include "GameMessageAudit.h"

#include "Emitter.h"
#include "Log.h"
#include "Message.h"
#include "MessageManager.h"
#include "Receiver.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>

namespace
{
    const char *const s_knownNames[] = {
#include "GameMessageNames.inc"
    };

    const GameMessageAudit::OriginalRow s_originalRows[] = {
#include "OriginalMessageReceivers.inc"
    };

    // The names the original connects whose receiver acts on nothing.  GroundScene::receiveMessage compares the message type name by name (isType /
    // the crc compare): AiDebugString and SaveTextOnClient are tested and the branch skips to the end without reading
    // them; UpdatePostureMessage has no branch at all (posture travels as controller message 0x131 and the creature delta).
    const char *const s_originalIgnored[] = {"AiDebugString", "SaveTextOnClient", "UpdatePostureMessage"};

    GameMessageAudit::LogSink s_sink = 0;

    struct State
    {
        std::map<uint32_t, GameMessageAudit::Tally> tallies;
        std::map<uint32_t, unsigned> logged;      // type -> bit mask of the dispositions already written
        uint64_t unhandled = 0;
    };
    State &state()
    {
        static State s;
        return s;
    }

    void emit(const std::string &line)
    {
        if (s_sink)
            s_sink(line.c_str());
        else
            Log::write("%s", line.c_str());
    }

    std::string format(const char *fmt, ...)
    {
        char buffer[512];
        va_list args;
        va_start(args, fmt);
        std::vsnprintf(buffer, sizeof(buffer), fmt, args);
        va_end(args);
        buffer[sizeof(buffer) - 1] = 0;
        return buffer;
    }

    const std::map<uint32_t, const char *> &nameMap()
    {
        static std::map<uint32_t, const char *> names;
        if (names.empty())
        {
            for (size_t i = 0; i < sizeof(s_knownNames) / sizeof(s_knownNames[0]); ++i)
                names.insert(std::make_pair(static_cast<uint32_t>(MessageDispatch::MessageBase::makeMessageTypeFromString(s_knownNames[i])), s_knownNames[i]));
        }
        return names;
    }

    const std::map<uint32_t, const GameMessageAudit::OriginalRow *> &originalMap()
    {
        static std::map<uint32_t, const GameMessageAudit::OriginalRow *> rows;
        if (rows.empty())
        {
            for (size_t i = 0; i < sizeof(s_originalRows) / sizeof(s_originalRows[0]); ++i)
                rows.insert(std::make_pair(s_originalRows[i].crc, &s_originalRows[i]));
        }
        return rows;
    }

    std::string label(const GameMessageAudit::Verdict &verdict)
    {
        if (verdict.name[0] != 0)
            return format("%s (0x%08x)", verdict.name, static_cast<unsigned>(verdict.type));
        return format("type 0x%08x (name not known)", static_cast<unsigned>(verdict.type));
    }
}

GameMessageAudit::Verdict::Verdict()
    : type(0), name(""), disposition(DispositionConsumed), emitterReceivers(0), managerReceivers(0), staticCallbacks(0), connectionConsumer(0),
      routerRole(GameMessageRouter::RoleNone), originalAddress(0), originalIgnores(false), parsedByStore(false)
{
}

const char *GameMessageAudit::nameOf(uint32_t type)
{
    const std::map<uint32_t, const char *> &names = nameMap();
    const std::map<uint32_t, const char *>::const_iterator i = names.find(type);
    return i == names.end() ? "" : i->second;
}

uint32_t GameMessageAudit::originalReceiverAddress(uint32_t type)
{
    const std::map<uint32_t, const OriginalRow *> &rows = originalMap();
    const std::map<uint32_t, const OriginalRow *>::const_iterator i = rows.find(type);
    return i == rows.end() ? 0 : i->second->address;
}

bool GameMessageAudit::originalIgnores(uint32_t type)
{
    const char *const name = nameOf(type);
    if (name[0] == 0)
        return false;
    for (size_t i = 0; i < sizeof(s_originalIgnored) / sizeof(s_originalIgnored[0]); ++i)
        if (std::strcmp(s_originalIgnored[i], name) == 0)
            return true;
    return false;
}

const GameMessageAudit::OriginalRow *GameMessageAudit::originalRows() { return s_originalRows; }
size_t GameMessageAudit::originalRowCount() { return sizeof(s_originalRows) / sizeof(s_originalRows[0]); }
const char *const *GameMessageAudit::knownNames() { return s_knownNames; }
size_t GameMessageAudit::knownNameCount() { return sizeof(s_knownNames) / sizeof(s_knownNames[0]); }

GameMessageAudit::Verdict GameMessageAudit::classify(const MessageDispatch::Emitter &emitter, uint32_t type, const char *connectionConsumer)
{
    Verdict verdict;
    verdict.type = type;
    verdict.name = nameOf(type);
    verdict.connectionConsumer = connectionConsumer;
    const unsigned long messageType = static_cast<unsigned long>(type);

    verdict.emitterReceivers = emitter.hasAnyReceiver(messageType) ? 1u : 0u;

    const MessageDispatch::MessageManager::Consumers consumers = MessageDispatch::MessageManager::getInstance().getConsumers(messageType);
    verdict.staticCallbacks = static_cast<unsigned>(consumers.staticCallbacks);
    const MessageDispatch::Receiver *const router = GameMessageRouter::listenerReceiver();
    for (size_t i = 0; i < consumers.receivers.size(); ++i)
    {
        const MessageDispatch::Receiver *const receiver = consumers.receivers[i];
        if (emitter.hasReceiver(*receiver, messageType))
            continue;                    // MessageManager::emitMessage skips the receivers the emitter has called itself (counted above)
        if (receiver == router)
            verdict.routerRole = GameMessageRouter::roleOf(messageType);
        else
            ++verdict.managerReceivers;
    }
    verdict.parsedByStore = verdict.routerRole == GameMessageRouter::RoleParseOnly;

    verdict.originalAddress = originalReceiverAddress(type);
    verdict.originalIgnores = originalIgnores(type);

    const bool acts = verdict.emitterReceivers != 0 || verdict.managerReceivers != 0 || verdict.staticCallbacks != 0 || verdict.connectionConsumer != 0 || verdict.routerRole == GameMessageRouter::RoleActs;
    if (acts)
        verdict.disposition = DispositionConsumed;
    else if (verdict.routerRole == GameMessageRouter::RoleActsSceneInactive)
        verdict.disposition = DispositionSceneNotThere;
    else if (verdict.originalAddress != 0 && !verdict.originalIgnores)
        verdict.disposition = DispositionUnhandled;
    else
        verdict.disposition = DispositionIgnoredLikeOriginal;
    return verdict;
}

std::string GameMessageAudit::describe(const Verdict &verdict)
{
    const std::string what = label(verdict);
    switch (verdict.disposition)
    {
    case DispositionConsumed:
    {
        std::string by;
        if (verdict.connectionConsumer)
            by = verdict.connectionConsumer;
        else if (verdict.routerRole == GameMessageRouter::RoleActs && verdict.managerReceivers == 0 && verdict.staticCallbacks == 0 && verdict.emitterReceivers == 0)
            by = "the object stream store (GameMessageRouter)";
        else
            by = format("%u emitter receiver(s), %u receiver(s) / %u callback(s) connected through MessageDispatch%s", verdict.emitterReceivers, verdict.managerReceivers,
                        verdict.staticCallbacks, verdict.routerRole == GameMessageRouter::RoleActs ? ", the object stream store" : "");
        return "game message " + what + " is consumed by " + by;
    }
    case DispositionSceneNotThere:
        return "game message " + what + " dropped: no scene exists, so the scene's receiver (GroundScene::init) is not connected, as in the original";
    case DispositionIgnoredLikeOriginal:
        if (verdict.originalIgnores)
            return "game message " + what + " ignored: the receiver the original connects for it (" + format("0x%08x", static_cast<unsigned>(verdict.originalAddress)) +
                   ") does nothing for it";
        return "game message " + what + " dropped: the original client connects no receiver for it either" +
               (verdict.parsedByStore ? " (here only the object stream store parses it)" : "");
    case DispositionUnhandled:
        return "UNIMPLEMENTED: no receiver for the game message " + what + ": the original connects one at " + format("0x%08x", static_cast<unsigned>(verdict.originalAddress)) +
               (verdict.parsedByStore ? " (here only the object stream store parses it)" : "");
    }
    return what;
}

void GameMessageAudit::noteReceived(const MessageDispatch::Emitter &emitter, uint32_t type, const char *connectionConsumer)
{
    const Verdict verdict = classify(emitter, type, connectionConsumer);
    State &s = state();
    Tally &t = s.tallies[type];
    if (t.received == 0 && t.name.empty())
    {
        t.type = type;
        t.name = verdict.name[0] != 0 ? verdict.name : format("0x%08x", static_cast<unsigned>(type));
    }
    ++t.received;
    switch (verdict.disposition)
    {
    case DispositionConsumed: ++t.consumed; break;
    case DispositionSceneNotThere: ++t.sceneNotThere; break;
    case DispositionIgnoredLikeOriginal: ++t.ignoredLikeOriginal; break;
    case DispositionUnhandled:
        ++t.unhandled;
        ++s.unhandled;
        break;
    }
    if (verdict.disposition == DispositionConsumed)
        return;
    unsigned &mask = s.logged[type];
    const unsigned bit = 1u << static_cast<unsigned>(verdict.disposition);
    if ((mask & bit) != 0)
        return;
    mask |= bit;
    emit(describe(verdict));
}

std::vector<GameMessageAudit::Tally> GameMessageAudit::tallies()
{
    std::vector<Tally> result;
    const State &s = state();
    for (std::map<uint32_t, Tally>::const_iterator i = s.tallies.begin(); i != s.tallies.end(); ++i)
        result.push_back(i->second);
    std::sort(result.begin(), result.end(), [](const Tally &a, const Tally &b) { return a.name != b.name ? a.name < b.name : a.type < b.type; });
    return result;
}

uint64_t GameMessageAudit::unhandledMessageCount() { return state().unhandled; }

void GameMessageAudit::writeSummary()
{
    const std::vector<Tally> all = tallies();
    if (all.empty())
        return;
    emit(format("game message routing: %u message type(s) received", static_cast<unsigned>(all.size())));
    for (size_t i = 0; i < all.size(); ++i)
    {
        const Tally &t = all[i];
        emit(format("game message routing: %-40s 0x%08x received %llu consumed %llu scene-not-there %llu ignored-like-original %llu UNHANDLED %llu", t.name.c_str(),
                    static_cast<unsigned>(t.type), static_cast<unsigned long long>(t.received), static_cast<unsigned long long>(t.consumed),
                    static_cast<unsigned long long>(t.sceneNotThere), static_cast<unsigned long long>(t.ignoredLikeOriginal), static_cast<unsigned long long>(t.unhandled)));
    }
}

void GameMessageAudit::setLogSink(LogSink sink) { s_sink = sink; }

void GameMessageAudit::reset()
{
    State &s = state();
    s.tallies.clear();
    s.logged.clear();
    s.unhandled = 0;
}
