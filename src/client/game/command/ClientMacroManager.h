// ClientMacroManager.h -- the player's custom macros (a command string plus a name, an icon and a colour), stored per login id.
//
#ifndef SWG_CLIENT_GAME_COMMAND_CLIENTMACROMANAGER_H
#define SWG_CLIENT_GAME_COMMAND_CLIENTMACROMANAGER_H

#include "NetworkId.h"
#include "Unicode.h"

#include <string>
#include <vector>

class Iff;
class InputMap;

class ClientMacroManager
{
public:
    struct Messages
    {
        struct Changed  { typedef bool Payload; };
        struct Reset    { typedef bool Payload; };
        struct Added    { typedef std::string Payload; };
        struct Removed  { typedef std::string Payload; };
        struct Modified { typedef std::string Payload; };
    };

    struct Data
    {
        Data() : number(0), name(), userDefinedName(), commandString(), icon(), color() {}
        int number;                         // +0x00
        std::string name;                   // +0x04  "custom_macro_%04d"
        std::string userDefinedName;        // +0x10
        std::string commandString;          // +0x1C
        std::string icon;                   // +0x28
        std::string color;                  // +0x34
    };

    typedef std::vector<Data> MacroDataVector;

    class Host
    {
    public:
        virtual ~Host() {}
        virtual bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id) = 0;   // Game::getPlayerPath
        virtual InputMap *getGameInputMap() = 0;                                                     // Game::getGameInputMap
        virtual bool executeCommandByString(const std::string &commands, bool echo) = 0;           // CuiMessageQueueManager::executeCommandByString
    };

    static void setHost(Host *host);

    static const MacroDataVector &getMacroDataVector();
    static const Data *findMacroData(const std::string &name);
    static const Data *createNewMacroData(const std::string &userDefinedName, const std::string &commandString, const std::string &icon, bool notify = true);
    static bool modifyMacroData(const std::string &name, const std::string &userDefinedName, const std::string &commandString, const std::string &icon,
                                bool notify = true, bool pushToInputMap = true);
    static bool eraseMacro(const std::string &name, bool notify = true);
    static bool save();                                                                              // saveText
    static bool load();
    static bool executeMacroByUserDefinedName(const std::string &userDefinedName, bool insertPause = true);
    static const std::string &getForcePauseCommand();
    static void synchronizeWithInputMap(InputMap *inputMap);
    static std::vector<std::string> &getDisallowedCommands();

    // IFF flavour of the file (saveIff has no caller in the image; loadIff is the fallback of load())
    static bool saveIff();
    static bool loadIff();

    // test support
    static void resetForTest();

private:
    static Data *findMacroDataInternal(const std::string &name);
    static Data *findMacroDataByUserDefinedNameInternal(const std::string &userDefinedName);
    static Data *createNewMacroDataInternal(int number);
    static bool saveText();
    static bool loadIff_0000(Iff &iff);
    static bool loadText();
    static std::string getTextPath();
    static std::string getIffPath();
};

#endif
