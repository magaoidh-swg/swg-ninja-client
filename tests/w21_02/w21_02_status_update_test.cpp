// w21_02_status_update_test -- SwgCuiStatusGround::handleMfdStatusUpdate, onMfdStatusUpdate and the replay of the held message in update,
// with expectations derived by hand from the behaviour of the original:
//   * onMfdStatusUpdate gives the ClientMfdStatusUpdateMessage to every status panel whose target is the message's source id;
//   * handleMfdStatusUpdate keeps a copy of the message (+0xf4); the message's scene equals the current scene id: slot 22 turns the direction arrow (atan2 of the direction to the
//     coordinates minus the heading of the viewer, over 2 pi, minus a quarter), with the distance shown (sqrt of the squared distance to the player, "\#ffffff  (%.0fm)\#.", the
//     format) behind the last name when the panel shows distances, and the arrow is shown; another scene: "<last name> (<localized planet name>)" and the arrow is
//     hidden; in both cases the arrow gets the colour (96, 96, 96, 255);
//   * update replays the held message every frame while the target does not resolve, and drops it the first frame the target resolves.
#include "CuiMediator.h"
#include "MiscServerClientMessages.h"
#include "NetworkId.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiStatusGround.h"
#include "TestHarness.h"
#include "W821Support.h"

#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace W821;

namespace
{
    typedef SwgCuiHudServices::TargetInfo TargetInfo;

    struct World
    {
        World() : now(10.0f), sceneId("tatooine"), playerX(0.0f), playerY(0.0f), playerZ(0.0f), viewerX(0.0f), viewerZ(0.0f), forwardX(0.0f), forwardZ(1.0f) {}
        float now;
        std::string sceneId;
        float playerX, playerY, playerZ;
        float viewerX, viewerZ, forwardX, forwardZ;
        std::map<int64_t, TargetInfo> targets;
    };
    World *s_world = nullptr;

    void collect()
    {
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    void installServices(World &w)
    {
        s_world = &w;
        SwgCuiHudServices::reset();
        SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        s.getElapsedTime = [] { return s_world->now; };
        s.getPlayerId = [] { return NetworkId(1); };
        s.describeTarget = [](const NetworkId &id, TargetInfo &out) {
            std::map<int64_t, TargetInfo>::const_iterator it = s_world->targets.find(id.getValue());
            if (it == s_world->targets.end())
                return false;
            out = it->second;
            return true;
        };
        s.getSceneId = [] { return s_world->sceneId; };
        s.getPlayerPosition = [](float &x, float &y, float &z) { x = s_world->playerX; y = s_world->playerY; z = s_world->playerZ; return true; };
        s.getViewerFrame = [](float &x, float &z, float &fx, float &fz) { x = s_world->viewerX; z = s_world->viewerZ; fx = s_world->forwardX; fz = s_world->forwardZ; return true; };
        s.getPlanetName = [](const std::string &scene) { return W(("Planet " + scene).c_str()); };
        s.attributeName = [](int a) { return W(SwgCuiHudServices::attributeKey(a)); };
        s.attributeDescription = [](int a) { return W(SwgCuiHudServices::attributeKey(a)); };
        s.stateKey = [](int state) { return std::string("state") + std::to_string(state); };
        s.postureKey = [](int posture) { return std::string("posture") + std::to_string(posture); };
        s.postureIconPath = [](int posture) { return std::string("/p/") + std::to_string(posture); };
        s.stateIconPath = [](const std::string &key) { return std::string("/s/") + key; };
        s.setIconStyle = [](UIWidget &, const std::string &) {};
        s.postureTooltip = [](int posture) { return W(("posture " + std::to_string(posture)).c_str()); };
        s.stateText = [](const std::string &key, bool) { return W(key.c_str()); };
    }

    const char *const kStatusDoc =
        "<Page Name='top' Size='800,600'><Page Name='status' Size='300,100'>"
        "<Data Name='CodeData' pageH='bars.barH' pageM='bars.barM' pageA='bars.barA' textName='textName' iconPosture='iconPosture' iconDifficulty='iconDifficulty' "
        "volumeStates='states' sampleStateIcon='sampleStateIcon' directionArrow='arrow'/>"
        "<Text Name='textName' Size='100,20'/><Image Name='iconPosture' Size='16,16'/><Image Name='iconDifficulty' Size='16,16'/><Image Name='arrow' Size='16,16'/>"
        "<Image Name='sampleStateIcon' Size='16,16'/><Page Name='states' Size='100,20'></Page>"
        "<Page Name='bars' Size='300,60'>@BARS@</Page></Page></Page>";

    std::string statusDoc()
    {
        std::string doc = kStatusDoc;
        const std::string bars = barXml("barH") + barXml("barM") + barXml("barA");
        doc.replace(doc.find("@BARS@"), 6, bars);
        return doc;
    }

    float expectedRotation(float targetX, float targetZ, const World &w)
    {
        const double pi = 3.1415927410125732;
        const double toTarget = std::atan2(static_cast<double>(targetX) - w.viewerX, static_cast<double>(targetZ) - w.viewerZ);
        const double forward = std::atan2(static_cast<double>(w.forwardX), static_cast<double>(w.forwardZ));
        return static_cast<float>((toTarget - forward) / (pi + pi) - 0.25);
    }

    void testStatusUpdate()
    {
        std::printf("-- SwgCuiStatusGround MFD status update\n");
        World world;
        installServices(world);
        UIPage *page = loadPage(statusDoc(), "status");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiStatusGround *status = new SwgCuiStatusGround(*page);
        status->fetch();
        UIWidget *const arrow = status->getDirectionArrow();
        CHECK(arrow != nullptr);
        if (!arrow)
            return;
        CHECK(status->getLastMfdStatus() == nullptr);                              // the constructor clears +0xf4

        // a group member the client has no object for (id 5 is not in the world): the panel only knows the name
        status->setLastName(W("Bob"));
        status->setTargetId(NetworkId(5));
        CHECK(status->getTargetId() == NetworkId(5));
        const UIString before = status->getNameText()->GetLocalText();
        (void)before;

        // another source: nothing happens to this panel
        SwgCuiStatusGround::onMfdStatusUpdate(ClientMfdStatusUpdateMessage("tatooine", 6, NetworkVector{ 0.0f, 0.0f, 100.0f }));
        CHECK(status->getLastMfdStatus() == nullptr);

        // the same scene, straight ahead, 100 m: the arrow points forward (-0.25 turns), grey, shown; the distance label is off
        SwgCuiStatusGround::onMfdStatusUpdate(ClientMfdStatusUpdateMessage("tatooine", 5, NetworkVector{ 0.0f, 0.0f, 100.0f }));
        CHECK(status->getLastMfdStatus() != nullptr);
        if (status->getLastMfdStatus())
        {
            CHECK_STR(status->getLastMfdStatus()->getSceneName().c_str(), "tatooine");
            CHECK_EQ(static_cast<long long>(status->getLastMfdStatus()->getSourceId()), 5LL);
            CHECK(status->getLastMfdStatus()->getWorldCoordinates().z == 100.0f);
        }
        CHECK(arrow->IsVisible());
        CHECK(arrow->GetRotation() == expectedRotation(0.0f, 100.0f, world));
        CHECK(std::fabs(arrow->GetRotation() - (-0.25f)) < 1.0e-6f);
        CHECK(arrow->GetColor() == UIColor(96, 96, 96, 255));
        CHECK_STR(N(status->getNameText()->GetLocalText()).c_str(), "");

        // the panel shows distances: "<last name>\#ffffff  (100m)\#."
        status->setShowDistance(true);
        SwgCuiStatusGround::onMfdStatusUpdate(ClientMfdStatusUpdateMessage("tatooine", 5, NetworkVector{ 0.0f, 0.0f, 100.0f }));
        CHECK_STR(N(status->getNameText()->GetLocalText()).c_str(), "Bob\\#ffffff  (100m)\\#.");

        // a 3-4-12 triangle away: 13 m, rounded to whole meters
        SwgCuiStatusGround::onMfdStatusUpdate(ClientMfdStatusUpdateMessage("tatooine", 5, NetworkVector{ 3.0f, 4.0f, 12.0f }));
        CHECK_STR(N(status->getNameText()->GetLocalText()).c_str(), "Bob\\#ffffff  (13m)\\#.");
        CHECK(arrow->GetRotation() == expectedRotation(3.0f, 12.0f, world));

        // the held message is replayed by update while the object does not resolve: the player (and the viewer) moved to z = 50 and turned to face +x
        world.playerZ = 50.0f;
        world.viewerZ = 50.0f;
        world.forwardX = 1.0f;
        world.forwardZ = 0.0f;
        world.now = 20.0f;
        status->update(0.1f);
        CHECK(status->getLastMfdStatus() != nullptr);
        CHECK(arrow->IsVisible());                                                 // the arrow is not hidden while a message is held
        CHECK(arrow->GetRotation() == expectedRotation(3.0f, 12.0f, world));
        CHECK_STR(N(status->getNameText()->GetLocalText()).c_str(), "Bob\\#ffffff  (38m)\\#.");   // sqrt(3^2 + 4^2 + (12 - 50)^2) = sqrt(1469) = 38.3

        // another scene: the name and the planet in brackets, no arrow
        SwgCuiStatusGround::onMfdStatusUpdate(ClientMfdStatusUpdateMessage("naboo", 5, NetworkVector{ 10.0f, 0.0f, 10.0f }));
        CHECK_STR(N(status->getNameText()->GetLocalText()).c_str(), "Bob (Planet naboo)");
        CHECK(!arrow->IsVisible());
        CHECK(arrow->GetColor() == UIColor(96, 96, 96, 255));
        world.now = 30.0f;
        status->update(0.1f);                                                      // replayed: still the other scene
        CHECK_STR(N(status->getNameText()->GetLocalText()).c_str(), "Bob (Planet naboo)");
        CHECK(!arrow->IsVisible());

        // the object resolves: the held message goes and the arrow follows the object
        TargetInfo target;
        target.exists = true;
        target.objectType = 0x53484950;
        target.isTangible = true;
        target.hitPoints = 10;
        target.maxHitPoints = 20;
        target.name = W("Bob");
        world.targets[5] = target;
        world.now = 40.0f;
        status->update(0.1f);
        CHECK(status->getLastMfdStatus() == nullptr);

        // without a target object and without a message the arrow is hidden
        world.targets.clear();
        world.now = 50.0f;
        status->update(0.1f);
        CHECK(status->getLastMfdStatus() == nullptr);
        CHECK(!arrow->IsVisible());

        status->release();
        collect();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testStatusUpdate();
    std::printf("w21_02_status_update_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
