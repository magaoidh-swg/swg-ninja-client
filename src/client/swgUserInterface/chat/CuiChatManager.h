// CuiChatManager.h -- chat window settings (style, font size, key click, time stamps) and the helpers that name chat avatars and turn chat room
// events into prose.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATMANAGER_H

#include "Unicode.h"

#include <string>

struct ChatAvatarId;
class Callback;
class StringId;

class CuiChatManager
{
public:
    enum ChatStyle
    {
        CS_Brief = 0,
        CS_Diku = 1,
        CS_Prose = 2
    };

    static void install();
    static void remove();
    static bool isInstalled();

    static int getChatStyle();
    static void setChatStyle(ChatStyle cs);

    static bool getChatBoxKeyClick();
    static void setChatBoxKeyClick(bool b);
    static bool getChatBoxTimestamp();
    static void setChatBoxTimestamp(bool b);

    static int getChatWindowFontSizeDefaultIndex();
    static int getChatWindowFontSizeDefaultSize();                           // inline in the callers
    static void setChatWindowFontSizeDefaultIndex(int index);

    static bool isChatBrief();
    static bool isChatDiku();
    static bool isChatProse();
    static bool isChatBriefDefault();
    static bool isChatDikuDefault();
    static bool isChatProseDefault();
    static void setChatBrief(bool b);
    static void setChatDiku(bool b);
    static void setChatProse(bool b);

    static void getShortName(const ChatAvatarId &avatarId, Unicode::String &str);
    static Unicode::String getShortName(const ChatAvatarId &avatarId);

    static ChatAvatarId getSelfAvatarId();
    static bool constructChatAvatarId(const std::string &name, ChatAvatarId &avatarId);

    static Unicode::String prosify(const ChatAvatarId &actor, const ChatAvatarId &target, const ChatAvatarId &other, const StringId &stringId);
    static Unicode::String prosify(const ChatAvatarId &actor, const ChatAvatarId &target, const StringId &stringId);
    static Unicode::String prosify(const ChatAvatarId &actor, const StringId &stringId);
    static Unicode::String prosify(const ChatAvatarId &actor, const Unicode::String &otherText, const StringId &stringId);

    static Callback &getChatFontSizeCallback();
    static Callback &getChatBoxKeyClickCallback();

    // the avatar-id string form of the original's ChatAvatarId(std::string) constructor: "[game.][cluster.]name", empty parts when absent
    static ChatAvatarId parseAvatarId(const std::string &fullName);
    static ChatAvatarId emptyAvatarId();                                     // ChatAvatarId: three empty strings
};

#endif
