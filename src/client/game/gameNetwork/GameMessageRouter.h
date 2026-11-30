// GameMessageRouter.h -- routes every message GameNetwork's connections emit to the in-world object stream consumer through MessageDispatch.
//
//
// The sink lives as long as the connection server session: ConnectionServerConnectionOpened starts a new one (LoginFlow's GameSession owned one per login).
#ifndef SWG_CLIENT_GAME_GAMENETWORK_GAMEMESSAGEROUTER_H
#define SWG_CLIENT_GAME_GAMENETWORK_GAMEMESSAGEROUTER_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace MessageDispatch
{
    class Receiver;
}

// The consumer of the object stream (GroundSceneMessages in the executable)
class WorldSink
{
public:
    virtual ~WorldSink() {}
    // one application message (u16 member count, u32 type, members); must not throw
    virtual void handleMessage(const uint8_t *data, size_t size) = 0;
    // the message type names the sink handles; the router connects to them
    virtual std::vector<std::string> handledNames() const = 0;
    // the subset of handledNames() the sink only parses and counts (the object stream store's regNoop entries): it keeps no state and does nothing for them, so
    // the routing audit (GameMessageAudit) does not count the sink as a consumer of these types.  Default: none.
    virtual std::vector<std::string> parseOnlyNames() const { return std::vector<std::string>(); }
};

namespace GameMessageRouter
{
    typedef WorldSink *(*SinkFactory)();

    // creates the sink with the factory and connects to its message names and to ConnectionServerConnectionOpened (which replaces the sink).  Idempotent.
    void install(SinkFactory factory);
    void remove();
    bool isInstalled();

    // the sink of the current connection server session (NULL before install)
    WorldSink *world();
    // connects to the names the sink handles now (names added after install); idempotent
    void syncNames();
    // starts a new sink (what ConnectionServerConnectionOpened does)
    void resetWorld();
    // Optional lifetime guard for the permanent reconstruction router. When set,
    // named scene messages are delivered only while the original scene receiver would exist.
    // The connection-open event is always processed so the old sink is replaced.
    void setWorldActivePredicate(bool (*predicate)(), const std::vector<std::string> &sceneMessageNames);
    // the scene-object messages the original GroundScene receiver handles: the set the production gate uses (GameNetworkBindings) and the
    // captured-session tests check
    const std::vector<std::string> &sceneObjectMessageNames();

    // messages delivered to the sink / envelopes that could not be delivered (no envelope payload or no sink)
    uint64_t getRoutedCount();
    uint64_t getDroppedCount();

    // What the router's listener does with a message type (the routing audit)
    //   RoleNone              the listener is not connected to the type
    //   RoleParseOnly         connected, but the sink only parses and counts the type (WorldSink::parseOnlyNames)
    //   RoleActsSceneInactive connected and acting, but the type is one of the scene object messages and no scene exists now (the predicate of
    //                         setWorldActivePredicate): the router drops the message, as the original does without a GroundScene receiver
    //   RoleActs              connected and acting
    enum Role { RoleNone = 0, RoleParseOnly, RoleActsSceneInactive, RoleActs };
    Role roleOf(unsigned long type);
    // the listener as a MessageDispatch receiver (NULL before install); MessageManager::getConsumers lists it among the receivers of the types it is connected to
    const MessageDispatch::Receiver *listenerReceiver();

    // Message types that appear in the captures of the original client and have no receiver yet.  `name` is the message type
    // name, `owner` names the part of the client that is to connect its Listener to MessageDispatch.
    struct PendingReceiver
    {
        const char *name;
        const char *owner;
    };
    const PendingReceiver *pendingReceivers();
    size_t pendingReceiverCount();
}

#endif
