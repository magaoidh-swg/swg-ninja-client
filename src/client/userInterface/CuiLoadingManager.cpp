// CuiLoadingManager.cpp -- see CuiLoadingManager.h.
#include "CuiLoadingManager.h"

#include "DetailAppearance.h"
#include "Emitter.h"
#include "Message.h"
#include "MeshAppearance.h"

namespace
{
    MessageDispatch::Emitter s_emitter;
    bool s_fullScreenLoadingEnabled = false;
    int s_fullScreenLoadingPercent = 0;
    Unicode::String s_fullScreenLoadingString;
    bool s_firstLoadingScreenHasBeenShown = false;
    bool s_previousDetailAppearanceFadeInEnabled = false;
    std::string s_currentPlanet;
    bool s_loadStage[CuiLoadingManager::LS_count];
}

const char *const CuiLoadingManager::Messages::FullscreenLoadingEnabled = "CuiLoadingManager::FullscreenLoadingEnabled";
const char *const CuiLoadingManager::Messages::FullscreenLoadingDisabled = "CuiLoadingManager::FullscreenLoadingDisabled";
const char *const CuiLoadingManager::Messages::FullscreenBackButtonEnabled = "CuiLoadingManager::FullscreenBackButtonEnabled";

void CuiLoadingManager::setFullscreenLoadingEnabled(bool b)
{
    if (s_fullScreenLoadingEnabled == b)
        return;
    s_fullScreenLoadingEnabled = b;

    setFullscreenLoadingPercent(0);
    setFullscreenLoadingString(Unicode::String());

    bool fadeIn = s_previousDetailAppearanceFadeInEnabled;
    if (b)
    {
        s_previousDetailAppearanceFadeInEnabled = DetailAppearance::getFadeInEnabled();
        fadeIn = false;
    }
    DetailAppearance::setFadeInEnabled(fadeIn);
    MeshAppearance::setFadeInEnabled(!b);
    s_firstLoadingScreenHasBeenShown = false;

    s_emitter.emitMessage(MessageDispatch::MessageBase(b ? Messages::FullscreenLoadingEnabled : Messages::FullscreenLoadingDisabled));
}

void CuiLoadingManager::setFullscreenLoadingPercent(int percent)
{
    s_fullScreenLoadingPercent = percent;
}

bool CuiLoadingManager::getFullscreenLoadingEnabled()
{
    return s_fullScreenLoadingEnabled;
}

int CuiLoadingManager::getFullscreenLoadingPercent()
{
    return s_fullScreenLoadingPercent;
}

void CuiLoadingManager::setFullscreenLoadingString(const Unicode::String &str)
{
    s_fullScreenLoadingString = str;
}

const Unicode::String &CuiLoadingManager::getFullscreenLoadingString()
{
    return s_fullScreenLoadingString;
}

void CuiLoadingManager::setFullscreenBackButtonEnabled(bool b)
{
    s_emitter.emitMessage(MessageDispatch::Message<bool>(Messages::FullscreenBackButtonEnabled, b));
}

void CuiLoadingManager::setPlanetName(const std::string &planetName)
{
    if (planetName == "yavin4")
        s_currentPlanet = "yavin";
    else
        s_currentPlanet = planetName;
}

const std::string &CuiLoadingManager::getPlanetName()
{
    return s_currentPlanet;
}

MessageDispatch::Emitter &CuiLoadingManager::getEmitter()
{
    return s_emitter;
}

bool CuiLoadingManager::getFirstLoadingScreenHasBeenShown()
{
    return s_firstLoadingScreenHasBeenShown;
}

void CuiLoadingManager::setFirstLoadingScreenHasBeenShown(bool b)
{
    s_firstLoadingScreenHasBeenShown = b;
}

void CuiLoadingManager::setLoadStage(LoadStage stage, bool value)
{
    if (stage >= 0 && stage < LS_count)
        s_loadStage[stage] = value;
}

bool CuiLoadingManager::getLoadStage(LoadStage stage)
{
    return stage >= 0 && stage < LS_count && s_loadStage[stage];
}
