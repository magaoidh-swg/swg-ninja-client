// GameMessageRouter.cpp -- see GameMessageRouter.h.
#include "GameMessageRouter.h"

#include "GameMessageEnvelope.h"
#include "Receiver.h"

#include <memory>
#include <set>

namespace
{
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver() {}
        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message);
        std::set<std::string> connected;
    };

    Listener *s_listener = 0;
    WorldSink *s_world = 0;
    GameMessageRouter::SinkFactory s_factory = 0;
    bool (*s_worldActive)() = 0;
    std::set<unsigned long> s_sceneMessageTypes;
    std::set<unsigned long> s_connectedTypes;    // the types the listener is connected to (audit)
    std::set<unsigned long> s_parseOnlyTypes;    // the connected types the sink only parses (audit)
    uint64_t s_routed = 0;
    uint64_t s_dropped = 0;

    void connectName(const std::string &name)
    {
        if (s_listener->connected.insert(name).second)
            s_listener->connectToMessage(name.c_str());
        s_connectedTypes.insert(MessageDispatch::MessageBase::makeMessageTypeFromString(name.c_str()));
    }

    void Listener::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
    {
        if (message.isType("ConnectionServerConnectionOpened"))
        {
            GameMessageRouter::resetWorld();
            return;
        }
        const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
        if (!envelope || !s_world)
        {
            ++s_dropped;
            return;
        }
        // The original GroundScene registers its object-message receiver at scene
        // initialization and removes it when the scene is destroyed.
        // Keep this permanent reconstruction listener from acting outside that lifetime.
        if (s_worldActive && s_sceneMessageTypes.count(message.getType()) && !s_worldActive())
        {
            ++s_dropped;
            return;
        }
        const Archive::ByteStream &bytes = envelope->getBytes();
        s_world->handleMessage(bytes.getBuffer(), bytes.getSize());
        ++s_routed;
    }
}

namespace GameMessageRouter
{
    void install(SinkFactory factory)
    {
        if (s_listener)
            return;
        s_factory = factory;
        s_world = factory();
        s_listener = new Listener;
        s_listener->connectToMessage("ConnectionServerConnectionOpened");
        s_listener->connected.insert("ConnectionServerConnectionOpened");
        s_connectedTypes.insert(MessageDispatch::MessageBase::makeMessageTypeFromString("ConnectionServerConnectionOpened"));
        syncNames();
    }

    void remove()
    {
        delete s_listener;
        s_listener = 0;
        delete s_world;
        s_world = 0;
        s_factory = 0;
        s_worldActive = 0;
        s_sceneMessageTypes.clear();
        s_connectedTypes.clear();
        s_parseOnlyTypes.clear();
    }

    bool isInstalled() { return s_listener != 0; }
    WorldSink *world() { return s_world; }

    void syncNames()
    {
        if (!s_listener || !s_world)
            return;
        const std::vector<std::string> names = s_world->handledNames();
        for (size_t i = 0; i < names.size(); ++i)
            connectName(names[i]);
        s_parseOnlyTypes.clear();
        const std::vector<std::string> parseOnly = s_world->parseOnlyNames();
        for (size_t i = 0; i < parseOnly.size(); ++i)
            s_parseOnlyTypes.insert(MessageDispatch::MessageBase::makeMessageTypeFromString(parseOnly[i].c_str()));
    }

    void resetWorld()
    {
        if (!s_listener)
            return;
        delete s_world;
        s_world = s_factory();
        syncNames();
    }

    void setWorldActivePredicate(bool (*predicate)(), const std::vector<std::string> &sceneMessageNames)
    {
        s_worldActive = predicate;
        s_sceneMessageTypes.clear();
        for (size_t i = 0; i < sceneMessageNames.size(); ++i)
            s_sceneMessageTypes.insert(MessageDispatch::MessageBase::makeMessageTypeFromString(sceneMessageNames[i].c_str()));
    }

    const std::vector<std::string> &sceneObjectMessageNames()
    {
        static const std::vector<std::string> s_names = {
            "SceneCreateObjectByCrc", "SceneCreateObjectByName", "SceneEndBaselines", "SceneDestroyObject", "BaselinesMessage", "DeltasMessage",
            "UpdateContainmentMessage", "UpdateTransformMessage", "UpdateTransformWithParentMessage", "UpdatePvpStatusMessage", "UpdateCellPermissionMessage"};
        return s_names;
    }

    uint64_t getRoutedCount() { return s_routed; }
    uint64_t getDroppedCount() { return s_dropped; }

    Role roleOf(unsigned long type)
    {
        if (!s_listener || !s_world || s_connectedTypes.count(type) == 0)
            return RoleNone;
        if (s_parseOnlyTypes.count(type) != 0)
            return RoleParseOnly;
        if (s_worldActive && s_sceneMessageTypes.count(type) != 0 && !s_worldActive())
            return RoleActsSceneInactive;
        return RoleActs;
    }

    const MessageDispatch::Receiver *listenerReceiver() { return s_listener; }
}
