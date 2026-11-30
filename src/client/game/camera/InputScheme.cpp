// InputScheme.cpp -- see InputScheme.h for the list of what is not reconstructed.
#include "InputScheme.h"
#include "CameraExternals.h"

#include "Callback.h"
#include "Fatal.h"
#include "InputMap.h"
#include "LocalMachineOptionManager.h"
#include "MessageQueue.h"
#include "StringId.h"

#include <cstdio>

namespace
{
    bool s_installed = false;
    std::map<std::string, InputScheme::Data> s_groundSchemes;
    std::map<std::string, InputScheme::Data> s_spaceSchemes;
    std::string s_defaultSchemeNames[3] = { "swg", "space", "" };
    std::string s_lastSchemeNames[3] = { "", "space", "" };
    InputMap   *s_groundInputMap = nullptr;
    int         s_useCount = 0;
    InputScheme::PlayerPath s_heldPlayerPath;
    Callback   *s_callback = nullptr;
    std::string s_pendingSchemeName;                            // resetFromType with apply == false

    InputScheme::Hooks &storage()
    {
        static InputScheme::Hooks h = {};
        return h;
    }

    void addScheme(std::map<std::string, InputScheme::Data> &table, const char *name, int sceneType, const char *file, int flags)
    {
        InputScheme::Data data;
        data.sceneType = sceneType;
        data.fileName = file;
        data.flags = flags;
        table[name] = data;
    }
}

InputScheme::Hooks &InputScheme::hooks() { return storage(); }

bool InputScheme::isInstalled() { return s_installed; }

// The tables are filled in this order; mmo2 and swg2 go through a second insertion routine in the original, which does not
// change the contents.  The two "last scheme" options are registered with the CurrentUserOptionManager.
void InputScheme::install()
{
    if (s_installed)
        return;
    addScheme(s_groundSchemes, "swg", 0, "input/groundinputmap_swg.iff", 0);
    addScheme(s_groundSchemes, "iso", 0, "input/groundinputmap_iso.iff", 2);
    addScheme(s_groundSchemes, "mmo", 0, "input/groundinputmap_mmorpg.iff", 0xf);
    addScheme(s_groundSchemes, "fps", 0, "input/groundinputmap_fps.iff", 5);
    addScheme(s_groundSchemes, "ja101", 0, "input/groundinputmap_ja101.iff", 0);
    addScheme(s_groundSchemes, "mmo2", 0, "input/groundinputmap_mmorpg2.iff", 0x1f);
    addScheme(s_groundSchemes, "swg2", 0, "input/groundinputmap_swg2.iff", 0x36);
    addScheme(s_spaceSchemes, "space", 1, "input/spaceinputmap_default.iff", 1);
    addScheme(s_spaceSchemes, "spaceja101", 1, "input/spaceinputmap_ja101.iff", 1);
    s_installed = true;
    if (CurrentUserOptionManager::isInstalled())
    {
        CurrentUserOptionManager::registerOption(s_lastSchemeNames[0], "ClientGame", "lastInputSchemeType");
        CurrentUserOptionManager::registerOption(s_lastSchemeNames[1], "ClientGame", "lastInputSchemeTypeSpace");
    }
    else
        CameraExternals::unimplemented("InputScheme::install: CurrentUserOptionManager is not installed, the last scheme names are not persisted");
}

void InputScheme::remove()
{
    s_groundSchemes.clear();
    s_spaceSchemes.clear();
    s_installed = false;
    delete s_groundInputMap;
    s_groundInputMap = nullptr;
    s_useCount = 0;
    if (s_callback)
        s_callback->release();
    s_callback = nullptr;
    s_pendingSchemeName.clear();
    s_heldPlayerPath = PlayerPath();
    s_lastSchemeNames[0] = "";
    s_lastSchemeNames[1] = "space";
    s_lastSchemeNames[2] = "";
}

const InputScheme::Data *InputScheme::findData(const std::string &schemeName)
{
    if (!s_installed)
        install();
    const int sceneType = hooks().getSceneType ? hooks().getSceneType() : 0;
    if (sceneType < 0 || sceneType > 2)
    {
        Warning("InputScheme findData() invalid scene type [%d]", sceneType);
        return nullptr;
    }
    if (!hooks().getSceneType)
        CameraExternals::unimplemented("InputScheme: Game scene type is not wired, scene type 0 (ground) is assumed");
    const std::map<std::string, Data> &table = sceneType == 1 ? s_spaceSchemes : s_groundSchemes;
    if (sceneType == 2)
        return nullptr;
    std::map<std::string, Data>::const_iterator i = table.find(schemeName);
    return i == table.end() ? nullptr : &i->second;
}

const std::string &InputScheme::getDefaultSchemeName(int sceneType) { return s_defaultSchemeNames[sceneType]; }
const std::string &InputScheme::getLastSchemeName(int sceneType) { return s_lastSchemeNames[sceneType]; }
void InputScheme::setLastSchemeName(int sceneType, const std::string &name) { s_lastSchemeNames[sceneType] = name; }

// "profiles/" + station + "/" + cluster + "/" + character id + ("_space" for the space scene) + ".inp"
std::string InputScheme::getCustomPath(const PlayerPath &path, int sceneType)
{
    std::string result = "profiles/";
    result += path.station;
    result += "/";
    result += path.cluster;
    result += "/";
    result += path.characterId.getValueString();
    if (sceneType == 1)
        result += "_space";
    else if (sceneType < 0 || sceneType > 2)
        Warning("InputScheme findData() invalid scene type [%d]", sceneType);                    // the string findData uses too
    result += ".inp";
    return result;
}

InputMap *InputScheme::fetchGroundInputMap()
{
    if (!s_installed)
        install();

    PlayerPath path;
    if (!hooks().getPlayerPath || !hooks().getPlayerPath(path))
    {
        if (!hooks().getPlayerPath)
            CameraExternals::unimplemented("InputScheme::fetchGroundInputMap: Game::getPlayerPath is not wired, no player profile exists");
        Warning("InputScheme::fetchGroundInputMap could not Game::getPlayerPath");
        return nullptr;
    }

    if (!s_groundInputMap)
    {
        const int sceneType = hooks().getSceneType ? hooks().getSceneType() : 0;
        if (sceneType < 0 || sceneType > 2)
        {
            Warning("InputScheme::fetchGroundInputMap() invalid scene type [%d]", sceneType);
            return nullptr;
        }
        std::string &last = s_lastSchemeNames[sceneType];
        const Data *data = findData(last);
        bool useDefault = false;
        if (!data)
        {
            data = findData(s_defaultSchemeNames[sceneType]);
            last = s_defaultSchemeNames[sceneType];
            useDefault = true;
        }
        if (!data)
        {
            Warning("InputScheme::fetchGroundInputMap: no input scheme data");
            return nullptr;
        }
        if (hooks().inputMapLoaded == nullptr)
            CameraExternals::unimplemented("InputScheme::fetchGroundInputMap: the InputMap post-load hook is not wired");
        if (hooks().loadMacros)
            hooks().loadMacros();
        const std::string custom = getCustomPath(path, sceneType);
        s_groundInputMap = new InputMap(data->fileName.c_str(), custom.c_str(), nullptr);
        // the held path is NOT assigned here: its only references are its construction, its atexit destructor and the comparison below
        // so it stays the default path and a fetch while the map is held (use count > 0) answers null for every real player
        if (hooks().inputMapLoaded)
            hooks().inputMapLoaded(s_groundInputMap);                                                // before the Callback
        if (Callback::isInstalled())
        {
            s_callback = new Callback;
            s_callback->fetch();
        }
        else
            CameraExternals::unimplemented("InputScheme::fetchGroundInputMap: Callback::install has not run, the scheme change Callback is not created");
        if (useDefault)
            resetFromType(last, true);                                                            // base file reloaded, flags, options saved
    }
    else if (!(path == s_heldPlayerPath))
        return nullptr;

    if (s_groundInputMap)
        ++s_useCount;
    return s_groundInputMap;
}

void InputScheme::releaseGroundInputMap()
{
    if (!s_installed)
        install();
    --s_useCount;
    if (s_useCount == 0)
    {
        delete s_groundInputMap;                                // InputMap::~InputMap deleting
        s_groundInputMap = nullptr;
        if (s_callback)
            s_callback->release();
        s_callback = nullptr;
    }
}

int InputScheme::getGroundInputMapUseCount() { return s_useCount; }
InputMap *InputScheme::getGroundInputMap() { return s_groundInputMap; }

InputMap *InputScheme::loadSchemeWithoutProfile(const std::string &schemeName, MessageQueue *queue, bool reportMissingProfile)
{
    if (!s_installed)
        install();
    if (reportMissingProfile)
        CameraExternals::unimplemented("InputScheme: no player profile (Game::getPlayerPath): the base scheme file is loaded without a custom .inp file");
    const std::map<std::string, Data>::const_iterator i = s_groundSchemes.find(schemeName);
    if (i == s_groundSchemes.end())
        return nullptr;
    return new InputMap(i->second.fileName.c_str(), nullptr, queue);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
// scheme selection

Callback *InputScheme::getCallback() { return s_callback; }

void InputScheme::getSchemeNames(std::vector<std::string> &names)
{
    if (!s_installed)
        install();
    const int sceneType = hooks().getSceneType ? hooks().getSceneType() : 0;     // Game::isSpaceInterface
    if (sceneType < 0 || sceneType > 2)
    {
        Warning("InputScheme invalid scene type [%d]", sceneType);
        return;
    }
    if (sceneType == 2)
        return;                                                  // the original indexes the (empty) third table
    const std::map<std::string, Data> &table = sceneType == 1 ? s_spaceSchemes : s_groundSchemes;
    names.reserve(names.size() + table.size());
    for (std::map<std::string, Data>::const_iterator i = table.begin(); i != table.end(); ++i)
        names.push_back(i->first);
}

const std::string &InputScheme::getPendingSchemeName() { return s_pendingSchemeName; }

void InputScheme::onSchemeChangeConfirmed(int boxResult)
{
    if (boxResult == 4 || boxResult == 1)
    {
        const std::string name = s_pendingSchemeName;             // resetFromType may assign from itself
        resetFromType(name, true);
    }
}

bool InputScheme::resetFromType(const std::string &schemeName, bool apply)
{
    if (!s_installed)
        install();
    if (!s_groundInputMap)
    {
        Warning("resetFromType with no input map");
        return false;
    }
    const Data *const data = findData(schemeName);
    if (!data)
    {
        Warning("resetFromType [%s] invalid", schemeName.c_str());
        return false;
    }

    if (!apply)
    {
        if (&schemeName != &s_pendingSchemeName)
            s_pendingSchemeName = schemeName;
        if (hooks().confirmSchemeChange)
            hooks().confirmSchemeChange(schemeName);
        else
            CameraExternals::unimplemented("InputScheme::resetFromType: no confirmation box hook (CuiMessageBox), the scheme is not applied");
        return hooks().confirmSchemeChange != nullptr;
    }

    const int sceneType = hooks().getSceneType ? hooks().getSceneType() : 0;
    if (sceneType < 0 || sceneType > 2)
    {
        Warning("InputScheme invalid scene type [%d]", sceneType);
        return false;
    }
    s_groundInputMap->setBaseFileName(data->fileName.c_str());
    if (!s_groundInputMap->reload(true))
    {
        Warning("Unable to reload inputmap");
        return false;
    }
    if (hooks().schemeSelected)
        hooks().schemeSelected(*data);          // CuiPreferences setUseSwgMouseMap (flags bit 5), setUseModelessInterface (bit 4), setModalChat (bit 0 and not bit 4),
                                                // setMouseModeDefault (bit 1), setTurnStrafesDuringMouseModeToggle (bit 3) (bit 2)
    else
        CameraExternals::unimplemented("InputScheme::resetFromType: the Game option setters (CuiPreferences) are not wired");
    if (&schemeName != &s_lastSchemeNames[sceneType])
        s_lastSchemeNames[sceneType] = schemeName;
    if (hooks().inputMapLoaded)
        hooks().inputMapLoaded(s_groundInputMap);                                  // ClientMacroManager::synchronizeWithInputMap
    if (s_callback)
        s_callback->performCallback();
    if (hooks().keybindingsChanged)
        hooks().keybindingsChanged();                                              // CuiPreferences::signalKeybindingsChanged
    if (LocalMachineOptionManager::isInstalled())
        LocalMachineOptionManager::save();
    if (CurrentUserOptionManager::isInstalled())
        CurrentUserOptionManager::save();
    return true;
}

Unicode::String InputScheme::getSchemeDisplayName(const std::string &schemeName)
{
    const StringId id("ui", std::string("inputscheme_") + schemeName + "_n");      // "ui", "inputscheme_", "_n"
    return id.localize();
}

const std::string &InputScheme::getCurrentLastSchemeName()
{
    const int sceneType = hooks().getSceneType ? hooks().getSceneType() : 0;
    if (sceneType >= 0 && sceneType < 3)
        return s_lastSchemeNames[sceneType];
    Warning("InputScheme::fetchGroundInputMap() invalid scene type [%d]", sceneType);
    return s_lastSchemeNames[0];
}
