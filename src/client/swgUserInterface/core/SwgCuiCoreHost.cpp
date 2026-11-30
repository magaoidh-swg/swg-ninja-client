// SwgCuiCoreHost.cpp -- see SwgCuiCoreHost.h.
#include "SwgCuiCoreHost.h"

#include "Log.h"

#include <cstring>

namespace
{
    SwgCuiCoreHost::Services s_services;
    std::set<std::string> s_reports;
}

SwgCuiCoreHost::Services &SwgCuiCoreHost::services() { return s_services; }

void SwgCuiCoreHost::reset()
{
    s_services = Services();
    s_reports.clear();
}

void SwgCuiCoreHost::reportUnimplemented(const char *what)
{
    if (s_reports.insert(what).second)
        Log::write("UNIMPLEMENTED: %s", what);
}

const std::set<std::string> &SwgCuiCoreHost::unimplementedReports() { return s_reports; }
void SwgCuiCoreHost::clearUnimplementedReports() { s_reports.clear(); }

bool SwgCuiCoreHost::isSpaceInterface()
{
    if (s_services.isSpaceInterface)
        return s_services.isSpaceInterface();
    reportUnimplemented("SwgCuiCoreHost::isSpaceInterface (Game::isSpaceInterface, hook not installed): the ground interface is assumed");
    return false;
}

bool SwgCuiCoreHost::isSceneLoading()
{
    if (s_services.isSceneLoading)
        return s_services.isSceneLoading();
    reportUnimplemented("SwgCuiCoreHost::isSceneLoading (Game, hook not installed): the scene is assumed to be loaded");
    return false;
}

bool SwgCuiCoreHost::isSameCharacterAsLast()
{
    if (s_services.isSameCharacterAsLast)
        return s_services.isSameCharacterAsLast();
    reportUnimplemented("SwgCuiCoreHost::isSameCharacterAsLast (Game, hook not installed): a different character is assumed");
    return false;
}

int SwgCuiCoreHost::getHudSceneType()
{
    if (s_services.getHudSceneType)
        return s_services.getHudSceneType();
    reportUnimplemented("SwgCuiCoreHost::getHudSceneType (Game, hook not installed): 3 (no scene yet) is assumed");
    return 3;
}

bool SwgCuiCoreHost::isSpaceSceneId(const std::string &sceneId)
{
    if (s_services.isSpaceSceneId)
        return s_services.isSpaceSceneId(sceneId);
    // _strnicmp("space_", id, 6) == 0 (the C locale: A .. Z fold to lower case)
    const char *const prefix = "space_";
    const char *const id = sceneId.c_str();
    for (int i = 0; i < 6; ++i)
    {
        unsigned char a = static_cast<unsigned char>(prefix[i]);
        unsigned char b = static_cast<unsigned char>(id[i]);
        if (b >= 'A' && b <= 'Z')
            b = static_cast<unsigned char>(b + 0x20);
        if (a != b)
            return false;
    }
    return true;
}

void SwgCuiCoreHost::call(const std::function<void()> &hook, const char *name)
{
    if (hook)
        hook();
    else
        reportUnimplemented(name);
}
