// unit_service.cpp -- CustomerServiceManager unit tests (see communitymanagers_unit_test.cpp).
#include "../common/SwgTestPrecision.h"   // swgTestControlfp (_controlfp_s on x86)
#include "UnitCommon.h"

#include "CuiStringIdsCustomerService.h"
#include "CustomerServiceManager.h"
#include "CustomerServiceMessages.h"
#include "GameMessages.h"
#include "Transceiver.h"
#include "X87Precision.h"

#include <float.h>

using namespace CommunityTest;
using namespace UnitCommon;

namespace
{
    typedef CustomerServiceManager CSM;

    template <class Msg>
    class ResponseTap : public MessageDispatch::Transceiver<const bool &, Msg>
    {
    public:
        ResponseTap(std::vector<std::string> &log, const char *tag) : m_log(log), m_tag(tag) { this->listenForAny(); }
        void receiveMessage(const bool &b) override { m_log.push_back(m_tag + (b ? ":1" : ":0")); }
        std::vector<std::string> &m_log;
        std::string m_tag;
    };

    NetCsTicket ticket(uint32_t id, const char *name, bool read)
    {
        NetCsTicket t;
        t.categoryId = 1;
        t.subCategoryId = 2;
        t.characterName = name;
        t.details = u"d";
        t.language = "en";
        t.ticketId = id;
        t.read = read ? 1 : 0;
        return t;
    }

    CustomerServiceCategory category(const char *name, uint32_t id, bool bug, bool service)
    {
        return CustomerServiceCategory(wide(name), id, bug, service);
    }

    std::vector<uint8_t> sentBytes(const GameNetworkMessage &m) { return packBytes(m); }
}

void testCustomerServiceManager()
{
    std::printf("-- CustomerServiceManager\n");
    installLocalization();
    World world;
    ServiceHost host(world);
    host.maxTickets = 3;
    CSM::setHost(&host);
    CSM::resetForTest();

    std::vector<std::string> tapLog;
    ResponseTap<CSM::Messages::RequestTicketsResponse> ticketsTap(tapLog, "tickets");
    ResponseTap<CSM::Messages::RequestTicketCommentsResponse> commentsTap(tapLog, "comments");
    ResponseTap<CSM::Messages::RequestTicketCategoriesResponse> categoriesTap(tapLog, "categories");

    CSM::install();
    CHK(CSM::isInstalled() && CSM::getMaximumNumberOfCustomerServiceTicketsAllowed() == 3, "install reads the configured maximum");

    // ---- connection --------------------------------------------------------------------------------------------------------------------------
    CSM::alter(0.25f);
    CHK(world.events.size() == 1 && world.events[0] == logSend(sentBytes(ConnectPlayerMessage(0)), true), "the first alter requests the connection");
    CHK(CSM::getConnectionRequestTimerForTest() == 600.0f, "...and starts the 10 minute timer");
    CSM::alter(0.25f);
    CHK(world.events.size() == 1, "no second request while the timer runs");
    world.events.clear();
    CSM::resetForTest();
    world.singlePlayer = true;
    CSM::alter(0.25f);
    CHK(world.events.empty(), "single player never connects");
    world.singlePlayer = false;
    world.playerPresent = false;
    CSM::alter(0.25f);
    CHK(world.events.empty(), "no player, no request");
    world.playerPresent = true;
    CHK(CSM::getConnectionRequestTimerForTest() == -0.25f, "the timer runs down even for a single player; not at all without a player");
    CSM::requestConnection();
    CHK(world.events.size() == 1 && CSM::getConnectionRequestTimerForTest() == 600.0f, "requestConnection sends once the timer ran below zero");
    CSM::requestConnection();
    CHK(world.events.size() == 1, "...and not again while the timer runs");
    CSM::resetForTest();
    world.events.clear();
    CSM::requestConnection();
    CHK(world.events.empty(), "a fresh timer (0) has not run below zero");
    CSM::alter(0.25f);
    CHK(world.events.size() == 1, "requested after the timer ran below zero");

    world.events.clear();
    CSM::requestConnectionResponse(false);
    CHK(world.events.empty() && !CSM::isConnected(), "a refused connection does nothing");
    CSM::requestConnectionResponse(true);
    CHK(world.events.size() == 2 && world.events[0] == logSend(sentBytes(RequestCategoriesMessage("en")), true) &&
            world.events[1] == logSend(sentBytes(NewTicketActivityMessage(0)), true) && CSM::isConnected(),
        "a connection asks for the categories and the new ticket activity");
    world.events.clear();
    CSM::requestConnectionResponse(true);
    CHK(world.events.size() == 1 && world.events[0] == logSend(sentBytes(RequestCategoriesMessage("en")), true), "...the activity only the first time");
    CSM::gameStart();
    CHK(!CSM::isConnected() && CSM::getConnectionRequestTimerForTest() == 0.0f, "gameStart");

    world.events.clear();
    CSM::requestNewTicketActivityResponseMessage(true, 0);
    CHK(world.events.empty(), "no tickets: nothing to get");
    CSM::requestNewTicketActivityResponseMessage(false, 2);
    CHK(world.events.size() == 1 && world.events[0] == logSend(sentBytes(GetTicketsMessage(0, 1000)), true), "tickets: get them (0, 1000)");

    // ---- the ticket list -----------------------------------------------------------------------------------------------------------------------
    {
        std::vector<NetCsTicket> tickets;
        tickets.push_back(ticket(10, "Jedi", false));
        tickets.push_back(ticket(11, "Sith", true));
        tickets.push_back(ticket(12, "Droid", false));
        world.events.clear();
        tapLog.clear();
        CSM::requestTicketsResponse(false, GetTicketsResponseMessage(0, 3, tickets));
        CHK(CSM::getTicketList().empty() && tapLog.empty() && world.events.empty(), "a failed response is ignored");
        CSM::requestTicketsResponse(true, GetTicketsResponseMessage(0, 3, tickets));
        CHK(CSM::getTicketList().size() == 3 && tapLog.size() == 1 && tapLog[0] == "tickets:1", "the ticket list is stored and announced");
        const std::string mailBody = hexOf(wide(processIdText("ui_serv", "ticket_email_message", varsText(0, 0, 0, 10, 0.0f, Unicode::String(), wide("Jedi"), Unicode::String())))) +
                                     "\\x000a" + hexOf(wide(processIdText("ui_serv", "ticket_email_message", varsText(0, 0, 0, 12, 0.0f, Unicode::String(), wide("Droid"), Unicode::String())))) +
                                     "\\x000a";
        CHK(world.events.size() == 1 && world.events[0] == "mail:Test|" + hexOf(wide("[ui_serv]:ticket_email_subject")) + "|" + mailBody + "|", world.events.empty() ? "" : world.events[0].c_str());
    }

    // comments: the ticket becomes read
    world.events.clear();
    tapLog.clear();
    CSM::requestTicketComments(10);
    CHK(world.events.size() == 1 && world.events[0] == logSend(sentBytes(GetCommentsMessage(10)), true) && tapLog.size() == 1 && tapLog[0] == "tickets:1" &&
            CSM::getTicketList()[0].read == 1,
        "requestTicketComments sends the request and marks the ticket read");
    tapLog.clear();
    CSM::requestTicketComments(77);
    CHK(tapLog.empty(), "an unknown ticket raises no event");
    {
        std::vector<NetCsComment> comments(2);
        comments[0].ticketId = 10;
        comments[0].commentId = 1;
        comments[0].comment = u"hello";
        CSM::requestTicketCommentsResponse(false, comments);
        CHK(CSM::getTicketCommentsList().empty(), "failed comments response");
        tapLog.clear();
        CSM::requestTicketCommentsResponse(true, comments);
        CHK(CSM::getTicketCommentsList().size() == 2 && tapLog.size() == 1 && tapLog[0] == "comments:1", "comments stored and announced");
    }

    // appending a comment and its responses
    world.events.clear();
    CSM::requestAppendTicketComment(10, "Player", wide("more"));
    CHK(world.events.size() == 1 && world.events[0] == logSend(sentBytes(AppendCommentMessage(10, "Player", u"more")), true), "append comment message");
    world.events.clear();
    tapLog.clear();
    CSM::requestAppendTicketCommentResponse(true, 10);
    CHK(world.events.size() == 2 && world.events[0] == logSend(sentBytes(GetCommentsMessage(10)), true) &&
            world.events[1] == logChat(wide(processIdText("ui_serv", "comment_add_success", varsText(0, 0, 0, 10, 0.0f, Unicode::String(), Unicode::String(), Unicode::String())))),
        "the new comment is requested before the chat text is sent");
    world.events.clear();
    CSM::requestAppendTicketCommentResponse(false, 10);
    CHK(world.events.size() == 1 && world.events[0] == logChat(wide(processIdText("ui_serv", "comment_add_fail", varsText(0, 0, 0, 10, 0.0f, Unicode::String(), Unicode::String(), Unicode::String())))),
        "append failure text");
    CSM::resetForTest();
    world.events.clear();
    CSM::requestAppendTicketComment(10, "Player", wide("more"));
    CHK(world.events.empty(), "with no tickets nothing is appended");

    // cancellation
    {
        std::vector<NetCsTicket> tickets;
        tickets.push_back(ticket(10, "Jedi", true));
        tickets.push_back(ticket(11, "Sith", true));
        tickets.push_back(ticket(12, "Droid", true));
        CSM::requestTicketsResponse(true, GetTicketsResponseMessage(0, 3, tickets));
        world.events.clear();
        tapLog.clear();
        CSM::requestTicketCancellation(11);
        CHK(world.events.size() == 1 && world.events[0] == logSend(sentBytes(CancelTicketMessage(11, std::u16string())), true) && CSM::getTicketList().size() == 2 &&
                CSM::getTicketList()[1].ticketId == 12 && tapLog.size() == 1,
            "cancel removes the ticket, tells the server and announces the list");
        tapLog.clear();
        CSM::requestTicketCancellation(99);
        CHK(tapLog.empty() && CSM::getTicketList().size() == 2, "unknown ticket: message sent, no change, no event");
        CSM::requestTicketCancellation(10, false);
        CHK(tapLog.empty() && CSM::getTicketList().size() == 1, "...without announcing when asked not to");
        world.events.clear();
        tapLog.clear();
        CSM::requestTicketsResponse(true, GetTicketsResponseMessage(0, 3, tickets));
        tapLog.clear();
        world.events.clear();
        CSM::cancelTickets();
        CHK(world.events.size() == 3 && world.events[0] == logSend(sentBytes(CancelTicketMessage(10, std::u16string())), true) && world.events[2] ==
                logSend(sentBytes(CancelTicketMessage(12, std::u16string())), true) && CSM::getTicketList().empty() && tapLog.size() == 1,
            "cancelTickets cancels every ticket and announces once");

        world.events.clear();
        CSM::requestTicketCancellationResponse(true, 5);
        CHK(world.events.size() == 1 && world.events[0] == logChat(wide(processIdText("ui_serv", "cancel_ticket_success", varsText(0, 0, 0, 5, 0.0f, Unicode::String(), Unicode::String(), Unicode::String())))),
            "cancel success text");
        world.events.clear();
        CSM::requestTicketCancellationResponse(false, 5);
        CHK(world.events.size() == 2 && world.events[0] == logChat(wide(processIdText("ui_serv", "cancel_ticket_failure", varsText(0, 0, 0, 5, 0.0f, Unicode::String(), Unicode::String(), Unicode::String())))) &&
                world.events[1] == logSend(sentBytes(GetTicketsMessage(0, 1000)), true),
            "cancel failure text, then a fresh ticket list is requested");
    }

    // creation
    {
        world.events.clear();
        host.information = CSM::PlayerInformation();
        CSM::requestTicketCreation("Test Player", 3, 4, wide("my problem"), Unicode::String());
        CHK(world.events.size() == 1 &&
                world.events[0] == logSend(sentBytes(CreateTicketMessage("Test Player", 3, 4, u"my problem", std::u16string(), std::u16string(), "en", false)), true),
            "ticket creation (no player information, no harassment)");
        world.events.clear();
        CSM::requestTicketCreation("Test Player", 3, 4, wide("my problem"), wide("Pest"));
        CHK(world.events.size() == 2 && world.events[1] == logCommand(crc("report"), 0, wide("Pest")), "a harassment ticket also sends a /report command");
        world.events.clear();
        world.playerPresent = false;
        CSM::requestTicketCreation("Test Player", 3, 4, wide("my problem"), wide("Pest"));
        CHK(world.events.empty(), "no player, no ticket");
        world.playerPresent = true;

        world.events.clear();
        CSM::requestTicketCreationResponse(true, 77);
        CHK(world.events.size() == 2 && world.events[0] == logSend(sentBytes(GetTicketsMessage(0, 1000)), true) &&
                world.events[1] == logChat(wide(processIdText("ui_serv", "create_ticket_success", varsText(0, 0, 0, 77, 0.0f, Unicode::String(), Unicode::String(), Unicode::String())))),
            "creation success: refresh the tickets, then the text");
        world.events.clear();
        CSM::requestTicketCreationResponse(false, 77);
        CHK(world.events.size() == 1 && world.events[0] == logChat(wide("[ui_serv]:create_ticket_failure")), "creation failure text");
        world.events.clear();
        CSM::ticketChangeResponseMessage(123);
        CHK(world.events.size() == 1 && world.events[0] == logChat(wide("Customer service ticket 123 has been modified.")), "ticket modified text");
    }

    // ---- categories ------------------------------------------------------------------------------------------------------------------------------
    {
        std::vector<CustomerServiceCategory> all;
        CustomerServiceCategory zeta = category("Zeta", 2, false, false);
        zeta.m_subCategories.push_back(category("zsub1", 21, true, false));
        zeta.m_subCategories.push_back(category("asub2", 22, false, true));
        zeta.m_subCategories.push_back(category("bsub3", 23, true, true));
        zeta.m_subCategories.push_back(category("none", 24, false, false));
        CustomerServiceCategory alpha = category("Alpha", 1, false, false);
        alpha.m_subCategories.push_back(category("only service", 11, false, true));
        CustomerServiceCategory empty = category("NoSubs", 3, true, true);
        CustomerServiceCategory bugOnly = category("BugOnly", 4, false, false);
        bugOnly.m_subCategories.push_back(category("b", 41, true, false));
        all.push_back(zeta);
        all.push_back(alpha);
        all.push_back(empty);
        all.push_back(bugOnly);
        tapLog.clear();
        CSM::requestTicketCategoriesResponse(all);
        CHK(tapLog.size() == 1 && tapLog[0] == "categories:1", "categories announced");

        const CSM::TicketCategoryList &service = CSM::getServiceCategoryList();
        CHK(service.size() == 2 && service[0].m_categoryName == wide("Alpha") && service[1].m_categoryName == wide("Zeta"), "service list: categories with a service sub category, sorted");
        if (service.size() == 2)
        {
            CHK(service[0].m_subCategories.size() == 1 && service[0].m_subCategories[0].m_categoryName == wide("only service") && service[0].m_subCategories[0].m_isServiceType &&
                    !service[0].m_subCategories[0].m_isBugType,
                "service sub category flags");
            CHK(service[1].m_subCategories.size() == 2 && service[1].m_subCategories[0].m_categoryName == wide("asub2") && service[1].m_subCategories[1].m_categoryName == wide("bsub3"),
                "service sub categories sorted by name");
            CHK(!service[0].m_isBugType && service[0].m_isServiceType && service[0].m_categoryId == 1, "service category flags (isBugType false, isServiceType true)");
        }
        const CSM::TicketCategoryList &bug = CSM::getBugCategoryList();
        CHK(bug.size() == 2 && bug[0].m_categoryName == wide("BugOnly") && bug[1].m_categoryName == wide("Zeta") && bug[1].m_isBugType && !bug[1].m_isServiceType, "bug list");
        if (bug.size() == 2)
            CHK(bug[1].m_subCategories.size() == 2 && bug[1].m_subCategories[0].m_categoryName == wide("bsub3") && bug[1].m_subCategories[1].m_categoryName == wide("zsub1") &&
                    bug[1].m_subCategories[0].m_isBugType && !bug[1].m_subCategories[0].m_isServiceType,
                "bug sub categories");

        Unicode::String name;
        CHK(CSM::getCategoryText(2, name) && name == wide("Zeta") && !CSM::getCategoryText(99, name), "getCategoryText");
        CHK(CSM::getSubCategoryText(2, 22, name) && name == wide("asub2") && !CSM::getSubCategoryText(2, 99, name) && !CSM::getSubCategoryText(99, 22, name), "getSubCategoryText");

        // a connection response with categories present does not request them again
        world.events.clear();
        CSM::requestConnectionResponse(true);
        CHK(world.events.size() == 1 && world.events[0] == logSend(sentBytes(NewTicketActivityMessage(0)), true), "categories known: only the activity request");
        CSM::remove();
        CHK(CSM::getServiceCategoryList().empty() && CSM::getBugCategoryList().empty() && CSM::getTicketCategoryListForTest().empty() && !CSM::isInstalled(), "remove clears the category lists");
    }

    // ---- getPlayerInformation ------------------------------------------------------------------------------------------------------------
    {
        CSM::PlayerInformation info;
        info.present = true;
        info.worldPosition[0] = 100.5f;
        info.worldPosition[1] = 0.25f;
        info.worldPosition[2] = -3.1875f;
        info.worldFrameK[0] = 0.0f;
        info.worldFrameK[2] = 1.0f;
        info.hasTerrain = true;
        info.terrainAppearanceName = "terrain/tatooine.trn";
        info.clusterName = "example.org";
        info.localizedName = wide("Jedi Knight");
        info.species = 3;
        info.gender = 1;
        info.speciesName = wide("Wookiee");
        info.gameVersion = "0.0.119.798";
        info.dateTime = wide("12/25/2005 10:20:30");
        host.information = info;

        const std::string baseExpected = "World Location: (100.50,   0.25,  -3.19) Heading:   0\n";
        const std::string tail = "Planet: tatooine\nCluster: example.org\nCharacter: Jedi Knight (Wookiee Female)\nGame Version: 0.0.119.798\nDate/Time: 12/25/2005 10:20:30";
        CHK(CSM::getPlayerInformation() == baseExpected + tail, CSM::getPlayerInformation().c_str());

        // heading: a quarter turn is 90 degrees at the retail 24 bit precision control (the float PI is larger than pi: 89 at 53 bits)
        host.information.worldFrameK[0] = 1.0f;
        host.information.worldFrameK[2] = 0.0f;
        unsigned int saved = 0;
        swgTestControlfp(&saved, 0, 0);
        unsigned int ignored = 0;
        swgTestControlfp(&ignored, _PC_24, _MCW_PC);
        const std::string at24 = CSM::getPlayerInformation();
        swgTestControlfp(&ignored, _PC_53, _MCW_PC);
        const std::string at53 = CSM::getPlayerInformation();
        swgTestControlfp(&ignored, saved & _MCW_PC, _MCW_PC);
        CHK(at24.find("Heading:  90\n") != std::string::npos, at24.c_str());
        CHK(at53.find("Heading:  89\n") != std::string::npos, at53.c_str());
        host.information.worldFrameK[0] = -1.0f;
        host.information.worldFrameK[2] = 0.0f;
        swgTestControlfp(&ignored, _PC_24, _MCW_PC);
        CHK(CSM::getPlayerInformation().find("Heading: -90\n") != std::string::npos, "west is -90");
        host.information.worldFrameK[0] = 0.0f;
        host.information.worldFrameK[2] = -1.0f;
        CHK(CSM::getPlayerInformation().find("Heading: 180\n") != std::string::npos, "south is 180");
        swgTestControlfp(&ignored, saved & _MCW_PC, _MCW_PC);

        // in a cell of a building
        host.information = info;
        host.information.inCell = true;
        host.information.cellPosition[0] = 1.0f;
        host.information.cellPosition[1] = 2.5f;
        host.information.cellPosition[2] = 3.75f;
        host.information.cellFrameK[0] = 0.0f;
        host.information.cellFrameK[2] = 1.0f;
        host.information.hasCellName = true;
        host.information.cellName = "foyer";
        host.information.hasCellObject = true;
        host.information.cellObjectId = NetworkId(555);
        host.information.hasPortalOwner = true;
        host.information.hasOwnerTemplateName = true;
        host.information.ownerTemplateName = "object/building/shared_house.iff";
        host.information.ownerId = NetworkId(777);
        const std::string cellText = baseExpected + "Cell Name: foyer\nCell NetworkId: 555\nCell's Owner Template Name: object/building/shared_house.iff\nCell's Owner NetworkId: 777\n" +
                                     "Position in cell:   1.00   2.50   3.75   0\n" + tail;
        CHK(CSM::getPlayerInformation() == cellText, CSM::getPlayerInformation().c_str());
        host.information.hasCellName = false;
        host.information.hasOwnerTemplateName = false;
        host.information.hasCellObject = false;
        const std::string cellText2 = baseExpected + "Cell Name: Unknown\nPosition in cell:   1.00   2.50   3.75   0\n" + tail;
        CHK(CSM::getPlayerInformation() == cellText2, CSM::getPlayerInformation().c_str());
        host.information = info;
        host.information.hasTerrain = false;
        host.information.gender = 7;
        CHK(CSM::getPlayerInformation().find("Planet") == std::string::npos && CSM::getPlayerInformation().find("(Wookiee Unknown gender)") != std::string::npos, "no terrain / unknown gender");
        host.information.gender = 0;
        CHK(CSM::getPlayerInformation().find("(Wookiee Male)") != std::string::npos, "male");
        host.information.gender = 2;
        CHK(CSM::getPlayerInformation().find("(Wookiee Other)") != std::string::npos, "other");
        host.information.present = false;
        CHK(CSM::getPlayerInformation().empty(), "no client player: empty text");

        // ticket creation carries it (widened) as the hidden details
        host.information = info;
        world.events.clear();
        CSM::requestTicketCreation("Test Player", 3, 4, wide("my problem"), Unicode::String());
        CHK(world.events.size() == 1 &&
                world.events[0] == logSend(sentBytes(CreateTicketMessage("Test Player", 3, 4, u"my problem", wide(baseExpected + tail), std::u16string(), "en", false)), true),
            "the hidden details of a ticket are the player information");
    }

    CSM::resetForTest();
    CSM::setHost(nullptr);
}
