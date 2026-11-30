// ClientCommandQueue.h -- the client side of the server command queue ("static class" in the original).
//
#ifndef SWG_CLIENT_GAME_COMMAND_CLIENTCOMMANDQUEUE_H
#define SWG_CLIENT_GAME_COMMAND_CLIENTCOMMANDQUEUE_H

#include "ClientCommandQueueEntry.h"
#include "Command.h"
#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>

class ClientCommandQueue
{
public:
    typedef ClientCommandQueueEntry Entry;

    struct Messages
    {
        // emitted after a command was stored: payload = (sequenceId, entry in the map)
        struct Added
        {
            typedef std::pair<uint32_t, const Entry *> Payload;
        };
        // emitted by handleCommandRemoved BEFORE the entry is erased
        struct Removing
        {
            struct Payload
            {
                Payload(uint32_t sequenceId_, float waitTime_, const Entry *commandEntry_, int status_, int statusDetail_)
                    : sequenceId(sequenceId_), waitTime(waitTime_), commandEntry(commandEntry_), status(status_), statusDetail(statusDetail_) {}
                uint32_t     sequenceId;        // [0]
                float        waitTime;          // [1]
                const Entry *commandEntry;      // [2]
                int          status;            // [3]  Command::ErrorCode
                int          statusDetail;      // [4]
            };
        };
    };

    typedef std::map<uint32_t, Entry> EntryMap;

    // C++ implementation of a client-side command (Command::m_cppHook, called from executeClientCommands as
    //   hook(command, &actor, &target, &params) with the cdecl convention)
    typedef void(__cdecl *CommandCppFunc)(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);

    // Services of the game the queue depends on.  The original reaches them through static functions of classes that are outside this
    // package; the function each member stands for is named next to it.
    class Host
    {
    public:
        virtual ~Host() {}
        virtual bool hasPlayer() const = 0;                                   // Game::getPlayer != 0
        virtual bool hasPlayerCreature() const = 0;                           // Game::getPlayerCreature != 0
        virtual NetworkId getPlayerNetworkId() const = 0;                     // Object::getNetworkId
        virtual NetworkId getPlayerIntendedTarget() const = 0;                // CreatureObject intended target (the cached id at +0x598)
        virtual NetworkId findObjectByName(const Unicode::String &name) const = 0;   // search for an object of that name around the player,
                                                                              // unlimited range; null id when none
        virtual bool isTestIoWinMode() const = 0;                             // Game flag, set by Game::install for the io-win test mode
                                                                              // commands are queued but not sent to the server
        virtual void sendCommandToServer(uint32_t sequenceId, uint32_t commandHash, const NetworkId &target, const Unicode::String &params) = 0;
        virtual void sendRemoveToServer(uint32_t sequenceId) = 0;             // message 0x117; sequenceId 0 = everything
        virtual void sendSystemMessage(const Unicode::String &text) = 0;      // CuiSystemMessageManager::sendFakeSystemMessage(text, false)
        // Localizes a prose package {stringId, actor (%TU), target (%TT), other (%TO)}: localizeProse for the three plain-text tokens,
        // localizeProseTargetStringId for the package that carries a StringId in the target token.
        virtual Unicode::String localizeProse(const StringId &stringId, const Unicode::String &actor, const Unicode::String &target,
                                              const Unicode::String &other) = 0;
        virtual Unicode::String localizeProseTargetStringId(const StringId &stringId, const StringId &target) = 0;
        virtual Unicode::String localize(const StringId &id) = 0;             // StringId::localize
        virtual bool tryLocalize(const StringId &id, Unicode::String &result) = 0;   // StringId::localize(String &): false and result untouched when the
                                                                              // string table has no such entry (used for the command names, table "cmd_n")
        virtual Unicode::String getLocomotionText(int locomotion) = 0;        // localized locomotion name (StringId::localize)
        virtual Unicode::String getStateText(int state) = 0;                  // localized state name (StringId::localize)
    };

    static void setHost(Host *host);
    static Host *getHost();

    static void install();
    static bool isInstalled();

    // returns the sequence id (0 when nothing was queued or the queue was full)
    static uint32_t enqueueCommand(const Command &command, const NetworkId &targetId, const Unicode::String &params, bool suppressServerMessage = false,
                                   uint32_t sequenceId = 0);
    static uint32_t enqueueCommand(uint32_t commandHash, const NetworkId &targetId, const Unicode::String &params, bool suppressServerMessage = false,
                                   uint32_t sequenceId = 0);
    static uint32_t enqueueCommand(const std::string &commandName, const NetworkId &targetId, const Unicode::String &params);

    static void determineTarget(const Unicode::String &params, NetworkId &target, Unicode::String &processedParams);

    static void removeCommand(uint32_t sequenceId);
    static void clear();
    static const EntryMap &get();
    static const Entry *findEntry(uint32_t sequenceId);
    static void handleCommandRemoved(uint32_t sequenceId, float waitTime, int status = Command::CEC_Success, int statusDetail = 0);
    static void generateCommandRemovedMessage(Unicode::String &result, const Command &command, int status, int statusDetail);
    static void executeClientCommands();
    static void update(float time);

    static bool isFull();
    static float getQueuePressure();
    static bool isClientOnlyCommand(const Command &command);
    static uint32_t nextSequenceId();

    // test support: forget everything (not in the original)
    static void resetForTest();
};

#endif
