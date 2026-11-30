// SpaceRadarGroupSetup.h -- the registration of the windows of this library in SwgCuiMediatorFactorySetup::install and the bindings of the launch invitation.
//
// "WS_SpaceConversation" -> "/space.convo" (SwgCuiSpaceConversation, Constructor vtable), "WS_SpaceAssignPlayerFormation" -> "/space.formation"
// (SwgCuiSpaceAssignPlayerFormation) and "WS_SpaceGroupLaunch" -> "/space.spaceGroupLaunch" (SwgCuiSpaceGroupLaunch) are workspace windows
// (duplicateOnly true).  The space radar, the group window and the fly out page are NOT created through the factory: the space HUD window manager (SwgCuiHudWindowManagerSpace
// builds them from the pages "RadarPage", "GroupStatus" and "FlyOut" (SwgCuiSpaceRadar::createForHud / SwgCuiSpaceGroup::createForHud / SwgCuiSpaceFlyOutPage::createForHud).
// The space HUD window manager takes from this library only the bare constructors, registered by installHudBindings with SpaceHud::registerHudMediator("SwgCuiSpaceRadar" /
// "SwgCuiSpaceGroup" / "SwgCuiSpaceFlyOutPage", [](UIPage &page) { return new <class>(page); }) (it performs the createForHud steps itself).  The dogfight taunt of the HUD action
// reaches SwgCuiSpaceConversation::setTauntInfo through SpaceHud::Host::setSpaceConversation (core/SpaceHudBindings.cpp), and the comm target goes to the ship
// target indicator (SpaceTargetBracketOverlay::setTargetId, the hook installed by installHudBindings).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SPACERADARGROUPSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SPACERADARGROUPSETUP_H

namespace SpaceRadarGroupSetup
{
    struct MediatorNames
    {
        static const char *const SpaceConversation;             // "WS_SpaceConversation"
        static const char *const SpaceAssignPlayerFormation;    // "WS_SpaceAssignPlayerFormation"
        static const char *const SpaceGroupLaunch;              // "WS_SpaceGroupLaunch"
    };

    // the three addConstructor calls, then the controller messages 0x437 / 0x439 of the launch invitation (GroupSpaceLaunch::install) and the travel window's
    // accepted launch members (SwgCuiTravelHost::getSpaceGroupLaunchMembers).  Idempotent: a name that already has a constructor keeps it.
    void installMediators();
    void installLaunchBindings();
    // the space HUD ends: the three HUD mediator constructors of SwgCuiHudWindowManagerSpace and the comm target hook.  Idempotent.
    void installHudBindings();
}

#endif
