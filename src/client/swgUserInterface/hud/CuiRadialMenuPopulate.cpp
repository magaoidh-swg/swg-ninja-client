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

    // TangibleObject::Conditions bits tested by the decision tree
    const uint32_t C_VENDOR = 0x2;                 // bit 1
    const uint32_t C_CONVERSABLE = 0x8;            // bit 3
    const uint32_t C_CONVERSE_WITH_BIT6 = 0x40;
                                                   // inverts the test; the 2005 code at adds CONVERSE_START up front when it IS set)

    // the combat entries of an attackable object
    void setupCombatMenu(CuiMenuInfoHelper &helper, const ObjectFacts &facts, const PlayerFacts &player, int gameObjectType)
    {
        if (!player.exists)
            return;
        Type type = Cui::MenuInfoTypes::COMBAT_ATTACK;
        bool addType = true;
        if (facts.hasCreature && facts.incapacitated)
        {
            // an incapacitated creature can only be finished off when it is player flagged
            if (!facts.playerOrAttackerFlagged)
                addType = false;
            else
                type = Cui::MenuInfoTypes::COMBAT_DEATH_BLOW;
        }
        if (addType)
            helper.addRootMenu(type, gameObjectType, false);
        if (player.inCombat)
            helper.addRootMenu(Cui::MenuInfoTypes::COMBAT_PEACE, gameObjectType, false);
    }
}

bool CuiRadialMenuManager::populateMenu(CuiMenuInfoHelper &helper, const Object &object, bool defaultOnly)
{
    using namespace Cui::MenuInfoTypes;
    const ObjectFacts facts = describe(object);
    if (!facts.isClientObject && !(host().getAllowTargetAnything && host().getAllowTargetAnything()))
        return false;

    const PlayerFacts playerState = playerFacts();
    const int gameObjectType = facts.isClientObject ? facts.gameObjectType : 0;

    const bool isVendor = (facts.isClientObject && gameObjectType == 7) || (facts.hasTangible && (facts.condition & C_VENDOR) != 0);
    const bool attackable = !isVendor && facts.hasTangible && facts.attackable && !(facts.hasCreature && facts.dead) && gameObjectType != GameObjectTypes::GOT_corpse;
    const bool isOnPlayer = facts.hasTangible && (facts.nestedInventory || facts.nestedEquipped);

    if (facts.hasTangible && !canBeManipulated(&object))
    {
        add(helper, EXAMINE, gameObjectType);
        return true;
    }

    // ------------------------------------------------------------------------------------------------------------------------------ creature
    if (facts.hasCreature)
    {
        if (isVendor)
        {
            add(helper, isOnPlayer ? ITEM_DROP : TERMINAL_AUCTION_USE, gameObjectType);
            if (defaultOnly)
                return true;
            add(helper, EXAMINE, gameObjectType);
            if (isOnPlayer)
                add(helper, ITEM_DROP, gameObjectType);
            return true;
        }

        if (facts.dead)
        {
            const int lootId = add(helper, LOOT_ALL, gameObjectType);
            if (defaultOnly)
                return true;
            helper.addSubMenu(lootId, LOOT, gameObjectType);
            add(helper, EXAMINE, gameObjectType);
            return true;
        }

        // alive
        bool needsConverse = (facts.condition & C_CONVERSABLE) != 0;
        if (needsConverse && (facts.condition & C_CONVERSE_WITH_BIT6) != 0)
        {
            add(helper, CONVERSE_START, gameObjectType);
            needsConverse = false;
        }

        if (attackable)
        {
            setupCombatMenu(helper, facts, playerState, gameObjectType);
            if (facts.playerOrAttackerFlagged)
                add(helper, TRADE_START, gameObjectType);
        }
        else if (facts.playerOrAttackerFlagged)
        {
            add(helper, TRADE_START, gameObjectType);
            if (defaultOnly)
                return true;
            add(helper, COMBAT_DUEL, gameObjectType);
        }
        else if (isOnPlayer)
        {
            add(helper, PET_CALL, gameObjectType);
            if (defaultOnly)
                return true;
        }

        if (needsConverse)
            add(helper, CONVERSE_START, gameObjectType);
        add(helper, EXAMINE, gameObjectType);

        if (facts.playerOrAttackerFlagged || (host().getTestImageDesignWithNpcs && host().getTestImageDesignWithNpcs()))
        {
            if (facts.playerHasGroup && facts.creatureInPlayersGroup && facts.imageDesignSkillMods)
                add(helper, IMAGEDESIGN, gameObjectType);
        }

        if (facts.playerOrAttackerFlagged || (host().getTestGroupWithNpcs && host().getTestGroupWithNpcs()))
        {
            if (!facts.groupExists)
            {
                if (facts.groupInviterIsThis)
                {
                    add(helper, GROUP_JOIN, gameObjectType);
                    add(helper, GROUP_DECLINE, gameObjectType);
                }
                else
                    add(helper, GROUP_INVITE, gameObjectType);
            }
            else if (!facts.groupHasCreature)
                add(helper, GROUP_INVITE, gameObjectType);
            else if (facts.playerIsGroupLeader)
            {
                const int kickId = add(helper, GROUP_KICK, gameObjectType);
                helper.addSubMenu(kickId, GROUP_DISBAND, gameObjectType);
            }
            else
                add(helper, GROUP_LEAVE, gameObjectType);
        }

        if (singlePlayer())
        {
            const int conversation = add(helper, CONVERSE_START, gameObjectType);
            helper.addSubMenu(conversation, CONVERSE_STOP, gameObjectType);
        }

        if (facts.autoFollowTargetIsThis)
        {
            add(helper, CREATURE_STOP_FOLLOW, gameObjectType);
            return true;
        }
        if (facts.combatTargetIsThis || facts.shareGroupForFollow)
            add(helper, CREATURE_FOLLOW, gameObjectType);
        return true;
    }

    // ------------------------------------------------------------------------------------------------------------------------------ not tangible
    if (!facts.hasTangible)
    {
        if (!facts.isIntangible)
        {
            add(helper, EXAMINE, gameObjectType);
            return true;
        }

        if (gameObjectType != GameObjectTypes::GOT_data_vehicle_control_device && gameObjectType != GameObjectTypes::GOT_data_pet_control_device &&
            gameObjectType != GameObjectTypes::GOT_data_droid_control_device)
        {
            if (facts.isMission)
            {
                add(helper, MISSION_DETAILS, gameObjectType);
                if (facts.missionHasVisibleWaypoint)
                    add(helper, facts.missionWaypointActive ? ITEM_DEACTIVATE : ITEM_ACTIVATE, gameObjectType);
                add(helper, facts.missionIsDuty ? MISSION_END_DUTY : MISSION_ABORT, gameObjectType);
                return true;
            }

            bool unowned = false;
            if (facts.isWaypoint)
            {
                add(helper, facts.waypointActive ? ITEM_DEACTIVATE : ITEM_ACTIVATE, gameObjectType);
                if (facts.waypointOnCurrentPlanet && host().getPlayerPilotedShipId && host().getPlayerPilotedShipId().isValid())
                    add(helper, WAYPOINT_AUTOPILOT, gameObjectType);
                if (defaultOnly)
                    return true;
                if (!facts.waypointPoiOrGroup)
                {
                    add(helper, SET_NAME, gameObjectType);
                    if (host().getCompositionWindowCount && host().getCompositionWindowCount() > 0)
                        add(helper, ITEM_MAIL, gameObjectType);
                }
                else
                    unowned = true;
            }
            if (gameObjectType == GameObjectTypes::GOT_data_ship_control_device)
            {
                const bool space = host().isSpace && host().isSpace();
                const bool admin = host().isAdmin && host().isAdmin();
                if (!space || admin)
                    add(helper, SHIP_MANAGE_COMPONENTS, gameObjectType);
            }
            if (unowned)
                return true;
            add(helper, EXAMINE, gameObjectType);
            add(helper, ITEM_DESTROY, gameObjectType);
            return true;
        }

        // pet / vehicle / droid control devices
        if (facts.count == 0)
            add(helper, gameObjectType == GameObjectTypes::GOT_data_vehicle_control_device ? VEHICLE_GENERATE : PET_CALL, gameObjectType, true);
        else if (facts.count == 1)
            add(helper, gameObjectType == GameObjectTypes::GOT_data_vehicle_control_device ? VEHICLE_STORE : PET_STORE, gameObjectType, true);
        add(helper, ITEM_DESTROY, gameObjectType);
        add(helper, EXAMINE, gameObjectType);
        if (gameObjectType != GameObjectTypes::GOT_data_droid_control_device)
            return true;
        if (!host().getGameFeatureBits || (host().getGameFeatureBits() & 0x10) == 0)
            return true;
        if (host().getPlayerPilotedShipId && host().getPlayerPilotedShipId().isValid())
            return true;
        if (!facts.isClientObject || !facts.droidProgrammable)
            return true;
        add(helper, PROGRAM_DROID, gameObjectType);
        return true;
    }

    // ------------------------------------------------------------------------------------------------------------------------------ tangible
    bool pickupable;
    if (!canPickUp(static_cast<unsigned int>(gameObjectType)))
    {
        if (attackable)
            setupCombatMenu(helper, facts, playerState, gameObjectType);
        pickupable = false;
    }
    else
        pickupable = !isOnPlayer;

    if (gameObjectType == GameObjectTypes::GOT_corpse)
    {
        const int lootId = add(helper, LOOT_ALL, gameObjectType);
        if (defaultOnly)
            return true;
        helper.addSubMenu(lootId, LOOT, gameObjectType);
    }
    else if (gameObjectType == GameObjectTypes::GOT_terminal_bazaar || gameObjectType == 7 || (facts.condition & C_VENDOR) != 0)
    {
        if (!isOnPlayer)
        {
            add(helper, TERMINAL_AUCTION_USE, gameObjectType);
            if (defaultOnly)
                return true;
        }
    }
    else if ((gameObjectType == GameObjectTypes::GOT_misc_container || gameObjectType == GameObjectTypes::GOT_misc_container_wearable ||
              gameObjectType == GameObjectTypes::GOT_misc_container_ship_loot) && facts.hasVolumeContainer)
    {
        const int openId = add(helper, ITEM_OPEN, gameObjectType);
        if (defaultOnly)
            return true;
        if (isOnPlayer)
            helper.addSubMenu(openId, ITEM_OPEN_NEW_WINDOW, gameObjectType);
    }

    const bool isInWorld = !facts.hasContainedBy || facts.containedByHasCell;
    const bool allowPickups = host().getAllowRadialMenuPickup && host().getAllowRadialMenuPickup();
    if ((pickupable && !isInWorld) || allowPickups)
    {
        add(helper, ITEM_PICKUP, gameObjectType);
        if (defaultOnly)
            return true;
    }

    if (facts.objectType == TAG_RCCT && facts.resourceQuantity > 1)
        add(helper, SPLIT, gameObjectType);

    const unsigned int unsignedType = static_cast<unsigned int>(gameObjectType);
    const bool equippable = gameObjectType == GameObjectTypes::GOT_misc_container_wearable || gameObjectType == GameObjectTypes::GOT_weapon_heavy_special ||
                            gameObjectType == GameObjectTypes::GOT_weapon_ranged_misc || gameObjectType == GameObjectTypes::GOT_weapon_ranged_pistol ||
                            gameObjectType == GameObjectTypes::GOT_weapon_ranged_carbine || gameObjectType == GameObjectTypes::GOT_weapon_ranged_rifle ||
                            gameObjectType == GameObjectTypes::GOT_weapon_melee_misc || gameObjectType == GameObjectTypes::GOT_weapon_melee_1h ||
                            gameObjectType == GameObjectTypes::GOT_weapon_melee_2h || gameObjectType == GameObjectTypes::GOT_weapon_melee_polearm ||
                            GameObjectTypes::isTypeOf(unsignedType, GameObjectTypes::GOT_armor) || GameObjectTypes::isTypeOf(unsignedType, GameObjectTypes::GOT_clothing) ||   // the categories 0x100, 0x1000000
                            GameObjectTypes::isTypeOf(unsignedType, GameObjectTypes::GOT_jewelry) || gameObjectType == GameObjectTypes::GOT_misc_instrument ||             // and 0x200000
                            gameObjectType == GameObjectTypes::GOT_misc_fishing_pole;
    if (equippable && (isOnPlayer || singlePlayer()) && !playerState.incapacitated && !playerState.dead && facts.hasArrangements && facts.canPotentiallyEquip)
    {
        if (isInWorld && !helper.getDefault())
            add(helper, EXAMINE, gameObjectType);
        add(helper, facts.itemIsEquipped ? ITEM_UNEQUIP : ITEM_EQUIP, gameObjectType);
        if (defaultOnly)
            return true;
    }

    // the per-type entries: ITEM_USE for what the player carries (group A) or for what stands in front of them (group B)
    const bool useIfCarried = isOnPlayer && !playerState.incapacitated && !playerState.dead;
    const bool useIfAble = !playerState.incapacitated && !playerState.dead;
    bool addUse = false;
    if (gameObjectType < GameObjectTypes::GOT_misc_droid_programming_chip)
    {
        if (gameObjectType == GameObjectTypes::GOT_misc_force_crystal)
        {
            add(helper, ITEM_USE, gameObjectType, true);
            add(helper, EXAMINE, gameObjectType);
            add(helper, ITEM_DESTROY, gameObjectType);
        }
        else
        {
            switch (gameObjectType)
            {
            case GameObjectTypes::GOT_misc_food:
            case GameObjectTypes::GOT_misc_pharmaceutical:
            case GameObjectTypes::GOT_misc_ticket_travel:
            case GameObjectTypes::GOT_misc_trap:
            case GameObjectTypes::GOT_misc_drink:
            case GameObjectTypes::GOT_misc_firework:
            case GameObjectTypes::GOT_misc_item_usable:
                addUse = useIfCarried;
                break;
            case GameObjectTypes::GOT_misc_furniture:
                if (!isOnPlayer && facts.canSitOn && facts.playerClosestChairIsThis)
                {
                    add(helper, ITEM_SIT, gameObjectType);
                    if (defaultOnly)
                        return true;
                }
                break;
            case GameObjectTypes::GOT_misc_instrument:
                if (!isOnPlayer && !playerState.incapacitated && !playerState.dead && (!facts.hasArrangements || !facts.canPotentiallyEquip))
                    addUse = true;
                break;
            case GameObjectTypes::GOT_misc_sign:
                addUse = useIfAble;
                break;
            case GameObjectTypes::GOT_misc_factory_crate:
                if (isOnPlayer)
                {
                    add(helper, EXTRACT_OBJECT, gameObjectType);
                    if (defaultOnly)
                        return true;
                    if (facts.count > 1)
                        add(helper, SPLIT, gameObjectType);
                }
                break;
            case GameObjectTypes::GOT_misc_fishing_pole:
                if (facts.hasVolumeContainer)
                {
                    const int openId = add(helper, ITEM_OPEN, gameObjectType);
                    if (defaultOnly)
                        return true;
                    if (isOnPlayer)
                        helper.addSubMenu(openId, ITEM_OPEN_NEW_WINDOW, gameObjectType);
                }
                break;
            default:
                break;
            }
        }
    }
    else if (gameObjectType < GameObjectTypes::GOT_tool_crafting)
    {
        if (gameObjectType != GameObjectTypes::GOT_tool)
        {
            switch (gameObjectType)
            {
            case GameObjectTypes::GOT_terminal_bank:
            case GameObjectTypes::GOT_terminal_cloning:
            case GameObjectTypes::GOT_terminal_insurance:
            case GameObjectTypes::GOT_terminal_manage:
            case GameObjectTypes::GOT_terminal_permissions:
            case GameObjectTypes::GOT_terminal_shipping:
            case GameObjectTypes::GOT_terminal_travel:
            case GameObjectTypes::GOT_terminal_space:
            case GameObjectTypes::GOT_terminal_misc:
                addUse = useIfAble;
                break;
            case GameObjectTypes::GOT_terminal_mission:
                if (useIfAble)
                {
                    add(helper, TERMINAL_MISSION_LIST, gameObjectType);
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
    else if (gameObjectType < GameObjectTypes::GOT_weapon_heavy_mine)
    {
        if (gameObjectType < GameObjectTypes::GOT_weapon_ranged_thrown)
        {
            if (gameObjectType == GameObjectTypes::GOT_tool_crafting)
            {
                if (isOnPlayer)
                {
                    add(helper, CRAFT_START, gameObjectType);
                    if (defaultOnly)
                        return true;
                }
            }
            else if (gameObjectType > GameObjectTypes::GOT_tool_crafting && gameObjectType < GameObjectTypes::GOT_tool_ship_component_repair)
                addUse = useIfCarried;
        }
        else
            addUse = useIfCarried;      // 0x20003 thrown weapon, 0x20004 heavy weapon
    }
    else if (gameObjectType >= GameObjectTypes::GOT_deed && gameObjectType <= GameObjectTypes::GOT_deed_installation)
        addUse = useIfCarried;          // deeds

    if (addUse)
    {
        add(helper, ITEM_USE, gameObjectType);
        if (defaultOnly)
            return true;
    }

    const int examineId = add(helper, EXAMINE, gameObjectType);
    if (singlePlayer())
    {
        helper.addSubMenu(examineId, PET_CALL, gameObjectType);
        helper.addSubMenu(examineId, CONVERSE_START, gameObjectType);
    }
    if (defaultOnly)
        return true;

    if (!isOnPlayer)
    {
        if (playerState.exists && facts.nestedInPlayerBank)
            add(helper, ITEM_DESTROY, gameObjectType);
    }
    else
    {
        if (facts.playerInInteriorCell)
            add(helper, ITEM_DROP, gameObjectType);
        add(helper, ITEM_DESTROY, gameObjectType);
    }
    return true;
}
