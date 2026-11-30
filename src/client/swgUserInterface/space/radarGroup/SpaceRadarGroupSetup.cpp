// SpaceRadarGroupSetup.cpp -- see SpaceRadarGroupSetup.h.
#include "SpaceRadarGroupSetup.h"

#include "CuiMediatorFactory.h"
#include "GroupSpaceLaunch.h"
#include "SpaceHudHost.h"
#include "SpaceTargetBracketOverlay.h"
#include "SwgCuiSpaceAssignPlayerFormation.h"
#include "SwgCuiSpaceConversation.h"
#include "SwgCuiSpaceFlyOutPage.h"
#include "SwgCuiSpaceGroup.h"
#include "SwgCuiSpaceGroupLaunch.h"
#include "SwgCuiSpaceRadar.h"
#include "SwgCuiTravelHost.h"

#include <typeinfo>

const char *const SpaceRadarGroupSetup::MediatorNames::SpaceConversation = "WS_SpaceConversation";
const char *const SpaceRadarGroupSetup::MediatorNames::SpaceAssignPlayerFormation = "WS_SpaceAssignPlayerFormation";
const char *const SpaceRadarGroupSetup::MediatorNames::SpaceGroupLaunch = "WS_SpaceGroupLaunch";

namespace
{
    // The ticket purchase window asks the launch window for the passengers; every other behaviour is the default host's
    class LaunchMembersTravelHost : public SwgCuiTravelHost
    {
    public:
        virtual void getSpaceGroupLaunchMembers(std::vector<NetworkId> &members)
        {
            members.clear();
            const SwgCuiSpaceGroupLaunch::NetworkIdSet &accepted = SwgCuiSpaceGroupLaunch::getAcceptedMembers();     // ascending order of the std::set
            members.assign(accepted.begin(), accepted.end());
        }
    };

    LaunchMembersTravelHost s_travelHost;
}

void SpaceRadarGroupSetup::installLaunchBindings()
{
    GroupSpaceLaunch::install();
    // the host is replaced only while it is the plain default (an application host keeps its own binding)
    if (typeid(SwgCuiTravelHost::get()) == typeid(SwgCuiTravelHost))
        SwgCuiTravelHost::setHost(&s_travelHost);
}

// The ends of this library's windows in the space HUD (space/hud)
void SpaceRadarGroupSetup::installHudBindings()
{
    // SwgCuiHudWindowManagerSpace performs the createForHud steps itself (SetEnabled flips, setSettingsAutoSizeLocation, setStickyVisible, fetch, activate,
    // addMediator) around the bare constructors of the pages "RadarPage", "FlyOut" and "GroupStatus"
    SpaceHud::registerHudMediator("SwgCuiSpaceRadar", [](UIPage &page) -> CuiMediator * { return new SwgCuiSpaceRadar(page); });
    SpaceHud::registerHudMediator("SwgCuiSpaceFlyOutPage", [](UIPage &page) -> CuiMediator * { return new SwgCuiSpaceFlyOutPage(page); });
    SpaceHud::registerHudMediator("SwgCuiSpaceGroup", [](UIPage &page) -> CuiMediator * { return new SwgCuiSpaceGroup(page); });
    // the comm window's target is the white bracket of the ship target indicator (SpaceTargetBracketOverlay::setTargetId)
    SwgCuiSpaceConversation::setCommTargetHook(&SpaceTargetBracketOverlay::setTargetId);
}

void SpaceRadarGroupSetup::installMediators()
{
    // SwgCuiMediatorFactorySetup::install registers the three windows with addConstructor(name, Constructor<T>(path, true)); they follow each other
    // in the original's order: SpaceConversation, SpaceAssignPlayerFormation ... SpaceGroupLaunch
    if (!CuiMediatorFactory::findConstructor(MediatorNames::SpaceConversation))
        CuiMediatorFactory::addConstructor(MediatorNames::SpaceConversation,
                                           new CuiMediatorFactory::Constructor<SwgCuiSpaceConversation>(SwgCuiSpaceConversation::PagePath, true));
    if (!CuiMediatorFactory::findConstructor(MediatorNames::SpaceAssignPlayerFormation))
        CuiMediatorFactory::addConstructor(MediatorNames::SpaceAssignPlayerFormation,
                                           new CuiMediatorFactory::Constructor<SwgCuiSpaceAssignPlayerFormation>(SwgCuiSpaceAssignPlayerFormation::PagePath, true));
    if (!CuiMediatorFactory::findConstructor(MediatorNames::SpaceGroupLaunch))
        CuiMediatorFactory::addConstructor(MediatorNames::SpaceGroupLaunch,
                                           new CuiMediatorFactory::Constructor<SwgCuiSpaceGroupLaunch>(SwgCuiSpaceGroupLaunch::PagePath, true));
    installLaunchBindings();
    installHudBindings();
}
