// SwgCuiCommandParserUI.h -- the "/ui" command parser (the production command set) and its three sub parsers: "messagebox", "show" and "chatBubble".
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICOMMANDPARSERUI_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICOMMANDPARSERUI_H

#include "CommandParser.h"

#include <functional>
#include <string>
#include <vector>

class UIBaseObject;

class SwgCuiCommandParserUI : public CommandParser
{
public:
    struct Host
    {
        // CuiManager::getIoWin + CuiIoWin::getDeadZone / setDeadZone: the dead zone rectangle's width and height
        std::function<void(int &width, int &height)> getDeadZone;
        std::function<void(int x, int y)> setDeadZone;
        // CuiPreferences::getCameraInertia / CuiManager::setCameraInertia
        std::function<float()> getCameraInertia;
        std::function<void(float)> setCameraInertia;
        // CuiPreferences::getPointerModeMouseCameraEnabled / setPointerModeMouseCameraEnabled
        std::function<bool()> getPointerModeMouseCamera;
        std::function<void(bool)> setPointerModeMouseCamera;
        // CuiActionManager::performAction (action name, parameter string)
        std::function<bool(const std::string &action, const Unicode::String &parameter)> performAction;
        // CuiSettings::resetForPlayer
        std::function<void()> resetHudSettings;
        // CuiPreferences::getPaletteNames(true) / setPaletteName(name, true)
        std::function<std::vector<std::string>()> getPaletteNames;
        std::function<bool(const std::string &name)> setPaletteName;
        // InputScheme::getSchemeNames / resetFromType(name, true)
        std::function<std::vector<std::string>()> getInputSchemes;
        std::function<bool(const std::string &name)> resetInputScheme;
        // CuiPreferences::setReticleSelect / setRadarSelect
        std::function<void(int)> setReticleSelect;
        std::function<void(int)> setRadarSelect;
        // CuiMessageBox::createMessageBox(0, modal, 0, true)
        std::function<void(bool modal)> createMessageBox;
        // CuiChatBubbleManager: the getters and setters of the bubble duration scale / min / max, and the enabled / minimized flags
        std::function<float()> getBubblesDurationScale;
        std::function<float()> getBubblesDurationMin;
        std::function<float()> getBubblesDurationMax;
        std::function<void(float)> setBubblesDurationScale;
        std::function<void(float)> setBubblesDurationMin;
        std::function<void(float)> setBubblesDurationMax;
        std::function<void(bool)> setBubblesEnabled;
        std::function<void(bool)> setBubblesMinimized;
        // UIManager::gUIManager.GetRootPage: the root the "show" commands start at.  Null function: the UIManager singleton is used.
        std::function<UIBaseObject *()> getUiRoot;
    };
    static Host &host();
    static void resetHost();

    class MessageBoxParser : public CommandParser
    {
    public:
        MessageBoxParser();
        virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result, const CommandParser *node);
    private:
        MessageBoxParser(const MessageBoxParser &);
        MessageBoxParser &operator=(const MessageBoxParser &);
    };

    class ShowParser : public CommandParser
    {
    public:
        ShowParser();
        virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result, const CommandParser *node);
    private:
        ShowParser(const ShowParser &);
        ShowParser &operator=(const ShowParser &);
    };

    class ChatBubbleParser : public CommandParser
    {
    public:
        ChatBubbleParser();
        virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result, const CommandParser *node);
    private:
        ChatBubbleParser(const ChatBubbleParser &);
        ChatBubbleParser &operator=(const ChatBubbleParser &);
    };

    SwgCuiCommandParserUI();
    virtual ~SwgCuiCommandParserUI() {}

    virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result, const CommandParser *node);

    // the tables (9 rows) and (5 rows); both end with an empty command
    static const CmdInfo *getCommandTable();
    static const CmdInfo *getChatBubbleCommandTable();

    // one line of the object tree ("<padding> <+|o>--- <name:-30> [<type:20>]\n") and, while `showChildren`, its children indented by five more blanks
    // (`recurse` false: the children are printed without theirs; fonts only when `showFonts`)
    static void showObjectAndChildren(const UIBaseObject &object, String_t &result, const std::string &padding, bool showChildren, bool recurse, bool showFonts);

private:
    SwgCuiCommandParserUI(const SwgCuiCommandParserUI &);
    SwgCuiCommandParserUI &operator=(const SwgCuiCommandParserUI &);
};

#endif
