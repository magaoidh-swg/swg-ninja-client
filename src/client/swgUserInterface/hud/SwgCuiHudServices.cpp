// SwgCuiHudServices.cpp -- see SwgCuiHudServices.h.
#include "SwgCuiHudServices.h"

#include <cstdio>

namespace
{
    SwgCuiHudServices::Services s_services;
    std::set<std::string> s_reports;
}

SwgCuiHudServices::Services &SwgCuiHudServices::services() { return s_services; }
void SwgCuiHudServices::reset() { s_services = Services(); }

void SwgCuiHudServices::unimplemented(const char *what)
{
    if (s_reports.insert(what).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
}

unsigned int SwgCuiHudServices::unimplementedCount() { return static_cast<unsigned int>(s_reports.size()); }
void SwgCuiHudServices::resetUnimplementedLog() { s_reports.clear(); }

const char *SwgCuiHudServices::attributeKey(int attribute)
{
    static const char *const keys[kNumAttributes] = { "health", "strength", "constitution", "action", "quickness", "stamina", "mind", "focus", "willpower" };
    return attribute >= 0 && attribute < kNumAttributes ? keys[attribute] : "";
}
