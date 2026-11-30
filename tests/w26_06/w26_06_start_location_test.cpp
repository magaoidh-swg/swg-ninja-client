// w26_06_start_location_test.cpp -- the starting location terminal: controller message 0x1fc (the locations the server offers) opens the "AvatarLocation2" page through
// PlayerMessageBindings (the original: the HUD window manager callback = CuiMediatorFactory::activate + SwgCuiHudFactory::setHudActive(false) +
// SwgCuiAvatarLocation2::setLocations); 0x1fd (the selection result) reaches the page's transceiver receiver.
// Expectations are hand derived from the wire layout and the page's own behaviour; the 0x1fc payload is unpacked
// from the bytes Core3 writes (StartingLocationList / StartingLocation::insertToMessage), and the ground HUD the callback hides is a stub mediator.
#include "TestHarness.h"
#include "CreationTestSupport.h"

#include "ByteStream.h"
#include "ControllerPayloads.h"
#include "ConfigFile.h"
#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "GroundHudBindings.h"
#include "Transceiver.h"
#include "PlayerMessageBindings.h"
#include "PlayerMessageExternals.h"
#include "SwgCuiAvatarLocation2.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiHudWindowManager.h"
#include "SwgCuiToolbarHost.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <typeinfo>
#include <vector>

using namespace CreationTest;

namespace
{
    const char *const kLocationDoc =
        "<Page Name='top' Size='800,600'><Page Name='loc' Size='800,600'>"
        "<Data Name='CodeData' buttonBack='buttonBack' buttonNext='buttonNext' volumeCities='volumeCities' text='text' textPlanet='textPlanet' viewer='viewer'/>"
        "<Button Name='buttonBack'/><Button Name='buttonNext'/><VolumePage Name='volumeCities' Size='300,100'/><Text Name='text'/><Text Name='textPlanet'/>"
        "<Viewer Name='viewer'/></Page></Page>";

    // the factory entry for "AvatarLocation2": the page comes from the test document instead of the UI root
    class TestConstructor : public CuiMediatorFactory::ConstructorBase
    {
    public:
        explicit TestConstructor(UIPage &page) : ConstructorBase(false, "/AvLoc2"), m_page(page), m_mediator(nullptr) {}
        virtual CuiMediator *get(bool create)
        {
            if (!m_mediator && create)
            {
                m_mediator = new SwgCuiAvatarLocation2(m_page);
                m_mediator->fetch();
            }
            return m_mediator;
        }
        virtual CuiMediator *create(UIPage &page) const { return new SwgCuiAvatarLocation2(page); }
        virtual CuiMediator *createInto(UIPage &page) const { return new SwgCuiAvatarLocation2(page); }
        virtual const std::type_info &getTypeId() const { return typeid(SwgCuiAvatarLocation2); }
        virtual void detachMediator()
        {
            if (m_mediator)
                m_mediator->release();
            m_mediator = nullptr;
        }
        virtual ~TestConstructor() { detachMediator(); }

    private:
        UIPage &m_page;
        CuiMediator *m_mediator;
    };

    // stands in for the ground HUD ("HudGround", SwgCuiHudFactory::getHudName): the callback hides it through setHudActive(false)
    class HudStub : public CuiMediator
    {
    public:
        explicit HudStub(UIPage &page) : CuiMediator("HudStub", page) {}
    };

    class HudConstructor : public CuiMediatorFactory::ConstructorBase
    {
    public:
        explicit HudConstructor(UIPage &page) : ConstructorBase(false, "/hud"), m_page(page), m_mediator(nullptr) {}
        virtual CuiMediator *get(bool create)
        {
            if (!m_mediator && create)
            {
                m_mediator = new HudStub(m_page);
                m_mediator->fetch();
            }
            return m_mediator;
        }
        virtual CuiMediator *create(UIPage &page) const { return new HudStub(page); }
        virtual CuiMediator *createInto(UIPage &page) const { return new HudStub(page); }
        virtual const std::type_info &getTypeId() const { return typeid(HudStub); }
        virtual void detachMediator()
        {
            if (m_mediator)
                m_mediator->release();
            m_mediator = nullptr;
        }
        virtual ~HudConstructor() { detachMediator(); }

    private:
        UIPage &m_page;
        CuiMediator *m_mediator;
    };

    // the message body as Core3 writes it (StartingLocationList::insertToMessage: insertInt(count); per location StartingLocation::insertToMessage:
    // insertAscii(location), insertAscii(planet), insertFloat(x), insertFloat(y), insertAscii(cell), insertAscii(image), insertAscii(description), insertByte(1)).
    // Little endian; an ascii string is a u16 length and the bytes.
    struct Core3Writer
    {
        std::vector<uint8_t> bytes;
        void u8(uint8_t v) { bytes.push_back(v); }
        void u16(uint16_t v) { u8(static_cast<uint8_t>(v & 0xff)); u8(static_cast<uint8_t>(v >> 8)); }
        void u32(uint32_t v) { u16(static_cast<uint16_t>(v & 0xffff)); u16(static_cast<uint16_t>(v >> 16)); }
        void f32(float f) { uint32_t v; std::memcpy(&v, &f, sizeof(v)); u32(v); }
        void ascii(const char *s) { const size_t n = std::strlen(s); u16(static_cast<uint16_t>(n)); bytes.insert(bytes.end(), s, s + n); }
        void location(const char *name, const char *planet, float x, float y, const char *image, uint8_t available)
        {
            ascii(name); ascii(planet); f32(x); f32(y); ascii("cell"); ascii(image); ascii("desc"); u8(available);
        }
    };

    void test()
    {
        World w;
        installWorld(w);
        events().clear();
        SwgCuiCreationHost::Services &h = SwgCuiCreationHost::services();
        FakeCreature *tatooine = w.make("tatooine");
        FakeCreature *corellia = w.make("corellia");
        h.createPlanetObject = [&](const std::string &name) -> void * { return name == "tatooine" ? tatooine : name == "corellia" ? corellia : nullptr; };
        h.getPlanetName = [](const void *p) { return C(p)->templateName; };
        h.getPlanetLocalizedName = [](const void *p) { return U(("Planet " + C(p)->templateName).c_str()); };
        h.getPlanetLocalizedDescription = [](const void *p) { return U(("About " + C(p)->templateName).c_str()); };
        h.destroyObject = [](void *p) { C(p)->destroyed = true; };
        h.enqueueCommand = [](uint32_t hash, const Unicode::String &params) {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "command:%08x:", hash);
            record(std::string(buffer) + UN(params));
        };
        SwgCuiLoginHost::services().getSinglePlayer = []() { return false; };      // multiplayer: the page waits for the server's list
        UIPage *page = loadPage(kLocationDoc, "loc");
        CHECK(page != nullptr);
        if (!page)
            return;
        w.turntableObjects = { tatooine, corellia };

        UIPage *hudPage = loadPage("<Page Name='top' Size='800,600'><Page Name='hud' Size='800,600'/></Page>", "hud");
        CHECK(hudPage != nullptr);
        if (!hudPage)
            return;
        SwgCuiCoreHost::services().isSpaceInterface = []() { return false; };     // ground: the HUD is "HudGround"

        CuiMediatorFactory::install();
        CuiMediatorFactory::addConstructor("AvatarLocation2", new TestConstructor(*page));
        CuiMediatorFactory::addConstructor("HudGround", new HudConstructor(*hudPage));
        CuiMediator *const hud = CuiMediatorFactory::activate("HudGround", nullptr, true);
        CHECK(hud != nullptr && hud->isActive());
        // the sender emits the StartingLocationsReceived transceiver; its receiver is the HUD window manager callback, connected
        // through the toolbar host (GroundHudToolbar.cpp ContainerSink).  The window manager itself needs the whole HUD page; the sink only keeps the reference.
        ConfigFile hudConfig;
        hudConfig.loadString("[ClientGame]\n\tdisableMovementInventoryOverload=5\n", ".", "<start location test>");
        GroundHudBindings::install(hudConfig);
        MessageDispatch::Callback hudCallback;
        SwgCuiHudWindowManager *const noManager = nullptr;
        CHECK(static_cast<bool>(SwgCuiToolbarHost::services().connectWindowCallbacks));
        std::shared_ptr<void> windowSinks = SwgCuiToolbarHost::services().connectWindowCallbacks(hudCallback, *noManager);
        PlayerMessageBindings::install();
        PlayerMessageExternals::Hooks &hooks = PlayerMessageExternals::hooks();
        CHECK(hooks.startingLocationsReceived != nullptr);

        // 0x1fc: the page opens with the list the server sent.  The payload is unpacked from the bytes Core3 sends (Core3's x / y are
        // the page's x / z).  Core3 always writes available = 1; bestine carries 0 to check the flag.
        Core3Writer core3;
        core3.u32(3);
        core3.location("mos_eisley", "tatooine", 3528.0f, -4804.0f, "/Styles.img", 1);
        core3.location("bestine", "tatooine", -1290.0f, -3590.0f, "/Styles.img", 0);
        core3.location("coronet", "corellia", -137.0f, -4723.0f, "/Styles.img", 1);
        const Archive::ByteStream stream(core3.bytes.data(), core3.bytes.size());
        Archive::ReadIterator reader = stream.begin();
        const std::unique_ptr<ControllerMessageData> unpacked = unpackExtendedControllerData(0x1fc, reader);
        CHECK_EQ(reader.getReadPosition(), core3.bytes.size());
        const StartingLocationsData *const wire = dynamic_cast<const StartingLocationsData *>(unpacked.get());
        CHECK(wire != nullptr);
        if (!wire)
            return;
        CHECK_EQ(wire->locations.size(), static_cast<size_t>(3));
        hooks.startingLocationsReceived(*wire);
        SwgCuiAvatarLocation2 *const m = dynamic_cast<SwgCuiAvatarLocation2 *>(CuiMediatorFactory::get("AvatarLocation2", false));
        CHECK(m != nullptr);
        if (!m)
            return;
        CHECK(m->isActive());
        CHECK(!hud->isActive());                                                   // setHudActive(false)
        CHECK_EQ(m->getPlanets().size(), static_cast<size_t>(2));
        const SwgCuiAvatarLocation2::LocationStatus *const bestine = m->findLocationStatus("tatooine", 1);
        CHECK(bestine != nullptr);
        if (bestine)
        {
            CHECK_EQ(bestine->first.name, std::string("bestine"));
            CHECK(!bestine->second);
            CHECK(bestine->first.x == -1290.0f && bestine->first.z == -3590.0f);
            CHECK_EQ(bestine->first.cellId, std::string("cell"));
            CHECK_EQ(bestine->first.image, std::string("/Styles.img"));
            CHECK_EQ(bestine->first.descriptionId, std::string("desc"));
        }
        CHECK_EQ(m->getVolumeCities()->GetChildCount(), 2UL);
        CHECK_EQ(m->getSelectedLocation(), std::string("mos_eisley"));
        CHECK(m->getButtonNext()->IsEnabled());

        // Next sends newbieSelectStartingLocation with the city name
        events().clear();
        m->OnButtonPressed(m->getButtonNext());
        CHECK_EQ(events().size(), static_cast<size_t>(1));
        if (!events().empty())
            CHECK(events()[0].find(":mos_eisley") != std::string::npos);

        // 0x1fd: the server's answer reaches the page
        StartingLocationSelectionResultData result;
        result.name = "mos_eisley";
        result.success = 0;
        hooks.startingLocationSelectionResult(result);
        CHECK(!m->isFinishing());
        result.success = 1;
        hooks.startingLocationSelectionResult(result);
        CHECK(m->isFinishing());

        m->deactivate();
        CuiMediatorFactory::remove();
        CuiMediator::garbageCollect(true);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    try
    {
        test();
    }
    catch (const std::exception &e)
    {
        ++TestHarness::failures();
        std::printf("FAIL: exception: %s\n", e.what());
    }
    SwgCuiCreationHost::reset();
    SwgCuiLoginHost::reset();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
