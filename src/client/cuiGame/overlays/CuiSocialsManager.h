// CuiSocialsManager.h -- receives the social (emote) messages, prints their text, shows the bubble and plays the animation; sends the player's socials.
//
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUISOCIALSMANAGER_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUISOCIALSMANAGER_H

#include "CuiOverlayHost.h"
#include "CuiSocials.h"
#include "Transceiver.h"

#include <cstdint>
#include <string>

class LocalizedStringTable;

class CuiSocialsManager
{
public:
    struct Messages
    {
        struct SocialReceived
        {
            typedef Unicode::String Payload;
        };
    };
    typedef MessageDispatch::Transceiver<const Unicode::String &, Messages::SocialReceived> SocialReceivedTransceiver;

    static void install();
    static void remove();
    static bool isInstalled();

    // prints / bubbles the text and plays the animation of a received social
    static void processMessage(const MessageQueueSocial &message);
    // sends a social from the player
    static void sendMessage(int64_t targetId, uint32_t socialType, bool animationOk = true, bool textOk = true);
    // single player processes the social itself, a network client sends the "socialInternal" command to the server
    static void sendMessage(int64_t sourceId, int64_t targetId, uint32_t socialType, bool animationOk = true, bool textOk = true);
    // the whisper social between two other players
    static void processWhisperMessage(int64_t sourceId, int64_t targetId, bool printMessage);
    static uint32_t getSocialIdForCommandName(const std::string &name);
    static void listSocials(const Unicode::String &abbrev, Unicode::String &result);
    static void testSocials(int64_t targetId, Unicode::String &result);

    static const LocalizedStringTable *getSocialsTable();
    static uint32_t getWhisperSocialId();
    static uint32_t getSocialChatType();

    static SocialReceivedTransceiver &getSocialReceivedTransceiver();    // the process-wide transceiver
};

#endif
