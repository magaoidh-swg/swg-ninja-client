// SwgCuiResourceHost.cpp -- see SwgCuiResourceHost.h.
#include "SwgCuiResourceHost.h"

#include "Object.h"

#include <cstdio>
#include <set>
#include <string>

namespace
{
    SwgCuiResourceHost *s_host = nullptr;

    std::set<std::string> &reports()
    {
        static std::set<std::string> *const logged = new std::set<std::string>;
        return *logged;
    }
}

void SwgCuiResourceHost::unimplemented(const char *what)
{
    const std::string text(what ? what : "");
    if (reports().insert(text).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", text.c_str());
}

void SwgCuiResourceHost::setHost(SwgCuiResourceHost *host) { s_host = host; }

SwgCuiResourceHost &SwgCuiResourceHost::get()
{
    static SwgCuiResourceHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

void SwgCuiResourceHost::resetUnimplementedReports() { reports().clear(); }
bool SwgCuiResourceHost::wasReported(const char *what) { return reports().count(std::string(what ? what : "")) != 0; }

bool SwgCuiResourceHost::sendEmptyHopper(const NetworkId &, const NetworkId &, const NetworkId &, int, bool, uint8_t)
{
    unimplemented("SwgCuiResourceHost::sendEmptyHopper (Controller::appendMessage 0xED, MessageQueueResourceEmptyHopper ctor; the message queue class is not reconstructed)");
    return false;
}

bool SwgCuiResourceHost::playerHasController(const Object &player)
{
    return player.getController() != nullptr;
}
