// swgcuiauction_binding_test -- AuctionManagerClientBinding (the AuctionManagerClient::Host bound to Game, GameNetwork, TextManager, CuiStringVariablesManager and
// CuiAuctionManager).  Hand derived expectations: the binding forwards to its neighbours, so the answers must equal theirs; install / remove must set up and
// tear down both managers.
#include "TestHarness.h"
#include "AuctionTestSupport.h"

#include "AuctionManagerClient.h"
#include "AuctionManagerClientBinding.h"
#include "CuiAuctionManager.h"
#include "CuiMediatorFactory.h"
#include "CuiStringIdsAuction.h"
#include "Game.h"

#include <cstdio>

using namespace AuctionTest;

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    installLocalization();
    CuiMediatorFactory::install();

    CHECK(AuctionManagerClient::getHost() == nullptr);
    AuctionManagerClientBinding::install();                                  // sets the host, AuctionManagerClient::install, CuiAuctionManager::install
    CHECK(AuctionManagerClient::getHost() == &AuctionManagerClientBinding::get());
    CHECK(CuiAuctionManager::isInstalled());

    AuctionManagerClient::Host &h = *AuctionManagerClient::getHost();
    CHECK(h.getSinglePlayer() == Game::getSinglePlayer());
    NetworkId id;
    CHECK(!h.getPlayerId(id) || Game::getPlayer() != nullptr);              // no player object in this process
    CHECK(h.getSceneId() == Game::getSceneId());
    // Game keeps the flag; the binding answers it
    CHECK(h.isProfanityFiltered() == Game::isProfanityFiltered());
    Game::setProfanityFiltered(false);
    CHECK(!h.isProfanityFiltered());
    Game::setProfanityFiltered(true);
    CHECK(h.isProfanityFiltered());

    // CuiStringVariablesManager::process of an id without variables is its localized text
    const Unicode::String text = h.process(CuiStringIdsAuction::waiting_sell(), Unicode::String(), Unicode::String(), Unicode::String(), 0, 0.0f);
    CHECK_EQ(N(text), std::string("[ui_auc]:waiting_sell"));

    // CuiAuctionManager::handleItemRetrieve of an unknown item only warns
    h.handleItemRetrieve(NetworkId(5));
    CHECK_EQ(CuiAuctionManager::getOutstandingRetrieveRequestCount(), 0);

    // the binding does not create item preview objects: no object
    CHECK(h.createObject("object/tangible/test.iff") == nullptr);

    // a second install is ignored; remove drops both managers and the host
    AuctionManagerClientBinding::install();
    AuctionManagerClientBinding::remove();
    CHECK(AuctionManagerClient::getHost() == nullptr);
    CHECK(!CuiAuctionManager::isInstalled());

    CuiMediatorFactory::remove();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
