// swgcui_login_unit_test -- behaviour of the login / character-select screens with hand-derived expectations.
// No client install needed.  Credentials are never used here.
#include "TestHarness.h"
#include "SwgCuiLoginTestSupport.h"

#include "CuiCachedAvatarManager.h"
#include "CuiLoginManager.h"
#include "SwgCuiLoadingGround.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiSceneSelection.h"
#include "SwgCuiSplash.h"
#include "UIManager.h"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace LoginTest;

namespace
{
    void testPingTracker()
    {
        std::printf("-- CuiLoginManagerPingTracker\n");
        CuiLoginManagerPingTracker t(3);
        CHECK_EQ(t.getAverageMs(), 0u);
        CHECK(t.getSuccessRatio() == 0.0f);
        const uint32_t a = t.startPing(1000);
        t.recordResponse(a, 1050);
        const uint32_t b = t.startPing(2000);
        t.recordResponse(b, 2100);
        t.startPing(3000);                        // the newest ping may still be on its way
        CHECK_EQ(t.getSampleCount(), 3u);
        CHECK_EQ(t.getAverageMs(), 75u);          // (50 + 100) / 2
        CHECK(t.getSuccessRatio() == 1.0f);       // 3 of 3: the newest does not count as lost
        CHECK(std::fabs(t.getScore() - 0.9625f) < 1e-6f);   // 1.0 * (2000 - 75) * 0.0005
        t.startPing(4000);                        // window of 3: the oldest goes
        CHECK_EQ(t.getSampleCount(), 3u);
        CHECK(t.isEnabled());
        t.setEnabled(false);
        CHECK(!t.isEnabled());
        // starts with "if (*param_1 == 0) return 0;": a zero window sends token 0 and records nothing
        CuiLoginManagerPingTracker z(0);
        CHECK_EQ(z.startPing(5000), 0u);
        CHECK_EQ(z.getSampleCount(), 0u);
    }

    void testCachedAvatarNames()
    {
        std::printf("-- CuiCachedAvatarManager file names\n");
        const NetworkId id(static_cast<int64_t>(12345));
        CHECK_EQ(CuiCachedAvatarManager::buildFileName(id, "acct", "Corellia"), std::string("profiles/acct/Corellia/12345.ca"));
        // never: an empty account keeps its "//" (normalizing would cut the name down to "profiles")
        CHECK_EQ(CuiCachedAvatarManager::buildFileName(id, "", "Corellia"), std::string("profiles//Corellia/12345.ca"));
        CHECK(!CuiCachedAvatarManager::getFileName(id, "acct", "Corellia"));     // always returns false
        std::string p = "a\\b\\\\c";
        CuiCachedAvatarManager::normalizePath(p);
        CHECK_EQ(p, std::string("a/b"));          // backslashes become slashes, the path ends at the first "//"
    }

    void testCachedAvatarFile()
    {
        std::printf("-- CuiCachedAvatarManager IFF round trip\n");
        CuiCachedAvatarManager::setRootDirectory("swgcui_login_test_root/");
        CuiCachedAvatarManager::CachedData d;
        d.templateName = "object/creature/player/shared_human_male.iff";
        d.customization = "cust";
        d.planet = "tatooine";
        CuiCachedAvatarManager::CachedData::Item it;
        it.templateName = "object/tangible/wearables/shirt/shared_shirt.iff";
        it.customization = "x";
        it.arrangement = 4;
        d.items.push_back(it);
        const std::string name = "profiles/acct/Test/777.ca";
        CHECK(CuiCachedAvatarManager::saveFile(name, d));
        CuiCachedAvatarManager::CachedData back;
        std::string planet;
        CHECK(CuiCachedAvatarManager::loadFile(name, nullptr, planet, &back));
        CHECK_EQ(planet, std::string("tatooine"));
        CHECK_EQ(back.templateName, d.templateName);
        CHECK_EQ(back.customization, d.customization);
        CHECK_EQ(back.items.size(), static_cast<size_t>(1));
        if (back.items.size() == 1)
        {
            CHECK_EQ(back.items[0].templateName, it.templateName);
            CHECK_EQ(back.items[0].arrangement, 4);
        }
        std::string none;
        CHECK(!CuiCachedAvatarManager::loadFile("profiles/acct/Test/missing.ca", nullptr, none, nullptr));
        CuiCachedAvatarManager::setRootDirectory("");
    }

    void testLoginManagerSimulated()
    {
        std::printf("-- CuiLoginManager simulated clusters\n");
        SwgCuiLoginHost::reset();
        SwgCuiLoginHost::Services &s = SwgCuiLoginHost::services();
        s.getSinglePlayer = []() { return true; };
        int seq = 0;
        s.random = [&seq]() { return seq++; };
        CuiLoginManager::install();
        CuiLoginManager::createSimulatedClusters();
        CHECK_EQ(CuiLoginManager::getClusterCount(), 15);
        CuiLoginManager::ClusterInfo *c0 = CuiLoginManager::findClusterInfo(0);
        CuiLoginManager::ClusterInfo *c1 = CuiLoginManager::findClusterInfo(1);
        CHECK(c0 && c1);
        if (c0 && c1)
        {
            CHECK_EQ(c0->name, std::string("simulated 0"));
            CHECK(!c0->online);                   // id % 3 == 0 is down
            CHECK(c1->online && c1->loading);     // odd and online: loading
            CHECK_EQ(c1->getConnectionAddress().first, std::string("1.2.3.1"));
        }
        CHECK_EQ(CuiLoginManager::findClusterIdByName("SIMULATED 4"), 4u);
        CHECK(CuiLoginManager::canCreateRegularCharacter());   // single player
        CuiLoginManager::remove();
        SwgCuiLoginHost::reset();
    }

    const char *const kSceneDoc =
        "<Page Name='top' Size='400,300'><Page Name='scene' Size='400,300' Visible='false'>"
        "<Data Name='CodeData' OkButton='OkButton' CancelButton='CancelButton' DescriptionText='DescriptionText' PlaceholderImage='PlaceholderImage'"
        " SelectionListbox='SelectionListbox' textbox='textbox' buttonCreate='buttonCreate'/>"
        "<Button Name='OkButton'/><Button Name='CancelButton'/><Button Name='buttonCreate'/><Text Name='DescriptionText'/><Image Name='PlaceholderImage'/>"
        "<Listbox Name='SelectionListbox'/><Textbox Name='textbox'/></Page></Page>";

    void testSceneSelection()
    {
        std::printf("-- SwgCuiSceneSelection\n");
        SwgCuiLoginHost::reset();
        events().clear();
        SwgCuiLoginHost::Services &s = SwgCuiLoginHost::services();
        s.startTransition = [](const std::string &from, const std::string &to) { record("transition:" + from + ">" + to); };
        s.createInfoBox = [](const Unicode::String &) -> void * { record("infobox"); return nullptr; };
        UIPage *page = loadPage(kSceneDoc, "scene");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiSceneSelection *m = new SwgCuiSceneSelection(*page);
        m->fetch();
        // an empty file name: the Ok button only complains
        m->OnButtonPressed(m->getOkButton());
        CHECK_EQ(joined(), std::string("infobox"));
        // Create with a file name leaves for the avatar creation, Cancel for the login page
        events().clear();
        m->getTextbox()->SetLocalText(W("naboo.trn"));
        m->OnButtonPressed(m->getCreateButton());
        m->OnButtonPressed(m->getCancelButton());
        CHECK_EQ(joined(), std::string("transition:SceneSelection>AvatarCreation,transition:SceneSelection>LoginScreen"));
        m->release();
        SwgCuiLoginHost::reset();
    }

    const char *const kSplashDoc =
        "<Page Name='top' Size='800,600'><Page Name='splash' Size='800,600'>"
        "<Data Name='CodeData' textVersion='textVersion'/>"
        "<Page Name='0'/><Page Name='1'/><Page Name='2noJTL'/><Page Name='2withJTL'/><Page Name='JTLJapan'/><Text Name='textVersion'/></Page></Page>";

    void testSplash()
    {
        std::printf("-- SwgCuiSplash page selection\n");
        SwgCuiLoginHost::reset();
        SwgCuiLoginHost::Services &s = SwgCuiLoginHost::services();
        s.getVersionString = []() { return std::string("1.2"); };
        s.getGameFeatureBits = []() { return 0x10u; };
        UIPage *page = loadPage(kSplashDoc, "splash");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiSplash *m = new SwgCuiSplash(*page);
        m->fetch();
        CHECK(m->getSplashPage(2) == page->GetChild("2withJTL"));     // SKU bit 0x10
        CHECK_EQ(m->getPageIndex(), 0);
        m->release();
        s.getLanguage = []() { return std::string("ja"); };
        UIPage *page2 = loadPage(kSplashDoc, "splash");
        SwgCuiSplash *m2 = new SwgCuiSplash(*page2);
        m2->fetch();
        CHECK(m2->getSplashPage(2) == page2->GetChild("JTLJapan"));
        m2->release();
        SwgCuiLoginHost::reset();
    }

    void testLoadingStages()
    {
        std::printf("-- CuiLoadingStages\n");
        CuiLoadingStages::set(CuiLoadingStages::WorldLoaded, true);
        CHECK(CuiLoadingStages::get(CuiLoadingStages::WorldLoaded));
        CHECK(!CuiLoadingStages::get(CuiLoadingStages::PlayerReady));
        CuiLoadingStages::setLoadingGroundShowing(true);
        CHECK(CuiLoadingStages::isLoadingGroundShowing());
        CuiLoadingStages::setLoadingGroundShowing(false);
        CuiLoadingStages::set(CuiLoadingStages::WorldLoaded, false);
    }
}

int main()
{
    testPingTracker();
    testCachedAvatarNames();
    testCachedAvatarFile();
    testLoginManagerSimulated();
    testSceneSelection();
    testSplash();
    testLoadingStages();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
