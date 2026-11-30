// Command.cpp -- see Command.h.
#include "Command.h"

Command::Command() :
    m_commandName(),
    m_commandHash(0),                                   // [3] (raw CRC of "")
    m_defaultPriority(4),
    m_scriptHook(),
    m_failScriptHook(),
    m_cppHook(0),
    m_failCppHook(0),
    m_defaultTime(0.0f),
    m_characterAbility(),
    m_locomotionPermissions(),
    m_statePermissions(),
    m_tempScript(),
    m_targetType(3),
    m_stringId(),
    m_visibleToClients(0),
    m_callOnTarget(false),
    m_commandGroup(0),
    m_maxRangeToTargetSquared(0.0f),
    m_godLevel(0),
    m_displayGroup(0),
    m_addToCombatQueue(false)
{
}

const char *Command::getErrorCodeStringIdTable() { return "cmd_err"; }

const char *Command::getErrorCodeStringIdName(ErrorCode code)
{
    static const char *const names[] = {
        "success_prose",
        "locomotion_prose",
        "ability_prose",
        "target_type_prose",
        "target_range_prose",
        "state_prose",
        "god_level_prose"
    };
    if (static_cast<unsigned>(code) >= sizeof(names) / sizeof(names[0]))
        return 0;
    return names[code];
}

namespace
{
    // table at (22 entries)
    const char *const s_locomotionNames[Command::NumberOfLocomotions] = {
        "standing", "sneaking", "walking", "running", "kneeling", "crouchSneaking", "crouchWalking", "prone", "crawling",
        "climbingStationary", "climbing", "hovering", "flying", "lyingDown", "sitting", "skillAnimating", "drivingVehicle",
        "ridingCreature", "knockedDown", "incapacitated", "dead", "blocking"
    };
    // table at (34 entries)
    const char *const s_stateNames[Command::NumberOfStates] = {
        "cover", "combat", "peace", "aiming", "alert", "berserk", "feignDeath", "combatAttitudeEvasive", "combatAttitudeNormal",
        "combatAttitudeAggressive", "tumbling", "rallied", "stunned", "blinded", "dizzy", "intimidated", "immobilized", "frozen",
        "swimming", "sittingOnChair", "crafting", "glowingJedi", "maskScent", "poisoned", "bleeding", "diseased", "onFire",
        "ridingMount", "mountedCreature", "pilotingShip", "shipOperations", "shipGunner", "shipInterior", "pilotingPobShip"
    };
}

const char *CommandNames::getLocomotionName(int index)
{
    if (index >= 0 && index < Command::NumberOfLocomotions)
        return s_locomotionNames[index];
    return "<locomotion value out of range>";
}

const char *CommandNames::getStateName(int index)
{
    if (index >= 0 && index < Command::NumberOfStates)
        return s_stateNames[index];
    return "<state value out of range>";
}
