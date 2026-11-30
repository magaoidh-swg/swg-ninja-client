// ClientMacroManager.cpp -- see ClientMacroManager.h.
#include "ClientMacroManager.h"

#include "Fatal.h"
#include "IffWriter.h"
#include "InputMap.h"
#include "InputMap_Command.h"
#include "Iff.h"
#include "Os.h"
#include "Tag.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
    typedef ClientMacroManager::Data Data;
    typedef ClientMacroManager::MacroDataVector MacroDataVector;

    MacroDataVector s_macros;
    int s_lastMacroNumber = 0;
    std::vector<std::string> s_disallowedMacroCommands;
    std::string s_forcePauseCommand = "/pause 0.25;";
    const std::string s_macroTextVersion = "0000";
    ClientMacroManager::Host *s_host = nullptr;

    const size_t cs_macroCommandLineLength = 1024;
    const size_t cs_maxMacroSize = 1024;                                // loadIff_0000: "quietly ignore over-long macros"
    const int cs_clientCommandParser = 0x144;                           // CM_clientCommandParser

    const Tag tagMacro = TAG(M, C, R, O);                               // "ORCM" as the bytes of the constant
    const Tag tagEntry = TAG(E, N, T, R);
    const Tag tag0000 = TAG(0, 0, 0, 0);

    namespace Transceivers
    {
        MessageDispatch::Transceiver<const ClientMacroManager::Messages::Changed::Payload &, ClientMacroManager::Messages::Changed> changed;
        MessageDispatch::Transceiver<const ClientMacroManager::Messages::Reset::Payload &, ClientMacroManager::Messages::Reset> reset;
        MessageDispatch::Transceiver<const ClientMacroManager::Messages::Added::Payload &, ClientMacroManager::Messages::Added> added;
        MessageDispatch::Transceiver<const ClientMacroManager::Messages::Removed::Payload &, ClientMacroManager::Messages::Removed> removed;
        MessageDispatch::Transceiver<const ClientMacroManager::Messages::Modified::Payload &, ClientMacroManager::Messages::Modified> modified;
    }

    std::string macroName(int number)
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "custom_macro_%04d", number);
        return buf;
    }

    // empty when the player path is not known
    std::string playerFile(const char *name)
    {
        std::string loginId;
        std::string cluster;
        Unicode::String playerName;
        NetworkId id;
        if (!s_host || !s_host->getPlayerPath(loginId, cluster, playerName, id))
            return std::string();
        return std::string("profiles/") + loginId + name;
    }

    bool readWholeFile(const std::string &path, std::string &out, bool &opened)
    {
        FILE *fp = std::fopen(path.c_str(), "rb");
        opened = fp != nullptr;
        if (!fp)
            return false;
        char buffer[4096];
        out.clear();
        size_t n;
        while ((n = std::fread(buffer, 1, sizeof(buffer), fp)) > 0)
            out.append(buffer, n);
        std::fclose(fp);
        return true;
    }

    // std::string::find on the first character of `needle`'s run -- the original calls basic_string::find(const char *, pos, n)
    size_t findText(const std::string &s, const char *needle, size_t pos)
    {
        return s.find(needle, pos, std::strlen(needle));
    }
}

void ClientMacroManager::setHost(Host *host) { s_host = host; }

void ClientMacroManager::resetForTest()
{
    s_macros.clear();
    s_lastMacroNumber = 0;
    s_disallowedMacroCommands.clear();
    s_forcePauseCommand = "/pause 0.25;";
    s_host = nullptr;
}

const ClientMacroManager::MacroDataVector &ClientMacroManager::getMacroDataVector() { return s_macros; }
const std::string &ClientMacroManager::getForcePauseCommand() { return s_forcePauseCommand; }
std::vector<std::string> &ClientMacroManager::getDisallowedCommands() { return s_disallowedMacroCommands; }

std::string ClientMacroManager::getTextPath() { return playerFile("/macros.txt"); }
std::string ClientMacroManager::getIffPath() { return playerFile("/macros.iff"); }

ClientMacroManager::Data *ClientMacroManager::findMacroDataInternal(const std::string &name)
{
    for (MacroDataVector::iterator it = s_macros.begin(); it != s_macros.end(); ++it)
        if (it->name == name)
            return &*it;
    return nullptr;
}

// _stricmp on the user defined name
ClientMacroManager::Data *ClientMacroManager::findMacroDataByUserDefinedNameInternal(const std::string &userDefinedName)
{
    for (MacroDataVector::iterator it = s_macros.begin(); it != s_macros.end(); ++it)
        if (_stricmp(it->userDefinedName.c_str(), userDefinedName.c_str()) == 0)
            return &*it;
    return nullptr;
}

const ClientMacroManager::Data *ClientMacroManager::findMacroData(const std::string &name) { return findMacroDataInternal(name); }

bool ClientMacroManager::executeMacroByUserDefinedName(const std::string &userDefinedName, bool insertPause)
{
    const Data *const data = findMacroDataByUserDefinedNameInternal(userDefinedName);
    if (!data)
        return false;
    if (!insertPause)
        return s_host->executeCommandByString(data->commandString, true);
    static const std::string prependPauseString = "/pause 0.1;";
    return s_host->executeCommandByString(prependPauseString + data->commandString, true);
}

// number 0 allocates the next one
ClientMacroManager::Data *ClientMacroManager::createNewMacroDataInternal(int number)
{
    if (number == 0)
        number = ++s_lastMacroNumber;
    Data data;
    data.name = macroName(number);
    data.number = number;
    data.color = "#ffffff";
    s_macros.push_back(data);
    return &s_macros.back();
}

bool ClientMacroManager::modifyMacroData(const std::string &name, const std::string &userDefinedName, const std::string &commandString, const std::string &icon,
                                         bool notify, bool pushToInputMap)
{
    Data *const data = findMacroDataInternal(name);
    if (!data)
    {
        Warning("Attempt to modify macro data [%s] which does not exist", name.c_str());
        return false;
    }

    // a forced pause is put in front unless the command already starts with one
    std::string command = commandString;
    const std::string::size_type pos = findText(command, s_forcePauseCommand.c_str(), 0);
    if (pos != 0)
        command = s_forcePauseCommand + command;

    if (&userDefinedName != &data->userDefinedName)
        data->userDefinedName = userDefinedName;
    data->commandString = command;
    if (&icon != &data->icon)
        data->icon = icon;

    if (pushToInputMap)
    {
        InputMap *const inputMap = s_host ? s_host->getGameInputMap() : nullptr;
        if (inputMap)
            inputMap->addCustomCommand(data->name, cs_clientCommandParser, data->commandString, true);
    }

    if (notify)
    {
        Transceivers::modified.emitMessage(name);
        Transceivers::changed.emitMessage(true);
    }
    return true;
}

const ClientMacroManager::Data *ClientMacroManager::createNewMacroData(const std::string &userDefinedName, const std::string &commandString, const std::string &icon,
                                                                       bool notify)
{
    Data *const data = createNewMacroDataInternal(0);
    modifyMacroData(data->name, userDefinedName, commandString, icon, false, true);
    if (notify)
    {
        Transceivers::added.emitMessage(data->name);
        Transceivers::changed.emitMessage(true);
    }
    return data;
}

bool ClientMacroManager::eraseMacro(const std::string &name, bool notify)
{
    for (MacroDataVector::iterator it = s_macros.begin(); it != s_macros.end(); ++it)
    {
        if (it->name != name)
            continue;
        s_macros.erase(it);
        InputMap *const inputMap = s_host ? s_host->getGameInputMap() : nullptr;
        if (inputMap)
            inputMap->removeCustomCommand(name);
        if (notify)
        {
            Transceivers::removed.emitMessage(name);
            Transceivers::changed.emitMessage(true);
        }
        return true;
    }
    return false;
}

bool ClientMacroManager::saveText()
{
    const std::string filename = getTextPath();
    if (filename.empty())
    {
        Warning("ClientMacroManager Unable to get player path for saving");
        return false;
    }

    const std::string::size_type slash = filename.find_last_of("\\/");
    if (slash != std::string::npos)
        Os::createDirectories(filename.substr(0, slash).c_str());

    FILE *file = std::fopen(filename.c_str(), "wb");
    if (!file)
    {
        Warning("ClientMacroManager::save Could not open [%s] for writing", filename.c_str());
        return false;
    }

    char buf[2048];
    std::snprintf(buf, sizeof(buf), "version: %s\n", s_macroTextVersion.c_str());
    std::fwrite(buf, 1, std::strlen(buf), file);

    for (MacroDataVector::const_iterator it = s_macros.begin(); it != s_macros.end(); ++it)
    {
        const Data &data = *it;
        std::string command = data.commandString;
        if (command.size() > cs_macroCommandLineLength)
            command = command.substr(0, cs_macroCommandLineLength);

        // a newline after a ';' disappears, any other newline becomes a ';'  (basic_string::at throws for a newline at index 0)
        std::string::size_type pos = findText(command, "\n", 0);
        while (pos != std::string::npos)
        {
            if (command.at(pos - 1) == ';')
                command.replace(pos, 1, "");
            else
                command.replace(pos, 1, ";");
            pos = findText(command, "\n", 0);
        }

        std::snprintf(buf, sizeof(buf), "%d %s %s %s %s\n", data.number, data.userDefinedName.empty() ? "." : data.userDefinedName.c_str(),
                      data.icon.empty() ? "." : data.icon.c_str(), data.color.empty() ? "." : data.color.c_str(), command.empty() ? "." : command.c_str());
        std::fwrite(buf, 1, std::strlen(buf), file);
    }
    std::fclose(file);
    return true;
}

bool ClientMacroManager::save() { return saveText(); }

bool ClientMacroManager::loadText()
{
    const std::string filename = getTextPath();
    if (filename.empty())
    {
        Warning("ClientMacroManager Unable to get player path for loading.");
        return false;
    }

    std::string content;
    bool opened = false;
    readWholeFile(filename, content, opened);
    if (!opened)
        return false;
    // the original builds the std::string from the NUL terminated view of the buffer
    const std::string::size_type nul = content.find('\0');
    const std::string sbuf = nul == std::string::npos ? content : content.substr(0, nul);

    size_t endpos = 0;
    std::string lineToken;
    int linenum = 0;
    size_t mid = 0;
    std::string tokens[4];

    // first line: "version: <number>"
    ++linenum;
    std::string tokens1[2];
    Unicode::getFirstToken(sbuf, endpos, endpos, lineToken, "\r\n");
    for (int i = 0; i < 2; ++i)
    {
        Unicode::getFirstToken(lineToken, mid, mid, tokens1[i], Unicode::ascii_whitespace);
        ++mid;
    }
    if (tokens1[1] != s_macroTextVersion)
    {
        Warning("Bad line in macro file [%s], line %d, token %d: [%s].\nline: [%s] Bad macro file version?", filename.c_str(), linenum, 1, tokens[1].c_str(),
                lineToken.c_str());
        return false;
    }

    int localLastMacroNumber = 0;
    while (Unicode::getFirstToken(sbuf, endpos, endpos, lineToken, "\r\n") && endpos != std::string::npos)
    {
        ++linenum;
        mid = 0;
        bool success = true;
        for (int j = 0; j < 4; ++j)
        {
            if (!Unicode::getFirstToken(lineToken, mid, mid, tokens[j], Unicode::ascii_whitespace) || mid == std::string::npos)
            {
                Warning("Bad line in macro file [%s], line %d, token %d: [%s].\nline: [%s]", filename.c_str(), linenum, j, tokens[j].c_str(), lineToken.c_str());
                success = false;
                break;
            }
            ++mid;
        }

        if (success)
        {
            const int number = std::atoi(tokens[0].c_str());
            localLastMacroNumber = std::max(number, localLastMacroNumber);
            const std::string name = macroName(number);
            const std::string &userDefinedName = tokens[1];
            const std::string &icon = tokens[2];
            const std::string &color = tokens[3];
            std::string commandString = lineToken.substr(mid);
            if (commandString.size() > cs_macroCommandLineLength)
                commandString = commandString.substr(0, cs_macroCommandLineLength);

            // every ';' starts a new line
            std::string::size_type pos = findText(commandString, ";", 0);
            while (pos != std::string::npos)
            {
                commandString.replace(pos, 1, ";\n");
                pos = findText(commandString, ";", pos + 1);
            }

            Data *const data = createNewMacroDataInternal(number);
            if (!data)
                Warning("Unable to set macro %d during loading: [%s] [%s]", number, name.c_str(), userDefinedName.c_str());
            else
            {
                modifyMacroData(name, userDefinedName, commandString, icon, false, false);
                data->color = color;
            }
        }
        ++endpos;
    }

    s_lastMacroNumber = localLastMacroNumber;
    Transceivers::reset.emitMessage(true);
    return true;
}

bool ClientMacroManager::loadIff_0000(Iff &iff)
{
    iff.enterForm(tag0000);
    int localLastMacroNumber = 0;
    while (iff.enterChunk(tagEntry))
    {
        const int macroNumber = iff.read_int32();
        const std::string macroUserName = iff.read_string();
        const std::string macroIcon = iff.read_string();
        const std::string macroColor = iff.read_string();
        std::string macroCommandText = iff.read_string();
        localLastMacroNumber = std::max(macroNumber, localLastMacroNumber);
        const std::string name = macroName(macroNumber);

        // remove the disallowed commands (case-insensitive); the erase length quirk of erase(pos, pos + size) is in the original
        for (std::vector<std::string>::const_iterator i = s_disallowedMacroCommands.begin(); i != s_disallowedMacroCommands.end(); ++i)
        {
            const std::string lowerText = Unicode::toLower(macroCommandText);
            const std::string lowerDisallowed = Unicode::toLower(*i);
            const std::string::size_type pos = lowerText.find(lowerDisallowed);
            if (pos != std::string::npos)
                macroCommandText.erase(pos, pos + i->size());
        }

        // over-long macros are ignored quietly
        if (macroCommandText.size() <= cs_maxMacroSize)
        {
            Data *const data = createNewMacroDataInternal(macroNumber);
            if (!data)
                Warning("Unable to set macro %d during loading: [%s] [%s]", macroNumber, name.c_str(), macroUserName.c_str());
            else
            {
                modifyMacroData(name, macroUserName, macroCommandText, macroIcon, false, false);
                data->color = macroColor;
            }
        }
        iff.exitChunk();
    }
    s_lastMacroNumber = localLastMacroNumber;
    iff.exitForm();
    return true;
}

bool ClientMacroManager::loadIff()
{
    const std::string filename = getIffPath();
    if (filename.empty())
    {
        Warning("ClientMacroManager Unable to get player path for saving");
        return false;
    }

    std::string content;
    bool opened = false;
    readWholeFile(filename, content, opened);
    if (!opened)
        return false;     // TreeFile::exists failed

    Iff probe(std::vector<uint8_t>(content.begin(), content.end()));
    if (!probe.isIff())   // Iff::isValid
    {
        Warning("Macro file %s is not valid\n", filename.c_str());
        return false;
    }

    Iff &iff = probe;
    if (iff.getCurrentName() == tagMacro)
        iff.enterForm();
    bool result = false;
    if (iff.getCurrentName() == tag0000)
        result = loadIff_0000(iff);
    iff.exitForm();
    return result;
}

// the image never calls it
bool ClientMacroManager::saveIff()
{
    const std::string filename = getIffPath();
    if (filename.empty())
    {
        Warning("ClientMacroManager Unable to get player path for saving");
        return false;
    }

    IffWriter iff;
    iff.insertForm(tagMacro);
    iff.insertForm(tag0000);
    for (MacroDataVector::const_iterator it = s_macros.begin(); it != s_macros.end(); ++it)
    {
        const Data &data = *it;
        iff.insertChunk(tagEntry);
        iff.insertChunkData(static_cast<int32_t>(data.number));
        iff.insertChunkString(data.userDefinedName.c_str());
        iff.insertChunkString(data.icon.c_str());
        iff.insertChunkString(data.color.c_str());
        iff.insertChunkString(data.commandString.c_str());
        iff.exitChunk();
    }
    iff.exitForm();
    iff.exitForm();
    Os::writeFile(filename.c_str(), iff.data().data(), static_cast<int>(iff.data().size()));
    return true;
}

// forget everything, then the text file, then the IFF file
bool ClientMacroManager::load()
{
    s_disallowedMacroCommands.clear();
    s_macros.clear();
    bool result = loadText();
    if (!result)
        result = loadIff();
    return result;
}

// the input map gets exactly the "custom" commands of the macros
void ClientMacroManager::synchronizeWithInputMap(InputMap *inputMap)
{
    if (!inputMap && s_host)
        inputMap = s_host->getGameInputMap();
    if (!inputMap)
        return;

    // obsolete commands first (a macro file may have been deleted or modified outside)
    InputMap::CommandVector customCommands;
    inputMap->getCommandsByCategory("custom", customCommands);
    std::vector<std::string> obsolete;
    for (InputMap::CommandVector::const_iterator it = customCommands.begin(); it != customCommands.end(); ++it)
        if (!findMacroData((*it)->name))
            obsolete.push_back((*it)->name);
    for (std::vector<std::string>::const_iterator it = obsolete.begin(); it != obsolete.end(); ++it)
        inputMap->removeCustomCommand(*it);

    for (MacroDataVector::const_iterator it = s_macros.begin(); it != s_macros.end(); ++it)
        inputMap->addCustomCommand(it->name, cs_clientCommandParser, it->commandString, true);
}
