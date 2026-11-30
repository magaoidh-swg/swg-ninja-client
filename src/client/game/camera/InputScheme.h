// InputScheme.h -- the input schemes (named key binding sets) of the client and the ground input map that the game cameras and the character
// controller read their messages from (subset of the clientGame InputScheme class: scheme table, lookup, custom map path, fetchGroundInputMap).
//
#ifndef SWG_CLIENT_GAME_CAMERA_INPUTSCHEME_H
#define SWG_CLIENT_GAME_CAMERA_INPUTSCHEME_H

#include "NetworkId.h"
#include "Unicode.h"

#include <map>
#include <string>
#include <vector>

class Callback;
class InputMap;
class MessageQueue;

class InputScheme
{
public:
    // The data of one scheme (the map value at +0x1c of a tree node in the original: file name string and the flag word at +0x10 of the value).
    struct Data
    {
        int         sceneType;     // 0 ground, 1 space
        std::string fileName;      // "input/groundinputmap_swg.iff"
        int         flags;
    };

    // What Game::getPlayerPath delivers: the profile directory pieces and the character.
    struct PlayerPath
    {
        std::string station;       // the profile directory of the account (second argument pieces)
        std::string cluster;
        NetworkId   characterId;
        bool operator==(const PlayerPath &rhs) const { return station == rhs.station && cluster == rhs.cluster && characterId == rhs.characterId; }
    };

    // Game state the retail InputScheme reads.  All pointers may be null (then the unreconstructed neighbour is treated as absent).
    struct Hooks
    {
        bool (*getPlayerPath)(PlayerPath &path);        // false when there is no player (-> Warning "could not Game::getPlayerPath", NULL)
        int  (*getSceneType)();                         // 0 ground, 1 space, 2 (valid, no scheme data)
        void (*inputMapLoaded)(InputMap *map);          // CuiPreferences / command table registration
        void (*schemeSelected)(const Data &data);       // the Game option setters (flags -> options)
        // the hooks below are zero initialised by hooks():
        // selecting a scheme with apply == false: the yes / no box "input_scheme_confirm_reset_prose" (client table) naming the scheme (getSchemeDisplayName); its result handler is
        // InputScheme::onSchemeChangeConfirmed.  Null: the request is refused with an UNIMPLEMENTED log.
        void (*confirmSchemeChange)(const std::string &schemeName);
        // CuiPreferences::signalKeybindingsChanged, sent at the end of a successful resetFromType
        void (*keybindingsChanged)();
        // ClientMacroManager::load, which fetchGroundInputMap runs right before it builds the player's input map, so that the map gets the custom
        // commands of the macros (inputMapLoaded)
        void (*loadMacros)();
    };
    static Hooks &hooks();

    static void install();
    static bool isInstalled();
    static void remove();                                        // test support: forgets the tables, the held map and the use count

    // ---- scheme selection --------------------------------------------------------------------------------------------------------------------------------
    // the scheme names of the current scene type (std::map order); an invalid scene type logs "InputScheme invalid scene type" and delivers nothing
    static void getSchemeNames(std::vector<std::string> &names);
    // apply == false: remember the scheme and ask for the confirmation box; apply == true: base file of the held map := the scheme's file, reload
    // the scheme flags into the options, last scheme name := the scheme, post-load hook, Callback::performCallback, keybindings-changed signal, option managers saved.
    static bool resetFromType(const std::string &schemeName, bool apply);
    // the confirm box was closed; result 4 (yes) or 1 (ok) applies the remembered scheme (resetFromType)
    static void onSchemeChangeConfirmed(int boxResult);
    static const std::string &getPendingSchemeName();
    // StringId("ui", "inputscheme_" + name + "_n").localize
    static Unicode::String getSchemeDisplayName(const std::string &schemeName);
    // &lastSchemeNames[scene type]; an invalid scene type logs "InputScheme::fetchGroundInputMap invalid scene type [%d]" and answers the ground entry
    static const std::string &getCurrentLastSchemeName();
    // the Callback performed after a scheme change (null until the first fetchGroundInputMap created the map)
    static Callback *getCallback();
    static const Data *findData(const std::string &schemeName);  // null: unknown scheme or invalid scene type
    static const std::string &getDefaultSchemeName(int sceneType);   // type * 0xc
    static const std::string &getLastSchemeName(int sceneType);      // type * 0xc
    static void setLastSchemeName(int sceneType, const std::string &name);

    // the scene type selects the "_space" suffix
    static std::string getCustomPath(const PlayerPath &path, int sceneType);

    // Null when no player path is available, the scene type is invalid or a map is already held: the held path it compares with is never
    // assigned in the original, so only the default path would match (its one caller, GroundScene, releases the scene's map before it fetches).
    static InputMap *fetchGroundInputMap();
    // install on demand; --use count; at 0 the held map is deleted (InputMap deleting destructor) and the Callback released
    static void releaseGroundInputMap();
    static int getGroundInputMapUseCount();
    static InputMap *getGroundInputMap();                        // null before the first fetch

    // NOT in the original: loads the base file of a scheme straight into an InputMap that writes into `queue` (no player profile, no custom file).  SwgClient
    // uses it until the Game / player classes exist; the call logs UNIMPLEMENTED once.  Null when the scheme is unknown or the file cannot be read.
    // `reportMissingProfile` false: the caller is one of the original's own base-file-only maps (GroundScene's free, portal and placement camera maps are made
    // with the base file alone), so nothing is missing and nothing is logged.
    static InputMap *loadSchemeWithoutProfile(const std::string &schemeName, MessageQueue *queue, bool reportMissingProfile = true);

private:
    InputScheme();
};

#endif
