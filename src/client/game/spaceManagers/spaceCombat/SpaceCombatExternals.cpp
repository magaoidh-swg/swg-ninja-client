// SpaceCombatExternals.cpp -- the logging defaults of the seams declared in SpaceCombatExternals.h.
#include "SpaceCombatExternals.h"

#include "ClientObjectExternals.h"

namespace
{
    bool d_sweepSphere(const Transform &, float, const Vector &, const Vector &, Vector &, const Object *, bool)
    {
        SpaceCombatExternals::unimplemented("the swept sphere test of the collision world is not reconstructed: nothing blocks a missile");
        return false;
    }

    bool d_performAction(const std::string &actionId, const Unicode::String &)
    {
        SpaceCombatExternals::unimplemented((std::string("CuiActionManager::performAction \"") + actionId + "\" is not bound").c_str());
        return false;
    }

    void d_shipDamage(const NetworkId &, const Vector &, float, bool)
    {
        SpaceCombatExternals::unimplemented("CuiDamageManager::handleShipDamage is not bound: the ship damage indicator is not shown");
    }

    void setDefaults(SpaceCombatExternals::Hooks &h)
    {
        h.sweepSphere = &d_sweepSphere;
        h.performAction = &d_performAction;
        h.shipDamage = &d_shipDamage;
    }

    SpaceCombatExternals::Hooks &storage()
    {
        static SpaceCombatExternals::Hooks s_hooks;
        static bool s_init = false;
        if (!s_init)
        {
            setDefaults(s_hooks);
            s_init = true;
        }
        return s_hooks;
    }
}

namespace SpaceCombatExternals
{
    Hooks &hooks() { return storage(); }
    void resetHooks() { setDefaults(storage()); }
    void unimplemented(const char *what) { ClientObjectExternals::unimplemented(what); }
}
