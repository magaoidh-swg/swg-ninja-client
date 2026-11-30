// CuiChatParser.cpp -- see CuiChatParser.h.
#include "CuiChatParser.h"

#include "CuiChatExternals.h"
#include "CuiChatHost.h"
#include "CuiChatText.h"
#include "CuiSpatialChatManager.h"
#include "Fatal.h"
#include "GameLanguageManager.h"
#include "LocalizationManager.h"
#include "LocalizedString.h"
#include "LocalizedStringTable.h"
#include "MoodManagerClient.h"
#include "SocialsManager.h"
#include "SpatialChatManager.h"
#include "UnicodeUtils.h"

#include <map>
#include <string>

namespace
{
    bool s_installed = false;
    uint32_t s_emoteChatType = 0;
    std::map<Unicode::String, uint32_t> s_emoticonSocials;
    const char *const s_emoticonSocialsName = "chat_emoticon_socials";

    const Unicode::unicode_char_t kCmdChar = '/';
    const Unicode::unicode_char_t kTargetChar = '>';
    const Unicode::unicode_char_t kStopParsingChar = '.';
    const Unicode::unicode_char_t kEmoteChar = ':';
    const Unicode::unicode_char_t kTokenSeparators[] = { '.', '>', ' ', '\n', '\t', 0 };       // L".> \n\t"

    Unicode::unicode_char_t charAt(const Unicode::String &s, size_t pos) { return pos < s.size() ? s[pos] : 0; }

    Unicode::String narrow(const char *s) { return Unicode::narrowToWide(s); }
}

bool CuiChatParser::isInstalled() { return s_installed; }
uint32_t CuiChatParser::getEmoteChatType() { return s_emoteChatType; }
size_t CuiChatParser::getEmoticonCount() { return s_emoticonSocials.size(); }

void CuiChatParser::install()
{
    s_emoteChatType = SpatialChatManager::getChatTypeByName("emote");
    s_installed = true;

    const LocalizedStringTable *const table = LocalizationManager::getManager().fetchStringTable(s_emoticonSocialsName);
    if (!table)
    {
        Warning("CuiChatParser could not load [%s]", s_emoticonSocialsName);
        return;
    }

    const LocalizedStringTable::NameMap_t &nameMap = table->getNameMap();
    for (LocalizedStringTable::NameMap_t::const_iterator nit = nameMap.begin(); nit != nameMap.end(); ++nit)
    {
        const std::string &socialName = nit->first;
        const uint32_t stringIndex = nit->second;

        const uint32_t socialId = SocialsManager::getSocialTypeByName(socialName);
        if (socialId == 0)
        {
            Warning("CuiChatParser [%s] specifies invalid social [%s]", s_emoticonSocialsName, socialName.c_str());
            continue;
        }

        const LocalizedString *const locstr = table->getLocalizedString(stringIndex);
        if (!locstr)
            continue;

        const size_t numLines = locstr->getNumLines();
        for (size_t i = 0; i < numLines; ++i)
        {
            const Unicode::String line = locstr->getStringLine(i);
            if (line.empty())
            {
                Warning("CuiChatParser [%s] social [%s] has blank line at line [%d]", s_emoticonSocialsName, socialName.c_str(), static_cast<int>(i));
                continue;
            }
            s_emoticonSocials.insert(std::make_pair(line, socialId));
        }
    }

    LocalizationManager::getManager().releaseStringTable(table);
}

void CuiChatParser::remove() { s_installed = false; }

uint32_t CuiChatParser::findEmoticonInfo(const Unicode::String &str)
{
    if (!CuiChatHost::get().getChatAutoEmote())
        return 0;

    size_t posEnd = 0;
    uint32_t socialId = 0;

    // the emoticons are searched in reverse order so that the longer ones are found first (">:)" before ":)")
    for (std::map<Unicode::String, uint32_t>::const_reverse_iterator it = s_emoticonSocials.rbegin(); it != s_emoticonSocials.rend(); ++it)
    {
        const Unicode::String &emoticon = it->first;
        const size_t epos = str.find(emoticon);

        if (epos != Unicode::String::npos && (posEnd == 0 || epos > posEnd))
        {
            // emoticons must be delimited by non alphanumeric characters
            if (epos != 0 && CuiChatText::crtIsAlnum(str[epos - 1]))
                continue;
            if (epos + emoticon.size() < str.size() && CuiChatText::crtIsAlnum(str[epos + emoticon.size()]))
                continue;

            posEnd = epos + emoticon.size();
            socialId = it->second;
        }
    }

    return socialId;
}

bool CuiChatParser::parse(const Unicode::String &rawCmd, Unicode::String &result, uint32_t chatRoomId, bool useChatRoom)
{
    CuiChatHost &host = CuiChatHost::get();

    const Unicode::String cmd = Unicode::getTrim(rawCmd);
    if (cmd.empty())
        return true;

    size_t curPos = 0;
    size_t endPos = 0;
    Unicode::String token;
    uint32_t mood = 0;
    uint32_t chatType = 0;
    uint32_t language = 0;

    const CuiChat::ObjectHandle playerObject = host.getPlayer();
    const CuiChat::ObjectHandle player = playerObject ? host.asCreature(playerObject) : nullptr;      // dynamic_cast<CreatureObject *>(Game::getPlayer())

    // the first token may be a language ("/wookiee hello")
    if (cmd[0] == kCmdChar && Unicode::getFirstToken(cmd, 1, endPos, token, kTokenSeparators) &&
        GameLanguageManager::isLanguageAbbreviationValid(std::u16string(token.begin(), token.end()), language))
    {
        if (host.hasPlayerObject() && !host.playerSpeaksLanguage(language))
        {
            std::string languageName;
            GameLanguageManager::getLanguageName(static_cast<int>(language), languageName);
            result += narrow(("You do not speak " + languageName + ".").c_str());
            return false;
        }

        // chew the language token
        curPos = cmd.find_first_not_of(Unicode::whitespace, endPos);
        if (!Unicode::getFirstToken(cmd, curPos, endPos, token, kTokenSeparators))
        {
            result += narrow("No text after the language command.");
            return false;
        }
    }

    const Unicode::unicode_char_t first = charAt(cmd, curPos);
    if (first == kCmdChar)
        ++curPos;
    else if (first != kTargetChar)
    {
        if (first == kStopParsingChar)
            ++curPos;
        else if (first == kEmoteChar)
        {
            ++curPos;
            chatType = s_emoteChatType;
        }

        if (curPos < cmd.size())
        {
            if (!useChatRoom)
            {
                const bool isPrivate = SpatialChatManager::isPrivate(chatType);
                const Unicode::String text = Unicode::getTrim(cmd.substr(curPos));

                if (language == 0 && host.hasPlayerObject())
                    language = host.getPlayerSpokenLanguage();

                mood = player ? host.getCreatureMood(player) : 0;
                CuiSpatialChatManager::sendMessage(0, chatType, mood, text, isPrivate, false, language);

                const uint32_t emoticon = findEmoticonInfo(text);
                if (emoticon)
                    host.sendSocial(0, emoticon, true, false);
            }
            else if (chatRoomId == 0)
                result += host.localize(CuiStringIdsChat::channel_unavailable());
            else
                host.sendToRoom(chatRoomId, cmd, Unicode::String());
            return true;
        }

        result += narrow("all command text got stripped at the beginning.");
        return false;
    }

    // are there any normal tokens?
    if (charAt(cmd, curPos) != kTargetChar && charAt(cmd, curPos) != kStopParsingChar)
    {
        // parse the first token
        if (!Unicode::getFirstToken(cmd, curPos, endPos, token, kTokenSeparators))
        {
            result += narrow("No tokens in the command.");
            return false;
        }

        // the token is either a chat type or a mood: a chat type wins
        chatType = CuiSpatialChatManager::findChatTypeByLocalizedAbbrev(token);
        if (chatType == 0)
        {
            mood = MoodManagerClient::getMoodByAbbrevNoCase(token);
            if (mood == 0)
            {
                result += narrow("No such command, mood, chat type: ") + token;
                return false;
            }

            curPos = cmd.find_first_not_of(Unicode::whitespace, endPos);
            if (charAt(cmd, curPos) == kCmdChar)
            {
                // a mood: look for a chat type following
                if (!Unicode::getFirstToken(cmd, curPos + 1, endPos, token, kTokenSeparators))
                {
                    result += narrow("No chat type specified after the '/' character.");
                    return false;
                }

                chatType = CuiSpatialChatManager::findChatTypeByLocalizedAbbrev(token);
                if (chatType == 0)
                {
                    result += narrow("No such chat type: ") + token;
                    return false;
                }
                curPos = cmd.find_first_not_of(Unicode::whitespace, endPos);
            }
        }
        else
        {
            mood = player ? host.getCreatureMood(player) : 0;
            curPos = cmd.find_first_not_of(Unicode::whitespace, endPos);
        }
    }

    int64_t targetId = 0;

    // finally see if there is a target
    if (charAt(cmd, curPos) == kTargetChar)
    {
        if (!Unicode::getFirstToken(cmd, curPos + 1, endPos, token, kTokenSeparators))
        {
            result += narrow("No target in the command.");
            return false;
        }

        const Unicode::NarrowString lowerToken = Unicode::toLower(Unicode::wideToNarrow(token));
        CuiChat::ObjectHandle target = nullptr;
        if (lowerToken == "self" || lowerToken == "me" || lowerToken == "this")
            target = player;
        else if (player)
            target = host.findObjectByLocalizedAbbrev(player, token);

        if (!target)
        {
            result += narrow("no such target.");
            return false;
        }

        targetId = host.getNetworkId(target);
        curPos = cmd.find_first_not_of(Unicode::whitespace, endPos);
    }

    if (charAt(cmd, curPos) == kStopParsingChar)
        curPos = cmd.find_first_not_of(Unicode::whitespace, curPos + 1);

    if (curPos < cmd.size())
    {
        const Unicode::String text = cmd.substr(curPos);
        const bool isPrivate = SpatialChatManager::isPrivate(chatType);
        CuiSpatialChatManager::sendMessage(targetId, chatType, mood, text, isPrivate, false, language);

        const uint32_t emoticon = findEmoticonInfo(text);
        if (emoticon)
            host.sendSocial(targetId, emoticon, true, false);
        return true;
    }

    result += narrow("No message text specified.");
    return false;
}
