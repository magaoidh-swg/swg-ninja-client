// SaddleExternals.cpp -- default implementations of the mount seams (see SaddleExternals.h).
#include "SaddleExternals.h"

#include "Fatal.h"

#include <set>
#include <string>

namespace
{
    std::set<std::string> s_reported;
    int s_unimplementedCount = 0;

    Object *defaultCreateHardpointObject(const CrcString &)
    {
        SaddleExternals::unimplemented("HardpointObject creation: HardpointObject is not reconstructed, no hardpoint object is created (original)");
        return nullptr;
    }
    bool defaultGetHardpointObjectName(const Object &, const CrcString *&name)
    {
        SaddleExternals::unimplemented("dynamic_cast<HardpointObject *> (RTTI): HardpointObject is not reconstructed, no object is recognised as a hardpoint object (original)");
        name = nullptr;
        return false;
    }
    Dynamics *defaultCreateVehicleHoverDynamicsClient(Object &, float, float, const char *)
    {
        SaddleExternals::unimplemented("VehicleHoverDynamicsClient creation: not reconstructed, the vehicle saddle gets no hover dynamics (original)");
        return nullptr;
    }

    SaddleExternals::Hooks makeDefaultHooks()
    {
        SaddleExternals::Hooks h = {};
        h.createHardpointObject = &defaultCreateHardpointObject;
        h.getHardpointObjectName = &defaultGetHardpointObjectName;
        h.createVehicleHoverDynamicsClient = &defaultCreateVehicleHoverDynamicsClient;
        return h;
    }

    SaddleExternals::Hooks s_hooks = makeDefaultHooks();
}

SaddleExternals::Hooks &SaddleExternals::hooks() { return s_hooks; }
void SaddleExternals::resetHooks() { s_hooks = makeDefaultHooks(); }

void SaddleExternals::unimplemented(const char *what)
{
    ++s_unimplementedCount;
    if (s_reported.insert(what).second)
        FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: %s\n", what);
}

int SaddleExternals::getUnimplementedCount() { return s_unimplementedCount; }

void SaddleExternals::resetUnimplementedLog()
{
    s_reported.clear();
    s_unimplementedCount = 0;
}
