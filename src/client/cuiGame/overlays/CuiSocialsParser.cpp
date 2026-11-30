// CuiSocialsParser.cpp -- see CuiSocialsParser.h.
#include "CuiSocialsParser.h"

#include "CuiSocials.h"
#include "CuiSocialsManager.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "LocalizationManager.h"
#include "LocalizedStringTable.h"
#include "SocialsManager.h"
#include "UnicodeUtils.h"

#include <cctype>
#include <map>

using CuiOverlay::CuiOverlayHost;

namespace
{
    bool s_installed = false;
    typedef std::map<Unicode::String, uint32_t> EmoticonSocialMap;
    EmoticonSocialMap *s_emoticonSocialMap = nullptr;

    const char *const kSocialsListCommand = "socials";
    const char *const kEmoticonSocialTableName = "emoticon_socials";

    // The command node of one social: a normal command parser node with the social id (vtable, size 0x40, id at +0x3c).
    class SocialCommandParserNode : public CommandParser
    {
    public:
        SocialCommandParserNode(uint32_t socialId, const String_t &cmd, size_t minArgs, const String_t &args, const String_t &help, CommandParser *delegate)
            : CommandParser(cmd, minArgs, args, help, delegate), m_socialId(socialId)
        {
        }
        uint32_t getSocialId() const { return m_socialId; }

    private:
        SocialCommandParserNode();
        SocialCommandParserNode(const SocialCommandParserNode &);
        SocialCommandParserNode &operator=(const SocialCommandParserNode &);
        uint32_t m_socialId;
    };
}

// upper case first, then lower case, for every character in turn
void CuiSocialsParser::findCasingPermutations(const Unicode::String &str, size_t start, std::vector<Unicode::String> &sv)
{
    if (start < str.size())
    {
        Unicode::String tmp = str;
        const Unicode::unicode_char_t c = tmp[start];
        tmp[start] = static_cast<Unicode::unicode_char_t>(c > 0x60 && c < 0x7b ? c - 0x20 : c);       // the ASCII toupper stub of the image
        findCasingPermutations(tmp, start + 1, sv);
        tmp[start] = static_cast<Unicode::unicode_char_t>(c > 0x40 && c < 0x5b ? c + 0x20 : c);       // tolower
        findCasingPermutations(tmp, start + 1, sv);
    }
    else
        sv.push_back(str);
}

// only the letters a-z and A-Z
bool CuiSocialsParser::isAlphabeticOnly(const Unicode::String &str)
{
    for (size_t i = 0; i < str.size(); ++i)
    {
        const Unicode::unicode_char_t c = str[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')))
            return false;
    }
    return true;
}

bool CuiSocialsParser::isInstalled() { return s_installed; }
size_t CuiSocialsParser::getEmoticonCount() { return s_emoticonSocialMap ? s_emoticonSocialMap->size() : 0; }

uint32_t CuiSocialsParser::findEmoticon(const Unicode::String &emoticon)
{
    if (!s_emoticonSocialMap)
        return 0;
    const EmoticonSocialMap::const_iterator it = s_emoticonSocialMap->find(emoticon);
    return it == s_emoticonSocialMap->end() ? 0 : it->second;
}

// the "socials" node with one sub command per social (the whisper social has none) and the "socials" list command
CuiSocialsParser::CuiSocialsParser() : CommandParser("socials", 0, "...", "all commands", nullptr)
{
    Unicode::String dummy;
    const LocalizedStringTable *const socialsTable = CuiSocialsManager::getSocialsTable();
    if (!socialsTable)
        WarningStrictFatal("Unable to initialize CuiSocialsParser without CuiSocialsManager::getSocialsTable ().");
    else
    {
        const LocalizedStringTable::Map_t &map = socialsTable->getMap();
        for (LocalizedStringTable::Map_t::const_iterator it = map.begin(); it != map.end(); ++it)
        {
            const std::string *const name = socialsTable->getStringNameByIdSlowly(it->first);
            if (!name)
                continue;
            const uint32_t type = SocialsManager::getSocialTypeByName(*name);
            if (type == CuiSocialsManager::getWhisperSocialId())
                continue;
            const Unicode::String command = it->second->getStringLine(0);
            addSubCommand(new SocialCommandParserNode(type, command, 0, dummy, dummy, this));
        }
    }
    addSubCommand(new CommandParser(Unicode::narrowToWide(kSocialsListCommand), 0, dummy, dummy, this));
}

CuiSocialsParser::~CuiSocialsParser()          // CommandParser::~CommandParser
{
}

void CuiSocialsParser::install()
{
    s_emoticonSocialMap = new EmoticonSocialMap;           // the map is created before the table is looked at

    LocalizedStringTable *const table = LocalizationManager::getManager().fetchStringTable(kEmoticonSocialTableName);
    if (!table)
        WarningStrictFatal("No emoticon socials table %s", kEmoticonSocialTableName);
    else
    {
        const LocalizedStringTable *const socialsTable = CuiSocialsManager::getSocialsTable();
        if (!socialsTable)
            WarningStrictFatal("CuiSocialsParser needs CuiSocialsManager::getSocialsTable ()");
        else
        {
            const LocalizedStringTable::NameMap_t &nameMap = table->getNameMap();
            for (LocalizedStringTable::NameMap_t::const_iterator it = nameMap.begin(); it != nameMap.end(); ++it)
            {
                const LocalizedString *const locstr = table->getLocalizedString(it->second);
                const std::string &socialName = it->first;
                const uint32_t socialType = SocialsManager::getSocialTypeByName(socialName);
                if (socialType == 0)
                {
                    Warning("Invalid social type specified in %s: '%s'", kEmoticonSocialTableName, socialName.c_str());
                    continue;
                }
                const size_t numLines = locstr ? locstr->getNumLines() : 0;
                for (size_t line = 0; line < numLines; ++line)
                {
                    const Unicode::String emoticon = Unicode::getTrim(locstr->getStringLine(line));
                    if (emoticon.empty())
                    {
                        Warning("Invalid empty emoticon for '%s', line %d", socialName.c_str(), static_cast<int>(line));
                        continue;
                    }
                    std::vector<Unicode::String> permutations;
                    if (isAlphabeticOnly(emoticon))
                        findCasingPermutations(emoticon, 0, permutations);
                    else
                        permutations.push_back(emoticon);
                    for (size_t p = 0; p < permutations.size(); ++p)
                    {
                        const std::pair<EmoticonSocialMap::iterator, bool> inserted = s_emoticonSocialMap->insert(std::make_pair(permutations[p], socialType));
                        if (!inserted.second)
                        {
                            // the original names the old social with its TYPE used as a string table id
                            const std::string *const oldName = socialsTable->getStringNameByIdSlowly(inserted.first->second);
                            Warning("Unable to insert duplicate emoticon '%s' into map.  Already exists for social '%s'", Unicode::wideToNarrow(permutations[p]).c_str(),
                                    oldName ? oldName->c_str() : "???");
                        }
                    }
                }
            }
        }
        LocalizationManager::getManager().releaseStringTable(table);
    }
    s_installed = true;
}

void CuiSocialsParser::remove()
{
    delete s_emoticonSocialMap;
    s_emoticonSocialMap = nullptr;
    s_installed = false;
}

bool CuiSocialsParser::performParsing(const NetworkId &, const StringVector_t &argv, const String_t &, String_t &result, const CommandParser *node)
{
    if (isCommand(argv[0], kSocialsListCommand))
    {
        Unicode::String abbrev;
        if (argv.size() >= 2)
            abbrev = argv[1];
        CuiSocialsManager::listSocials(abbrev, result);
        return true;
    }

    const SocialCommandParserNode *const socialNode = dynamic_cast<const SocialCommandParserNode *>(node);
    const uint32_t socialId = socialNode ? socialNode->getSocialId() : 0;
    if (socialId == 0)
    {
        result += Unicode::narrowToWide("Data error: that social was not found in the string file.");
        return true;
    }
    static const Unicode::String empty;
    performSocial(argv.size() >= 2 ? argv[1] : empty, socialId, result);
    return true;
}

bool CuiSocialsParser::preparseEmoticons(const Unicode::String &str, Unicode::String &result)
{
    Unicode::String cmd;
    size_t endpos = 0;
    if (!s_emoticonSocialMap || !Unicode::getFirstToken(str, 0, endpos, cmd))
        return false;
    const EmoticonSocialMap::const_iterator it = s_emoticonSocialMap->find(cmd);
    if (it == s_emoticonSocialMap->end())
        return false;
    Unicode::String targetName;
    if (endpos != Unicode::String::npos)
        Unicode::getFirstToken(str, endpos + 1, endpos, targetName);
    performSocial(targetName, it->second, result);
    return true;
}

void CuiSocialsParser::performSocialClient(CuiOverlay::ObjectHandle actor, const Unicode::String &targetName, const std::string &socialName, Unicode::String &result)
{
    CuiOverlay::ObjectInfo info;
    CuiOverlayHost::get().describe(actor, info);
    const int64_t targetId = findTarget(actor, targetName, result);
    if (targetName.empty() || targetId != 0)
    {
        const uint32_t social = SocialsManager::getSocialTypeByName(socialName);
        CuiSocialsManager::processMessage(MessageQueueSocial(info.id, targetId, social, true, true));
    }
}

void CuiSocialsParser::performSocial(const Unicode::String &targetName, uint32_t socialId, Unicode::String &result)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    const CuiOverlay::ObjectHandle player = host.getPlayer();
    if (!player)
        return;
    const int64_t targetId = findTarget(player, targetName, result);
    if (targetName.empty() || targetId != 0)
        CuiSocialsManager::sendMessage(targetId, socialId, true, true);
}

int64_t CuiSocialsParser::findTarget(CuiOverlay::ObjectHandle actor, const Unicode::String &targetName, Unicode::String &result)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    int64_t targetId = 0;

    const CuiOverlay::ObjectHandle clientPlayer = host.getClientPlayer();
    CuiOverlay::ObjectInfo playerInfo;
    const bool havePlayer = clientPlayer && host.describe(clientPlayer, playerInfo) && playerInfo.isCreature;
    const CuiOverlay::ObjectHandle lookAt = havePlayer ? host.findObject(playerInfo.lookAtTargetId) : nullptr;

    if (targetName.empty())
    {
        // the creature the player looks at
        if (lookAt)
        {
            CuiOverlay::ObjectInfo lookAtInfo;
            if (host.describe(lookAt, lookAtInfo) && lookAtInfo.isCreature)
                targetId = playerInfo.lookAtTargetId;
        }
        return targetId;
    }

    // the name goes through the prose variables first (%TT is the look-at target)
    Unicode::String resultText;
    CuiStringVariablesData data;
    data.source = const_cast<void *>(clientPlayer);
    CuiOverlay::ObjectInfo lookAtInfo;
    if (lookAt && host.describe(lookAt, lookAtInfo) && lookAtInfo.isClientObject)
        data.target = const_cast<void *>(lookAt);
    CuiStringVariablesManager::process(targetName, data, resultText);

    const Unicode::String lowerName = Unicode::toLower(resultText);
    static const Unicode::String strSelf = Unicode::narrowToWide("self");
    static const Unicode::String strMe = Unicode::narrowToWide("me");
    static const Unicode::String strThis = Unicode::narrowToWide("this");

    CuiOverlay::ObjectHandle target = nullptr;
    if (lowerName == strSelf || lowerName == strMe || lowerName == strThis)
        target = actor;
    else
    {
        const float socialRange = 50.0f;
        CuiOverlay::ObjectInfo actorInfo;
        host.describe(actor, actorInfo);
        target = host.findObjectByLocalizedAbbrev(actorInfo.o2w.getPosition_p(), resultText, socialRange, false);
        if (!target)
        {
            result += Unicode::narrowToWide("Nothing or no-one by that name could be found in range.");
            return 0;
        }
    }
    CuiOverlay::ObjectInfo targetInfo;
    host.describe(target, targetInfo);
    return targetInfo.id;
}
