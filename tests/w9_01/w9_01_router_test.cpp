// w9_01_router_test.cpp -- GameMessageRouter (the MessageDispatch route of the object stream).
//
// The router connects the sink's message names to MessageDispatch; the envelope GameNetwork's connections emit reaches the sink with the exact packed bytes, a
// name nobody connected to is not delivered (the original drops it too), ConnectionServerConnectionOpened starts a new sink, syncNames connects names added later,
// remove disconnects.  GameMessageEnvelope IS a MessageDispatch::Message<Archive::ByteStream> (as in the original): a receiver that reads the payload of a
// Message<ByteStream> (CuiLoginManager's Listener) and one that casts to the envelope see the same bytes.
#include "TestHarness.h"
#include "PerThreadData.h"

#include "ByteStream.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "GameMessageRouter.h"
#include "GameNetworkMessage.h"
#include "GroundSceneMessages.h"
#include "Message.h"
#include "Receiver.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    struct FakeSink : public WorldSink
    {
        virtual void handleMessage(const uint8_t *data, size_t size) { received.push_back(std::vector<uint8_t>(data, data + size)); }
        virtual std::vector<std::string> handledNames() const { return names; }
        std::vector<std::vector<uint8_t> > received;
        std::vector<std::string> names;
    };
    int g_created = 0;
    FakeSink *g_last = 0;
    bool g_sceneActive = false;
    bool sceneActive() { return g_sceneActive; }
    WorldSink *makeFake()
    {
        ++g_created;
        g_last = new FakeSink;
        g_last->names.push_back("AlphaMessage");
        g_last->names.push_back("BetaMessage");
        return g_last;
    }

    std::vector<uint8_t> packedBytes(const char *name)
    {
        const GameNetworkMessage message(name);
        const Archive::ByteStream b = message.pack();
        return std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize());
    }

    // a receiver that reads the payload the way CuiLoginManager::Listener::receiveMessage does
    class PayloadReader : public MessageDispatch::Receiver
    {
    public:
        PayloadReader() : MessageDispatch::Receiver(), payloadCasts(0), envelopeCasts(0) { connectToMessage("AlphaMessage"); }
        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
            if (const PayloadMessage *const p = dynamic_cast<const PayloadMessage *>(&message))
            {
                ++payloadCasts;
                payload.assign(p->getValue().getBuffer(), p->getValue().getBuffer() + p->getValue().getSize());
            }
            if (dynamic_cast<const GameMessageEnvelope *>(&message))
                ++envelopeCasts;
        }
        int payloadCasts, envelopeCasts;
        std::vector<uint8_t> payload;
    };

    void emitEnvelope(MessageDispatch::Emitter &emitter, const char *name)
    {
        const GameNetworkMessage message(name);
        GameMessageEnvelope envelope(message);
        emitter.emitMessage(envelope);
    }

    void testRouter()
    {
        std::printf("-- GameMessageRouter\n");
        MessageDispatch::Emitter emitter;
        CHECK(!GameMessageRouter::isInstalled());
        CHECK(GameMessageRouter::world() == 0);
        GameMessageRouter::install(&makeFake);
        CHECK(GameMessageRouter::isInstalled());
        CHECK_EQ(g_created, 1);
        WorldSink *const first = GameMessageRouter::world();
        CHECK(first != 0 && first == g_last);
        GameMessageRouter::install(&makeFake);   // idempotent
        CHECK_EQ(g_created, 1);

        PayloadReader reader;
        emitEnvelope(emitter, "AlphaMessage");
        CHECK_EQ(g_last->received.size(), static_cast<size_t>(1));
        CHECK(!g_last->received.empty() && g_last->received[0] == packedBytes("AlphaMessage"));
        CHECK_EQ(reader.payloadCasts, 1);                                     // the envelope IS a Message<ByteStream>
        CHECK_EQ(reader.envelopeCasts, 1);
        CHECK(reader.payload == packedBytes("AlphaMessage"));                 // ... with the packed message as payload
        CHECK_EQ(GameMessageRouter::getRoutedCount(), static_cast<uint64_t>(1));

        emitEnvelope(emitter, "GammaMessage");                                  // nobody connected to it
        CHECK_EQ(g_last->received.size(), static_cast<size_t>(1));

        // a message of a connected name that is not an envelope cannot be delivered
        {
            const MessageDispatch::MessageBase plain("BetaMessage");
            emitter.emitMessage(plain);
        }
        CHECK_EQ(g_last->received.size(), static_cast<size_t>(1));
        CHECK_EQ(GameMessageRouter::getDroppedCount(), static_cast<uint64_t>(1));

        // names added to the sink later are connected by syncNames
        g_last->names.push_back("GammaMessage");
        GameMessageRouter::syncNames();
        emitEnvelope(emitter, "GammaMessage");
        CHECK_EQ(g_last->received.size(), static_cast<size_t>(2));

        // ConnectionServerConnectionOpened: a new sink for the new session (the old one is gone)
        {
            const MessageDispatch::MessageBase opened("ConnectionServerConnectionOpened");
            emitter.emitMessage(opened);
        }
        CHECK_EQ(g_created, 2);
        CHECK(GameMessageRouter::world() == g_last);
        emitEnvelope(emitter, "BetaMessage");
        CHECK_EQ(g_last->received.size(), static_cast<size_t>(1));

        GameMessageRouter::remove();
        CHECK(!GameMessageRouter::isInstalled());
        CHECK(GameMessageRouter::world() == 0);
        emitEnvelope(emitter, "AlphaMessage");                                  // the router is gone: nothing connects the sink any more (the reader is its own receiver)
        CHECK_EQ(GameMessageRouter::getRoutedCount(), static_cast<uint64_t>(3));
    }

    // The original's object-message receiver belongs to GroundScene. Late messages after
    // logout must not create world objects while terrain is absent; messages from the new
    // session are accepted as soon as that scene exists, without leaking the previous sink.
    void testSceneLifetime()
    {
        MessageDispatch::Emitter emitter;
        g_sceneActive = false;
        GameMessageRouter::install(&makeFake);
        const std::vector<std::string> sceneNames = {"AlphaMessage", "BetaMessage"};
        GameMessageRouter::setWorldActivePredicate(&sceneActive, sceneNames);
        g_last->names.push_back("GammaMessage");
        GameMessageRouter::syncNames();
        emitEnvelope(emitter, "GammaMessage"); // another manager's handler stays active
        CHECK_EQ(g_last->received.size(), static_cast<size_t>(1));
        g_last->received.clear();
        emitEnvelope(emitter, "AlphaMessage");
        CHECK(g_last->received.empty());
        g_sceneActive = true;
        emitEnvelope(emitter, "AlphaMessage");
        CHECK_EQ(g_last->received.size(), static_cast<size_t>(1));

        g_sceneActive = false; // logout has removed the old GroundScene and its terrain
        emitEnvelope(emitter, "BetaMessage");
        CHECK_EQ(g_last->received.size(), static_cast<size_t>(1));
        const MessageDispatch::MessageBase opened("ConnectionServerConnectionOpened");
        emitter.emitMessage(opened);
        CHECK(g_last->received.empty());
        emitEnvelope(emitter, "BetaMessage"); // still between scenes
        CHECK(g_last->received.empty());
        g_sceneActive = true; // scene is constructed and terrain is ready
        emitEnvelope(emitter, "AlphaMessage");
        emitEnvelope(emitter, "BetaMessage");
        CHECK_EQ(g_last->received.size(), static_cast<size_t>(2));
        CHECK(g_last->received[0] == packedBytes("AlphaMessage"));
        CHECK(g_last->received[1] == packedBytes("BetaMessage"));
        GameMessageRouter::remove();
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    testRouter();
    testSceneLifetime();
    std::printf("w9_01_router_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
