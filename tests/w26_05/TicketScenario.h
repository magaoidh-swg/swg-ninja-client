// TicketScenario.h -- TEST-ONLY: the Core3 answers and the interplanetary purchase scenario of the unit test (a page built from text).
#ifndef SWG_TESTS_W26_05_TICKET_SCENARIO_H
#define SWG_TESTS_W26_05_TICKET_SCENARIO_H

#include "TestHarness.h"
#include "TravelTestSupport.h"

#include "Crc.h"
#include "Emitter.h"
#include "Message.h"
#include "MessageManager.h"
#include "MiscServerClientMessages.h"
#include "SwgCuiTicketPurchase.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace W2605
{
    using namespace TravelTest;
    typedef SwgCuiTicketPurchase TP;

    // the planets (columns and rows) of the 16 x 16 fare matrix of w26_05_ticket_interplanetary_test.cpp (a datatables/travel/travel.iff with six planets added to the original ten).
    // The original's table is 10 x 10: the first ten names of this list, in the same order (kInstalledPlanets).
    const char *const kPlanets[16] = { "corellia", "dantooine", "dathomir", "endor", "lok", "naboo", "rori", "talus", "tatooine", "yavin4", "hutta", "chandrila", "kaas", "coruscant",
                                       "moraband", "hoth" };

    const int kInstalledPlanets = 10;

    // ---- a Core3 packet: little endian, ascii strings with a 16 bit length
    struct Core3Packet
    {
        std::vector<uint8_t> b;
        void u8(uint8_t v) { b.push_back(v); }
        void u16(uint16_t v) { b.push_back(static_cast<uint8_t>(v)); b.push_back(static_cast<uint8_t>(v >> 8)); }
        void u32(uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i))); }
        void f32(float v) { uint32_t u; std::memcpy(&u, &v, 4); u32(u); }
        void ascii(const std::string &s) { u16(static_cast<uint16_t>(s.size())); b.insert(b.end(), s.begin(), s.end()); }
    };

    struct Point { const char *name; float x, height, y; uint32_t tax; uint8_t interplanetary; };

    // PlanetTravelPointListResponse as PlanetTravelPointListResponse.h of the emulator writes it
    inline Archive::ByteStream core3Answer(const std::string &zone, const Point *points, size_t count)
    {
        Core3Packet p;
        p.u16(6);
        p.u32(0x4D32541F);
        p.ascii(zone);
        p.u32(static_cast<uint32_t>(count));
        for (size_t i = 0; i < count; ++i) p.ascii(points[i].name);
        p.u32(static_cast<uint32_t>(count));
        for (size_t i = 0; i < count; ++i) { p.f32(points[i].x); p.f32(points[i].height); p.f32(points[i].y); }
        p.u32(static_cast<uint32_t>(count));
        for (size_t i = 0; i < count; ++i) p.u32(points[i].tax);
        p.u32(static_cast<uint32_t>(count));
        for (size_t i = 0; i < count; ++i) p.u8(points[i].interplanetary);
        Archive::ByteStream bs;
        bs.put(p.b.data(), static_cast<unsigned int>(p.b.size()));
        return bs;
    }

    inline std::vector<std::string> rows(UIComboBox &combo)
    {
        std::vector<std::string> out;
        const int count = combo.GetItemCount();
        for (int i = 0; i < count; ++i)
        {
            const UIData *d = combo.GetDataAtIndex(i);
            std::string t;
            if (d)
                d->GetPropertyNarrow(UIList::DataProperties::TEXT, t);
            out.push_back(t);
        }
        return out;
    }

    inline bool select(UIComboBox &combo, const std::string &row)
    {
        const std::vector<std::string> all = rows(combo);
        for (size_t i = 0; i < all.size(); ++i)
        {
            if (all[i] == row)
            {
                combo.SetSelectedIndex(static_cast<int>(i), true);
                return true;
            }
        }
        return false;
    }

    static const Point kNaboo[] = { { "Theed Spaceport", -4858.834f, 5.9483199f, 4164.0679f, 0, 1 }, { "Moenia Shuttleport", 4961.9409f, 3.75f, -4892.6997f, 0, 0 },
                             { "Kaadara Starport", 5280.2002f, -192.0f, 6688.0498f, 0, 1 }, { "Keren Starport", 1371.5938f, 13.0f, 2747.9043f, 0, 1 } };
    static const Point kCorellia[] = { { "Coronet Starport", -66.760902f, 28.0f, -4711.3281f, 0, 1 }, { "Tyrena Starport", -5003.0649f, 21.0f, -2228.3665f, 0, 1 },
                                { "Kor Vella Shuttleport", -3775.2546f, 31.0f, 3234.2202f, 0, 0 }, { "Kor Vella Starport", -3157.2834f, 31.0f, 2876.2029f, 0, 1 } };
    static const Point kTatooine[] = { { "Mos Eisley Shuttleport", 3416.6914f, 5.0f, -4648.1411f, 0, 0 }, { "Mos Eisley Starport", 3599.894f, 5.0f, -4780.4487f, 0, 1 },
                                { "Bestine Starport", -1361.1917f, 12.0f, -3600.0254f, 0, 1 }, { "Bestine Shuttleport", -1098.4836f, 12.0f, -3563.5342f, 0, 0 } };
    static const Point kOneStarport[] = { { "Starport", 100.0f, 10.0f, 100.0f, 0, 1 } };
    static const Point kDisabled[] = { { "", 0.0f, 0.0f, 0.0f, 0, 0 } };       // PlanetTravelPointListRequestCallback: addPoint("", 0, 0, 0, 0, 0) for a zone that does not exist or is disabled

    inline bool enabledZone(const std::string &zone)
    {
        static const char *const enabled[] = { "corellia", "dantooine", "dathomir", "endor", "lok", "naboo", "rori", "talus", "tatooine", "yavin4" };
        for (size_t i = 0; i < sizeof(enabled) / sizeof(enabled[0]); ++i)
            if (zone == enabled[i])
                return true;
        return false;
    }

    // opens the window at the Theed terminal and delivers one answer per planet of the travel table (the first `planets` names of kPlanets) through the message manager
    inline void openAndAnswer(TP &w, RecordingManagersHost &mh, int planets = 16)
    {
        w.activate();
        w.setTravelType(TP::TT_buyTicket);
        w.setData("naboo", "Theed Spaceport");
        CHECK_EQ(w.getRequestsOutstanding(), planets);
        CHECK_EQ(static_cast<int>(mh.sent.size()), planets);
        MessageDispatch::Emitter emitter;
        for (int i = 0; i < planets; ++i)
        {
            const std::string zone = kPlanets[i];
            Archive::ByteStream bytes;
            if (zone == "naboo") bytes = core3Answer(zone, kNaboo, 4);
            else if (zone == "corellia") bytes = core3Answer(zone, kCorellia, 4);
            else if (zone == "tatooine") bytes = core3Answer(zone, kTatooine, 4);
            else if (enabledZone(zone)) bytes = core3Answer(zone, kOneStarport, 1);
            else bytes = core3Answer(zone, kDisabled, 1);
            MessageDispatch::Message<Archive::ByteStream> message("PlanetTravelPointListResponse", bytes);
            MessageDispatch::MessageManager::getInstance().emitMessage(emitter, message);
        }
    }


    // the scenario: the player stands at the Theed terminal; the window opens, the sixteen answers arrive, the player buys tickets to Corellia and Tatooine
    inline void interplanetaryScenario(TP &w, RecordingManagersHost &mh, FakeWorkspace &workspace, UIPage *workspacePage, int planets = 16)
    {
        workspace.page = workspacePage;
        openAndAnswer(w, mh, planets);
        w.setContainingWorkspace(&workspace);

        CHECK_EQ(w.getRequestsOutstanding(), 0);
        CHECK(!w.getTextLoadingStatus()->IsVisible());

        // the planets of the window: the answers from planets with a route from naboo in the table (naboo: corellia 500, endor 500, lok 500, naboo 100, rori 500, tatooine 500,
        // hutta 2500, chandrila 5000, coruscant 5000, hoth 1000), in name order.  A 10 x 10 table has the same first six names.
        const std::vector<std::string> planetRows = rows(*w.getComboArrivePlanet());
        std::printf("   arrival planets:");
        for (size_t i = 0; i < planetRows.size(); ++i)
            std::printf(" %s", planetRows[i].c_str());
        std::printf("\n");
        CHECK(std::find(planetRows.begin(), planetRows.end(), "corellia") != planetRows.end());
        CHECK(std::find(planetRows.begin(), planetRows.end(), "tatooine") != planetRows.end());
        CHECK(w.getSelectedArrivePlanet() == "naboo");
        CHECK(rows(*w.getComboArriveLocation()).size() == 3);       // naboo itself: every point but the departure one (Theed Spaceport)

        // ---- Theed -> Coronet, one way
        CHECK(select(*w.getComboArrivePlanet(), "corellia"));
        CHECK(w.getSelectedArrivePlanet() == "corellia");
        CHECK(rows(*w.getComboArriveLocation()) == std::vector<std::string>({ "Coronet Starport", "Tyrena Starport", "Kor Vella Starport" }));
        CHECK(w.getSelectedArriveLocation() == "Coronet Starport");
        CHECK(N(w.getLabelNumericCost()->GetLocalText()) == "500");       // the hop naboo - corellia 500, no point costs (taxes 0)
        w.getCheckRoundTrip()->SetChecked(false, true);
        w.OnButtonPressed(w.getButtonPurchase());
        CHECK(mh.commands.size() == 1);
        if (!mh.commands.empty())
        {
            CHECK(mh.commands[0].hash == Crc::normalizeAndCalculate("purchaseTicket"));
            CHECK(mh.commands[0].params == "naboo Theed_Spaceport corellia Coronet_Starport 0");
        }
        CHECK(w.getTimer() == 2.0f && !w.getButtonPurchase()->IsEnabled());
        w.update(2.5f);
        CHECK(w.getButtonPurchase()->IsEnabled());

        // ---- the same round trip
        w.getCheckRoundTrip()->SetChecked(true, true);
        CHECK(N(w.getLabelNumericCost()->GetLocalText()) == "1000");
        w.OnButtonPressed(w.getButtonPurchase());
        CHECK(mh.commands.size() == 2);
        if (mh.commands.size() > 1)
            CHECK(mh.commands[1].params == "naboo Theed_Spaceport corellia Coronet_Starport 1");
        w.update(2.5f);

        // ---- Theed -> Bestine
        w.getCheckRoundTrip()->SetChecked(false, true);
        CHECK(select(*w.getComboArrivePlanet(), "tatooine"));
        CHECK(rows(*w.getComboArriveLocation()) == std::vector<std::string>({ "Mos Eisley Starport", "Bestine Starport" }));
        CHECK(select(*w.getComboArriveLocation(), "Bestine Starport"));
        CHECK(N(w.getLabelNumericCost()->GetLocalText()) == "500");
        w.OnButtonPressed(w.getButtonPurchase());
        CHECK(mh.commands.size() == 3);
        if (mh.commands.size() > 2)
            CHECK(mh.commands[2].params == "naboo Theed_Spaceport tatooine Bestine_Starport 0");
        w.update(2.5f);

        // ---- through the point button of the planet page (the click the player makes on the map)
        CHECK(select(*w.getComboArrivePlanet(), "corellia"));
        bool clicked = false;
        for (size_t i = 0; i < w.getPointButtons().size(); ++i)
        {
            if (w.getPointButtons()[i]->GetName() == "Tyrena Starport")
            {
                w.OnButtonPressed(w.getPointButtons()[i]);
                clicked = true;
            }
        }
        CHECK(clicked);
        CHECK(w.getSelectedArriveLocation() == "Tyrena Starport");
        w.OnButtonPressed(w.getButtonPurchase());
        CHECK(mh.commands.size() == 4);
        if (mh.commands.size() > 3)
            CHECK(mh.commands[3].params == "naboo Theed_Spaceport corellia Tyrena_Starport 0");

        // the galactic map: a click on the planet button of Corellia, then on the button of its starport
        w.update(2.5f);
        CHECK(select(*w.getComboArrivePlanet(), "naboo"));
        const TP::PlanetMap::const_iterator corellia = w.getPlanets().find("corellia");
        CHECK(corellia != w.getPlanets().end());
        if (corellia != w.getPlanets().end() && corellia->second.button)
        {
            w.OnButtonPressed(corellia->second.button);
            CHECK(w.getSelectedArrivePlanet() == "corellia");
            CHECK(w.getPointButtons().size() == 3);                 // only the three starports of the other planet
            for (size_t i = 0; i < w.getPointButtons().size(); ++i)
            {
                if (w.getPointButtons()[i]->GetName() == "Coronet Starport")
                {
                    w.OnButtonPressed(w.getPointButtons()[i]);
                    break;
                }
            }
            CHECK(w.getSelectedArriveLocation() == "Coronet Starport");
            w.OnButtonPressed(w.getButtonPurchase());
            CHECK(mh.commands.size() == 5);
            if (mh.commands.size() > 4)
                CHECK(mh.commands[4].params == "naboo Theed_Spaceport corellia Coronet_Starport 0");
        }

        // the planets the server has disabled are no destinations: no empty point is offered
        for (size_t i = 0; i < planetRows.size(); ++i)
        {
            if (enabledZone(planetRows[i]))
                continue;
            CHECK(select(*w.getComboArrivePlanet(), planetRows[i]));
            CHECK(rows(*w.getComboArriveLocation()).empty());
        }
    }
}

#endif
