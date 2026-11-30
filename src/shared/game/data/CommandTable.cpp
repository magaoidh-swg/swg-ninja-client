// CommandTable.cpp -- see CommandTable.h.
#include "CommandTable.h"

#include "CrcString.h"
#include "DataTable.h"
#include "GameDataText.h"
#include "IffSource.h"
#include "UtilityDiag.h"

#include <cstdio>

namespace
{
    CommandTable::CommandMap s_commandMap;
    std::map<std::string, Command::CppFunc> s_functionMap;
    const Command s_nullCommand;

    // columns are read in the exact order of the original (matters only for which column is reported when a table lacks one)
    std::string trimmed(const DataTable &t, const char *column, int row)
    {
        return GameDataText::trim(t.getStringValue(column, row));  // trims " \n\r\t"
    }
}

void CommandTable::clear()
{
    s_commandMap.clear();
    s_functionMap.clear();
}

void CommandTable::addCppFunction(const std::string &funcName, Command::CppFunc func)
{
    std::map<std::string, Command::CppFunc>::iterator i = s_functionMap.find(funcName);
    if (i == s_functionMap.end())
        s_functionMap[funcName] = func;
    else if (i->second != func)
        UtilityDiag::fatal("Tried to add multiple cpp functions with identical names to the command table.");
}

Command::CppFunc CommandTable::lookupCppFunc(const std::string &funcName)
{
    std::map<std::string, Command::CppFunc>::const_iterator i = s_functionMap.find(funcName);
    return i == s_functionMap.end() ? 0 : i->second;
}

const Command &CommandTable::getCommand(uint32_t commandHash)
{
    return s_commandMap.insert(std::make_pair(commandHash, s_nullCommand)).first->second;
}

const CommandTable::CommandMap &CommandTable::getCommandMap() { return s_commandMap; }
const Command &CommandTable::getNullCommand() { return s_nullCommand; }

void CommandTable::loadCommandTables(const std::vector<std::string> &filenames)
{
    for (CommandMap::iterator i = s_commandMap.begin(); i != s_commandMap.end(); ++i)
        i->second = s_nullCommand;

    for (size_t n = 0; n < filenames.size(); ++n)
    {
        Iff iff;
        if (!IffSource::open(filenames[n], iff, true))
            continue;
        DataTable table;
        table.load(iff);
        for (int row = 0; row < table.getNumRows(); ++row)
            loadCommandRow(table, row);
    }
}

void CommandTable::loadCommandRow(const DataTable &t, int row)
{
    const std::string commandName = trimmed(t, "commandName", row);
    const uint32_t commandHash = CrcString::normalizeAndCalculate(commandName.c_str());

    Command &cmd = s_commandMap[commandHash];                                               // inserts a copy of the null command

    if (t.getIntValue("disabled", row) != 0)
    {
        cmd = s_nullCommand;
        return;
    }

    cmd.m_commandName = commandName;
    cmd.m_commandHash = commandHash;

    {
        const int priority = t.getIntValue("defaultPriority", row);
        cmd.m_defaultPriority = (priority < 0 || priority > 3) ? static_cast<int>(Command::CP_Default) : priority;
    }

    cmd.m_scriptHook = trimmed(t, "scriptHook", row);
    cmd.m_failScriptHook = trimmed(t, "failScriptHook", row);

    {
        const std::string cppHook = trimmed(t, "cppHook", row);
        cmd.m_cppHook = cppHook.empty() ? 0 : lookupCppFunc(cppHook);
        const std::string failCppHook = trimmed(t, "failCppHook", row);
        cmd.m_failCppHook = failCppHook.empty() ? 0 : lookupCppFunc(failCppHook);
    }

    cmd.m_defaultTime = t.getFloatValue("defaultTime", row);
    cmd.m_characterAbility = trimmed(t, "characterAbility", row);

    for (int i = 0; i < Command::NumberOfLocomotions; ++i)
    {
        char colName[128];
        std::snprintf(colName, sizeof(colName) - 1, "L:%s", CommandNames::getLocomotionName(i));
        colName[sizeof(colName) - 1] = '\0';
        const int column = t.findColumnNumber(colName);
        cmd.m_locomotionPermissions[i] = column < 0 ? true : t.getIntValue(column, row) != 0;
    }
    for (int i = 0; i < Command::NumberOfStates; ++i)
    {
        char colName[128];
        std::snprintf(colName, sizeof(colName) - 1, "S:%s", CommandNames::getStateName(i));
        colName[sizeof(colName) - 1] = '\0';
        const int column = t.findColumnNumber(colName);
        cmd.m_statePermissions[i] = column < 0 ? true : t.getIntValue(column, row) != 0;
    }

    cmd.m_tempScript = trimmed(t, "tempScript", row);

    {
        const int targetType = t.getIntValue("targetType", row);
        cmd.m_targetType = (targetType < 0 || targetType > 2) ? 0 : targetType;
    }

    cmd.m_callOnTarget = t.getIntValue("callOnTarget", row) != 0;
    {
        const float range = t.getFloatValue("maxRangeToTarget", row);
        cmd.m_maxRangeToTargetSquared = range * range;               // x87 product of two floats rounded once to float == float multiply
    }
    cmd.m_godLevel = t.getIntValue("godLevel", row);

    {
        const int column = t.findColumnNumber("addToCombatQueue");
        if (column >= 0)
            cmd.m_addToCombatQueue = t.getIntValue(column, row) != 0;
    }

    // The following preserve previously set values when the new row holds the default (empty / zero)
    {
        const std::string stringId = trimmed(t, "stringId", row);
        if (!stringId.empty())
            cmd.m_stringId = stringId;
    }
    {
        const int visible = t.getIntValue("visible", row);
        if (visible != 0)
            cmd.m_visibleToClients = visible;
    }
    {
        const int commandGroup = t.getIntValue("commandGroup", row);
        if (commandGroup != 0)
            cmd.m_commandGroup = static_cast<uint32_t>(commandGroup);
    }
    {
        const int displayGroup = t.getIntValue("displayGroup", row);
        if (displayGroup != 0)
            cmd.m_displayGroup = static_cast<uint32_t>(displayGroup);
    }
}
