// ConfigClientUserInterfaceChat.cpp -- see ConfigClientUserInterfaceChat.h.
#include "ConfigClientUserInterfaceChat.h"

#include "ConfigFile.h"
#include "UnicodeUtils.h"

#include <cstdlib>
#include <string>

namespace
{
    int s_chatWindowFontSizeDefaultIndex = 0;
    ConfigClientUserInterfaceChat::IntVector s_chatWindowFontSizes;
    bool s_chatTimestampEnabled = false;
    bool s_chatBoxKeyClick = true;
    int s_chatTabMaxTextLines = 1000;
    int s_chatTabMaxOutputTextLines = 500;
    int s_chatTabOutputAverageCharactersPerLine = 0x50;

    const char *const section = "ClientUserInterface";
    const char *const defaultFontSizes = "12, 13, 14, 16, 18, 20, 22, 24";

    void parseFontSizes(const std::string &text)
    {
        s_chatWindowFontSizes.clear();
        size_t pos = 0;
        std::string token;
        // thunk (Unicode::getFirstToken, narrow) with the separators ", "
        while (pos != std::string::npos && Unicode::getFirstToken(text, pos, pos, token, ", "))
        {
            s_chatWindowFontSizes.push_back(std::atoi(token.c_str()));     // atoi
            if (pos == std::string::npos)
                break;
            ++pos;
        }
    }
}

void ConfigClientUserInterfaceChat::install(const ConfigFile &config)
{
    parseFontSizes(config.getKeyString(section, "tmpChatFontSizes", 0, defaultFontSizes));
    s_chatWindowFontSizeDefaultIndex = config.getKeyInt(section, "chatWindowFontSizeDefaultIndex", 0, 0);
    s_chatTimestampEnabled = config.getKeyBool(section, "chatTimestampEnabled", 0, false);
    s_chatBoxKeyClick = config.getKeyBool(section, "chatBoxKeyClick", 0, true);
    s_chatTabMaxTextLines = config.getKeyInt("ClientGame", "chatTabMaxTextLines", 0, 1000);
    s_chatTabMaxOutputTextLines = config.getKeyInt("ClientGame", "chatTabMaxOutputTextLines", 0, 500);
    s_chatTabOutputAverageCharactersPerLine = config.getKeyInt("ClientGame", "chatTabOutputAverageCharactersPerLine", 0, 0x50);
}

void ConfigClientUserInterfaceChat::installDefaults()
{
    parseFontSizes(defaultFontSizes);
    s_chatWindowFontSizeDefaultIndex = 0;
    s_chatTimestampEnabled = false;
    s_chatBoxKeyClick = true;
    s_chatTabMaxTextLines = 1000;
    s_chatTabMaxOutputTextLines = 500;
    s_chatTabOutputAverageCharactersPerLine = 0x50;
}

int ConfigClientUserInterfaceChat::getChatWindowFontSizeDefaultIndex() { return s_chatWindowFontSizeDefaultIndex; }
int ConfigClientUserInterfaceChat::getChatWindowFontSizesCount() { return static_cast<int>(s_chatWindowFontSizes.size()); }
const ConfigClientUserInterfaceChat::IntVector &ConfigClientUserInterfaceChat::getChatWindowFontSizes() { return s_chatWindowFontSizes; }
bool ConfigClientUserInterfaceChat::getChatTimestampEnabled() { return s_chatTimestampEnabled; }
bool ConfigClientUserInterfaceChat::getChatBoxKeyClick() { return s_chatBoxKeyClick; }
int ConfigClientUserInterfaceChat::getChatTabMaxTextLines() { return s_chatTabMaxTextLines; }
int ConfigClientUserInterfaceChat::getChatTabMaxOutputTextLines() { return s_chatTabMaxOutputTextLines; }
int ConfigClientUserInterfaceChat::getChatTabOutputAverageCharactersPerLine() { return s_chatTabOutputAverageCharactersPerLine; }
