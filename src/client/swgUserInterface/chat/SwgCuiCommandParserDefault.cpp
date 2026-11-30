// SwgCuiCommandParserDefault.cpp -- see SwgCuiCommandParserDefault.h.
#include "SwgCuiCommandParserDefault.h"

#include "AlarmManager.h"
#include "ApplicationVersion.h"
#include "AwayFromKeyBoardManager.h"
#include "CrashReportInformation.h"
#include "CuiChatExternals.h"
#include "CuiChatParser.h"
#include "CuiSpatialChatManager.h"
#include "CuiStringIdsAlarm.h"
#include "Fatal.h"
#include "LocalizedStringTable.h"
#include "MoodManager.h"
#include "MoodManagerClient.h"
#include "NetworkId.h"
#include "StdioFile.h"
#include "StringId.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace
{
    typedef SwgCuiCommandParserDefault Self;
    typedef Unicode::String String_t;
    typedef Unicode::unicode_char_t UChar;

    // the sub command table (33 rows and the terminator), built at run time by the initialiser at from the strings
    // and the name pointers.
    const CommandParser::CmdInfo s_commandTable[] = {
        { "help", 0, "[command]", "List clientside commands." },
        { "info", 0, "", "Get info." },
        { "who", 0, "<name> <lfg> <roleplay> <helper>", "List players based on filters." },
        { "history", 0, "", "List command history." },
        { "version", 0, "", "Show version info." },
        { "quit", 0, "", "Quit the game." },
        { "spatialChat", 1, "<message>", "Spatial chat." },
        { "alias", 0, "[<key> [<values...>]]", "Set or show an alias." },
        { "unalias", 1, "<key>", "Remove an alias." },
        { "save_alias", 0, "[filename]", "Save your aliases." },
        { "load_alias", 0, "[filename]", "Load your aliases." },
        { "mood", 0, "[mood]", "Set or check your mood." },
        { "moods", 0, "", "List available moods." },
        { "chatTypes", 0, "", "List available chat types." },
        { "emoticons", 0, "", "List known emoticons." },
        { "bug", 0, "", "Submit a bug" },
        { "brightnessContrastGamma", 3, "<brightness> <contrast> <gamma>", "Set the brightness, contrast, and gamma" },
        { "alarmAddIn", 3, "<hours> <minutes> <message> Ex. /alarmAddIn 0 30 Pizza is ready!", "Set an alarm to go off in the specified time" },
        { "alarmAddAt", 3, "<hour> <minute> <message> Ex. /alarmAddAt 0 0 Time to go to bed...it is midnight!", "Set an alarm to go off at the specified military time" },
        { "alarmAddInRepeat", 3, "<hours> <minutes> <message> Ex. /alarmAddInRepeat 1 0 Laundry is ready!",
          "Set an alarm to go off in the specified time. The alarm is reset to the initial duration each time the alarm expires." },
        { "alarmAddAtRepeat", 3, "<hour> <minute> <message> Ex. /alarmAddAtRepeat 0 0 Time to go to bed...it is midnight!",
          "Set an alarm to go off at the specified military time every day" },
        { "alarm", 0, "", "Displays all pending alarms" },
        { "alarmRemove", 1, "<index> Ex. /alarmRemove 0", "Stops the specifed alarm. Type /alarm for a list of indexed alarms." },
        { "alarmSnooze", 1, "<alarmId> <hours> <minutes> Ex. /alarmSnooze 1 0 15", "Extends the alarm time. Type /alarm for a list of alarms and ids." },
        { "earthTime", 0, "", "Displays the time on your computer" },
        { "filter", 0, "", "Toggle the profanity filter" },
        { "afk", 0, "", "Toggle away from keyboard status" },
        { "afktime", 0, "<minutes>", "Set the time in minutes until you are automatically set to away from keyboard" },
        { "afkmessage", 0, "<message>", "Set the auto-response message to people who message you while you are away from the keyboard" },
        { "match", 1, "[match] <category or type>", "Quick single parameter matchmaking" },
        { "flushGraphicsResources", 1, "<fullReset>", "Flush the graphics resources, or perform a full reset" },
        { "copyCrashReportInformation", 0, "", "Copy the test that would be sent with a client crash to the windows clipboard" },
        { "reloadTextures", 0, "", "Reload all textures from disk" },
        { "", 0, "", "" } };

    // the shared alias table and the live parsers
    Self::AliasMap s_aliases;
    std::vector<Self *> s_instances;
    Self::Host s_host;
    const String_t s_aliasHelpPrefix = Unicode::narrowToWide("\\#aaffaaalias\\#ffffff: ");

    // the ui_afk / ui_alarm / ui StringIds the commands print (the table text is the original's)
    const StringId &afkTimeMany() { static const StringId id("ui_afk", "away_from_keyboard_automatic_time_many"); return id; }
    const StringId &afkTimeOne() { static const StringId id("ui_afk", "away_from_keyboard_automatic_time_one"); return id; }
    const StringId &afkTimeInvalid() { static const StringId id("ui_afk", "away_from_keyboard_automatic_time_invalid"); return id; }
    const StringId &afkAutomaticDisabled() { static const StringId id("ui_afk", "away_from_keyboard_automatic_disabled"); return id; }
    const StringId &earthTimeId() { static const StringId id("ui", "earth_time"); return id; }
    const StringId &profanityFilterOn() { static const StringId id("ui", "profanity_filter_on"); return id; }
    const StringId &profanityFilterOff() { static const StringId id("ui", "profanity_filter_off"); return id; }

    void unimplemented(const char *what) { CuiChatExternals::unimplemented(what); }

    String_t wide(const char *s) { return Unicode::narrowToWide(s); }
    String_t ch(char c) { return String_t(1, static_cast<UChar>(static_cast<unsigned char>(c))); }

    // wcscmp semantics: the text up to the first NUL
    bool sameText(const String_t &a, const String_t &b)
    {
        size_t i = 0;
        for (;; ++i)
        {
            const UChar ca = i < a.size() ? a[i] : 0;
            const UChar cb = i < b.size() ? b[i] : 0;
            if (ca != cb)
                return false;
            if (ca == 0)
                return true;
        }
    }

    int toInt(const String_t &s) { return std::atoi(Unicode::wideToNarrow(s).c_str()); }                    // atoi of the narrowed text

    String_t localize(const StringId &id)
    {
        if (Self::host().localize)
            return Self::host().localize(id);
        AlarmManager::Host *const alarmHost = AlarmManager::getHost();
        if (alarmHost)
            return alarmHost->localize(id);
        unimplemented("SwgCuiCommandParserDefault: StringId::localize: no localization host");
        return String_t();
    }

    String_t processAlarmString(const StringId &id, int digitI)
    {
        AlarmManager::Host *const alarmHost = AlarmManager::getHost();
        if (!alarmHost)
        {
            unimplemented("SwgCuiCommandParserDefault: CuiStringVariablesManager::process: no AlarmManager host");
            return String_t();
        }
        AlarmManager::StringVariables data;
        data.digit_i = digitI;
        return alarmHost->process(id, data);
    }

    void gameOptionChanged()
    {
        if (Self::host().gameOptionChanged)
            Self::host().gameOptionChanged();
        else if (AlarmManager::getHost())
            AlarmManager::getHost()->gameOptionChanged();
        else
            unimplemented("SwgCuiCommandParserDefault: Game::gameOptionChanged");
    }

    // the arguments from `first` on, each followed by a separator (all but the last one when `trailing` is false)
    String_t joinArgs(const CommandParser::StringVector_t &argv, size_t first, bool trailing)
    {
        String_t out;
        for (size_t i = first; i < argv.size(); ++i)
        {
            out += argv[i];
            if (trailing || i + 1 < argv.size())
                out += ch(' ');
        }
        return out;
    }

    void appendNarrowLine(std::string &out, const String_t &s) { out += Unicode::wideToNarrow(s); }
}

Self::Host &Self::host() { return s_host; }
void Self::resetHost() { s_host = Host(); }

const CommandParser::CmdInfo *Self::getCommandTable() { return s_commandTable; }
const Unicode::String &Self::getAliasHelpPrefix() { return s_aliasHelpPrefix; }
const Self::AliasMap &Self::getAliases() { return s_aliases; }
size_t Self::getInstanceCount() { return s_instances.size(); }
void Self::resetAliasesForTests() { s_aliases.clear(); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiCommandParserDefault::SwgCuiCommandParserDefault(const HistorySource *history)
: CommandParser(static_cast<const char *>(""), 0, static_cast<const char *>(""), "all commands", nullptr),
  m_history(history),
  m_aliasDepth(0),
  m_activeAliases(new std::set<String_t>),
  m_aliasFileName("aliases.txt"),
  m_strategy(nullptr)
{
    createDelegateCommands(s_commandTable);
    s_instances.push_back(this);

    // the default aliases the 2005 build removes again ("warpme", "warp", "drawNetworkIds"): an alias table that was loaded from an older
    // aliases.txt must not keep the developer shortcuts
    removeAlias(wide("warpme"));
    removeAlias(wide("warp"));
    removeAlias(wide("drawNetworkIds"));

    if (host().createSubParsers)
    {
        const std::vector<CommandParser *> subs = host().createSubParsers();
        for (size_t i = 0; i < subs.size(); ++i)
            addSubCommand(subs[i]);
    }
    else
        unimplemented("SwgCuiCommandParserDefault: the UI / chat room / ship sub parsers are not installed");

    loadAliases(m_aliasFileName.c_str());
}

SwgCuiCommandParserDefault::~SwgCuiCommandParserDefault()
{
    const std::vector<Self *>::iterator it = std::find(s_instances.begin(), s_instances.end(), this);
    if (it != s_instances.end())
        s_instances.erase(it);
    delete m_activeAliases;
    m_activeAliases = nullptr;
    m_history = nullptr;
    m_strategy = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the alias table
bool Self::loadAliases(const char *fileName)
{
    std::unique_ptr<StdioFile> file(new StdioFile(fileName, "rb"));
    if (!file->isOpen())
    {
        Warning("SwgCuiCommandParserDefault unable to open alias file for load [%s]\n", fileName);
        return false;
    }
    const int length = file->length();
    std::string buffer(static_cast<size_t>(length > 0 ? length : 0), '\0');
    if (length > 0)
        file->read(&buffer[0], length);
    const std::string text(buffer.c_str());                                         // std::string(const char *): the text up to the first NUL

    size_t lineEnd = 0;
    std::string line;
    bool more = Unicode::getFirstToken(text, 0, lineEnd, line, "\r\n");
    while (more)
    {
        size_t keyEnd = 0;
        std::string key;
        if (!Unicode::getFirstToken(line, 0, keyEnd, key, " \n\r\t") || keyEnd == std::string::npos)
            return false;
        const std::string value = line.substr(keyEnd + 1);
        setAlias(key, value);
        if (lineEnd == std::string::npos)
            return true;
        more = Unicode::getFirstToken(text, lineEnd + 1, lineEnd, line, "\r\n");
    }
    return true;
}

bool Self::saveAliases(const char *fileName)
{
    std::unique_ptr<StdioFile> file(new StdioFile(fileName, "wb"));
    if (!file->isOpen())
        return false;
    for (AliasMap::const_iterator it = s_aliases.begin(); it != s_aliases.end(); ++it)
    {
        const std::string key = Unicode::wideToNarrow(it->first);
        const std::string value = Unicode::wideToNarrow(it->second);
        file->write(static_cast<int>(key.size()), key.data());
        file->write(1, " ");
        file->write(static_cast<int>(value.size()), value.data());
        file->write(1, "\n");
    }
    return true;
}

bool Self::setAlias(const std::string &key, const std::string &value)
{
    return setAlias(Unicode::narrowToWide(key), Unicode::narrowToWide(value));
}

bool Self::setAlias(const String_t &key, const String_t &value)
{
    // a row whose key is the same text (wcscmp) but differs in length / data (an embedded NUL) is replaced
    for (AliasMap::const_iterator it = s_aliases.begin(); it != s_aliases.end(); ++it)
    {
        if (sameText(key, it->first))
        {
            if (it->first != key)
            {
                const String_t oldKey = it->first;
                if (!removeAlias(oldKey))
                    Warning("Unable to remove existing alias '%s'", Unicode::wideToNarrow(oldKey).c_str());
            }
            break;
        }
    }

    for (size_t i = 0; i < s_instances.size(); ++i)
    {
        if (s_instances[i] && !s_instances[i]->addAliasCommand(key, value))
        {
            Warning("Unable to set alias: '%s'", Unicode::wideToNarrow(key).c_str());
            removeAlias(key);
            return false;
        }
    }

    AliasMap::iterator it = s_aliases.lower_bound(key);
    if (it == s_aliases.end() || key < it->first)
        it = s_aliases.insert(it, std::make_pair(key, String_t()));
    it->second = value;
    return true;
}

bool Self::removeAlias(const String_t &key)
{
    for (AliasMap::iterator it = s_aliases.begin(); it != s_aliases.end(); ++it)
    {
        if (sameText(key, it->first))
        {
            s_aliases.erase(it);
            break;
        }
    }
    for (size_t i = 0; i < s_instances.size(); ++i)
        if (s_instances[i])
            s_instances[i]->removeAliasCommand(key);
    return true;
}

bool SwgCuiCommandParserDefault::addAliasCommand(const String_t &key, const String_t &value)
{
    StringVector_t path;
    path.push_back(key);
    CommandParser *const existing = findParser(path, 0);
    if (!existing)
    {
        CommandParser *const node = new CommandParser(key, 0, String_t(), s_aliasHelpPrefix + value, this);
        if (!addSubCommand(node))
        {
            Warning("SwgCuiCommandParserDefault unable to addSubCommand for alias [%s]", Unicode::wideToNarrow(key).c_str());
            delete node;
            return false;
        }
        return true;
    }
    // an existing node is accepted only when it is one of this parser's aliases (its delegate is this parser and its help starts with the alias prefix)
    return existing->getDelegate() == this && existing->getHelp().find(s_aliasHelpPrefix) != String_t::npos;
}

bool SwgCuiCommandParserDefault::removeAliasCommand(const String_t &key)
{
    StringVector_t path;
    path.push_back(key);
    CommandParser *const node = findParser(path, 0);
    if (!node)
        return false;
    if (!removeParser(node))
        return false;
    delete node;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiCommandParserDefault::performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result, const CommandParser *node)
{
    (void)userId;
    (void)originalCommand;
    (void)node;
    if (argv.empty())
        return false;
    const String_t &cmd = argv[0];
    const size_t argc = argv.size();

    if (isCommand(cmd, "help"))
    {
        CommandParser *const target = findParser(argv, 1);
        if (!target)
        {
            String_t name;
            for (size_t i = 1; i < argc; ++i)
            {
                name += argv[i];
                name += ch(' ');
            }
            result += getErrorMessage(name, ERR_CMD_NOT_FOUND);
            return true;
        }
        target->showHelp(result);
        return true;
    }

    if (isCommand(cmd, "serverhelp"))
    {
        std::string text;
        for (size_t i = 0; i < argc; ++i)
        {
            appendNarrowLine(text, argv[i]);
            text += ' ';
        }
        if (host().sendConGenericMessage)
            host().sendConGenericMessage(text);
        else
            unimplemented("SwgCuiCommandParserDefault serverhelp: ConGenericMessage send through GameNetwork (sendConGenericMessage hook not installed)");
        return true;
    }

    if (isCommand(cmd, "history"))
    {
        if (!m_history)
            return true;
        result = wide("History:\n-----------------------------------------------\n");
        std::vector<String_t> lines;
        m_history->getHistory(lines);
        // newest first, numbered from the oldest line ("%3d ]  %s\n" with (count - 1 - n))
        int index = static_cast<int>(lines.size());
        for (std::vector<String_t>::const_reverse_iterator it = lines.rbegin(); it != lines.rend(); ++it)
        {
            --index;
            char buffer[1024];
            std::snprintf(buffer, sizeof(buffer), "%3d ]  %s\n", index, Unicode::wideToNarrow(*it).c_str());
            result += wide(buffer);
        }
        return true;
    }

    if (isCommand(cmd, "version"))
    {
        result += wide(ApplicationVersion::getInternalVersion());
        return true;
    }

    if (isCommand(cmd, "breakPoint"))
        return true;

    if (isCommand(cmd, "memoryReport"))
    {
        if (host().memoryReport)
            host().memoryReport();
        else
            unimplemented("SwgCuiCommandParserDefault memoryReport: MemoryManager::report");
        return true;
    }

    if (isCommand(cmd, "garbageCollect"))
    {
        if (host().garbageCollect)
            host().garbageCollect();
        else
            unimplemented("SwgCuiCommandParserDefault garbageCollect");
        return true;
    }

    if (isCommand(cmd, "brightnessContrastGamma"))
    {
        if (argc < 4)
            return true;
        const float brightness = static_cast<float>(std::atof(Unicode::wideToNarrow(argv[1]).c_str()));      // atof
        const float contrast = static_cast<float>(std::atof(Unicode::wideToNarrow(argv[2]).c_str()));
        const float gamma = static_cast<float>(std::atof(Unicode::wideToNarrow(argv[3]).c_str()));
        if (host().setBrightnessContrastGamma)
            host().setBrightnessContrastGamma(brightness, contrast, gamma);
        else
            unimplemented("SwgCuiCommandParserDefault brightnessContrastGamma: Graphics");
        return true;
    }

    if (isCommand(cmd, "resize"))
    {
        static const int resolutions[5][2] = { { 800, 600 }, { 1024, 768 }, { 1280, 960 }, { 1280, 1024 }, { 1600, 1200 } };
        const int width = argc > 1 ? toInt(argv[1]) : 0;
        const int height = argc > 2 ? toInt(argv[2]) : 0;
        for (int i = 0; i < 5; ++i)
        {
            if (resolutions[i][0] == width && resolutions[i][1] == height)
            {
                if (host().resizeWindow)
                    host().resizeWindow(width, height);
                else
                    unimplemented("SwgCuiCommandParserDefault resize: Graphics::resize");
                return true;
            }
        }
        result += wide("Valid resolutions are:\n");
        for (int i = 0; i < 5; ++i)
        {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "  %i %i\n", resolutions[i][0], resolutions[i][1]);
            result += wide(buffer);
        }
        return true;
    }

    if (isCommand(cmd, "createMail"))
    {
        static int s_mailCounter = 0;
        if (argc < 2)
            return true;
        int count = toInt(argv[1]);
        count = count < 1 ? 1 : (count > 128 ? 128 : count);
        if (!host().hasPlayerCreature || !host().getPlayerCreatureName || !host().sendMail)
        {
            unimplemented("SwgCuiCommandParserDefault createMail: player creature / name / mail send");
            return true;
        }
        if (!host().hasPlayerCreature())                                            // null: nothing is sent
            return true;
        for (; count > 0; --count)
        {
            ++s_mailCounter;
            char subject[256];
            char body[256];
            std::snprintf(subject, sizeof(subject), "subject: %d", s_mailCounter);
            std::snprintf(body, sizeof(body), "body: %d", s_mailCounter);
            host().sendMail(host().getPlayerCreatureName(), wide(subject), wide(body));    // the name is read again for every mail
        }
        return true;
    }

    if (isCommand(cmd, "fatal"))
    {
        // the crash report line "fatal from UI\n" (CrashReportInformation::addStaticText), then Fatal
        CrashReportInformation::addStaticText("fatal from UI\n");
        Fatal("Terminating from UI.\n");
        return true;
    }

    if (isCommand(cmd, "exception"))
    {
        // the original adds "exception from UI" to the crash report text, then stores to address 0 (an access violation); a deliberate null store is undefined
        // behaviour in C++, so the reconstruction ends the process through Fatal instead
        CrashReportInformation::addStaticText("exception from UI\n");
        Fatal("exception from UI\n");
        return true;
    }

    if (isCommand(cmd, "quit"))
    {
        if (host().quitBlocked && host().quitBlocked())
            return true;
        if (host().quitGame)
            host().quitGame();
        else
            unimplemented("SwgCuiCommandParserDefault quit: Game::quit");
        return true;
    }

    if (isCommand(cmd, "spatialChat"))
    {
        String_t text;
        for (size_t i = 1; i < argc; ++i)
        {
            text += argv[i];
            text += ch(' ');
        }
        if (!text.empty())
            CuiChatParser::parse(text, result, 0, false);
        return true;
    }

    if (isCommand(cmd, "alias"))
    {
        static const String_t separator = wide("  \\@02 - ");
        if (argc < 2)
        {
            result += wide("Aliases:\n");
            for (AliasMap::const_iterator it = s_aliases.begin(); it != s_aliases.end(); ++it)
            {
                result += it->first;
                result += separator;
                result += it->second;
                result += ch('\n');
            }
            return true;
        }
        if (argc < 3)
        {
            result += wide("Matching aliases (abbrev):\n");
            for (AliasMap::const_iterator it = s_aliases.begin(); it != s_aliases.end(); ++it)
            {
                if (isAbbrev(argv[1], it->first))
                {
                    result += it->first;
                    result += separator;
                    result += it->second;
                    result += ch('\n');
                }
            }
            return true;
        }
        String_t value;
        for (size_t i = 2; i < argc; ++i)
        {
            if (!argv[i].empty() && argv[i].find(static_cast<UChar>(' ')) != String_t::npos)
            {
                value += ch('"');
                value += argv[i];
                value += ch('"');
            }
            else
                value += argv[i];
            value += ch(' ');
        }
        if (!setAlias(argv[1], value))
        {
            result += wide("Unable to set alias.");
            return true;
        }
        result += wide("Alias set.");
        saveAliases(m_aliasFileName.c_str());
        return true;
    }

    if (isCommand(cmd, "unalias"))
    {
        for (size_t i = 1; i < argc; ++i)
        {
            const bool removed = removeAlias(argv[i]);                              // always true
            result += wide("Alias '");
            result += argv[i];
            result += wide(removed ? "' removed" : "' not found");
            result += wide(".\n");
        }
        saveAliases(m_aliasFileName.c_str());
        return true;
    }

    if (isCommand(cmd, "save_alias"))
    {
        if (argc > 1 && !argv[1].empty())
            m_aliasFileName = Unicode::wideToNarrow(argv[1]);
        const bool ok = saveAliases(m_aliasFileName.c_str());
        result += wide(ok ? "Aliases saved to: " : "FAILED to save aliases to: ");
        result += wide(m_aliasFileName.c_str());
        return true;
    }

    if (isCommand(cmd, "load_alias"))
    {
        if (argc > 1 && !argv[1].empty())
            m_aliasFileName = Unicode::wideToNarrow(argv[1]);
        const bool ok = loadAliases(m_aliasFileName.c_str());
        result += wide(ok ? "Aliases loaded from: " : "FAILED to load aliases from: ");
        result += wide(m_aliasFileName.c_str());
        return true;
    }

    if (isCommand(cmd, "mood"))
    {
        const String_t none = wide("none");
        if (!host().hasPlayerCreature || !host().getPlayerMood || !host().setPlayerMood)
        {
            unimplemented("SwgCuiCommandParserDefault mood: the player creature and CreatureObject::getMood / setMood");
            return true;
        }
        if (!host().hasPlayerCreature())
            return true;
        uint32_t mood = 0;
        if (argc < 2)
            mood = host().getPlayerMood();
        else if (sameText(none, argv[1]) && none.size() == argv[1].size())
            host().setPlayerMood(0);
        else
        {
            mood = MoodManagerClient::getMoodByAbbrevNoCase(argv[1]);
            if (mood == 0)
            {
                result += wide("No such mood.");
                return true;
            }
            host().setPlayerMood(mood);
        }
        result += wide("Your mood is: ");
        String_t name;
        result += MoodManagerClient::getMoodName(mood, name) ? name : none;
        return true;
    }

    if (isCommand(cmd, "moods"))
    {
        static const char *const tabs[4] = { "", "\\@2", "\\@4", "\\@6" };
        result += wide("--- Mood Types: ---");
        String_t filter;
        if (argc > 1)
            filter = argv[1];
        const LocalizedStringTable *const table = MoodManagerClient::getMoodsTable();
        if (!table)
        {
            result += wide("No moods table available.\n");
            return true;
        }
        int column = 0;
        const LocalizedStringTable::NameMap_t &names = table->getNameMap();
        for (LocalizedStringTable::NameMap_t::const_iterator it = names.begin(); it != names.end(); ++it)
        {
            const String_t name = Unicode::narrowToWide(it->first);
            const uint32_t mood = MoodManager::getMoodByCanonicalName(it->first);
            std::string emote;
            const bool hasEmote = MoodManagerClient::getMoodEmoteAnimation(mood, emote);
            bool show;
            if (filter.empty())
                show = true;
            else if (filter[0] != static_cast<UChar>('*'))
                show = isAbbrev(filter, name);
            else
                show = hasEmote && mood != 0;
            if (!show)
                continue;
            if (column >= 4)
                column = 0;
            if (column == 0)
                result += ch('\n');
            result += wide(tabs[column]);
            result += String_t(4, static_cast<UChar>(' '));
            result += ch(hasEmote ? '*' : ' ');
            result += String_t(2, static_cast<UChar>(' '));
            result += name;
            ++column;
        }
        return true;
    }

    if (isCommand(cmd, "chatTypes"))
    {
        static const char *const tabs[4] = { "", "\\@2    ", "\\@4    ", "\\@6    " };
        result += wide("--- Chat Types: ---\n");
        String_t filter;
        if (argc > 1)
            filter = argv[1];
        std::vector<String_t> names;
        CuiSpatialChatManager::getLocalizedChatTypeNames(names);
        int column = 0;
        for (size_t i = 0; i < names.size(); ++i)
        {
            if (filter.empty() || isAbbrev(filter, names[i]))
            {
                if (column >= 4)
                    column = 0;
                if (column == 0)
                    result += ch('\n');
                result += wide(tabs[column]);
                result += names[i];
                ++column;
            }
        }
        result += ch('\n');
        return true;
    }

    if (isCommand(cmd, "emoticons"))
    {
        // the 2005 build prints the header, copies the optional filter argument into a local and returns: no emoticon is listed (the "emoticons" branch)
        result += wide("--- Emoticon Types: ---\n");
        return true;
    }

    if (isCommand(cmd, "reloadClientTemplate"))
    {
        if (argc < 2)
            return true;
        bool ok = false;
        if (host().reloadClientTemplate)
            ok = host().reloadClientTemplate(Unicode::wideToNarrow(argv[1]));
        else
            unimplemented("SwgCuiCommandParserDefault reloadClientTemplate: ObjectTemplateList");
        result += getErrorMessage(argv[0], ok ? ERR_SUCCESS : ERR_INVALID_OBJECT);
        return true;
    }

    if (isCommand(cmd, "vtune"))
        return true;

    if (isCommand(cmd, "who"))
    {
        if (host().who)
            host().who(argv);
        else
            unimplemented("SwgCuiCommandParserDefault who: MatchMakingId search query");
        return true;
    }

    if (isCommand(cmd, "bug"))
    {
        if (host().performAction)
            host().performAction("bugReport");                                      // CuiActionManager::performAction
        else
            unimplemented("SwgCuiCommandParserDefault bug: CuiActionManager::performAction");
        return true;
    }

    // ---- the alarms (AlarmManager) ----------------------------------------------------------------------------------------------------
    const bool addInRepeat = isCommand(cmd, "alarmAddInRepeat");
    const bool addAtRepeat = isCommand(cmd, "alarmAddAtRepeat");
    const bool addIn = isCommand(cmd, "alarmAddIn");
    const bool addAt = isCommand(cmd, "alarmAddAt");
    if (addIn || addInRepeat || addAt || addAtRepeat)
    {
        const int first = argc > 1 ? toInt(argv[1]) : 0;
        const int second = argc > 2 ? toInt(argv[2]) : 0;
        const String_t message = joinArgs(argv, 3, false);
        int id;
        if (addIn || addInRepeat)
            id = AlarmManager::addAlarmIn(first, second, message, 0, addInRepeat);
        else
            id = AlarmManager::addAlarmAt(first, second, message, 0, addAtRepeat);
        if (AlarmManager::isAlarmIdValid(id))
        {
            String_t text;
            AlarmManager::getAlarmExpireTimeString(id, text);
            result += text;
            gameOptionChanged();
        }
        return true;
    }

    if (isCommand(cmd, "alarm"))
    {
        result += localize(CuiStringIdsAlarm::alarm_title());
        result += ch('\n');
        std::vector<int> alarms;
        AlarmManager::getAlarms(alarms);
        if (alarms.empty())
        {
            result += localize(CuiStringIdsAlarm::alarm_none());
            return true;
        }
        int number = 1;
        for (size_t i = 0; i < alarms.size(); ++i, ++number)
        {
            String_t text;
            AlarmManager::getAlarmExpireTimeString(alarms[i], text);
            char buffer[32];
            std::snprintf(buffer, sizeof(buffer), "%2d ", number);
            result += wide(buffer);
            result += text;
            result += ch('\n');
        }
        return true;
    }

    if (isCommand(cmd, "alarmRemove"))
    {
        const int entered = argc > 1 ? toInt(argv[1]) : 0;
        const int index = entered - 1;
        std::vector<int> alarms;
        AlarmManager::getAlarms(alarms);
        int id = -1;
        if (index >= 0 && index < static_cast<int>(alarms.size()))
            id = alarms[static_cast<size_t>(index)];
        if (AlarmManager::isAlarmIdValid(id))
        {
            String_t text;
            AlarmManager::getAlarmExpireTimeString(id, text);
            if (AlarmManager::removeAlarm(id))
            {
                String_t line = localize(CuiStringIdsAlarm::alarm_remove());
                line += ch(' ');
                line += text;
                result += line;
                gameOptionChanged();
            }
            return true;
        }
        if (alarms.empty())
        {
            result += localize(CuiStringIdsAlarm::alarm_none());
            return true;
        }
        result += processAlarmString(CuiStringIdsAlarm::alarm_id_invalid(), entered);
        return true;
    }

    if (isCommand(cmd, "alarmSnooze"))
    {
        const int index = (argc > 1 ? toInt(argv[1]) : 0) - 1;
        std::vector<int> alarms;
        AlarmManager::getAlarms(alarms);
        if (alarms.empty())
        {
            result += localize(CuiStringIdsAlarm::alarm_none());
            return true;
        }
        if (index >= 0 && index < static_cast<int>(alarms.size()))
        {
            const int id = alarms[static_cast<size_t>(index)];
            if (id >= 0 && argc > 3)
            {
                const int hours = toInt(argv[2]);
                const int minutes = toInt(argv[3]);
                if (AlarmManager::snoozeAlarm(id, hours, minutes))
                {
                    String_t text;
                    AlarmManager::getAlarmExpireTimeString(id, text);
                    result += text;
                    gameOptionChanged();
                }
            }
        }
        return true;
    }

    if (isCommand(cmd, "earthTime"))
    {
        if (!host().getSystemSeconds || !host().formatDate)
        {
            unimplemented("SwgCuiCommandParserDefault earthTime: CuiUtils::GetSystemSeconds / FormatDate");
            return true;
        }
        result += localize(earthTimeId());
        result += ch(' ');
        result += host().formatDate(host().getSystemSeconds());
        return true;
    }

    if (isCommand(cmd, "filter"))
    {
        if (!host().isProfanityFiltered || !host().setProfanityFiltered)
        {
            unimplemented("SwgCuiCommandParserDefault filter: Game::isProfanityFiltered / setProfanityFiltered");
            return true;
        }
        host().setProfanityFiltered(!host().isProfanityFiltered());
        result += localize(host().isProfanityFiltered() ? profanityFilterOn() : profanityFilterOff());
        return true;
    }

    if (isCommand(cmd, "afk"))
    {
        AwayFromKeyBoardManager::toggleAwayFromKeyBoard();
        return true;
    }

    if (isCommand(cmd, "afktime"))
    {
        if (argc > 1)
        {
            const int minutes = toInt(argv[1]);
            if (minutes == 0)
                AwayFromKeyBoardManager::setAutoAwayFromKeyBoardEnabled(false);
            else
            {
                if (minutes < 1 || minutes > 30)
                {
                    result += localize(afkTimeInvalid());
                    return true;
                }
                AwayFromKeyBoardManager::setAutoAwayFromKeyBoardEnabled(true);
                AwayFromKeyBoardManager::setAutomaticAwayFromKeyBoardMinutes(minutes);
            }
            gameOptionChanged();
        }
        const int minutes = AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutes();
        if (!AwayFromKeyBoardManager::isAutoAwayFromKeyBoardEnabled())
        {
            result += localize(afkAutomaticDisabled());
            return true;
        }
        if (minutes < 1 || minutes > 30)
            return true;
        result += processAlarmString(minutes == 1 ? afkTimeOne() : afkTimeMany(), minutes);
        return true;
    }

    if (isCommand(cmd, "afkmessage"))
    {
        if (argc > 1)
        {
            AwayFromKeyBoardManager::setAutomaticResponseMessage(joinArgs(argv, 1, false));
            gameOptionChanged();
        }
        result += AwayFromKeyBoardManager::getAutomaticResponseMessagePrefix();
        result += AwayFromKeyBoardManager::getAutomaticResponseMessage();
        return true;
    }

    if (isCommand(cmd, "match"))
    {
        if (argc < 2)
            return true;
        if (host().quickMatch)
            host().quickMatch(joinArgs(argv, 1, false));
        else
            unimplemented("SwgCuiCommandParserDefault match: MatchMakingManager quick match");
        return true;
    }

    if (isCommand(cmd, "flushGraphicsResources"))
    {
        const std::string arg = argc > 1 ? Unicode::wideToNarrow(argv[1]) : std::string();
        const char c = arg.empty() ? '\0' : arg[0];
        const bool fullReset = c == 't' || c == 'T' || c == 'y' || c == 'Y' || c == '1';
        if (host().flushGraphicsResources)
            host().flushGraphicsResources(fullReset);
        else
            unimplemented("SwgCuiCommandParserDefault flushGraphicsResources: Graphics");
        return true;
    }

    if (isCommand(cmd, "copyCrashReportInformation"))
    {
        std::string text;
        for (int i = 0;; ++i)
        {
            const char *const line = CrashReportInformation::get(i);
            if (!line)
                break;
            text += line;
        }
        if (host().copyToClipboard)
            host().copyToClipboard(text);
        else
            unimplemented("SwgCuiCommandParserDefault copyCrashReportInformation: Os::copyTextToClipboard");
        return true;
    }

    if (isCommand(cmd, "reloadTextures"))
    {
        if (host().reloadTextures)
            host().reloadTextures();
        else
            unimplemented("SwgCuiCommandParserDefault reloadTextures: Graphics");
        return true;
    }

    // ---- the fall-through: a user alias -------------------------------------------------------------------------------------------------
    AliasMap::const_iterator alias = s_aliases.end();
    for (AliasMap::const_iterator it = s_aliases.begin(); it != s_aliases.end(); ++it)
    {
        if (sameText(cmd, it->first))
        {
            alias = it;
            break;
        }
    }
    if (alias == s_aliases.end())
    {
        result += getErrorMessage(argv[0], ERR_NO_HANDLER);
        return true;
    }

    if (m_aliasDepth <= 0)
        m_activeAliases->clear();
    else if (m_activeAliases->find(alias->first) != m_activeAliases->end())
    {
        result += wide("Alias recursion guard hit.  Stopping alias execution.");
        return true;
    }

    String_t expanded = alias->second;
    expanded += ch(' ');
    for (size_t i = 1; i < argc; ++i)
    {
        expanded += argv[i];
        expanded += ch(' ');
    }
    result += wide("Executing alias '");
    result += alias->first;
    result += wide("' -> '");
    result += alias->second;
    result += wide("'...\n");

    ++m_aliasDepth;
    m_activeAliases->insert(alias->first);
    ErrorType error;
    if (m_strategy)
        error = m_strategy->parse(expanded, result) ? ERR_SUCCESS : ERR_FAIL;
    else
        error = parse(NetworkId::cms_invalid, expanded, result);
    --m_aliasDepth;
    return error != ERR_NO_HANDLER;
}
