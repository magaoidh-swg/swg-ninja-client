// AwayFromKeyBoardManager.cpp -- see AwayFromKeyBoardManager.h.
#include "AwayFromKeyBoardManager.h"

#include "ExitChain.h"
#include "LocalMachineOptionManager.h"

#include <string>

namespace
{
    bool s_installed = false;
    uint32_t s_touchTime = 0;
    bool s_autoAwayFromKeyBoard = false;
    bool s_resetAwayFromKeyBoard = false;
    int s_automaticAwayFromKeyBoardMinutes = 10;
    bool s_autoAwayFromKeyBoardEnabled = true;
    // The option manager binds std::u16string variables; Unicode::String is std::u16string.  The message is kept in the bound
    // variable and mirrored into a Unicode::String when it is read.
    std::u16string s_automaticResponseMessage;
    std::u16string s_defaultAFKMessage;
    Unicode::String s_messageView;
    AwayFromKeyBoardManager::Host *s_host = nullptr;

    Unicode::String toUnicode(const std::u16string &s) { return Unicode::String(s.begin(), s.end()); }
    std::u16string fromUnicode(const Unicode::String &s) { return std::u16string(s.begin(), s.end()); }
}

#define SWG_UI_AFK_STRING_ID(name)                                                                                           \
    const StringId &CuiStringIdsAwayFromKeyBoard::name()                                                                     \
    {                                                                                                                        \
        static const StringId id("ui_afk", #name);                                                                           \
        return id;                                                                                                           \
    }
SWG_UI_AFK_STRING_ID(away_from_keyboard_default_message)
SWG_UI_AFK_STRING_ID(away_from_keyboard_automatic_on)
SWG_UI_AFK_STRING_ID(away_from_keyboard_automatic_off)
SWG_UI_AFK_STRING_ID(away_from_keyboard_automatic_response_prefix)
#undef SWG_UI_AFK_STRING_ID

void AwayFromKeyBoardManager::setHost(Host *host) { s_host = host; }

void AwayFromKeyBoardManager::resetForTest()
{
    s_installed = false;
    s_touchTime = 0;
    s_autoAwayFromKeyBoard = false;
    s_resetAwayFromKeyBoard = false;
    s_automaticAwayFromKeyBoardMinutes = 10;
    s_autoAwayFromKeyBoardEnabled = true;
    s_automaticResponseMessage.clear();
    s_defaultAFKMessage.clear();
}
bool AwayFromKeyBoardManager::isInstalled() { return s_installed; }

void AwayFromKeyBoardManager::install()
{
    s_installed = true;
    ExitChain::add(&AwayFromKeyBoardManager::remove, "AwayFromKeyBoardManager::remove", 0, false);

    s_automaticResponseMessage = fromUnicode(s_host->localize(CuiStringIdsAwayFromKeyBoard::away_from_keyboard_default_message()));
    s_defaultAFKMessage = s_automaticResponseMessage;

    CurrentUserOptionManager::registerOption(s_autoAwayFromKeyBoardEnabled, "ClientGame", "AwayFromKeyBoardAuto");
    CurrentUserOptionManager::registerOption(s_automaticResponseMessage, "ClientGame", "AwayFromKeyBoardResponseMessage");
    CurrentUserOptionManager::registerOption(s_automaticAwayFromKeyBoardMinutes, "ClientGame", "AwayFromKeyBoardMinutes");
}

void AwayFromKeyBoardManager::remove() { s_installed = false; }

void AwayFromKeyBoardManager::toggleAwayFromKeyBoard()
{
    if (s_host->hasPlayerObject())
        s_host->togglePlayerAwayFromKeyBoard();
}

void AwayFromKeyBoardManager::alter(float)
{
    if (s_touchTime == 0)
        s_touchTime = s_host->getSystemSeconds();

    if (!s_autoAwayFromKeyBoard && s_automaticAwayFromKeyBoardMinutes > 0 && s_autoAwayFromKeyBoardEnabled)
    {
        const uint32_t elapsed = s_host->getSystemSeconds() - s_touchTime;
        if (static_cast<uint32_t>(s_automaticAwayFromKeyBoardMinutes * 60) < elapsed)
        {
            if (s_host->hasPlayerObject() && !s_host->isPlayerAwayFromKeyBoard())
            {
                s_autoAwayFromKeyBoard = true;
                s_host->sendSystemMessage(s_host->localize(CuiStringIdsAwayFromKeyBoard::away_from_keyboard_automatic_on()));
                toggleAwayFromKeyBoard();
            }
        }
    }

    // a newly logged in player that is flagged away from the keyboard is set back to present
    if (s_resetAwayFromKeyBoard)
    {
        if (s_host->hasPlayerObject())
        {
            s_resetAwayFromKeyBoard = false;
            if (s_host->isPlayerAwayFromKeyBoard())
                s_host->togglePlayerAwayFromKeyBoard();
        }
    }
}

void AwayFromKeyBoardManager::touch()
{
    if (s_autoAwayFromKeyBoard)
    {
        s_autoAwayFromKeyBoard = false;
        s_host->sendSystemMessage(s_host->localize(CuiStringIdsAwayFromKeyBoard::away_from_keyboard_automatic_off()));
        toggleAwayFromKeyBoard();
    }
    s_touchTime = s_host->getSystemSeconds();
}

bool AwayFromKeyBoardManager::isAwayFromKeyBoard()
{
    bool result = false;
    if (s_host->hasPlayerObject() && s_host->isPlayerAwayFromKeyBoard())
        result = true;
    return s_autoAwayFromKeyBoard ? true : result;
}

void AwayFromKeyBoardManager::setAutomaticAwayFromKeyBoardMinutes(int minutes)
{
    const int minimum = getAutomaticAwayFromKeyBoardMinutesMin();
    s_automaticAwayFromKeyBoardMinutes = getAutomaticAwayFromKeyBoardMinutesMax();
    if (minutes < minimum)
        s_automaticAwayFromKeyBoardMinutes = minimum;
    else if (minutes <= s_automaticAwayFromKeyBoardMinutes)
        s_automaticAwayFromKeyBoardMinutes = minutes;
}

int AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutes() { return s_automaticAwayFromKeyBoardMinutes; }
int AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutesDefault() { return 10; }
int AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutesMin() { return 1; }
int AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutesMax() { return 0x1e; }

void AwayFromKeyBoardManager::setAutomaticResponseMessage(const Unicode::String &message) { s_automaticResponseMessage = fromUnicode(message); }

// the default text stands in while the message is empty
const Unicode::String &AwayFromKeyBoardManager::getAutomaticResponseMessage()
{
    s_messageView = toUnicode(s_automaticResponseMessage.empty() ? s_defaultAFKMessage : s_automaticResponseMessage);
    return s_messageView;
}

Unicode::String AwayFromKeyBoardManager::getAutomaticResponseMessagePrefix()
{
    return s_host->localize(CuiStringIdsAwayFromKeyBoard::away_from_keyboard_automatic_response_prefix());
}

Unicode::String AwayFromKeyBoardManager::getAutomaticResponseMessageDefault() { return toUnicode(s_defaultAFKMessage); }

bool AwayFromKeyBoardManager::isAutoAwayFromKeyBoardEnabled() { return s_autoAwayFromKeyBoardEnabled; }
bool AwayFromKeyBoardManager::isAutoAwayFromKeyBoardEnabledDefault() { return true; }
void AwayFromKeyBoardManager::setAutoAwayFromKeyBoardEnabled(bool enabled) { s_autoAwayFromKeyBoardEnabled = enabled; }
void AwayFromKeyBoardManager::resetAwayFromKeyBoard() { s_resetAwayFromKeyBoard = true; }
