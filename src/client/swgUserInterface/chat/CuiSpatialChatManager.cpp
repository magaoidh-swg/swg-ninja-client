// CuiSpatialChatManager.cpp -- see CuiSpatialChatManager.h.
#include "CuiSpatialChatManager.h"

#include "ClientTextManager.h"
#include "Colors.h"
#include "Crc.h"
#include "CuiChatExternals.h"
#include "CuiChatFormatter.h"
#include "CuiChatHost.h"
#include "CuiChatManager.h"
#include "CuiChatParser.h"
#include "CuiChatText.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameLanguageManager.h"
#include "LocalizationManager.h"
#include "LocalizedString.h"
#include "LocalizedStringTable.h"
#include "MoodManagerClient.h"
#include "NetworkId.h"
#include "ProsePackageManagerClient.h"
#include "Report.h"
#include "SpatialChatManager.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <map>
#include <string>

const char *const CuiSpatialChatManager::Messages::CHAT_RECEIVED = "CuiSpatialChatManager::Messages::CHAT_RECEIVED";

namespace
{
    typedef std::map<Unicode::String, uint32_t> LocalizedIntMap;
    typedef std::map<uint32_t, Unicode::String> IntLocalizedMap;

    const char *const s_chatTypesTableName = "chat_types";
    LocalizedIntMap s_localizedChatTypes;
    IntLocalizedMap s_localizedChatVerbs;
    MessageDispatch::Emitter *s_sender = nullptr;
    bool s_installed = false;
    uint32_t s_spatialChatInternalCommandHash = 0;

    bool s_emoteTypeKnown = false;                                     // bit 0
    uint32_t s_emoteChatType = 0;

    // CuiChatBubbleManager's flag word
    const uint32_t kBubbleEmotesEnabled = 0x2;
    const uint32_t kBubbleProse = 0x10000;

    void emitChatReceived(const Unicode::String &text)
    {
        const CuiSpatialChatManager::Messages::ChatReceived message(CuiSpatialChatManager::Messages::CHAT_RECEIVED, text);
        if (s_sender)
            s_sender->emitMessage(message);
    }

    Unicode::String upperFirstAndEndPunctuation(Unicode::String text)
    {
        if (!text.empty())
        {
            text[0] = static_cast<Unicode::unicode_char_t>(CuiChatText::crtToUpper(text[0]));
            const Unicode::unicode_char_t lastChar = text[text.size() - 1];
            if (CuiChatText::crtIsAlnum(lastChar) || lastChar == ' ')
                text.append(1, '.');
        }
        return text;
    }
}

bool CuiSpatialChatManager::isInstalled() { return s_installed; }
uint32_t CuiSpatialChatManager::getSpatialChatInternalCommandHash() { return s_spatialChatInternalCommandHash; }
size_t CuiSpatialChatManager::getLocalizedChatTypeCount() { return s_localizedChatTypes.size(); }
size_t CuiSpatialChatManager::getVerbCount() { return s_localizedChatVerbs.size(); }

void CuiSpatialChatManager::install()
{
    s_localizedChatTypes.clear();
    s_localizedChatVerbs.clear();

    const LocalizedStringTable *const chatTypesTable = LocalizationManager::getManager().fetchStringTable(s_chatTypesTableName);

    if (!chatTypesTable)
        Warning("CuiSpatialChatManager needs stf table [%s] to function properly.", s_chatTypesTableName);
    else
    {
        const LocalizedStringTable::NameMap_t &nameMap = chatTypesTable->getNameMap();
        for (LocalizedStringTable::NameMap_t::const_iterator it = nameMap.begin(); it != nameMap.end(); ++it)
        {
            const std::string &name = it->first;
            const uint32_t stringId = it->second;

            const uint32_t chatType = SpatialChatManager::getChatTypeByName(name);
            if (chatType == 0)
            {
                WarningStrictFatal("CuiSpatialChatManager '%s' specifies invalid chat type '%s", s_chatTypesTableName, name.c_str());
                continue;
            }

            const LocalizedString *const locStr = chatTypesTable->getLocalizedString(stringId);
            if (locStr)
            {
                const Unicode::String command = locStr->getStringLine(0);
                const Unicode::String verb = locStr->getStringLine(1);
                s_localizedChatTypes.insert(std::make_pair(command, chatType));
                s_localizedChatVerbs.insert(std::make_pair(chatType, verb));
            }
        }

        LocalizationManager::getManager().releaseStringTable(chatTypesTable);
    }

    CuiChatParser::install();
    CuiChatFormatter::install();

    s_sender = new MessageDispatch::Emitter;
    s_spatialChatInternalCommandHash = Crc::normalizeAndCalculate("spatialChatInternal");
    s_installed = true;
}

void CuiSpatialChatManager::remove()
{
    delete s_sender;
    s_sender = nullptr;

    s_localizedChatTypes.clear();
    s_localizedChatVerbs.clear();

    CuiChatFormatter::remove();
    CuiChatParser::remove();

    s_installed = false;
}

Unicode::String CuiSpatialChatManager::getChatVerbPhrase(uint32_t chatType)
{
    if (chatType == 0)
        return Unicode::String();

    const IntLocalizedMap::const_iterator it = s_localizedChatVerbs.find(chatType);
    if (it != s_localizedChatVerbs.end())
        return it->second;

    Warning("Request for verb chat phrase for unknown chat type: %d in %d verbs", static_cast<int>(chatType), static_cast<int>(s_localizedChatVerbs.size()));
    return Unicode::narrowToWide("ERROR");
}

// the first localized chat type name, in map order, that starts with the abbreviation (case insensitive)
uint32_t CuiSpatialChatManager::findChatTypeByLocalizedAbbrev(const Unicode::String &abbrev)
{
    for (LocalizedIntMap::const_iterator it = s_localizedChatTypes.begin(); it != s_localizedChatTypes.end(); ++it)
    {
        if (CuiChatText::caseInsensitiveCompare(it->first, abbrev, 0, static_cast<unsigned int>(abbrev.size())))
            return it->second;
    }
    return 0;
}

void CuiSpatialChatManager::getLocalizedChatTypeNames(StringVector &sv)
{
    for (LocalizedIntMap::const_iterator it = s_localizedChatTypes.begin(); it != s_localizedChatTypes.end(); ++it)
        sv.push_back(it->first);
}

void CuiSpatialChatManager::processMessage(const MessageQueueSpatialChat &spatialChat, bool chatBoxOk, bool chatBubbleOk)
{
    CuiChatHost &host = CuiChatHost::get();
    Unicode::String str;

    const CuiChat::ObjectHandle source = host.getObjectById(spatialChat.sourceId);

    if (!host.getShowAFKSpeech() && source)
    {
        const CuiChat::ObjectHandle sourceCreature = host.asCreature(source);
        if (sourceCreature && host.creatureHasPlayerObject(sourceCreature) && host.creatureIsAwayFromKeyBoard(sourceCreature))
            return;
    }

    if (!host.getShowNPCSpeech() && source)
    {
        const CuiChat::ObjectHandle sourceCreature = host.asCreature(source);
        if (!sourceCreature)
            return;
        if (!host.creatureHasPlayerObject(sourceCreature))
            return;
    }

    if (spatialChat.language == 0 || spatialChat.chatType == CuiChatParser::getEmoteChatType() || !host.hasPlayerObject() || host.playerComprehendsLanguage(spatialChat.language))
    {
        // common language, an emote, no player object, or understood: no translation
        str = spatialChat.text;
    }
    else
    {
        const int languageId = static_cast<int>(spatialChat.language);
        if (!GameLanguageManager::isLanguageAudible(languageId))
        {
            if (source)
            {
                // "<name> says something in a language you can not hear" -- the line is delivered at once
                str = host.processStringId(CuiStringIdsChat::lekku_no_comprehend(), Unicode::String(), host.getLocalizedName(source), Unicode::String());
                emitChatReceived(str);
                return;
            }
        }
        else
        {
            std::u16string converted;
            GameLanguageManager::convertToLanguage(std::u16string(spatialChat.text.begin(), spatialChat.text.end()), languageId, converted);
            str.assign(converted.begin(), converted.end());
        }
    }

    str = Unicode::getTrim(str);

    if (!spatialChat.outOfBand.empty())
        ProsePackageManagerClient::appendAllProsePackages(spatialChat.outOfBand, str, -1, -1);

    str = Unicode::getTrim(str);

    if (host.isProfanityFiltered())
        str = host.filterText(str);

    if (!source)
        return;

    const CuiChat::ObjectHandle target = host.getObjectById(spatialChat.targetId);
    const CuiChat::ObjectHandle player = host.getPlayer();

    if ((spatialChat.flags & MessageQueueSpatialChat::F_isPrivate) != 0 && player && target)
    {
        if (target != player && source != player)
        {
            host.processWhisperMessage(spatialChat.sourceId, spatialChat.targetId, true);
            if (!spatialChat.text.empty())
                Warning("Received a private chat message with private text in it!\n");
            return;
        }
        host.processWhisperMessage(spatialChat.sourceId, spatialChat.targetId, false);
    }

    Unicode::String displayStr;

    if (spatialChat.mood)
    {
        Unicode::String moodName;
        if (MoodManagerClient::getMoodName(spatialChat.mood, moodName))
        {
            displayStr.append(1, '(');
            displayStr += moodName;
            displayStr.append(1, ')');
            displayStr.append(1, ' ');

            // the mood manager listens for creature mood changes: show the mood for three seconds, then return to the ambient mood
            const CuiChat::ObjectHandle creature = host.asCreature(source);
            if (creature && host.getCreatureMood(creature) != spatialChat.mood)
                host.clientSetMoodTemporary(creature, static_cast<uint32_t>(static_cast<char>(spatialChat.mood)), 3.0f);
        }
    }

    if (spatialChat.chatType == CuiChatParser::getEmoteChatType())
    {
        Unicode::String prefix = host.getLocalizedName(source);
        prefix.append(1, ' ');
        str = prefix + str;

        str[0] = static_cast<Unicode::unicode_char_t>(CuiChatText::crtToUpper(str[0]));
        const Unicode::unicode_char_t lastChar = str[str.size() - 1];
        if (CuiChatText::crtIsAlnum(lastChar) || lastChar == ' ')
            str.append(1, '.');
    }

    if (!s_emoteTypeKnown)
    {
        s_emoteTypeKnown = true;
        s_emoteChatType = SpatialChatManager::getChatTypeByName("emote");
    }

    if (chatBubbleOk)
    {
        const uint32_t bubbleFlags = host.getChatBubbleFlags();
        if ((bubbleFlags & kBubbleEmotesEnabled) != 0 || spatialChat.chatType != s_emoteChatType)
        {
            Unicode::String chatBubbleStr = str;
            if ((bubbleFlags & kBubbleProse) != 0)
            {
                chatBubbleStr = upperFirstAndEndPunctuation(chatBubbleStr);
                chatBubbleStr = displayStr + chatBubbleStr;
            }
            host.enqueueChatBubble(source, chatBubbleStr, spatialChat.chatType, spatialChat.mood, spatialChat.volume);
        }
    }

    // colorize the text (it was filtered above)
    if (spatialChat.chatType == CuiChatParser::getEmoteChatType())
        str = ClientTextManager::colorAndFilterText(str, ClientTextManager::TT_emote, false);
    else
        str = ClientTextManager::colorAndFilterText(str, ClientTextManager::TT_spatial, false);

    if (chatBoxOk)
    {
        displayStr += str;
        if (spatialChat.chatType == CuiChatParser::getEmoteChatType())
        {
            emitChatReceived(displayStr);
            return;
        }

        if ((spatialChat.flags & MessageQueueSpatialChat::F_ship) == 0)
        {
            const int chatStyle = CuiChatManager::getChatStyle();
            if (chatStyle == CuiChatManager::CS_Brief)
            {
                if (GameLanguageManager::isLanguageValid(static_cast<int>(spatialChat.language)) &&
                    static_cast<int>(spatialChat.language) != GameLanguageManager::getBasicLanguageId())
                {
                    // prefix the language name
                    Unicode::String languageName;
                    languageName += ClientTextManager::getColorCode(PackedRgb::solidYellow);
                    languageName += Unicode::narrowToWide("[");
                    languageName += ClientTextManager::getColorCode(PackedRgb::solidGreen);

                    std::u16string localizedLanguage;
                    GameLanguageManager::getLocalizedLanguageName(static_cast<int>(spatialChat.language), localizedLanguage);
                    languageName.append(localizedLanguage.begin(), localizedLanguage.end());
                    languageName += ClientTextManager::getColorCode(PackedRgb::solidYellow);
                    languageName += Unicode::narrowToWide("]");
                    languageName.append(1, ' ');

                    str.insert(0, languageName);
                }
                CuiChatFormatter::formatRaw(spatialChat, str);
            }
            else if (chatStyle == CuiChatManager::CS_Prose)
                CuiChatFormatter::formatProse(spatialChat, str);
            else if (chatStyle == CuiChatManager::CS_Diku)
                CuiChatFormatter::formatDiku(spatialChat, str);
            else
                Warning("CuiSpatialChatManager unknown chat style %d", chatStyle);
        }
        else
            CuiChatFormatter::formatSpaceComm(spatialChat, str);

        str.append(1, '\n');
        emitChatReceived(str);
    }
}

void CuiSpatialChatManager::sendMessage(int64_t targetId, uint32_t chatType, uint32_t mood, const Unicode::String &str, bool isPrivate, bool skipSource, uint32_t language)
{
    CuiChatHost &host = CuiChatHost::get();

    if (!host.isNetworkScene())
    {
        Report::setFlags(Report::RF_print | Report::RF_log);          // REPORT_LOG_PRINT
        Report::printf("Can't chat when not in scene.\n");
        return;
    }

    const CuiChat::ObjectHandle player = host.getPlayerCreature();

    uint32_t chatFlags = 0;
    if (isPrivate)
        chatFlags |= MessageQueueSpatialChat::F_isPrivate;
    if (skipSource)
        chatFlags |= MessageQueueSpatialChat::F_skipSource;

    if (mood > 16384 || chatType > 16384)
    {
        Warning("mood or chatType out of 16 bit range: %d, %d", static_cast<int>(mood), static_cast<int>(chatType));
        return;
    }

    // run the text through the socials parser: "hi %TT" becomes "hi luke"
    const CuiChat::ObjectHandle other = host.getObjectById(targetId);
    const CuiChat::ObjectHandle lookAt = player ? host.getLookAtTarget(player) : nullptr;
    Unicode::String actualText = host.processRaw(str, player, lookAt, other);

    if (actualText.size() > 256)
    {
        host.sendFakeSystemMessage(host.localize(CuiStringIdsChat::msg_truncated_spatial()));
        actualText = actualText.substr(0, 256);
    }

    if (!host.getSinglePlayer())
    {
        if (language == 0 && host.hasPlayerObject())
            language = host.getPlayerSpokenLanguage();

        // the server parses "<target> <chatType> <mood> <flags> <language> <text>"; the volume is chosen by the server
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%s %d %d %d %d ", NetworkId(targetId).getValueString().c_str(), static_cast<int>(chatType), static_cast<int>(mood),
                      static_cast<int>(chatFlags), static_cast<int>(language));
        Unicode::String params = Unicode::narrowToWide(buf);
        params += actualText;
        host.enqueueSpatialChatCommand(s_spatialChatInternalCommandHash, NetworkId::cms_invalid.getValue(), params);
    }
    else
    {
        MessageQueueSpatialChat chat;
        chat.sourceId = host.getNetworkId(player);
        chat.targetId = targetId;
        chat.text = actualText;
        chat.volume = SpatialChatManager::getVolume(chatType);
        chat.chatType = static_cast<uint16_t>(chatType);
        chat.mood = static_cast<uint16_t>(mood);
        chat.flags = static_cast<uint8_t>(chatFlags);
        chat.language = static_cast<uint8_t>(language);
        processMessage(chat, true, true);
    }
}
