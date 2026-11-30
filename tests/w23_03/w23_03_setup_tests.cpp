// w23_03_setup_tests.cpp -- the registration of the three workspace windows (SpaceRadarGroupSetup::installMediators, the additions to SwgCuiMediatorFactorySetup::install)
// and the bindings of the launch invitation.  Expectations come from the registrations of the original: Constructor<T>(path, true) under the names WS_SpaceConversation,
// WS_SpaceAssignPlayerFormation and WS_SpaceGroupLaunch.
#include "TestHarness.h"

#include "W2303Support.h"

#include "CuiMediatorFactory.h"
#include "GroupSpaceLaunch.h"
#include "SpaceRadarGroupSetup.h"
#include "SwgCuiSpaceAssignPlayerFormation.h"
#include "SwgCuiSpaceConversation.h"
#include "SwgCuiSpaceGroupLaunch.h"
#include "SwgCuiTravelHost.h"

#include <cstdio>
#include <typeinfo>
#include <vector>

using namespace W2303Test;

void runSetupTests();

namespace
{
    void testRegistration()
    {
        std::printf("-- SpaceRadarGroupSetup::installMediators: the three workspace windows\n");
        CHECK_STR(SpaceRadarGroupSetup::MediatorNames::SpaceConversation, "WS_SpaceConversation");
        CHECK_STR(SpaceRadarGroupSetup::MediatorNames::SpaceAssignPlayerFormation, "WS_SpaceAssignPlayerFormation");
        CHECK_STR(SpaceRadarGroupSetup::MediatorNames::SpaceGroupLaunch, "WS_SpaceGroupLaunch");

        CuiMediatorFactory::install();
        CHECK(CuiMediatorFactory::findConstructor("WS_SpaceConversation") == nullptr);
        GroupSpaceLaunch::remove();
        SpaceRadarGroupSetup::installMediators();

        CuiMediatorFactory::ConstructorBase *const convo = CuiMediatorFactory::findConstructor("WS_SpaceConversation");
        CuiMediatorFactory::ConstructorBase *const formation = CuiMediatorFactory::findConstructor("WS_SpaceAssignPlayerFormation");
        CuiMediatorFactory::ConstructorBase *const launch = CuiMediatorFactory::findConstructor("WS_SpaceGroupLaunch");
        CHECK(convo && formation && launch);
        if (!(convo && formation && launch))
            return;
        CHECK(convo->isDuplicateOnly() && formation->isDuplicateOnly() && launch->isDuplicateOnly());
        CHECK_EQ(convo->getPath(), std::string("/space.convo"));
        CHECK_EQ(formation->getPath(), std::string("/space.formation"));
        CHECK_EQ(launch->getPath(), std::string("/space.spaceGroupLaunch"));
        CHECK(convo->getTypeId() == typeid(SwgCuiSpaceConversation));
        CHECK(formation->getTypeId() == typeid(SwgCuiSpaceAssignPlayerFormation));
        CHECK(launch->getTypeId() == typeid(SwgCuiSpaceGroupLaunch));
        CHECK(CuiMediatorFactory::findConstructor("ws_spaceconversation") == convo);           // the map compares without case
        CHECK(CuiMediatorFactory::isValidName("WS_SpaceGroupLaunch"));

        // the radar, the group window and the fly out page are created by the HUD, not by the factory
        CHECK(CuiMediatorFactory::findConstructor("SwgCuiSpaceRadar") == nullptr && CuiMediatorFactory::findConstructor("WS_SpaceRadar") == nullptr);
        CHECK(CuiMediatorFactory::findConstructor("FlyOut") == nullptr && CuiMediatorFactory::findConstructor("SwgCuiSpaceGroupStatus") == nullptr);

        // idempotent: a name that has a constructor keeps it
        SpaceRadarGroupSetup::installMediators();
        CHECK(CuiMediatorFactory::findConstructor("WS_SpaceConversation") == convo);
        CHECK(CuiMediatorFactory::findConstructor("WS_SpaceAssignPlayerFormation") == formation);
        CHECK(CuiMediatorFactory::findConstructor("WS_SpaceGroupLaunch") == launch);

        // the launch bindings: the controller messages 0x437 / 0x439 and the travel window's list of passengers
        CHECK(GroupSpaceLaunch::isInstalled());
        std::vector<NetworkId> members;
        members.push_back(NetworkId(1));
        SwgCuiTravelHost::get().getSpaceGroupLaunchMembers(members);
        CHECK(members.empty());                                                                // nobody accepted yet
        CuiMediatorFactory::remove();
        GroupSpaceLaunch::remove();
        SwgCuiTravelHost::setHost(nullptr);
    }
}

void runSetupTests() { testRegistration(); }
