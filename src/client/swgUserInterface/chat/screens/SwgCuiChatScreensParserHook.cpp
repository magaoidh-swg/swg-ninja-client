// SwgCuiChatScreensParserHook.cpp -- SwgCuiChatScreensSetup::installParserHooks (see SwgCuiChatScreensSetup.h).
//
// Kept in its own library (swg_client_cui_chat_screens_parser_hook) so that the unit tests of the screens can link the bindings without the default parser.  the
// AbstractFile clash that used to keep SwgCuiCommandParserDefault (it opens its alias files through StdioFile) out of SwgClient is gone (one AbstractFile, sharedFile's), so the
// bindings library links this one and SwgCuiChatScreensSetup::installMediators calls installParserHooks.  The same install binds the host function of the default parser that
// is Game::gameOptionChanged to SwgCuiOptExternals::invokeOptionsChangedCallback, which calls the callback the options window registered with.
#include "SwgCuiChatScreensSetup.h"

#include "SwgCuiCommandParserChatRoom.h"
#include "SwgCuiCommandParserDefault.h"
#include "SwgCuiCommandParserUI.h"
#include "SwgCuiOptExternals.h"

#include <functional>
#include <vector>

namespace
{
    bool s_parserHookInstalled = false;
}

void SwgCuiChatScreensSetup::installParserHooks()
{
    if (s_parserHookInstalled)
        return;
    s_parserHookInstalled = true;
    SwgCuiCommandParserDefault::Host &parserHost = SwgCuiCommandParserDefault::host();
    if (!parserHost.gameOptionChanged)
        parserHost.gameOptionChanged = []() { SwgCuiOptExternals::invokeOptionsChangedCallback(); };      // Game::gameOptionChanged
    std::function<std::vector<CommandParser *>()> &hook = SwgCuiCommandParserDefault::host().createSubParsers;
    const std::function<std::vector<CommandParser *>()> previous = hook;
    hook = [previous]()
    {
        std::vector<CommandParser *> parsers = previous ? previous() : std::vector<CommandParser *>();
        parsers.push_back(new SwgCuiCommandParserChatRoom);                                  // added by the default parser constructor
        parsers.push_back(new SwgCuiCommandParserUI);                                        // added by the SwgCuiChatWindow constructor
        return parsers;
    };
}

void SwgCuiChatScreensSetup::resetParserHookForTests()
{
    s_parserHookInstalled = false;
}
