// ConfigClientUserInterfaceChat.h -- the chat keys of ConfigClientUserInterface (the [ClientUserInterface] section of swgemu.cfg).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_CONFIGCLIENTUSERINTERFACECHAT_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_CONFIGCLIENTUSERINTERFACECHAT_H

#include <vector>

class ConfigFile;

class ConfigClientUserInterfaceChat
{
public:
    typedef std::vector<int> IntVector;

    static void install(const ConfigFile &config);             // the chat part
    static void installDefaults();                              // the defaults without a ConfigFile (tests)

    static int getChatWindowFontSizeDefaultIndex();
    static int getChatWindowFontSizesCount();
    static const IntVector &getChatWindowFontSizes();
    static bool getChatTimestampEnabled();
    static bool getChatBoxKeyClick();

    // the three chat tab keys of ConfigClientGame ([ClientGame], install; ConfigClientGame itself belongs to another library)
    static int getChatTabMaxTextLines();                        // chatTabMaxTextLines (1000)
    static int getChatTabMaxOutputTextLines();                  // chatTabMaxOutputTextLines (500)
    static int getChatTabOutputAverageCharactersPerLine();      // chatTabOutputAverageCharactersPerLine (0x50)
};

#endif
