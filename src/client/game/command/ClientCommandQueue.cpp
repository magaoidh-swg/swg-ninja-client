// ClientCommandQueue.cpp -- reconstruction of the pre-CU client command queue.
// See ClientCommandQueue.h.  The argument order, the x87 float handling and the order of the side effects follow the original.
#include "ClientCommandQueue.h"

#include "ClientStringIds.h"
#include "CommandTable.h"
#include "Crc.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <deque>

namespace
{
    typedef ClientCommandQueue::Entry Entry;

    bool s_installed = false;
    uint32_t s_nextSequenceId = 0;
    float s_queuePressure = 0.0f;
    ClientCommandQueue::Host *s_host = nullptr;
    ClientCommandQueue::EntryMap s_commandQueue;
    std::deque<Entry> s_clientOnlyQueue;

    MessageDispatch::Transceiver<const ClientCommandQueue::Messages::Added::Payload &, ClientCommandQueue::Messages::Added> s_addedTransceiver;
    MessageDispatch::Transceiver<const ClientCommandQueue::Messages::Removing::Payload &, ClientCommandQueue::Messages::Removing> s_removingTransceiver;

    // 1.0f / 16.0f: the immediate-priority commands each fill 1/16 of the queue
    const float cs_immediateCommandLoad = 1.0f / 16.0f;

    bool hasPlayer() { return s_host && s_host->hasPlayer(); }
    bool hasPlayerCreature() { return s_host && s_host->hasPlayerCreature(); }

    // copy of a wide string keeping the low byte of every character
    std::string wideToNarrowLow(const Unicode::String &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r.push_back(static_cast<char>(s[i] & 0xff));
        return r;
    }
}

// ----------------------------------------------------------------------------------------------------------------------------------
void ClientCommandQueue::setHost(Host *host) { s_host = host; }
ClientCommandQueue::Host *ClientCommandQueue::getHost() { return s_host; }

void ClientCommandQueue::install()
{
    s_queuePressure = 0.0f;
    s_installed = true;
}

bool ClientCommandQueue::isInstalled() { return s_installed; }

// "1.0 <= pressure" (an unordered compare is false)
bool ClientCommandQueue::isFull() { return s_queuePressure >= 1.0f; }

float ClientCommandQueue::getQueuePressure() { return s_queuePressure; }

// the id advances by 0x20 and stays below 2^30 (bit 30 is the "normal priority" flag of enqueueCommand)
uint32_t ClientCommandQueue::nextSequenceId()
{
    s_nextSequenceId = (s_nextSequenceId + 0x20) & 0x3fffffffu;
    return s_nextSequenceId;
}

// Command::m_commandGroup equals the CRC of "client_only"
bool ClientCommandQueue::isClientOnlyCommand(const Command &command)
{
    static const uint32_t clientOnlyCrc = Crc::normalizeAndCalculate("client_only");
    return command.m_commandGroup == clientOnlyCrc;
}

void ClientCommandQueue::determineTarget(const Unicode::String &params, NetworkId &target, Unicode::String &processedParams)
{
    const bool havePlayer = hasPlayerCreature();

    size_t pos = 0;
    Unicode::String token;
    if (Unicode::getFirstToken(params, 0, pos, token, Unicode::whitespace))
    {
        const std::string word = Unicode::toLower(wideToNarrowLow(token));
        bool resolved = false;
        NetworkId resolvedId;
        if (word == "self" || word == "me" || word == "this")
        {
            if (havePlayer)
            {
                resolved = true;
                resolvedId = s_host->getPlayerNetworkId();
            }
        }
        else if (havePlayer)
        {
            resolvedId = s_host->findObjectByName(token);
            resolved = resolvedId.isValid();
        }

        if (resolved)
        {
            // the remaining text starts at the next character that is not whitespace (is a find_first_not_of)
            const size_t rest = pos == Unicode::String::npos ? Unicode::String::npos : params.find_first_not_of(Unicode::whitespace, pos);
            if (rest == Unicode::String::npos)
                processedParams.clear();
            else
                processedParams = params.substr(rest);
            target = resolvedId;
            return;
        }
    }

    if (&params != &processedParams)
        processedParams = params;
    // nothing named: use the intended target of the player when the caller did not give one
    if (havePlayer && target.getValue() == 0)
        target = s_host->getPlayerIntendedTarget();
}

uint32_t ClientCommandQueue::enqueueCommand(const Command &command, const NetworkId &targetId, const Unicode::String &params, bool suppressServerMessage,
                                            uint32_t sequenceId)
{
    if (!s_installed)
        return 0;

    NetworkId target;
    Unicode::String processedParams;

    if (isFull())
    {
        if (command.m_visibleToClients >= 1)
        {
            // "%TT: too many commands queued" with the lower case command name looked up in the "cmd_n" table
            const std::string lowerName = Unicode::toLower(command.m_commandName);
            const Unicode::String text =
                s_host ? s_host->localizeProseTargetStringId(ClientStringIds::too_many_commands_queued(), StringId("cmd_n", lowerName)) : Unicode::String();
            if (s_host)
                s_host->sendSystemMessage(text);
        }
        else if (s_host)
            s_host->sendSystemMessage(s_host->localize(ClientStringIds::too_many_commands_queued_generic()));
        return 0;
    }

    if (command.m_targetType != 0 && targetId == NetworkId::cms_invalid)
        determineTarget(params, target, processedParams);
    else
    {
        target = targetId;
        processedParams = params;
    }

    if (command.m_cppHook != nullptr)
    {
        s_clientOnlyQueue.push_back(Entry(command, target, processedParams));
        if (isClientOnlyCommand(command) || (s_host && s_host->isTestIoWinMode()))
            return 0;
    }

    if (!hasPlayerCreature())
        return 0;

    const Entry *stored = nullptr;
    if (!command.isNull() && command.m_visibleToClients != 0)
    {
        if (sequenceId == 0)
        {
            sequenceId = nextSequenceId();
            if (command.m_defaultPriority == Command::CP_Normal)
                sequenceId |= 0x40000000u;
        }
        stored = &(s_commandQueue[sequenceId] = Entry(command, target, processedParams));
    }

    if (!suppressServerMessage)
    {
        if (!(s_host && s_host->isTestIoWinMode()))
            s_host->sendCommandToServer(sequenceId, command.m_commandHash, target, processedParams);
        if (command.m_defaultPriority == Command::CP_Immediate)
            s_queuePressure = cs_immediateCommandLoad + s_queuePressure;
    }

    if (stored)
        s_addedTransceiver.emitMessage(std::make_pair(sequenceId, stored));

    return sequenceId;
}

uint32_t ClientCommandQueue::enqueueCommand(uint32_t commandHash, const NetworkId &targetId, const Unicode::String &params, bool suppressServerMessage,
                                            uint32_t sequenceId)
{
    return enqueueCommand(CommandTable::getCommand(commandHash), targetId, params, suppressServerMessage, sequenceId);
}

uint32_t ClientCommandQueue::enqueueCommand(const std::string &commandName, const NetworkId &targetId, const Unicode::String &params)
{
    return enqueueCommand(Crc::normalizeAndCalculate(commandName.c_str()), targetId, params, false, 0);
}

void ClientCommandQueue::removeCommand(uint32_t sequenceId)
{
    if (hasPlayer())
    {
        s_host->sendRemoveToServer(sequenceId);
        handleCommandRemoved(sequenceId, 0.0f, 0, 0);
    }
}

// everything is dropped without any message
void ClientCommandQueue::clear()
{
    if (hasPlayer())
    {
        s_host->sendRemoveToServer(0);
        if (!s_commandQueue.empty())
            s_commandQueue.clear();
    }
}

const ClientCommandQueue::EntryMap &ClientCommandQueue::get() { return s_commandQueue; }

const ClientCommandQueue::Entry *ClientCommandQueue::findEntry(uint32_t sequenceId)
{
    EntryMap::const_iterator it = s_commandQueue.find(sequenceId);
    return it == s_commandQueue.end() ? nullptr : &it->second;
}

void ClientCommandQueue::handleCommandRemoved(uint32_t sequenceId, float waitTime, int status, int statusDetail)
{
    EntryMap::iterator it = s_commandQueue.find(sequenceId);
    if (it == s_commandQueue.end())
        return;

    s_removingTransceiver.emitMessage(Messages::Removing::Payload(sequenceId, waitTime, &it->second, status, statusDetail));

    if (status != 0 && it->second.m_command != nullptr && s_host)
    {
        Unicode::String message;
        generateCommandRemovedMessage(message, *it->second.m_command, status, statusDetail);
        s_host->sendSystemMessage(message);
    }
    s_commandQueue.erase(it);
}

void ClientCommandQueue::generateCommandRemovedMessage(Unicode::String &result, const Command &command, int status, int statusDetail)
{
    // the command name is the localized text of StringId("cmd_n", lower case name); empty when the table has no entry
    Unicode::String commandName;
    if (s_host)
        s_host->tryLocalize(StringId("cmd_n", Unicode::toLower(command.m_commandName)), commandName);
    // Command::getStringIdForErrorCode: table "cmd_err", entries 0..6 (the binary indexes without a range check)
    const char *const errorName = Command::getErrorCodeStringIdName(static_cast<Command::ErrorCode>(status));
    const StringId errorId = errorName ? StringId(Command::getErrorCodeStringIdTable(), errorName) : StringId();

    Unicode::String detailText;
    if (s_host)
    {
        if (status == Command::CEC_Locomotion)
            detailText = s_host->getLocomotionText(statusDetail);
        else if (status == Command::CEC_State)
            detailText = s_host->getStateText(statusDetail);
        result = s_host->localizeProse(errorId, detailText, Unicode::String(), commandName);
    }
}

void ClientCommandQueue::executeClientCommands()
{
    if (!hasPlayer())
        return;
    const NetworkId actor = s_host->getPlayerNetworkId();
    while (!s_clientOnlyQueue.empty())
    {
        Entry &entry = s_clientOnlyQueue.front();
        if (entry.m_command != nullptr && entry.m_command->m_cppHook != nullptr)
            reinterpret_cast<CommandCppFunc>(entry.m_command->m_cppHook)(*entry.m_command, actor, entry.m_targetId, entry.m_params);
        s_clientOnlyQueue.pop_front();
    }
}

// the pressure falls with time and stays in [0, 1]
void ClientCommandQueue::update(float time)
{
    const float value = s_queuePressure - time;
    s_queuePressure = value;
    if (value <= 0.0f)
    {
        s_queuePressure = 0.0f;
        return;
    }
    if (value > 1.0f)
        s_queuePressure = 1.0f;
}

void ClientCommandQueue::resetForTest()
{
    s_installed = false;
    s_nextSequenceId = 0;
    s_queuePressure = 0.0f;
    s_commandQueue.clear();
    s_clientOnlyQueue.clear();
    s_host = nullptr;
}
