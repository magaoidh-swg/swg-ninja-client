// GameMessageAudit.h -- who consumes the application messages the server sends: the classification behind the "no receiver" diagnostic of
// ClientGameNetworkConnection::onReceive.  Not in the original: the 2005 client drops a message nobody connected to
// without a word; this client reports the messages that a receiver of the ORIGINAL would have acted on and that nothing here acts on.
//
// Asking only the connection's own MessageDispatch::Emitter whether a receiver is registered for the message type is not enough.  Nearly every receiver
// of the client (GameNetwork's Listener, CuiLoginManager, the scene's receiver, the chat / mail / customer service / auction / trade
// listeners ...) is connected globally, through Receiver::connectToMessage -> MessageManager::addReceiver, and MessageManager::emitMessage
// (called at the end of Emitter::emitMessage) delivers to them; the emitter's own list is nearly always empty, so ~35 handled types would be reported on
// every login.  A message type is consumed here when any of these acts on it:
//   * a receiver on the connection's emitter (Receiver::connectToEmitter)
//   * a receiver connected through the MessageManager (Receiver::connectToMessage) other than the router's listener, or a static callback (connectToMessage(name, fn)),
//   * the router's listener (GameMessageRouter) with a sink that acts on the type (the object stream store; its parse-and-count entries do not count), while the scene
//     exists for the scene object messages (the original's scene receiver is created by GroundScene::init and removed with the scene)
//   * the connection itself (ConnectionServerConnection::onReceive answers the lag messages before the emitter sees them).
// A message nothing consumes is judged against the original: OriginalMessageReceivers.inc lists the names the original connects a receiver to.  A name that is not there
// (ChatServerStatus, ChatOnGetFriendsList, ChatOnGetIgnoreList: Core3 sends them, the 2005 client has no receiver and no string for them) or whose receiver does nothing
// (AiDebugString, SaveTextOnClient: the scene receiver tests the name and skips it) is dropped by the original too; a name the original acts on is an UNHANDLED message,
// the only kind logged as UNIMPLEMENTED.
#ifndef SWG_CLIENT_GAME_GAMENETWORK_GAMEMESSAGEAUDIT_H
#define SWG_CLIENT_GAME_GAMENETWORK_GAMEMESSAGEAUDIT_H

#include "GameMessageRouter.h"

#include <cstdint>
#include <string>
#include <vector>

namespace MessageDispatch
{
    class Emitter;
}

namespace GameMessageAudit
{
    enum Disposition
    {
        DispositionConsumed = 0,         // something acts on the message
        DispositionSceneNotThere,        // only the scene object receiver would act on it and no scene exists: dropped, as the original does
        DispositionIgnoredLikeOriginal,  // nothing acts on it, and the original's receiver for it does nothing or does not exist
        DispositionUnhandled             // nothing acts on it, but the original connects a receiver that acts: a gap of the reconstruction
    };

    struct Verdict
    {
        Verdict();
        uint32_t type;
        const char *name;                         // "" when the project does not know the name of the crc
        Disposition disposition;
        unsigned emitterReceivers;                // receivers connected to the emitter for the type
        unsigned managerReceivers;                // receivers connected through the MessageManager (the router's listener not counted)
        unsigned staticCallbacks;                 // MessageManager static callbacks
        const char *connectionConsumer;           // the connection class that acts on it itself, or NULL
        GameMessageRouter::Role routerRole;       // what the router's listener does with the type
        uint32_t originalAddress;                 // the lowest function of the original that connects a receiver for the name; 0 = the original connects none
        bool originalIgnores;                     // the original connects the name but the receiver does nothing for it
        bool parsedByStore;                       // only the object stream store parses it (routerRole == RoleParseOnly)
    };

    // The verdict for one message type about to be emitted on `emitter`.  `connectionConsumer` names the connection class that has acted on the message already.
    Verdict classify(const MessageDispatch::Emitter &emitter, uint32_t type, const char *connectionConsumer = 0);

    // The name of a message type (GameMessageNames.inc), "" when unknown.
    const char *nameOf(uint32_t type);
    // Whether the original connects a receiver for the name of the type (OriginalMessageReceivers.inc): its address, 0 when it connects none.
    uint32_t originalReceiverAddress(uint32_t type);
    // The names the original connects a receiver to whose receiver does nothing (skips them): AiDebugString, SaveTextOnClient, UpdatePostureMessage.
    bool originalIgnores(uint32_t type);
    // The rows of the generated tables (for the tests: the crc of every row must be the Crc of its name).
    struct OriginalRow
    {
        const char *name;
        uint32_t crc;
        uint32_t address;
        unsigned connectingFunctions;
    };
    const OriginalRow *originalRows();
    size_t originalRowCount();
    const char *const *knownNames();
    size_t knownNameCount();

    // The text of the log line for a verdict (the same words the diagnostic uses).
    std::string describe(const Verdict &verdict);

    // Called by ClientGameNetworkConnection::onReceive for every application message before it is emitted: classifies, tallies and logs the first message of each type
    // per disposition (UNIMPLEMENTED only for DispositionUnhandled).
    void noteReceived(const MessageDispatch::Emitter &emitter, uint32_t type, const char *connectionConsumer = 0);

    struct Tally
    {
        uint32_t type;
        std::string name;
        uint64_t received;
        uint64_t consumed;
        uint64_t sceneNotThere;
        uint64_t ignoredLikeOriginal;
        uint64_t unhandled;
    };
    std::vector<Tally> tallies();                 // one entry per type received, ordered by name (then type)
    uint64_t unhandledMessageCount();             // messages of DispositionUnhandled so far
    // One log line per received type (the "ClientGame/logMessageRouting" debug flag writes it when the connection layer is removed).
    void writeSummary();

    // The sink of the log lines (default Log::write); NULL restores it.  The tests read the lines through it.
    typedef void (*LogSink)(const char *line);
    void setLogSink(LogSink sink);
    void reset();                                 // forgets the tallies and the "already logged" marks
}

#endif
