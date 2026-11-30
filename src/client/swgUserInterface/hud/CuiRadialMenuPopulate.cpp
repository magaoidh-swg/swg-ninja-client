// CuiRadialMenuPopulate.cpp -- CuiRadialMenuManager::populateMenu and setupCombatMenu: which entries the client itself offers for an object.
// The decision tree is the one of the 2005 client; the facts it tests are ObjectFacts / PlayerFacts.
#include "CuiRadialMenuInternal.h"
#include "CuiRadialMenuManager.h"
#include "GameObjectTypes.h"

namespace
{
    using namespace CuiRadialMenuInternal;
    typedef CuiRadialMenuManager::ObjectFacts ObjectFacts;
    typedef CuiRadialMenuManager::PlayerFacts PlayerFacts;
    using Cui::MenuInfoTypes::Type;

    // 'RCCT' -- SharedResourceContainerObjectTemplate tag (Object::getObjectType)
    const uint32_t TAG_RCCT = 0x52434354;

    // TangibleObject::Conditions bits tested by the decision tree (the numbers are the tested bit positions of TangibleObject +0x38c)
    const uint32_t C_VENDOR = 0x2;                 // bit 1
    const uint32_t C_CONVERSABLE = 0x8;            // bit 3
    const uint32_t C_CONVERSE_WITH_BIT6 = 0x40;
                                                   // inverts the test; the 2005 code at adds CONVERSE_START up front when it IS set)

    // the combat entries of an attackable object
    void setupCombatMenu(CuiMenuInfoHelper &helper, const ObjectFacts &f, const PlayerFacts &player, int got)
    {
        if (!player.exists)
            return;
        Type type = Cui::MenuInfoTypes::COMBAT_ATTACK;
        bool addType = true;
        if (f.hasCreature && f.incapacitated)
        {
            // an incapacitated creature can only be finished off when it is player flagged
            if (!f.playerOrAttackerFlagged)
                addType = false;
            else
                type = Cui::MenuInfoTypes::COMBAT_DEATH_BLOW;
        }
        if (addType)
            helper.addRootMenu(type, got, false);
        if (player.inCombat)
            helper.addRootMenu(Cui::MenuInfoTypes::COMBAT_PEACE, got, false);
    }
}

bool CuiRadialMenuManager::populateMenu(CuiMenuInfoHelper &helper, const Object &object, bool defaultOnly)
{
    using namespace Cui::MenuInfoTypes;
    const ObjectFacts f = describe(object);
    if (!f.isClientObject && !(host().getAllowTargetAnything && host().getAllowTargetAnything()))
        return false;

    const PlayerFacts pf = playerFacts();
    const int got = f.isClientObject ? f.gameObjectType : 0;

    const bool isVendor = (f.isClientObject && got == 7) || (f.hasTangible && (f.condition & C_VENDOR) != 0);
    const bool attackable = !isVendor && f.hasTangible && f.attackable && !(f.hasCreature && f.dead) && got != 1;
    const bool isOnPlayer = f.hasTangible && (f.nestedInventory || f.nestedEquipped);

    if (f.hasTangible && !canBeManipulated(&object))
    {
        add(helper, EXAMINE, got);
        return true;
    }

    // ------------------------------------------------------------------------------------------------------------------------------ creature
    if (f.hasCreature)
    {
        if (isVendor)
        {
            add(helper, isOnPlayer ? ITEM_DROP : TERMINAL_AUCTION_USE, got);
            if (defaultOnly)
                return true;
            add(helper, EXAMINE, got);
            if (isOnPlayer)
                add(helper, ITEM_DROP, got);
            return true;
        }

        if (f.dead)
        {
            const int lootId = add(helper, LOOT_ALL, got);
            if (defaultOnly)
                return true;
            helper.addSubMenu(lootId, LOOT, got);
            add(helper, EXAMINE, got);
            return true;
        }

        // alive
        bool needsConverse = (f.condition & C_CONVERSABLE) != 0;
        if (needsConverse && (f.condition & C_CONVERSE_WITH_BIT6) != 0)
        {
            add(helper, CONVERSE_START, got);
            needsConverse = false;
        }

        if (attackable)
        {
            setupCombatMenu(helper, f, pf, got);
            if (f.playerOrAttackerFlagged)
                add(helper, TRADE_START, got);
        }
        else if (f.playerOrAttackerFlagged)
        {
            add(helper, TRADE_START, got);
            if (defaultOnly)
                return true;
            add(helper, COMBAT_DUEL, got);
        }
        else if (isOnPlayer)
        {
            add(helper, PET_CALL, got);
            if (defaultOnly)
                return true;
        }

        if (needsConverse)
            add(helper, CONVERSE_START, got);
        add(helper, EXAMINE, got);

        if (f.playerOrAttackerFlagged || (host().getTestImageDesignWithNpcs && host().getTestImageDesignWithNpcs()))
        {
            if (f.playerHasGroup && f.creatureInPlayersGroup && f.imageDesignSkillMods)
                add(helper, IMAGEDESIGN, got);
        }

        if (f.playerOrAttackerFlagged || (host().getTestGroupWithNpcs && host().getTestGroupWithNpcs()))
        {
            if (!f.groupExists)
            {
                if (f.groupInviterIsThis)
                {
                    add(helper, GROUP_JOIN, got);
                    add(helper, GROUP_DECLINE, got);
                }
                else
                    add(helper, GROUP_INVITE, got);
            }
            else if (!f.groupHasCreature)
                add(helper, GROUP_INVITE, got);
            else if (f.playerIsGroupLeader)
            {
                const int kickId = add(helper, GROUP_KICK, got);
                helper.addSubMenu(kickId, GROUP_DISBAND, got);
            }
            else
                add(helper, GROUP_LEAVE, got);
        }

        if (singlePlayer())
        {
            const int conversation = add(helper, CONVERSE_START, got);
            helper.addSubMenu(conversation, CONVERSE_STOP, got);
        }

        if (f.autoFollowTargetIsThis)
        {
            add(helper, CREATURE_STOP_FOLLOW, got);
            return true;
        }
        if (f.combatTargetIsThis || f.shareGroupForFollow)
            add(helper, CREATURE_FOLLOW, got);
        return true;
    }

    // ------------------------------------------------------------------------------------------------------------------------------ not tangible
    if (!f.hasTangible)
    {
        if (!f.isIntangible)
        {
            add(helper, EXAMINE, got);
            return true;
        }

        if (got != 0x808 && got != 0x807 && got != 0x80b)
        {
            if (f.isMission)
            {
                add(helper, MISSION_DETAILS, got);
                if (f.missionHasVisibleWaypoint)
                    add(helper, f.missionWaypointActive ? ITEM_DEACTIVATE : ITEM_ACTIVATE, got);
                add(helper, f.missionIsDuty ? MISSION_END_DUTY : MISSION_ABORT, got);
                return true;
            }

            bool unowned = false;
            if (f.isWaypoint)
            {
                add(helper, f.waypointActive ? ITEM_DEACTIVATE : ITEM_ACTIVATE, got);
                if (f.waypointOnCurrentPlanet && host().getPlayerPilotedShipId && host().getPlayerPilotedShipId().isValid())
                    add(helper, WAYPOINT_AUTOPILOT, got);
                if (defaultOnly)
                    return true;
                if (!f.waypointPoiOrGroup)
                {
                    add(helper, SET_NAME, got);
                    if (host().getCompositionWindowCount && host().getCompositionWindowCount() > 0)
                        add(helper, ITEM_MAIL, got);
                }
                else
                    unowned = true;
            }
            if (got == 0x80a)
            {
                const bool space = host().isSpace && host().isSpace();
                const bool admin = host().isAdmin && host().isAdmin();
                if (!space || admin)
                    add(helper, SHIP_MANAGE_COMPONENTS, got);
            }
            if (unowned)
                return true;
            add(helper, EXAMINE, got);
            add(helper, ITEM_DESTROY, got);
            return true;
        }

        // pet / vehicle / droid control devices
        if (f.count == 0)
            add(helper, got == 0x808 ? VEHICLE_GENERATE : PET_CALL, got, true);
        else if (f.count == 1)
            add(helper, got == 0x808 ? VEHICLE_STORE : PET_STORE, got, true);
        add(helper, ITEM_DESTROY, got);
        add(helper, EXAMINE, got);
        if (got != 0x80b)
            return true;
        if (!host().getGameFeatureBits || (host().getGameFeatureBits() & 0x10) == 0)
            return true;
        if (host().getPlayerPilotedShipId && host().getPlayerPilotedShipId().isValid())
            return true;
        if (!f.isClientObject || !f.droidProgrammable)
            return true;
        add(helper, PROGRAM_DROID, got);
        return true;
    }

    // ------------------------------------------------------------------------------------------------------------------------------ tangible
    bool pickupable;
    if (!canPickUp(static_cast<unsigned int>(got)))
    {
        if (attackable)
            setupCombatMenu(helper, f, pf, got);
        pickupable = false;
    }
    else
        pickupable = !isOnPlayer;

    if (got == 1)
    {
        const int lootId = add(helper, LOOT_ALL, got);
        if (defaultOnly)
            return true;
        helper.addSubMenu(lootId, LOOT, got);
    }
    else if (got == 0x4002 || got == 7 || (f.condition & C_VENDOR) != 0)
    {
        if (!isOnPlayer)
        {
            add(helper, TERMINAL_AUCTION_USE, got);
            if (defaultOnly)
                return true;
        }
    }
    else if ((got == 0x2005 || got == 0x2015 || got == 0x2027) && f.hasVolumeContainer)
    {
        const int openId = add(helper, ITEM_OPEN, got);
        if (defaultOnly)
            return true;
        if (isOnPlayer)
            helper.addSubMenu(openId, ITEM_OPEN_NEW_WINDOW, got);
    }

    const bool isInWorld = !f.hasContainedBy || f.containedByHasCell;
    const bool allowPickups = host().getAllowRadialMenuPickup && host().getAllowRadialMenuPickup();
    if ((pickupable && !isInWorld) || allowPickups)
    {
        add(helper, ITEM_PICKUP, got);
        if (defaultOnly)
            return true;
    }

    if (f.objectType == TAG_RCCT && f.resourceQuantity > 1)
        add(helper, SPLIT, got);

    const unsigned int ugot = static_cast<unsigned int>(got);
    const bool equippable = got == 0x2015 || got == 0x20006 || got == 0x20002 || got == 0x2000a || got == 0x2000b || got == 0x2000c || got == 0x20001 ||
                            got == 0x20007 || got == 0x20008 || got == 0x20009 || GameObjectTypes::isTypeOf(ugot, 0x100) ||
                            GameObjectTypes::isTypeOf(ugot, 0x1000000) || GameObjectTypes::isTypeOf(ugot, 0x200000) || got == 0x200c || got == 0x2016;
    if (equippable && (isOnPlayer || singlePlayer()) && !pf.incapacitated && !pf.dead && f.hasArrangements && f.canPotentiallyEquip)
    {
        if (isInWorld && !helper.getDefault())
            add(helper, EXAMINE, got);
        add(helper, f.itemIsEquipped ? ITEM_UNEQUIP : ITEM_EQUIP, got);
        if (defaultOnly)
            return true;
    }

    // the per-type entries: ITEM_USE for what the player carries (group A) or for what stands in front of them (group B)
    const bool useIfCarried = isOnPlayer && !pf.incapacitated && !pf.dead;
    const bool useIfAble = !pf.incapacitated && !pf.dead;
    bool addUse = false;
    if (got < 0x2022)
    {
        if (got == 0x2021)
        {
            add(helper, ITEM_USE, got, true);
            add(helper, EXAMINE, got);
            add(helper, ITEM_DESTROY, got);
        }
        else
        {
            switch (got)
            {
            case 0x200a: case 0x200d: case 0x2012: case 0x2014: case 0x2018: case 0x2019: case 0x201a:
                addUse = useIfCarried;
                break;
            case 0x200b:
                if (!isOnPlayer && f.canSitOn && f.playerClosestChairIsThis)
                {
                    add(helper, ITEM_SIT, got);
                    if (defaultOnly)
                        return true;
                }
                break;
            case 0x200c:
                if (!isOnPlayer && !pf.incapacitated && !pf.dead && (!f.hasArrangements || !f.canPotentiallyEquip))
                    addUse = true;
                break;
            case 0x200f:
                addUse = useIfAble;
                break;
            case 0x2011:
                if (isOnPlayer)
                {
                    add(helper, EXTRACT_OBJECT, got);
                    if (defaultOnly)
                        return true;
                    if (f.count > 1)
                        add(helper, SPLIT, got);
                }
                break;
            case 0x2016:
                if (f.hasVolumeContainer)
                {
                    const int openId = add(helper, ITEM_OPEN, got);
                    if (defaultOnly)
                        return true;
                    if (isOnPlayer)
                        helper.addSubMenu(openId, ITEM_OPEN_NEW_WINDOW, got);
                }
                break;
            default:
                break;
            }
        }
    }
    else if (got < 0x8001)
    {
        if (got != 0x8000)
        {
            switch (got)
            {
            case 0x4001: case 0x4003: case 0x4004: case 0x4005: case 0x4007: case 0x4009: case 0x400a: case 0x400b: case 0x400c:
                addUse = useIfAble;
                break;
            case 0x4006:
                if (useIfAble)
                {
                    add(helper, TERMINAL_MISSION_LIST, got);
                    if (defaultOnly)
                        return true;
                }
                break;
            default:
                break;
            }
        }
        else
            addUse = useIfCarried;
    }
    else if (got < 0x20005)
    {
        if (got < 0x20003)
        {
            if (got == 0x8001)
            {
                if (isOnPlayer)
                {
                    add(helper, CRAFT_START, got);
                    if (defaultOnly)
                        return true;
                }
            }
            else if (got > 0x8001 && got < 0x8005)
                addUse = useIfCarried;
        }
        else
            addUse = useIfCarried;      // 0x20003 thrown weapon, 0x20004 heavy weapon
    }
    else if (got >= 0x800000 && got <= 0x800002)
        addUse = useIfCarried;          // deeds

    if (addUse)
    {
        add(helper, ITEM_USE, got);
        if (defaultOnly)
            return true;
    }

    const int examineId = add(helper, EXAMINE, got);
    if (singlePlayer())
    {
        helper.addSubMenu(examineId, PET_CALL, got);
        helper.addSubMenu(examineId, CONVERSE_START, got);
    }
    if (defaultOnly)
        return true;

    if (!isOnPlayer)
    {
        if (pf.exists && f.nestedInPlayerBank)
            add(helper, ITEM_DESTROY, got);
    }
    else
    {
        if (f.playerInInteriorCell)
            add(helper, ITEM_DROP, got);
        add(helper, ITEM_DESTROY, got);
    }
    return true;
}
