// w23_05_hyperspace_test -- the hyperspace map screen (SwgCuiHyperspaceMap, "/space.hyperspace") on a synthetic page built from text (the real
// UIButton / UIText / UIPage widgets): the constructor (the CodeData lookups, the widgets' initial state, the mediator states), the system button table, formatSystemLocation
// with in-memory string tables, the cancel flow and the presses that need a player creature (no popup without one).  The flows with the real popup menu, the real hyperspace tables and
// the command that reaches the server need the game installation and are not covered here.
#include "TestHarness.h"

#include "W2305Support.h"

#include "TestTables.h"

#include "CuiMediator.h"
#include "CreatureObject.h"
#include "DataTableManager.h"
#include "HyperspaceManager.h"
#include "SwgCuiHyperspaceMap.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIPopupMenu.h"
#include "UIButton.h"
#include "UIDataLoaders.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIPage.h"
#include "UIText.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W2305;

namespace
{
    std::string pageDocument(const char *omitted = nullptr)
    {
        std::string doc = "<Page Name='root' Size='800,600'><Page Name='space' Size='800,600'><Page Name='hyperspace' Size='400,300'><Data Name='CodeData'";
        const char *const keys[] = { "buttonHyperspace", "buttonCancel", "buttonCorellia", "buttonDantooine", "buttonDathomir", "buttonEndor", "buttonLok", "buttonNaboo", "buttonRori",
                                     "buttonTalus", "buttonTatooine", "buttonYavin4", "hyperspacePointName", "hyperspacePointDescription", "hyperspacePointSystemLocation" };
        for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
            doc += std::string(" ") + keys[i] + "='" + ((omitted && std::strcmp(omitted, keys[i]) == 0) ? "nowhere" : keys[i]) + "'";   // a path that names no object
        doc += "/>";
        for (size_t i = 0; i < 12; ++i)
            doc += std::string("<Button Name='") + keys[i] + "'/>";
        for (size_t i = 12; i < 15; ++i)
            doc += std::string("<Text Name='") + keys[i] + "'/>";
        doc += "</Page></Page></Page>";
        return doc;
    }

    bool sameBits(float a, float b) { return std::memcmp(&a, &b, 4) == 0; }

    void testTable()
    {
        std::printf("-- the system button table (OnButtonPressed)\n");
        CHECK_STR(SwgCuiHyperspaceMap::MediatorName, "WS_HyperspaceMap");
        CHECK_STR(SwgCuiHyperspaceMap::PagePath, "/space.hyperspace");
        CHECK_EQ(SwgCuiHyperspaceMap::systemButtonCount(), 10);
        const SwgCuiHyperspaceMap::SystemButton *table = SwgCuiHyperspaceMap::systemButtons();
        const char *const planets[10] = { "Corellia", "Dantooine", "Dathomir", "Endor", "Lok", "Naboo", "Rori", "Talus", "Tatooine", "Yavin4" };
        for (int i = 0; i < 10; ++i)
        {
            CHECK_EQ(std::string(table[i].codeDataName), std::string("button") + planets[i]);
            std::string scene = std::string("space_") + planets[i];
            for (size_t k = 0; k < scene.size(); ++k)
                if (scene[k] >= 'A' && scene[k] <= 'Z')
                    scene[k] = static_cast<char>(scene[k] - 'A' + 'a');
            CHECK_EQ(std::string(table[i].sceneId), scene);
        }
    }

    void testFormat()
    {
        std::printf("-- formatSystemLocation\n");
        StringTables tables;
        tables["planet_n"]["space_tatooine"] = "Tatooine";
        tables["planet_n"]["space_naboo"] = "Naboo";
        installLocalization(tables);

        HyperspaceManager::HyperspaceLocation location;
        location.name = "tatooine_station";
        location.sceneName = "space_tatooine";
        location.location = Vector(1.4f, -2.5f, 300.7f);
        // " (%.0f, %.0f, %.0f)" after the localized system name: round half to even for the exact halves, the doubles of the three floats
        CHECK_EQ(N(SwgCuiHyperspaceMap::formatSystemLocation(location)), std::string("Tatooine (1, -2, 301)"));
        location.sceneName = "space_naboo";
        location.location = Vector(-4000.0f, 0.0f, 12345.0f);
        CHECK_EQ(N(SwgCuiHyperspaceMap::formatSystemLocation(location)), std::string("Naboo (-4000, 0, 12345)"));
        location.location = Vector(0.49f, 0.5f, 1.5f);
        CHECK_EQ(N(SwgCuiHyperspaceMap::formatSystemLocation(location)), std::string("Naboo (0, 0, 2)"));
        // an unknown system: the localized text of a missing entry (the string table has no such key) followed by the location
        location.sceneName = "space_unknown";
        location.location = Vector(7.0f, 8.0f, 9.0f);
        const std::string unknown = N(SwgCuiHyperspaceMap::formatSystemLocation(location));
        CHECK(unknown.size() > std::string(" (7, 8, 9)").size());
        CHECK(unknown.compare(unknown.size() - 10, 10, " (7, 8, 9)") == 0);
    }

    void testScreen()
    {
        std::printf("-- the constructor, the activation and the cancel flow\n");
        UIPage *const page = loadPage(pageDocument(), "space.hyperspace");
        CHECK(page != nullptr);
        if (!page)
            return;
        UIText *const nameText = dynamic_cast<UIText *>(page->GetObjectFromPath("hyperspacePointName"));
        UIText *const descriptionText = dynamic_cast<UIText *>(page->GetObjectFromPath("hyperspacePointDescription"));
        UIText *const locationText = dynamic_cast<UIText *>(page->GetObjectFromPath("hyperspacePointSystemLocation"));
        CHECK(nameText && descriptionText && locationText);
        if (!nameText || !descriptionText || !locationText)
            return;
        nameText->SetText(W("stale name"));
        descriptionText->SetText(W("stale description"));
        locationText->SetText(W("stale location"));

        SwgCuiHyperspaceMap *const screen = new SwgCuiHyperspaceMap(*page);
        screen->fetch();
        // the buttons are the CodeData objects, the Hyperspace button starts disabled, the texts are cleared
        CHECK(screen->getButtonHyperspace() == page->GetObjectFromPath("buttonHyperspace"));
        CHECK(screen->getButtonCancel() == page->GetObjectFromPath("buttonCancel"));
        for (int i = 0; i < 10; ++i)
            CHECK(screen->getSystemButton(i) == page->GetObjectFromPath(SwgCuiHyperspaceMap::systemButtons()[i].codeDataName));
        CHECK(screen->getSystemButton(-1) == nullptr && screen->getSystemButton(10) == nullptr);
        CHECK(screen->getButtonHyperspace() && !screen->getButtonHyperspace()->IsEnabled());
        CHECK(nameText->GetLocalText().empty() && descriptionText->GetLocalText().empty() && locationText->GetLocalText().empty());
        CHECK(screen->getTextName() == nameText && screen->getTextDescription() == descriptionText && screen->getTextSystemLocation() == locationText);
        CHECK(screen->getSelectedHyperspacePoint().empty());
        CHECK(screen->hasState(CuiMediator::MS_closeable));
        CHECK(screen->hasState(CuiMediator::MS_closeDeactivates));
        CHECK(!screen->isActive());

        screen->activate();
        CHECK(screen->isActive());

        // a press of a system button needs the player creature (returns without one): no popup menu appears
        CHECK(Game::getPlayerCreature() == nullptr);
        for (int i = 0; i < 10; ++i)
            screen->OnButtonPressed(screen->getSystemButton(i));
        CHECK(UIMenuContext::GetContextPage() == nullptr || UIMenuContext::GetContextPage()->GetChildCount() == 0);

        // the Hyperspace button without a selected point does nothing; the screen stays open
        screen->getButtonHyperspace()->SetEnabled(true);
        screen->OnButtonPressed(screen->getButtonHyperspace());
        CHECK(screen->isActive());

        // an unrelated widget is ignored
        screen->OnButtonPressed(nameText);
        CHECK(screen->isActive());

        // Cancel closes through the workspace (none here: close, which deactivates a closeDeactivates mediator)
        screen->OnButtonPressed(screen->getButtonCancel());
        CHECK(!screen->isActive());

        screen->release();
    }

    void testMissingCodeData()
    {
        std::printf("-- a missing CodeData entry is fatal (getCodeDataObject with optional = false)\n");
        UIPage *const page = loadPage(pageDocument("buttonRori"), "space.hyperspace");
        CHECK(page != nullptr);
        if (!page)
            return;
        bool threw = false;
        try
        {
            SwgCuiHyperspaceMap *const screen = new SwgCuiHyperspaceMap(*page);
            screen->fetch();
            screen->release();
        }
        catch (const std::exception &)
        {
            threw = true;
        }
        CHECK(threw);
    }

    // The popup of a system lists the points of the scene whose required command the player has (CreatureObject::hasCommand), in the table's order.  The 2005 install's table has
    // no required commands, so the filter is driven by synthetic hyperspace tables (DTII) behind the IffSource provider.
    std::vector<std::string> popupItemNames()
    {
        std::vector<std::string> names;
        UIPage *const contextPage = UIMenuContext::GetContextPage();
        if (!contextPage)
            return names;
        UIBaseObject::UIObjectList kids;
        contextPage->GetChildren(kids);
        for (UIBaseObject::UIObjectList::iterator i = kids.begin(); i != kids.end(); ++i)
            if (UIPopupMenu *const popup = dynamic_cast<UIPopupMenu *>(*i))
                if (UIDataSourceContainer *const container = popup->GetDataSourceContainer())
                {
                    UIBaseObject::UIObjectList items;
                    container->GetChildren(items);
                    for (UIBaseObject::UIObjectList::iterator k = items.begin(); k != items.end(); ++k)
                        names.push_back((*k)->GetName());
                }
        return names;
    }

    void testRequiredCommands()
    {
        std::printf("-- the popup of a system: points whose required command the player has\n");
        W2305::provider().files["datatables/space/hyperspace/system_locations.iff"] =
            CmTables::simpleTable({ "SCENE", "X", "Y", "Z" }, { "s", "i", "i", "i" }, { { "space_corellia", "0", "0", "0" }, { "space_naboo", "100", "0", "0" } });
        W2305::provider().files["datatables/space/hyperspace/hyperspace_locations.iff"] = CmTables::simpleTable(
            { "HYPERSPACE_POINT_NAME", "SCENE", "X", "Y", "Z", "REQUIRED_COMMAND" }, { "s", "s", "i", "i", "i", "s" },
            { { "point_free", "space_corellia", "10", "20", "30", "" },
              { "point_gated", "space_corellia", "40", "50", "60", "jump_gated" },
              { "point_free_too", "space_corellia", "7", "8", "9", "" },
              { "naboo_point", "space_naboo", "1", "2", "3", "" } });
        DataTableManager::install(false);
        HyperspaceManager::install();
        std::vector<HyperspaceManager::HyperspaceLocation> locations;
        CHECK(HyperspaceManager::getHyperspacePoints("space_corellia", locations));
        CHECK_EQ(locations.size(), static_cast<size_t>(3));
        CHECK(locations.size() == 3 && locations[1].name == "point_gated" && locations[1].requiredCommand == "jump_gated" && locations[1].location.y == 50.0f);

        UIPage *const page = loadPage(pageDocument(), "space.hyperspace");
        CHECK(page != nullptr);
        if (!page)
            return;
        UIManager::gUIManager().SetRootPage(dynamic_cast<UIPage *>(page->GetParent() ? page->GetParent()->GetParent() : nullptr));
        PlayerScene player("w23_05_hyperspace", 9700);
        SwgCuiHyperspaceMap *const screen = new SwgCuiHyperspaceMap(*page);
        screen->fetch();
        screen->activate();

        // The player lacks the command (the command list lives on the PlayerObject in the creature's ghost slot; this creature has none): the gated point is left out and the
        // others keep the table's order.
        CHECK(!player.creature->hasCommand("jump_gated"));
        UIMenuContext::PopContextWidgets(nullptr);
        screen->OnButtonPressed(screen->getSystemButton(0));                    // Corellia
        std::vector<std::string> names = popupItemNames();
        CHECK(names == (std::vector<std::string>{ "point_free", "point_free_too" }));
        UIMenuContext::PopContextWidgets(nullptr);

        // Naboo has one free point; a system without points (Dantooine) opens no popup at all (answers false)
        screen->OnButtonPressed(screen->getSystemButton(5));
        names = popupItemNames();
        CHECK(names == (std::vector<std::string>{ "naboo_point" }));
        UIMenuContext::PopContextWidgets(nullptr);
        screen->OnButtonPressed(screen->getSystemButton(1));
        CHECK(popupItemNames().empty());
        UIMenuContext::PopContextWidgets(nullptr);

        screen->release();
        UIManager::gUIManager().SetRootPage(nullptr);
        HyperspaceManager::remove();
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    installCrashFilter();
    setUpObjectEnvironment();
    installPlayerEnvironment();
    UIDataLoaders::registerAll();
    testTable();
    testFormat();
    testScreen();
    testMissingCodeData();
    testRequiredCommands();
    std::printf("w23_05_hyperspace_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
