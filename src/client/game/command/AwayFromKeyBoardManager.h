// AwayFromKeyBoardManager.h -- automatic "away from keyboard" status after a period without input.
//
#ifndef SWG_CLIENT_GAME_COMMAND_AWAYFROMKEYBOARDMANAGER_H
#define SWG_CLIENT_GAME_COMMAND_AWAYFROMKEYBOARDMANAGER_H

#include "StringId.h"
#include "Unicode.h"

#include <cstdint>

namespace CuiStringIdsAwayFromKeyBoard
{
    const StringId &away_from_keyboard_default_message();
    const StringId &away_from_keyboard_automatic_on();
    const StringId &away_from_keyboard_automatic_off();
    const StringId &away_from_keyboard_automatic_response_prefix();
}

class AwayFromKeyBoardManager
{
public:
    class Host
    {
    public:
        virtual ~Host() {}
        virtual uint32_t getSystemSeconds() = 0;                        // CuiUtils::GetSystemSeconds
        virtual bool hasPlayerObject() = 0;                             // Game::getConstPlayerObject != 0
        virtual bool isPlayerAwayFromKeyBoard() = 0;                    // PlayerObject::isAwayFromKeyBoard
        virtual void togglePlayerAwayFromKeyBoard() = 0;                // PlayerObject::toggleAwayFromKeyBoard
        virtual Unicode::String localize(const StringId &id) = 0;       // StringId::localize
        virtual void sendSystemMessage(const Unicode::String &text) = 0;   // CuiSystemMessageManager::sendFakeSystemMessage
    };

    static void setHost(Host *host);

    static void install();
    static void remove();
    static bool isInstalled();
    static void alter(float deltaTime);
    static void touch();
    static void toggleAwayFromKeyBoard();
    static bool isAwayFromKeyBoard();

    static void setAutomaticAwayFromKeyBoardMinutes(int minutes);
    static int getAutomaticAwayFromKeyBoardMinutes();
    static int getAutomaticAwayFromKeyBoardMinutesDefault();
    static int getAutomaticAwayFromKeyBoardMinutesMin();
    static int getAutomaticAwayFromKeyBoardMinutesMax();
    static void setAutomaticResponseMessage(const Unicode::String &message);
    static const Unicode::String &getAutomaticResponseMessage();
    static Unicode::String getAutomaticResponseMessagePrefix();
    static Unicode::String getAutomaticResponseMessageDefault();
    static bool isAutoAwayFromKeyBoardEnabled();
    static bool isAutoAwayFromKeyBoardEnabledDefault();
    static void setAutoAwayFromKeyBoardEnabled(bool enabled);
    static void resetAwayFromKeyBoard();

    static void resetForTest();                                         // test support: the process state of the image at startup
};

#endif
