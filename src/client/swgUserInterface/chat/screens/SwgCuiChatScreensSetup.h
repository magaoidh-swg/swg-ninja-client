// SwgCuiChatScreensSetup.h -- the wiring of the chat room screens and parsers:
//   installMediators  the CuiMediatorFactory registration of this package's mediator, in the order of SwgCuiMediatorFactorySetup::install:
//                           "WS_ChatRooms"  "/pda.ChatRooms"  duplicateOnly = true  SwgCuiChatRooms
//                         (the Create / Who / Ban / Invite dialogs and the tab editor are not factory screens: they are created with createInto into the workspace page.)
//                         It also binds the hooks below (installBindings, installParserHooks).  Idempotent.
//   installParserHooks  SwgCuiCommandParserDefault::host.createSubParsers answers the "chatRoom" and "ui" parsers (the original's default
//                         command parser constructor adds the chat room parser, the SwgCuiChatWindow constructor adds the ui parser right after it).
//                         Defined in SwgCuiChatScreensParserHook.cpp (library swg_client_cui_chat_screens_parser_hook, linked by the bindings library).  installMediators
//                         calls it; it also binds the parser host's gameOptionChanged (Game) to
//                         SwgCuiOptExternals::invokeOptionsChangedCallback.  Idempotent.
//   installBindings       the real services of the hosts: SwgCuiCommandParserUI::Host (CuiManager / CuiIoWin, CuiPreferences, CuiSettings, InputScheme, CuiMessageBox,
//                         CuiChatBubbleManager), CuiConsoleHelper::Host (system message, UI sounds), SwgCuiChatRoomsHost::performAction (CuiManagersHost)
// The tree widget of SwgCuiChatRooms (UITreeView) has no reconstruction: SwgCuiChatRoomsHost keeps logging UNIMPLEMENTED for it.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATSCREENSSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATSCREENSSETUP_H

namespace SwgCuiChatScreensSetup
{
    void installMediators();
    void installParserHooks();
    void installBindings();

    // test support: forgets that the parser hook was chained (the caller resets SwgCuiCommandParserDefault::resetHost()) and unbinds the chat room host;
    // resetParserHookForTests lives with installParserHooks
    void resetForTests();
    void resetParserHookForTests();
}

#endif
