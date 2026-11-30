// SwgCuiChatWindowBindings.h -- the production wiring of the chat window: the message callbacks of the SwgCuiChatWindow constructor
// whose transceivers live outside the window's library, and the window's other seams.
//
// install() binds SwgCuiChatWindowMediator::Hooks:
//   connectWindowCallbacks   one receiver object per window holding the window's MessageDispatch::Callback connections ("listen for any" of the transceiver types the
//                            constructor names, RTTI of the OwnedTransceivers)
//                              CuiChatRoomManager  CreateFailed, Created, Destroyed, DestroyFailed, JoinFailed, MessageReceived
//                                                  OtherEntered, OtherLeft, SelfEntered, SelfLeft, StatusMessage
//                                                  ModeratorAdded, ModeratorRemoved, Planet / Group / Guild / NamedRoomIdChanged
//                              CuiInstantMessageManager  MessageFailed, MessageReceived
//                              CuiPersistentMessageManager  HeaderReceived
//                              SwgCuiChatWindow::TabEditor  ChangeCompleted
//                              MatchMakingManager  MatchFoundResultString, QuickMatchFoundResultString
//                              PlayerCreatureController CharacterMatchRetrieved (the tag here: SwgCuiCommunityMessages::CharacterMatchRetrieved)
//                              CommunityManager  ShowFriendListMessage, ShowIgnoreListMessage, FriendOnlineStatusChanged
//                            Not here: the combat spam / system messages (GroundHudBindings), the socials (cuiGame/hosts SocialChatBinding), the console
//                            output (the window's own library), Game::Messages::ChatStartInput / DebugPrintUi and PlayerObject::Messages::WhoStatusMessage (their tags
//                            are the chat library's, SwgCuiChatMessages.h, and the windows connect them themselves).  The sender of the last one is PlayerObject's match
//                            making callback: install() binds PlayerObject::hooks().whoStatusMessage to SwgCuiChatMessages::emitWhoStatusMessage.
//   findChatRoomId / getPlanetRoomId / getGroupRoomId / getGuildRoomId  CuiChatRoomManager
//   setChatRoomParserRoom  SwgCuiCommandParserChatRoom::setCurrentChatRoom
//   openTabEditor  the window's TabEditor part (find / createInto / addMediator, activate, focus, setTab)
//   readDragInfo  CuiDragInfo
//   performAction  CuiActionManager::performAction (SwgCuiChatRoomsHost)
//   createAuxParser  CuiCommandTableParser (and CuiCommandTableParser::Host: Game::getPlayer / getPlayerObject, ConfigClientGame)
// SwgCuiChatScreensSetup::installBindings calls install().  Idempotent; remove() restores what install() replaced (tests).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATWINDOWBINDINGS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATWINDOWBINDINGS_H

namespace SwgCuiChatWindowBindings
{
    void install();
    void remove();
    bool isInstalled();
}

#endif
