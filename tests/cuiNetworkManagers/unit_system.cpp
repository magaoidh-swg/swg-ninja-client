// unit_system.cpp -- CuiSystemMessageManager and CuiPoiManager.
#include "NmTestSupport.h"

#include "SyntheticTables.h"      // tests/gameData: generic DataTable builder

#include "CuiPoiManager.h"
#include "CuiSystemMessageManager.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "IffSource.h"
#include "OutOfBandPackager.h"
#include "ProsePackage.h"
#include "Receiver.h"
#include "Transceiver.h"
#include "UIManager.h"

namespace nm
{
    namespace
    {
        struct SystemSink
        {
            MessageDispatch::Callback callback;
            std::vector<CuiSystemMessageManagerData> got;
            SystemSink() { callback.connect(*this, &SystemSink::on, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr)); }
            void on(const CuiSystemMessageManagerData &d) { got.push_back(d); }
        };

        bool resolveAt(const UIString &reference, UIString &text)
        {
            if (reference == UIString(u"@ui:known"))
            {
                text = u"Known text";
                return true;
            }
            return false;
        }

        void deliverToSystem(const ChatSystemMessage &message)
        {
            const GameMessageEnvelope envelope(message);
            MessageDispatch::Emitter emitter;
            CuiSystemMessageManager::getReceiver()->receiveMessage(emitter, envelope);
        }

        struct PoiHost : CuiPoiManager::Host
        {
            std::vector<std::string> log;
            std::vector<ClientWaypointObject *> created, destroyed;
            int failEvery = 0;
            int calls = 0;
            bool fatalFlag = true;

            ClientWaypointObject *createClientWaypoint(const UStr &name, const std::string &planet, const Vector &location, const std::string &color, bool group, const char *appearance,
                                                        bool poi) override
            {
                char b[512];
                std::snprintf(b, sizeof(b), "create:%s|%s|%g,%g,%g|%s|%d|%s|%d", N(name).c_str(), planet.c_str(), location.x, location.y, location.z, color.c_str(), group ? 1 : 0, appearance,
                              poi ? 1 : 0);
                log.push_back(b);
                ++calls;
                if (failEvery && calls % failEvery == 0)
                    return nullptr;
                ClientWaypointObject *const wp = reinterpret_cast<ClientWaypointObject *>(static_cast<uintptr_t>(0x1000 + calls));
                created.push_back(wp);
                return wp;
            }
            void setDescription(ClientWaypointObject &wp, const StringId &description) override
            {
                log.push_back("desc:" + std::to_string(reinterpret_cast<uintptr_t>(&wp)) + ":" + description.getCanonicalRepresentation());
            }
            bool getFatalOnBadPoiEntry() override { return fatalFlag; }
            void destroyWaypoint(ClientWaypointObject *wp) override { destroyed.push_back(wp); }
        };
    }

    // ======================================================================================================================================================
    void testSystemMessage()
    {
        std::printf("-- CuiSystemMessageManager\n");
        installLocalization(std::map<std::string, std::map<std::string, std::string> >());
        ProseHost prose;
        ProsePackageManagerClient::setHost(&prose);
        SystemSink sink;

        CHECK(!CuiSystemMessageManager::isInstalled() && CuiSystemMessageManager::getReceiver() == nullptr, "not installed at start");
        CuiSystemMessageManager::sendFakeSystemMessage(W("nothing"));
        CHECK(sink.got.empty(), "sendFakeSystemMessage does nothing while the manager is not installed");

        CuiSystemMessageManager::install();
        CHECK(CuiSystemMessageManager::isInstalled() && CuiSystemMessageManager::getReceiver() != nullptr, "installed: the listener exists");

        CuiSystemMessageManager::sendFakeSystemMessage(W("hello"));
        CHECK(sink.got.size() == 1 && sink.got[0].flags == 0 && sink.got[0].msg == W("hello") && sink.got[0].oob.empty() && sink.got[0].translated == W("hello"),
              "fake message: flags 0, msg, no oob, translated = msg");
        CuiSystemMessageManager::sendFakeSystemMessage(W("box only"), true);
        CHECK(sink.got.size() == 2 && sink.got[1].flags == CuiSystemMessageManagerData::F_chatBoxOnly, "chatBoxOnly sets flag 2");

        // a real ChatSystemMessage through the dispatcher (the Listener)
        const UStr wide = W("broadcast ") + UStr(1, static_cast<char16_t>(0x4e2d));
        deliverToSystem(ChatSystemMessage(1, wide, UStr()));
        CHECK(sink.got.size() == 3 && sink.got[2].flags == 1 && sink.got[2].msg == wide && sink.got[2].translated == wide, "dispatched message: flags 1, wide characters unchanged");
        {
            const GameMessageEnvelope other((ChatPersistentMessageToClient(PersistentMailData())));
            MessageDispatch::Emitter emitter;
            CuiSystemMessageManager::getReceiver()->receiveMessage(emitter, other);
            CHECK(sink.got.size() == 3, "other message types are ignored");
        }

        // "@table:key" references: UIManager::CreateLocalizedString
        UIManager::SetStringResolver(&resolveAt);
        CuiSystemMessageManager::sendFakeSystemMessage(W("@ui:known"));
        CuiSystemMessageManager::sendFakeSystemMessage(W("@ui:unknown"));
        UIManager::SetStringResolver(nullptr);
        CHECK(sink.got.size() == 5 && sink.got[3].msg == W("@ui:known") && sink.got[3].translated == W("Known text"), "a resolvable reference is translated, msg stays");
        CHECK(sink.got.size() == 5 && sink.got[4].translated == W("[@ui:unknown]"), "an unresolvable reference is shown in brackets");

        // out-of-band prose packages are appended to the translated text, '\n' separated (appendAllProsePackages)
        UStr oob;
        ProsePackage a, b;
        a.stringId = StringId("ui", "one");
        b.stringId = StringId("ui", "two");
        OutOfBandPackager::pack(a, 0, oob);
        OutOfBandPackager::pack(b, 1, oob);
        deliverToSystem(ChatSystemMessage(0, W("head"), oob));
        CHECK(sink.got.size() == 6 && sink.got[5].oob == oob && sink.got[5].translated == W("head\n[ui]:one\n[ui]:two"), "prose packages follow the message: [%s]",
              sink.got.size() > 5 ? N(sink.got[5].translated).c_str() : "-");
        deliverToSystem(ChatSystemMessage(0, UStr(), oob));
        CHECK(sink.got.size() == 7 && sink.got[6].translated == W("[ui]:one\n[ui]:two"), "an empty message gets the prose without a leading newline");

        CuiSystemMessageManager::remove();
        CHECK(!CuiSystemMessageManager::isInstalled() && CuiSystemMessageManager::getReceiver() == nullptr, "removed");
        CuiSystemMessageManager::sendFakeSystemMessage(W("after remove"));
        CHECK(sink.got.size() == 7, "no message after remove");
        ProsePackageManagerClient::setHost(nullptr);
    }

    // ======================================================================================================================================================
    void testPoi()
    {
        std::printf("-- CuiPoiManager\n");
        installLocalization(std::map<std::string, std::map<std::string, std::string> >());
        PoiHost host;
        CuiPoiManager::setHost(&host);
        LayeredProvider prov;
        IffSource::setProvider(&prov);
        nm::resetDataTables();
        warnings().clear();

        host.fatalFlag = false;
        CuiPoiManager::install();
        CHECK(CuiPoiManager::isInstalled() && !CuiPoiManager::getFatalOnBadPoiEntryForTest(), "install reads the config flag");
        CHECK(std::string(CuiPoiManager::getTableName()) == "datatables/clientpoi/clientpoi.iff", "table name");

        // no table: a warning, an empty list, and the next call tries again (the loaded flag is not set)
        CHECK(CuiPoiManager::getData().empty() && !CuiPoiManager::isLoadedForTest(), "no table: empty, not loaded");
        CHECK(warned("CuiPoiManager::loadData failed for data table [datatables/clientpoi/clientpoi.iff]"), "warning text");
        warnings().clear();
        CuiPoiManager::getData();
        CHECK(warnings().size() == 1, "the load is retried on the next call");

        std::vector<std::string> cols, types;
        const char *cn[] = { "name", "description", "planet", "appearance", "x", "y", "z" };
        const char *ct[] = { "s", "s", "s", "s", "f", "f", "f" };
        for (int i = 0; i < 7; ++i)
        {
            cols.push_back(cn[i]);
            types.push_back(ct[i]);
        }
        std::vector<std::vector<std::string> > rows;
        #define POI(...) { std::string a[] = { __VA_ARGS__ }; rows.push_back(std::vector<std::string>(a, a + 7)); }
        POI("poi_n:one", "poi_d:one", "tatooine", "appearance/pt_poi_one.apt", "1.5", "-2", "300.25")
        POI("poi_n:two", "poi_d:two", "naboo", "", "0", "0", "0")
        POI("poi_n:three", "poi_d:three", "corellia", "appearance/pt_poi_three.apt", "-10", "20", "-30")
        #undef POI
        prov.files["datatables/clientpoi/clientpoi.iff"] = SyntheticTables::table(cols, types, rows);
        nm::resetDataTables();
        host.failEvery = 2;   // the second row cannot be created: skipped, no description, not listed
        host.log.clear();
        const std::vector<ClientWaypointObject *> &data = CuiPoiManager::getData();
        CHECK(CuiPoiManager::isLoadedForTest() && data.size() == 2, "two of three rows created, loaded: %d", static_cast<int>(data.size()));
        CHECK(host.log.size() == 5, "3 creations + 2 descriptions: %d", static_cast<int>(host.log.size()));
        if (host.log.size() == 5)
        {
            CHECK(host.log[0] == "create:" + N(StringId("poi_n:one").localize()) + "|tatooine|1.5,-2,300.25|yellow|0|appearance/pt_poi_one.apt|1", "row 0 arguments: %s", host.log[0].c_str());
            CHECK(host.log[1] == "desc:" + std::to_string(0x1001) + ":" + StringId("poi_d:one").getCanonicalRepresentation(), "row 0 description: %s", host.log[1].c_str());
            CHECK(host.log[2].find("|naboo|0,0,0|yellow|0||1") != std::string::npos, "row 1 (empty appearance): %s", host.log[2].c_str());
            CHECK(host.log[3].find("|corellia|-10,20,-30|yellow|0|appearance/pt_poi_three.apt|1") != std::string::npos, "row 2: %s", host.log[3].c_str());
        }
        host.log.clear();
        CuiPoiManager::getData();
        CHECK(host.log.empty(), "loaded once");
        CuiPoiManager::remove();
        CHECK(!CuiPoiManager::isInstalled() && host.destroyed.size() == 2 && !CuiPoiManager::isLoadedForTest(), "remove destroys the waypoints and clears the loaded flag");
        CuiPoiManager::setHost(nullptr);
        nm::removeDataTables();
    }
}
