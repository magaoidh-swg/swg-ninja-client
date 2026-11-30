// w23_03_formation_tests.cpp -- the formation assignment window (SwgCuiSpaceAssignPlayerFormation, the helper unit, associatePlayerWithShip) on a
// synthetic "/space.formation" page: the page properties that carry the data of the list pages, the drag and drop of a player onto a ship, the min / max helpers.  The formation tables
// (names, offsets), the group of the player and the commands sent to the server need the game data and are not covered here.  Expectations come from the behaviour of the
// original client.
#include "TestHarness.h"

#include "W2303Support.h"

#include "NetworkId.h"
#include "SwgCuiSpaceAssignPlayerFormation.h"
#include "UIButton.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIVolumePage.h"

#include <cstdio>
#include <exception>

using namespace W2303Test;
namespace F = SwgCuiSpaceAssignPlayerFormationNamespace;

void runFormationTests();

namespace
{
    const char *const kFormationDoc =
        "<Page Name='root' Size='800,600'><Page Name='formation' Size='400,300'>"
        "<Data Name='CodeData' buttonDone='buttonDone' volumeMembers='volumeMembers' volumeFormations='volumeFormations' formationShips='formationShips' "
        "formationNameText='formationNameText' formationButtonNameSample='formationButtonNameSample' playerSample='playerSample' shipSample='shipSample'/>"
        "<Button Name='buttonDone'/><VolumePage Name='volumeMembers' Size='100,100'/><VolumePage Name='volumeFormations' Size='100,100'/>"
        "<Page Name='formationShips' Size='200,100'/><Text Name='formationNameText'/><Button Name='formationButtonNameSample'/>"
        "<Page Name='playerSample' Size='50,20'><Text Name='text'/></Page><Page Name='shipSample' Size='20,20'><Text Name='text'/></Page>"
        "</Page></Page>";

    // the Fatal of the helpers throws in the tests (FoundationDebug::setThrowOnFatal)
    template <class Fn>
    bool fatals(Fn fn)
    {
        try
        {
            fn();
        }
        catch (const std::exception &)
        {
            return true;
        }
        return false;
    }

    std::string textOf(const UIPage *page)
    {
        const UIText *const text = dynamic_cast<const UIText *>(page->GetChild("text"));
        return text ? N(text->GetLocalText()) : std::string("<no text>");
    }

    void testConstants()
    {
        std::printf("-- the names and the constants\n");
        CHECK_STR(SwgCuiSpaceAssignPlayerFormation::MediatorName, "SwgCuiSpaceAssignPlayerFormation");
        CHECK_STR(SwgCuiSpaceAssignPlayerFormation::PagePath, "/space.formation");
        CHECK_STR(F::IsPlayer, "IsPlayer");
        CHECK_STR(F::IsShip, "IsShip");
        CHECK_STR(F::IsFormationName, "IsFormationName");
        CHECK_STR(F::Index, "Index");
        CHECK_STR(F::ShipCurrentPlayerIndex, "ShipCurrentPlayerIndex");
        CHECK_STR(F::PlayerCurrentShipIndex, "PlayerCurrentShipIndex");
        CHECK_STR(F::PlayerName, "PlayerName");
        CHECK_STR(F::PlayerNetworkID, "PlayerNetworkID");
        CHECK_STR(F::FormationNameIndex, "FormationNameIndex");
        CHECK(sameBits(F::TimeUntilGroupCheck, 5.0f));
    }

    void testMinMax()
    {
        std::printf("-- minimumValues / maximumValues\n");
        const Vector a(1.0f, 5.0f, -3.0f), b(2.0f, 4.0f, -3.0f);
        const Vector lo = F::minimumValues(a, b);
        const Vector hi = F::maximumValues(a, b);
        CHECK(sameBits(lo.x, 1.0f) && sameBits(lo.y, 4.0f) && sameBits(lo.z, -3.0f));
        CHECK(sameBits(hi.x, 2.0f) && sameBits(hi.y, 5.0f) && sameBits(hi.z, -3.0f));
        const Vector2d c(-1.0f, 7.0f), d(-2.0f, 7.5f);
        const Vector2d lo2 = F::minimumValues(c, d);
        const Vector2d hi2 = F::maximumValues(c, d);
        CHECK(sameBits(lo2.x, -2.0f) && sameBits(lo2.y, 7.0f));
        CHECK(sameBits(hi2.x, -1.0f) && sameBits(hi2.y, 7.5f));
    }

    void testHelpers()
    {
        std::printf("-- the helper unit: text values, duplicates, index and data properties\n");
        UIPage *const page = loadPage(kFormationDoc, "formation");
        CHECK(page != nullptr);
        if (!page)
            return;
        UIPage *const playerSample = dynamic_cast<UIPage *>(page->GetObjectFromPath("playerSample"));
        UIPage *const shipSample = dynamic_cast<UIPage *>(page->GetObjectFromPath("shipSample"));
        UIButton *const buttonSample = dynamic_cast<UIButton *>(page->GetObjectFromPath("formationButtonNameSample"));
        CHECK(playerSample && shipSample && buttonSample);
        if (!(playerSample && shipSample && buttonSample))
            return;

        // setTextValue(UIText): pre-localized text of at most 31 characters
        UIText *const text = dynamic_cast<UIText *>(playerSample->GetChild("text"));
        CHECK(text != nullptr);
        F::setTextValue(static_cast<UIText *>(nullptr), "ignored");               // a null text is ignored
        F::setTextValue(text, "Short");
        CHECK_EQ(N(text->GetLocalText()), std::string("Short"));
        CHECK((text->GetFlags() & UIText::F_PreLocalized) != 0);
        F::setTextValue(text, std::string(40, 'x'));
        CHECK_EQ(N(text->GetLocalText()), std::string(31, 'x'));
        F::setTextValue(playerSample, "FromPage");                                 // the child "text" of a page
        CHECK_EQ(textOf(playerSample), std::string("FromPage"));
        F::setTextValue(buttonSample, "Wedge");
        CHECK_EQ(N(buttonSample->GetText()), std::string("Wedge"));
        F::setTextValue(playerSample, std::string());
        CHECK_EQ(textOf(playerSample), std::string());

        // the duplicates carry the type marker; the sample does not
        UIPage *const player = dynamic_cast<UIPage *>(F::duplicateObjectAsPlayer(playerSample));
        UIPage *const ship = dynamic_cast<UIPage *>(F::duplicateObjectAsShip(shipSample));
        UIButton *const name = dynamic_cast<UIButton *>(F::duplicateObjectAsFormationName(buttonSample));
        CHECK(player && ship && name);
        CHECK(player != playerSample && ship != shipSample && name != buttonSample);
        CHECK(F::isPlayer(player) && !F::isShip(player) && !F::isFormationName(player));
        CHECK(F::isShip(ship) && !F::isPlayer(ship) && !F::isFormationName(ship));
        CHECK(F::isFormationName(name) && !F::isPlayer(name) && !F::isShip(name));
        CHECK(!F::isPlayer(playerSample) && !F::isShip(shipSample) && !F::isFormationName(buttonSample));

        // the indexes: unset reads -1, set reads back; the wrong kind of page is fatal
        CHECK_EQ(F::getPlayerIndex(player), -1);
        F::setPlayerIndex(player, 3);
        CHECK_EQ(F::getPlayerIndex(player), 3);
        CHECK_EQ(F::getPlayerCurrentShipIndex(player), -1);
        F::setPlayerCurrentShipIndex(player, 5);
        CHECK_EQ(F::getPlayerCurrentShipIndex(player), 5);
        CHECK_EQ(F::getShipIndex(ship), -1);
        F::setShipIndex(ship, 7);
        CHECK_EQ(F::getShipIndex(ship), 7);
        CHECK_EQ(F::getShipCurrentPlayerIndex(ship), -1);
        F::setShipCurrentPlayerIndex(ship, 2);
        CHECK_EQ(F::getShipCurrentPlayerIndex(ship), 2);
        CHECK_EQ(F::getFormationNameIndex(name), -1);
        F::setFormationNameIndex(name, 4);
        CHECK_EQ(F::getFormationNameIndex(name), 4);
        // the player and the ship share the property "Index": they never live on the same page
        CHECK(fatals([&]() { F::getPlayerIndex(ship); }));
        CHECK(fatals([&]() { F::setPlayerIndex(ship, 1); }));
        CHECK(fatals([&]() { F::getPlayerCurrentShipIndex(ship); }));
        CHECK(fatals([&]() { F::setPlayerCurrentShipIndex(ship, 1); }));
        CHECK(fatals([&]() { F::getShipIndex(player); }));
        CHECK(fatals([&]() { F::setShipIndex(player, 1); }));
        CHECK(fatals([&]() { F::getShipCurrentPlayerIndex(player); }));
        CHECK(fatals([&]() { F::setShipCurrentPlayerIndex(player, 1); }));
        CHECK(fatals([&]() { F::getFormationNameIndex(player); }));
        CHECK(fatals([&]() { F::setFormationNameIndex(ship, 1); }));
        CHECK(fatals([&]() { F::getPlayerNetworkId(ship); }));
        CHECK(fatals([&]() { F::getShipNetworkId(player); }));
        CHECK(fatals([&]() { F::populatePlayerData(ship, GroupObject::GroupMember(NetworkId(1), "x")); }));
        CHECK(fatals([&]() { F::populateShipData(player, GroupObject::GroupMember(NetworkId(1), "x")); }));
        CHECK(fatals([&]() { F::clearShipOfPlayerData(player); }));
        CHECK(fatals([&]() { F::populateShipWithPlayerData(player, player); }));
        CHECK(fatals([&]() { F::populateShipWithPlayerData(ship, ship); }));

        // the member data of a player page: the name text, the id and the name as properties
        F::populatePlayerData(player, GroupObject::GroupMember(NetworkId(123456789), "Ann Beta"));
        CHECK_EQ(textOf(player), std::string("Ann Beta"));
        CHECK(F::getPlayerNetworkId(player) == NetworkId(123456789));
        std::string value;
        CHECK(player->GetPropertyNarrow(UILowerString("PlayerName"), value) && value == "Ann Beta");
        // and of a ship page
        F::populateShipData(ship, GroupObject::GroupMember(NetworkId(42), "Bob Gamma"));
        CHECK_EQ(textOf(ship), std::string("Bob Gamma"));
        CHECK(F::getShipNetworkId(ship) == NetworkId(42));
        // the ship takes over the player: name and id, and the two index associations
        F::populateShipWithPlayerData(ship, player);
        CHECK_EQ(textOf(ship), std::string("Ann Beta"));
        CHECK(F::getShipNetworkId(ship) == NetworkId(123456789));
        CHECK_EQ(F::getShipCurrentPlayerIndex(ship), 3);                        // the index of the player
        CHECK_EQ(F::getPlayerCurrentShipIndex(player), 7);                      // the index of the ship
        // clearing the ship: empty text, no player associated, no name, no id
        F::clearShipOfPlayerData(ship);
        CHECK_EQ(textOf(ship), std::string());
        CHECK_EQ(F::getShipCurrentPlayerIndex(ship), -1);
        CHECK(!ship->GetPropertyNarrow(UILowerString("PlayerName"), value));
        CHECK(!ship->GetPropertyNarrow(UILowerString("PlayerNetworkID"), value));
        CHECK(F::getShipNetworkId(ship) == NetworkId());                         // an empty string is the invalid id
        CHECK_EQ(F::getShipIndex(ship), 7);                                     // the ship keeps its own index

        player->Attach(nullptr);
        player->Detach(nullptr);
    }

    // the mediator on the synthetic page; the lists are the ones the group would make (three players, three ships), put in place by hand
    void testDragAndDrop()
    {
        std::printf("-- the constructor, associatePlayerWithShip, OnMessage\n");
        UIPage *const page = loadPage(kFormationDoc, "formation");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiSpaceAssignPlayerFormation *const window = new SwgCuiSpaceAssignPlayerFormation(*page);
        window->fetch();
        CHECK(window->getDoneButton() && window->getVolumeMembers() && window->getVolumeFormations() && window->getFormationShips() && window->getFormationNameText());
        CHECK(window->getPlayerSample() != nullptr && window->getShipSample() != nullptr);
        CHECK(window->isCloseable() && window->isCloseDeactivates());
        CHECK_EQ(window->getCurrentFormation(), 0);
        CHECK(window->getPlayerData().empty() && window->getPlayerShips().empty());

        // without a player in the scene the lists stay empty and the samples are hidden
        window->populateGroupMembersAndShips();
        CHECK(window->getPlayerData().empty() && window->getPlayerShips().empty());
        CHECK(!window->getPlayerSample()->IsVisible() && !window->getShipSample()->IsVisible());

        SwgCuiSpaceAssignPlayerFormation::PageList &players = const_cast<SwgCuiSpaceAssignPlayerFormation::PageList &>(window->getPlayerData());
        SwgCuiSpaceAssignPlayerFormation::PageList &ships = const_cast<SwgCuiSpaceAssignPlayerFormation::PageList &>(window->getPlayerShips());
        const char *const names[3] = { "Ann", "Bob", "Cyd" };
        for (int i = 0; i < 3; ++i)
        {
            UIPage *const player = dynamic_cast<UIPage *>(F::duplicateObjectAsPlayer(window->getPlayerSample()));
            F::setPlayerIndex(player, i);
            F::populatePlayerData(player, GroupObject::GroupMember(NetworkId(100 + i), names[i]));
            players.push_back(player);
            UIPage *const ship = dynamic_cast<UIPage *>(F::duplicateObjectAsShip(window->getShipSample()));
            F::setShipIndex(ship, i);
            F::setTextValue(ship, std::string());
            ships.push_back(ship);
        }
        // every player on the ship of the same index (the end of populateGroupMembersAndShips)
        for (int i = 0; i < 3; ++i)
            window->associatePlayerWithShip(players[static_cast<size_t>(i)], ships[static_cast<size_t>(i)]);
        for (int i = 0; i < 3; ++i)
        {
            CHECK_EQ(textOf(ships[static_cast<size_t>(i)]), std::string(names[i]));
            CHECK_EQ(F::getShipCurrentPlayerIndex(ships[static_cast<size_t>(i)]), i);
            CHECK_EQ(F::getPlayerCurrentShipIndex(players[static_cast<size_t>(i)]), i);
        }

        // Ann (ship 0) dropped on the ship of Bob: they swap
        window->associatePlayerWithShip(players[0], ships[1]);
        CHECK_EQ(textOf(ships[0]), std::string("Bob"));
        CHECK_EQ(textOf(ships[1]), std::string("Ann"));
        CHECK_EQ(textOf(ships[2]), std::string("Cyd"));
        CHECK_EQ(F::getShipCurrentPlayerIndex(ships[0]), 1);
        CHECK_EQ(F::getShipCurrentPlayerIndex(ships[1]), 0);
        CHECK_EQ(F::getPlayerCurrentShipIndex(players[0]), 1);
        CHECK_EQ(F::getPlayerCurrentShipIndex(players[1]), 0);
        CHECK(F::getShipNetworkId(ships[1]) == NetworkId(100) && F::getShipNetworkId(ships[0]) == NetworkId(101));

        // a player dropped on his own ship changes nothing
        window->associatePlayerWithShip(players[2], ships[2]);
        CHECK_EQ(textOf(ships[2]), std::string("Cyd"));
        CHECK_EQ(F::getShipCurrentPlayerIndex(ships[2]), 2);

        // the drag end message of the window: a ship that is the target of a drag from another widget takes the player; other messages and the source itself are ignored
        UIMessage message;
        message.Type = UIMessage::DragEnd;
        message.DragSource = players[2];
        CHECK(window->OnMessage(ships[0], message));
        CHECK_EQ(textOf(ships[0]), std::string("Cyd"));
        CHECK_EQ(textOf(ships[2]), std::string("Bob"));
        message.DragSource = ships[0];
        const std::string before = textOf(ships[0]);
        CHECK(window->OnMessage(ships[0], message));                           // the source is the ship itself: nothing
        CHECK_EQ(textOf(ships[0]), before);
        message.DragSource = players[1];
        message.Type = UIMessage::KeyDown;
        CHECK(window->OnMessage(ships[1], message));                           // not a drag end: nothing
        CHECK_EQ(textOf(ships[1]), std::string("Ann"));
        message.Type = UIMessage::DragEnd;
        CHECK(window->OnMessage(players[0], message));                         // the target is not one of the ships: nothing
        CHECK_EQ(textOf(ships[1]), std::string("Ann"));

        // a drop that is not a player / not a ship is fatal
        CHECK(fatals([&]() { window->associatePlayerWithShip(ships[0], ships[1]); }));
        CHECK(fatals([&]() { window->associatePlayerWithShip(players[0], players[1]); }));

        // fewer ships than players is fatal
        ships.pop_back();
        CHECK(fatals([&]() { window->associatePlayerWithShip(players[0], ships[1]); }));

        players.clear();
        ships.clear();
        window->release();
    }
}

void runFormationTests()
{
    testConstants();
    testMinMax();
    testHelpers();
    testDragAndDrop();
}
