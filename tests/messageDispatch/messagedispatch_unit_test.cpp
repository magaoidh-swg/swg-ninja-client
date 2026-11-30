// messagedispatch_unit_test.cpp -- behaviour tests of MessageDispatch (Message, Emitter, Receiver,
// GlobalFunctionReceiver, MessageManager, Transceiver, Callback). Expected behaviour comes from the original client
// and, for the Transceiver template, from its emitMessage instantiation of a process-wide transceiver.
#include "Crc.h"
#include "Emitter.h"
#include "Message.h"
#include "MessageManager.h"
#include "Receiver.h"
#include "TestHarness.h"
#include "Transceiver.h"

#include <string>
#include <vector>

using namespace MessageDispatch;

namespace
{
    std::vector<std::string> g_log;

    class LogReceiver : public Receiver
    {
    public:
        explicit LogReceiver(const char *n) : name(n) {}
        void receiveMessage(const Emitter &, const MessageBase &message) override
        {
            g_log.push_back(name + ":" + std::to_string(message.getType()));
            if (onReceive)
                onReceive(*this, message);
        }
        std::string name;
        void (*onReceive)(LogReceiver &, const MessageBase &) = nullptr;
    };

    void globalFn(const Emitter &, const MessageBase &m) { g_log.push_back("fn:" + std::to_string(m.getType())); }
    void staticCb(const Emitter &, const MessageBase &m) { g_log.push_back("cb:" + std::to_string(m.getType())); }
}

static void testMessageBase()
{
    MessageBase a("ObjectMenuRequest");
    CHECK_EQ(a.getType(), static_cast<unsigned long>(Crc::calculate("ObjectMenuRequest")));
    CHECK_EQ(MessageBase::makeMessageTypeFromString(nullptr), 0ul);
    CHECK_EQ(MessageBase::makeMessageTypeFromString(""), 0ul);   // CRC of the empty string
    CHECK(a.isType("ObjectMenuRequest"));
    CHECK(!a.isType("objectmenurequest"));   // the hash is case sensitive
    a.setType(5ul);
    CHECK_EQ(a.getType(), 5ul);
    a.setType("x");
    CHECK_EQ(a.getType(), static_cast<unsigned long>(Crc::calculate("x")));
    Message<int> m("t", 42);
    CHECK_EQ(m.getValue(), 42);
    Message<int> copy(m);
    CHECK_EQ(copy.getType(), m.getType());
    copy.setValue(7);
    CHECK_EQ(m.getValue(), 42);
}

static void testEmitterReceiver()
{
    g_log.clear();
    const unsigned long tA = MessageBase::makeMessageTypeFromString("A");
    const unsigned long tB = MessageBase::makeMessageTypeFromString("B");
    {
        Emitter e;
        LogReceiver r1("r1"), r2("r2");
        r1.connectToEmitter(e, "A");
        r2.connectToEmitter(e, "A");
        r2.connectToEmitter(e, "B");
        CHECK(e.hasReceiver(r1, tA));
        CHECK(!e.hasReceiver(r1, tB));
        CHECK(e.hasReceiver(r2));

        e.emitMessage(MessageBase("A"));
        // ascending pointer order == the order of the set: both orders are fine, but both receivers get it exactly once
        CHECK_EQ(g_log.size(), static_cast<size_t>(2));
        g_log.clear();
        e.emitMessage(MessageBase("B"));
        CHECK_EQ(g_log.size(), static_cast<size_t>(1));
        CHECK_EQ(g_log[0], std::string("r2:") + std::to_string(tB));
        g_log.clear();
        e.emitMessage(MessageBase("C"));
        CHECK(g_log.empty());

        // disconnecting from one type keeps the emitter connection while another type is still registered
        r2.disconnectFromEmitter(e, "A");
        CHECK(e.hasReceiver(r2));
        r2.disconnectFromEmitter(e, "B");
        CHECK(!e.hasReceiver(r2));
        g_log.clear();
        e.emitMessage(MessageBase("A"));
        CHECK_EQ(g_log.size(), static_cast<size_t>(1));
    }

    // a receiver that is destroyed unregisters itself from its emitters; an emitter that is destroyed from its receivers
    g_log.clear();
    Emitter e;
    {
        LogReceiver gone("gone");
        gone.connectToEmitter(e, "A");
        CHECK(e.hasReceiver(gone));
    }
    e.emitMessage(MessageBase("A"));
    CHECK(g_log.empty());
    LogReceiver keep("keep");
    {
        Emitter shortLived;
        keep.connectToEmitter(shortLived, "A");
    }
    // keep forgot the emitter (emitterDestroyed): disconnecting must not touch a dead emitter -- nothing to assert but no crash
    keep.disconnectAll();
}

static void testDuringEmit()
{
    g_log.clear();
    Emitter e;
    LogReceiver r1("r1"), r2("r2");
    r1.connectToEmitter(e, "A");
    // r1 connects r2 while A is delivered: the delivery loop works on a copy, r2 is only reached by the NEXT message
    r1.onReceive = [](LogReceiver &, const MessageBase &) {};
    static LogReceiver *s_r2 = &r2;
    static Emitter *s_e = &e;
    r1.onReceive = [](LogReceiver &, const MessageBase &) { s_r2->connectToEmitter(*s_e, "A"); };
    e.emitMessage(MessageBase("A"));
    CHECK_EQ(g_log.size(), static_cast<size_t>(1));
    g_log.clear();
    r1.onReceive = nullptr;
    e.emitMessage(MessageBase("A"));
    CHECK_EQ(g_log.size(), static_cast<size_t>(2));

    // a receiver that disconnects itself while the copy is being delivered still receives the current message
    g_log.clear();
    r1.onReceive = [](LogReceiver &r, const MessageBase &) { r.disconnectFromEmitter(*s_e, "A"); };
    e.emitMessage(MessageBase("A"));
    CHECK_EQ(g_log.size(), static_cast<size_t>(2));
    r1.onReceive = nullptr;
    g_log.clear();
    e.emitMessage(MessageBase("A"));
    CHECK_EQ(g_log.size(), static_cast<size_t>(1));
    CHECK_EQ(g_log[0].substr(0, 2), std::string("r2"));
}

static void testMessageManager()
{
    g_log.clear();
    Emitter e1, e2;
    GlobalFunctionReceiver gfr(&globalFn);
    gfr.connectToMessage("G");
    CHECK(gfr.getHasTargets());
    connectToMessage("G", &staticCb);

    // a global receiver sees the message of EVERY emitter; the static callback runs after the receivers
    e1.emitMessage(MessageBase("G"));
    e2.emitMessage(MessageBase("G"));
    const std::string t = std::to_string(MessageBase::makeMessageTypeFromString("G"));
    CHECK_EQ(g_log.size(), static_cast<size_t>(4));
    CHECK_EQ(g_log[0], "fn:" + t);
    CHECK_EQ(g_log[1], "cb:" + t);

    // when the emitter itself has the receiver registered for the type the global copy is suppressed (no double delivery)
    g_log.clear();
    gfr.connectToEmitter(e1, "G");
    e1.emitMessage(MessageBase("G"));
    CHECK_EQ(g_log.size(), static_cast<size_t>(2));   // once as the emitter's receiver, plus the static callback
    g_log.clear();
    e2.emitMessage(MessageBase("G"));
    CHECK_EQ(g_log.size(), static_cast<size_t>(2));   // e2: global receiver + callback

    gfr.disconnectFromEmitter(e1, "G");
    gfr.disconnectFromMessage("G");
    g_log.clear();
    e2.emitMessage(MessageBase("G"));
    CHECK_EQ(g_log.size(), static_cast<size_t>(1));   // only the callback
    // destroying a receiver removes it from the manager
    {
        LogReceiver temp("temp");
        temp.connectToMessage("H");
    }
    g_log.clear();
    e1.emitMessage(MessageBase("H"));
    CHECK(g_log.empty());
}

namespace
{
    struct TInt
    {
        std::vector<int> got;
        void onInt(int v) { got.push_back(v); }
    };
    struct TOther
    {
        std::vector<int> got;
        void onInt(int v) { got.push_back(v * 10); }
    };
}

static void testTransceiver()
{
    // direct connection: Callback::connect(source, object, member)
    {
        Transceiver<int> source;
        TInt a;
        TOther b;
        Callback cb;
        cb.connect(source, a, &TInt::onInt);
        cb.connect(source, b, &TOther::onInt);
        source.emitMessage(3);
        source.emitMessage(4);
        CHECK(a.got == (std::vector<int>{ 3, 4 }));
        CHECK(b.got == (std::vector<int>{ 30, 40 }));
        cb.disconnect(source, a, &TInt::onInt);
        source.emitMessage(5);
        CHECK(a.got.size() == 2);
        CHECK(b.got.size() == 3);
    }

    // anonymous connection: receives the emission of every transceiver of its message type
    {
        Transceiver<int> s1, s2;
        TInt any;
        {
            Callback cb;
            cb.connect(any, &TInt::onInt);
            s1.emitMessage(1);
            s2.emitMessage(2);
            CHECK(any.got == (std::vector<int>{ 1, 2 }));
            cb.disconnect<int, TInt>(any, &TInt::onInt);
            s1.emitMessage(3);
            CHECK_EQ(any.got.size(), static_cast<size_t>(2));
            cb.connect(any, &TInt::onInt);
        }
        // the Callback was destroyed: the OwnedTransceiver is gone and removed from the global list
        s1.emitMessage(4);
        CHECK_EQ(any.got.size(), static_cast<size_t>(2));
    }

    // destroying the SOURCE first: the callback's receiver must not be touched afterwards
    {
        TInt a;
        Callback cb;
        {
            Transceiver<int> source;
            cb.connect(source, a, &TInt::onInt);
            source.emitMessage(1);
        }
        CHECK_EQ(a.got.size(), static_cast<size_t>(1));
    }

    // free emitMessage<T>: process wide transceiver, anonymous receivers see it
    {
        TInt a;
        Callback cb;
        cb.connect(a, &TInt::onInt);
        MessageDispatch::emitMessage<int>(9);
        CHECK(a.got == (std::vector<int>{ 9 }));
    }

    // connecting while the source is dispatching is deferred until the dispatch ends (pendingAdds)
    {
        struct Reconnect
        {
            Transceiver<int> *source;
            Callback *cb;
            TInt *late;
            int calls = 0;
            void onInt(int)
            {
                ++calls;
                if (calls == 1)
                    cb->connect(*source, *late, &TInt::onInt);
            }
        };
        Transceiver<int> source;
        Callback cb;
        TInt late;
        Reconnect r;
        r.source = &source;
        r.cb = &cb;
        r.late = &late;
        cb.connect(source, r, &Reconnect::onInt);
        source.emitMessage(1);   // the late receiver is added during this dispatch ...
        CHECK(late.got.empty());   // ... but did not get the message
        source.emitMessage(2);
        CHECK(late.got == (std::vector<int>{ 2 }));
    }

    // a receiver removed during the dispatch is skipped for the rest of it and detached afterwards
    {
        struct Killer
        {
            Callback *cb = nullptr;
            Transceiver<int> *source = nullptr;
            TInt *victim = nullptr;
            void onInt(int)
            {
                cb->disconnect(*source, *victim, &TInt::onInt);
            }
        };
        Transceiver<int> source;
        Callback cbKiller, cbVictim;
        TInt victim;
        Killer k;
        k.cb = &cbVictim;
        k.source = &source;
        k.victim = &victim;
        cbKiller.connect(source, k, &Killer::onInt);   // first in the list
        cbVictim.connect(source, victim, &TInt::onInt);
        source.emitMessage(1);
        // the victim's OwnedTransceiver was deleted by the disconnect (the removal is queued while locked): not delivered
        CHECK(victim.got.empty());
        source.emitMessage(2);
        CHECK(victim.got.empty());
    }
}

int main()
{
    testMessageBase();
    testEmitterReceiver();
    testDuringEmit();
    testMessageManager();
    testTransceiver();
    std::printf("messagedispatch_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
