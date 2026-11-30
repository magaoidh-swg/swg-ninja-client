// CuiConversationManager.h -- the NPC conversation state: the target, the player's response list, the last NPC message, and the messages / commands that drive it.
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUICONVERSATIONMANAGER_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUICONVERSATIONMANAGER_H

#include "NetworkId.h"
#include "Unicode.h"

#include <string>
#include <vector>

class CachedNetworkId;

class CuiConversationManager
{
public:
    struct Messages
    {
        static const char *const RESPONSES_CHANGED;     // "CuiConversationManager::RESPONSES_CHANGED", an Emitter message
        static const char *const TARGET_CHANGED;        // "CuiConversationManager::TARGET_CHANGED"

        struct ConsoleOutput { typedef Unicode::String Payload; };
        struct ResponsesChanged { typedef bool Payload; };
        struct TargetChanged { typedef bool Payload; };
        struct ConversationEnded { typedef bool Payload; };
    };

    typedef std::vector<Unicode::String> StringVector;

    static const char *const cs_actionNames[6];          // CuiActions::conversationResponse0 .. 5

    static void install();
    static void remove();
    static bool isInstalled();

    static bool performAction(const std::string &id);
    static bool respond(const NetworkId &id, int responseNum);
    static void getResponses(StringVector &result);
    static const StringVector &getResponses();
    static void setResponses(const StringVector &responses);
    static void issueMessage(const Unicode::String &msg);
    static const CachedNetworkId &getTarget();
    static void setTarget(const NetworkId &id, unsigned appearanceOverrideSharedTemplateCrc);
    static unsigned getAppearanceOverrideTemplateCrc();
    static void onServerStopConversing(const NetworkId &id);
    static void start(const NetworkId &id);
    static bool stop();
    static const Unicode::String &getLastMessage();

    static void resetForTest();
};

#endif
