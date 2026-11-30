// ChatLogManager.h -- optional log of the chat text, appended to profiles/<login>/<cluster>/<player id>_chatlog.txt.
//
#ifndef SWG_CLIENT_GAME_COMMAND_CHATLOGMANAGER_H
#define SWG_CLIENT_GAME_COMMAND_CHATLOGMANAGER_H

#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"

#include <cstdint>
#include <string>

namespace CuiStringIdsChatLog
{
    const StringId &chat_log_enabled();
    const StringId &chat_log_disabled();
    const StringId &chat_log_file_size_kb();
    const StringId &chat_log_file_size_mb();
}

class ChatLogManager
{
public:
    class Host
    {
    public:
        virtual ~Host() {}
        virtual bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id) = 0;   // Game::getPlayerPath
        virtual bool isChatLoggingConfigured() = 0;                                                  // ConfigClientGame::getEnableChatLogging
        virtual uint32_t getSystemSeconds() = 0;                                                     // CuiUtils::GetSystemSeconds
        virtual Unicode::String formatDate(uint32_t seconds) = 0;                                    // CuiUtils::FormatDate
        virtual Unicode::String getPrintableText(const Unicode::String &text) = 0;                   // TextIterator(text).getPrintableText
        virtual Unicode::String localize(const StringId &id) = 0;                                    // StringId::localize
        virtual Unicode::String processTargetName(const StringId &id, const Unicode::String &targetName) = 0;   // CuiStringVariablesManager::process
        virtual Unicode::String colorSystemMessage(const Unicode::String &text) = 0;                 // ClientTextManager::colorText(text, TT_systemMessage = 0xB)
        virtual void sendPrelocalizedChat(const Unicode::String &text) = 0;                          // CuiChatRoomManager::sendPrelocalizedChat
    };

    static void setHost(Host *host);
    static bool hasHost();                       // gameStart needs the host

    static void install();
    static void remove();
    static bool isInstalled();
    static void setEnabled(bool enabled);
    static bool isEnabled();
    static void appendLine(const Unicode::String &text);
    static void gameStart();
    static void flush();
    static void showEnabledText();
    static void showDisabledText();
    static std::string getFileName();
    static size_t getCachedLineCount();                             // test support
};

#endif
