// CuiSocialsManager.cpp -- see CuiSocialsManager.h.
#include "CuiSocialsManager.h"

#include "CommandParser.h"
#include "Crc.h"
#include "CuiAnimationManager.h"
#include "CuiChatBubbleManager.h"
#include "CuiSocialsParser.h"
#include "CuiStringGrammarManager.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "DebugFlags.h"
#include "Fatal.h"
#include "LocalizationManager.h"
#include "LocalizedStringTable.h"
#include "NetworkId.h"
#include "SocialsManager.h"
#include "SpatialChatManager.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <map>

using CuiOverlay::CuiOverlayHost;

namespace
{
    bool s_installed = false;
    LocalizedStringTable *s_socialsTable = nullptr;
    uint32_t s_whisperSocialId = 0;
    uint32_t s_socialInternalCommandHash = 0;
    uint32_t s_socialChatType = 0;
    bool s_testSocialsData = false;                // the debug flag ClientUserInterface/testSocialsData

    const char *const kSocialsTableName = "socials";

    std::string valueString(int64_t id) { return NetworkId(id).getValueString(); }
}

CuiSocialsManager::SocialReceivedTransceiver &CuiSocialsManager::getSocialReceivedTransceiver()
{
    static SocialReceivedTransceiver s_transceiver;
    return s_transceiver;
}

bool CuiSocialsManager::isInstalled() { return s_installed; }
const LocalizedStringTable *CuiSocialsManager::getSocialsTable() { return s_socialsTable; }
uint32_t CuiSocialsManager::getWhisperSocialId() { return s_whisperSocialId; }
uint32_t CuiSocialsManager::getSocialChatType() { return s_socialChatType; }

void CuiSocialsManager::install()
{
    DebugFlags::registerFlag(s_testSocialsData, "ClientUserInterface", "testSocialsData");

    s_socialChatType = SpatialChatManager::getChatTypeByName("social");
    s_socialsTable = LocalizationManager::getManager().fetchStringTable(kSocialsTableName);
    if (!s_socialsTable)
        WarningStrictFatal("Unable to locate socials table: %s", kSocialsTableName);
    else
    {
        // sanity-check the file: every entry must be a known social and have all 44 lines
        const LocalizedStringTable::Map_t &map = s_socialsTable->getMap();
        for (LocalizedStringTable::Map_t::const_iterator it = map.begin(); it != map.end(); ++it)
        {
            const std::string *const name = s_socialsTable->getStringNameByIdSlowly(it->first);
            if (name)
            {
                if (SocialsManager::getSocialTypeByName(*name) == 0)
                    Warning("CuiSocialsManager:: Entry [%s] is not a valid social type.", name->c_str());
                const size_t lines = it->second->getNumLines();
                if (lines < static_cast<size_t>(CuiSocials::LMF_Null))
                    Warning("CuiSocialsManager:: Entry [%s] is malformed.  Not enough lines.  Has %d, needs %d.", name->c_str(), static_cast<int>(lines),
                            static_cast<int>(CuiSocials::LMF_Null));
            }
        }
        s_whisperSocialId = SocialsManager::getSocialTypeByName("whisper");
    }

    CuiSocialsParser::install();
    s_socialInternalCommandHash = Crc::normalizeAndCalculate("socialInternal");
    s_installed = true;
}

void CuiSocialsManager::remove()
{
    CuiSocialsParser::remove();
    if (s_socialsTable)
    {
        LocalizationManager::getManager().releaseStringTable(s_socialsTable);
        s_socialsTable = nullptr;
    }
    s_installed = false;
}

void CuiSocialsManager::processMessage(const MessageQueueSocial &message)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    const bool printMessage = message.isTextOk();
    const bool playAnimation = message.isAnimationOk();
    Unicode::String str = Unicode::narrowToWide("empty social");

    const CuiOverlay::ObjectHandle source = host.findObject(message.getSourceId());
    CuiOverlay::ObjectInfo sourceInfo;
    const bool sourceIsClientObject = source && host.describe(source, sourceInfo) && sourceInfo.isClientObject;
    if (!sourceIsClientObject)
    {
        Warning("Received social message for non-existant source object %s", valueString(message.getSourceId()).c_str());
        return;
    }
    if (!s_socialsTable)
    {
        Warning("Cannot process message qith no socials table.");
        return;
    }

    const CuiOverlay::ObjectHandle targetObject = host.findObject(message.getTargetId());
    CuiOverlay::ObjectInfo targetInfo;
    const bool targetIsClientObject = targetObject && host.describe(targetObject, targetInfo) && targetInfo.isClientObject;
    const CuiOverlay::ObjectHandle target = targetIsClientObject ? targetObject : nullptr;

    std::string socialName;
    if (!SocialsManager::getSocialNameByType(message.getSocialType(), socialName))
    {
        Warning("Received invalid social type %d in CuiSocialsManager::processMessage");
        return;
    }

    const LocalizedString *const locstr = s_socialsTable->getLocalizedString(socialName);
    if (!locstr)
    {
        str = Unicode::narrowToWide("UNABLE TO LOAD SOCIAL !!");
        getSocialReceivedTransceiver().emitMessage(str);
        return;
    }

    if (printMessage)
    {
        Unicode::String raw;
        if (!CuiStringGrammarManager::getRawMessage(*locstr, source, target, raw))
            str = Unicode::narrowToWide("AN ERROR OCCURED PROCESSING THE SOCIAL TEXT!");
        else
        {
            CuiStringVariablesData data;
            data.source = const_cast<void *>(source);
            data.target = const_cast<void *>(target);
            CuiStringVariablesManager::process(raw, data, str);
        }
        getSocialReceivedTransceiver().emitMessage(str);

        if (source != host.getPlayer() && CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_enabledSocials))
            CuiChatBubbleManager::enqueueChat(message.getSourceId(), str, s_socialChatType, 0, 0x20);
    }

    bool animationWasPlayed = false;
    if (playAnimation)
    {
        // the animation line: the social is aimed at nobody, at the source itself or at somebody else
        Unicode::String animationLine;
        if (message.getTargetId() == message.getSourceId())
            animationLine = locstr->getStringLine(static_cast<size_t>(CuiSocials::LMF_Animation_Target_Self));
        else if (message.getTargetId() != 0)
            animationLine = locstr->getStringLine(static_cast<size_t>(CuiSocials::LMF_Animation_Target_Other));
        else
            animationLine = locstr->getStringLine(static_cast<size_t>(CuiSocials::LMF_Animation_Target_None));

        if (!animationLine.empty() && animationLine[0] != '~')
        {
            const std::string animation = Unicode::wideToNarrow(animationLine);
            size_t endpos = 0;
            std::string animationName;
            if (!Unicode::getFirstToken(animation, 0, endpos, animationName))
                Warning("Bad animation line for social %s. No first token.", socialName.c_str());
            else
            {
                // the second token is a repeat count that nothing uses
                if (endpos != std::string::npos)
                {
                    std::string countToken;
                    size_t countEnd = 0;
                    Unicode::getFirstToken(animation, endpos + 1, countEnd, countToken);
                }
                CuiAnimationManager::attemptPlayEmote(source, target, animationName);
                animationWasPlayed = true;
            }
        }
    }

    // without an animation the source at least turns towards the target
    if (!animationWasPlayed && target)
    {
        if (sourceInfo.hasController)
        {
            CuiOverlay::ObjectInfo info;
            host.describe(target, info);
            host.faceTowards(source, info.o2w.getPosition_p());
        }
    }
}

void CuiSocialsManager::sendMessage(int64_t targetId, uint32_t socialType, bool animationOk, bool textOk)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    const CuiOverlay::ObjectHandle player = host.getPlayer();
    if (player)
    {
        CuiOverlay::ObjectInfo info;
        host.describe(player, info);
        sendMessage(info.id, targetId, socialType, animationOk, textOk);
    }
}

void CuiSocialsManager::sendMessage(int64_t sourceId, int64_t targetId, uint32_t socialType, bool animationOk, bool textOk)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    if (host.getSinglePlayer())
    {
        processMessage(MessageQueueSocial(sourceId, targetId, socialType, animationOk, textOk));
        return;
    }
    const CuiOverlay::ObjectHandle player = host.getPlayer();
    if (!player)
        return;
    CuiOverlay::ObjectInfo info;
    host.describe(player, info);
    if (sourceId != info.id)
    {
        Warning("Trying to send non-player social in network mode");
        return;
    }
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%s %d %d %d", valueString(targetId).c_str(), static_cast<int>(socialType), animationOk ? 1 : 0, textOk ? 1 : 0);
    host.enqueueCommand(s_socialInternalCommandHash, 0, Unicode::narrowToWide(buffer));
}

// Whisper socials are used when there is both a source and a target and neither is the player.
void CuiSocialsManager::processWhisperMessage(int64_t sourceId, int64_t targetId, bool printMessage)
{
    processMessage(MessageQueueSocial(sourceId, targetId, s_whisperSocialId, true, printMessage));
}

uint32_t CuiSocialsManager::getSocialIdForCommandName(const std::string &name)
{
    if (!s_socialsTable)
        return 0;
    const std::string lowerName = Unicode::toLower(name);
    const LocalizedString::id_type id = s_socialsTable->getIdByName(lowerName);
    if (id != 0)
    {
        const std::string *const lookupName = s_socialsTable->getStringNameByIdSlowly(id);
        if (lookupName)
            return SocialsManager::getSocialTypeByName(*lookupName);
    }
    return 0;
}

void CuiSocialsManager::listSocials(const Unicode::String &abbrev, Unicode::String &result)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    const CuiOverlay::ObjectHandle player = host.getClientPlayer();
    if (!s_socialsTable)
        return;

    // the socials, alphabetically by their command name, with the name of their animation
    typedef std::map<Unicode::String, std::string> SocialInfoMap;
    SocialInfoMap socialInfoMap;
    {
        const LocalizedStringTable::NameMap_t &nameMap = s_socialsTable->getNameMap();
        for (LocalizedStringTable::NameMap_t::const_iterator it = nameMap.begin(); it != nameMap.end(); ++it)
        {
            const uint32_t socialType = SocialsManager::getSocialTypeByName(it->first);
            if (socialType == 0 || socialType == s_whisperSocialId)
                continue;
            const LocalizedString *const locStr = s_socialsTable->getLocalizedString(it->second);
            if (!locStr)
                return;
            const Unicode::String str = locStr->getStringLine(0);
            const Unicode::String animationName = locStr->getStringLine(static_cast<size_t>(CuiSocials::LMF_Animation_Target_None));
            bool listed = true;
            if (!abbrev.empty())
            {
                if (abbrev[0] == '*')
                    listed = !(animationName.empty() || animationName[0] == '~');
                else
                    listed = CommandParser::isAbbrev(abbrev, str);
            }
            if (listed)
                socialInfoMap.insert(std::make_pair(str, Unicode::wideToNarrow(animationName)));
        }
    }

    result += Unicode::narrowToWide("\\#ffffff");
    result += Unicode::narrowToWide("Available socials:");
    const Unicode::String color = Unicode::narrowToWide("\\#ffccff");

    static const int NUM_COLS = 4;
    static const Unicode::String colTabstops[NUM_COLS] = { Unicode::String(), Unicode::narrowToWide("\\@2"), Unicode::narrowToWide("\\@4"), Unicode::narrowToWide("\\@6") };
    int col = 0;
    for (SocialInfoMap::const_iterator it = socialInfoMap.begin(); it != socialInfoMap.end(); ++it)
    {
        const Unicode::String &str = it->first;
        const std::string &animation = it->second;
        if (col >= NUM_COLS)
        {
            col = 0;
            result.push_back('\n');
        }
        else if (col == 0)
            result.push_back('\n');
        result += colTabstops[col];

        if (animation.empty() || animation[0] == '~')
            result.append(8, ' ');
        else
        {
            result.append(4, ' ');
            if (player && !CuiAnimationManager::isValidEmote(player, nullptr, animation))
            {
                Warning("Unable to find animation [%s] for social [%s]", animation.c_str(), Unicode::wideToNarrow(str).c_str());
                result.append(1, '-');
            }
            else
                result.append(1, '*');
            result.append(3, ' ');
        }
        result += color + str;
        ++col;
    }
    result += Unicode::narrowToWide("\\#ffffff");
    result.push_back('\n');
}

void CuiSocialsManager::testSocials(int64_t targetId, Unicode::String &result)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    const CuiOverlay::ObjectHandle player = host.getClientPlayer();
    if (!player)
    {
        result += Unicode::narrowToWide("Unable to test socials without a player.");
        return;
    }
    if (!s_socialsTable)
        return;
    CuiOverlay::ObjectInfo info;
    host.describe(player, info);
    const LocalizedStringTable::Map_t &map = s_socialsTable->getMap();
    for (LocalizedStringTable::Map_t::const_iterator it = map.begin(); it != map.end(); ++it)
    {
        const uint32_t id = static_cast<uint32_t>(it->second->getId());
        if (id == s_whisperSocialId)
            continue;
        sendMessage(info.id, 0, id);
        sendMessage(info.id, info.id, id);
        if (targetId != 0)
            sendMessage(info.id, 0, id);
    }
}
