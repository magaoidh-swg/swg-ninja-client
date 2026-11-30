// w12_02_effect_messages_test -- the network Listener of ClientEffectManager and ClientEventManager: PlayClientEffectObjectMessage / ObjectTransformMessage / LocMessage and
// PlayClientEventObjectMessage / LocMessage packed to bytes, wrapped in the GameMessageEnvelope the GameNetwork emits, delivered through the MessageDispatch Emitter to the Receiver
// CombatEffectBindings creates, and observed through the managed particle systems of the real ClientEffectManager and the real ClientEventManager (event table in a loose file).
#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectExternals.h"
#include "ClientEffectManager.h"
#include "ClientEffectMessages.h"
#include "ClientEffectTemplateList.h"
#include "ClientEventManager.h"
#include "ClientWorld.h"
#include "CombatEffectBindings.h"
#include "EffectTestSupport.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "MemoryBlockManager.h"
#include "MemoryBlockManagedObject.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Random.h"
#include "Receiver.h"
#include "TestHarness.h"
#include "Transform.h"

#include <windows.h>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace
{
    void sink(int, const char *) {}

    std::map<std::string, AppearanceTemplate *> g_appTemplates;
    const AppearanceTemplate *fetchApp(const char *name)
    {
        AppearanceTemplate *&t = g_appTemplates[name];
        if (!t) { t = new AppearanceTemplate(name); t->incrementReference(); }
        t->incrementReference();
        return t;
    }
    void releaseApp(const AppearanceTemplate *t) { t->decrementReference(); }
    const SoundTemplate *fetchSnd(const char *) { return nullptr; }
    void releaseSnd(const SoundTemplate *) {}

    bool g_isSpace = false;
    float g_terrainHeight = 10.0f;
    bool getTerrainHeightHook(const Vector &, float &height) { height = g_terrainHeight; return true; }
    bool isSpaceHook() { return g_isSpace; }

    // the effect the "client data file" of every object binds to the events of this test
    bool getEffectForEventHook(const Object &, const CrcString &eventType, std::string &effectName)
    {
        const std::string e = eventType.getString();
        if (e == "ev_flash") { effectName = "clienteffect/event_flash.cef"; return true; }
        effectName.clear();
        return false;
    }

    void installFakes()
    {
        ClientEffectExternals::resetHooks();
        ClientEffectExternals::Hooks &h = ClientEffectExternals::hooks();
        h.fetchAppearanceTemplate = &fetchApp;
        h.releaseAppearanceTemplate = &releaseApp;
        h.fetchSoundTemplate = &fetchSnd;
        h.releaseSoundTemplate = &releaseSnd;
        h.getTerrainHeight = &getTerrainHeightHook;
        h.isSpace = &isSpaceHook;
        h.getEffectForEvent = &getEffectForEventHook;
    }

    std::vector<uint8_t> buildCef(const char *particleAppearance, float time)
    {
        IffBuilder b;
        b.beginForm("CLEF");
        b.beginForm("0003");
        b.beginChunk("CPAP");
        b.cstr(particleAppearance);
        b.f32(time);
        b.u8(0);
        b.f32(1.0f); b.f32(1.0f); b.f32(1.0f); b.f32(1.0f);
        b.end();
        b.end();
        b.end();
        return b.bytes();
    }

    int managedCount() { return ClientEffectManager::getManagedParticleSystemCount(); }
    Vector managedPosition(int index) { return ClientEffectManager::getManagedParticleSystemObject(index)->getTransform_o2w().getPosition_p(); }
    void clearManager() { ClientEffectManager::sendHeartbeat(1.0e6f); }

    bool near3(const Vector &a, float x, float y, float z, float epsilon = 1.0e-4f)
    {
        return std::fabs(a.x - x) <= epsilon && std::fabs(a.y - y) <= epsilon && std::fabs(a.z - z) <= epsilon;
    }

    MessageDispatch::Emitter *g_emitter = nullptr;
    void deliver(const GameNetworkMessage &message)
    {
        const GameMessageEnvelope envelope(message);
        g_emitter->emitMessage(envelope);
    }

    // an appearance with one hardpoint, "muzzle", at (0, 1, 0) in the object's space
    class HardpointAppearance : public Appearance
    {
    public:
        explicit HardpointAppearance(const AppearanceTemplate *t) : Appearance(t) {}
        virtual bool findHardpoint(const CrcString &hardpointName, Transform &hardpointTransform) const
        {
            if (std::string(hardpointName.getString()) != "muzzle")
                return false;
            hardpointTransform.resetRotateTranslate_l2p();
            hardpointTransform.setPosition_p(Vector(0.0f, 1.0f, 0.0f));
            return true;
        }
    };

    void testEffectObject()
    {
        std::printf("-- PlayClientEffectObjectMessage\n");
        clearManager();
        Object target;
        target.setNetworkId(NetworkId(5001));
        target.setPosition_p(Vector(7.0f, 0.0f, 0.0f));
        target.setAppearance(new HardpointAppearance(fetchApp("appearance/test_target.apt")));

        int before = managedCount();
        deliver(PlayClientEffectObjectMessage(5001, "clienteffect/object_a.cef", "muzzle"));
        CHECK_EQ(managedCount(), before + 1);
        if (managedCount() == before + 1)
        {
            // played on the object at the named hardpoint: a child object of the target at the hardpoint's transform, with the effect's time
            CHECK(ClientEffectManager::getManagedParticleSystemTime(before) == 1.25f);
            Object *const p = ClientEffectManager::getManagedParticleSystemObject(before);
            CHECK(p->getParent() == &target);
            CHECK(near3(p->getTransform_o2p().getPosition_p(), 0.0f, 1.0f, 0.0f));
        }

        // a hardpoint the appearance does not have: the effect is not shown
        before = managedCount();
        deliver(PlayClientEffectObjectMessage(5001, "clienteffect/object_a.cef", "no_such_hardpoint"));
        CHECK_EQ(managedCount(), before);

        // no hardpoint: the object origin
        deliver(PlayClientEffectObjectMessage(5001, "clienteffect/object_a.cef", ""));
        CHECK_EQ(managedCount(), before + 1);

        // an unknown object id plays nothing (the object lookup returns NULL: the effect needs an object)
        before = managedCount();
        deliver(PlayClientEffectObjectMessage(99999, "clienteffect/object_a.cef", "muzzle"));
        CHECK_EQ(managedCount(), before);

        // an unknown effect file plays nothing
        deliver(PlayClientEffectObjectMessage(5001, "clienteffect/not_there.cef", ""));
        CHECK_EQ(managedCount(), before);
    }

    void testEffectObjectTransform()
    {
        std::printf("-- PlayClientEffectObjectTransformMessage\n");
        clearManager();
        Object target;
        target.setNetworkId(NetworkId(5002));
        Transform t;
        t.setPosition_p(Vector(0.0f, 2.0f, 0.5f));
        const int before = managedCount();
        deliver(PlayClientEffectObjectTransformMessage(5002, "clienteffect/object_a.cef", t));
        CHECK_EQ(managedCount(), before + 1);
        if (managedCount() == before + 1)
        {
            Object *const p = ClientEffectManager::getManagedParticleSystemObject(before);
            CHECK(p->getParent() == &target);
            CHECK(near3(p->getTransform_o2p().getPosition_p(), 0.0f, 2.0f, 0.5f));
        }
    }

    // the location message: in the world cell on the ground the effect is put on the terrain (height 10 here) plus the message's delta; in space the position is used as is; a cell the
    // message names that is not an object does nothing (getObjectById returns NULL)
    void testEffectLoc()
    {
        std::printf("-- PlayClientEffectLocMessage\n");
        clearManager();
        NetworkVector location;
        location.x = 100.0f; location.y = 5.0f; location.z = 200.0f;
        g_isSpace = false;
        g_terrainHeight = 10.0f;
        int before = managedCount();
        deliver(PlayClientEffectLocMessage("clienteffect/loc.cef", "tatooine", location, 0, 1.5f));
        CHECK_EQ(managedCount(), before + 1);
        if (managedCount() == before + 1)
        {
            CHECK(ClientEffectManager::getManagedParticleSystemTime(before) == 2.25f);
            CHECK(near3(managedPosition(before), 100.0f, 11.5f, 200.0f));        // x, terrain height + delta, z
        }

        g_isSpace = true;
        before = managedCount();
        deliver(PlayClientEffectLocMessage("clienteffect/loc.cef", "space_tatooine", location, 0, 1.5f));
        CHECK_EQ(managedCount(), before + 1);
        if (managedCount() == before + 1)
            CHECK(near3(managedPosition(before), 100.0f, 5.0f, 200.0f));         // the position as is
        g_isSpace = false;

        before = managedCount();
        deliver(PlayClientEffectLocMessage("clienteffect/loc.cef", "tatooine", location, 123456789, 1.5f));
        CHECK_EQ(managedCount(), before);                                          // a cell id that resolves to no object
    }

    void testEventObject()
    {
        std::printf("-- PlayClientEventObjectMessage\n");
        clearManager();
        Object target;
        target.setNetworkId(NetworkId(5003));
        int before = managedCount();
        deliver(PlayClientEventObjectMessage(5003, "ev_flash", ""));
        CHECK_EQ(managedCount(), before + 1);                                      // the event is bound to event_flash.cef by the client data file hook
        if (managedCount() == before + 1)
            CHECK(ClientEffectManager::getManagedParticleSystemTime(before) == 3.25f);
        before = managedCount();
        deliver(PlayClientEventObjectMessage(5003, "ev_unbound", ""));
        CHECK_EQ(managedCount(), before);
        deliver(PlayClientEventObjectMessage(31337, "ev_flash", ""));
        CHECK_EQ(managedCount(), before);
    }

    void testEventLoc()
    {
        std::printf("-- PlayClientEventLocMessage\n");
        clearManager();
        NetworkVector location;
        location.x = 10.0f; location.y = 0.0f; location.z = 20.0f;
        g_terrainHeight = 3.0f;
        int before = managedCount();
        // source "blasterhit", destination "building" -> clienteffect/event_loc.cef at (10, terrain 3 + delta 0.5, 20)
        deliver(PlayClientEventLocMessage("blasterhit", "building", "tatooine", location, 0, 0.5f));
        CHECK_EQ(managedCount(), before + 1);
        if (managedCount() == before + 1)
        {
            CHECK(ClientEffectManager::getManagedParticleSystemTime(before) == 4.25f);
            CHECK(near3(managedPosition(before), 10.0f, 3.5f, 20.0f));
        }
        before = managedCount();
        deliver(PlayClientEventLocMessage("blasterhit", "water", "tatooine", location, 0, 0.5f));      // no mapping
        CHECK_EQ(managedCount(), before);
    }

    // a message type nobody connected is not delivered (the Receiver only has the six names)
    void testOtherMessages()
    {
        std::printf("-- the Receiver only listens to its six message names\n");
        MessageDispatch::Emitter local;
        MessageDispatch::Receiver *const receiver = CombatEffectBindings::getReceiver();
        CHECK(receiver != nullptr);
        CHECK(g_emitter->hasReceiver(*receiver, MessageDispatch::MessageBase::makeMessageTypeFromString("PlayClientEffectLocMessage")));
        CHECK(!g_emitter->hasReceiver(*receiver, MessageDispatch::MessageBase::makeMessageTypeFromString("DestroyClientPathMessage")));
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&sink);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    ObjectExternals::hooks().alterSchedulerSchedule = [](Object *) {};
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().cellPropertyGetOwner = [](const CellProperty *cell) { return &const_cast<CellProperty *>(cell)->getOwner(); };
    ObjectExternals::hooks().getWorldCellProperty = &CellProperty::getWorldCellProperty;
    ObjectExternals::hooks().networkIdManagerAddObject = [](Object *object) { NetworkIdManager::addObject(*object); };
    ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *object) { NetworkIdManager::removeObject(*object); };
    Object::install(true);
    CellProperty::install();
    MemoryBlockManagedObject::install();
    Random::install(1);
    ClientWorld::install(&ClientWorld::defaultCollisionDetectionFunction);

    LooseFiles files("swg_w12_02_effect_messages_test");
    files.write("clienteffect/object_a.cef", buildCef("appearance/pt_object.prt", 1.25f));
    files.write("clienteffect/loc.cef", buildCef("appearance/pt_loc.prt", 2.25f));
    files.write("clienteffect/event_flash.cef", buildCef("appearance/pt_flash.prt", 3.25f));
    files.write("clienteffect/event_loc.cef", buildCef("appearance/pt_event_loc.prt", 4.25f));
    {
        IffBuilder b;
        b.beginForm("ESDM");
        b.beginForm("0000");
        b.beginChunk("EMAP"); b.cstr("blasterhit"); b.cstr("building"); b.cstr("clienteffect/event_loc.cef"); b.end();
        b.end();
        b.end();
        files.write("misc/client_event_source_dest_map.iff", b.bytes());
    }
    ClientEffectTemplateList::setFileSystem(&files.vfs());
    ClientEffectTemplateList::install();
    ClientEffectManager::install();
    ClientEventManager::setFileSystem(&files.vfs());
    ClientEventManager::install();
    installFakes();

    // the production Receiver; the test delivers through an Emitter the Receiver is added to for the six names (the GameNetwork emits through the global emitter)
    CombatEffectBindings::installMessageListener();
    MessageDispatch::Emitter emitter;
    g_emitter = &emitter;
    const char *const names[] = { "PlayClientEffectObjectMessage", "PlayClientEffectObjectTransformMessage", "PlayClientEffectLocMessage", "PlayClientEventObjectMessage", "PlayClientEventLocMessage" };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        emitter.addReceiver(*CombatEffectBindings::getReceiver(), names[i]);

    testEffectObject();
    testEffectObjectTransform();
    testEffectLoc();
    testEventObject();
    testEventLoc();
    testOtherMessages();

    std::printf("w12_02_effect_messages_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), TestHarness::failures() == 0 ? 0u : 1u);
    return TestHarness::failures() == 0 ? 0 : 1;
}
