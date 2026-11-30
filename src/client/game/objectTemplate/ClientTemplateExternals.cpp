// ClientTemplateExternals.cpp -- default implementations of the client template seams (see ClientTemplateExternals.h).
#include "ClientTemplateExternals.h"

#include "Fatal.h"

#include <set>
#include <string>

namespace
{
    std::set<std::string> s_reported;
    int s_unimplementedCount = 0;

    void defaultApplyInteriorLayout(Object &, const InteriorLayoutReaderWriter *)
    {
        ClientTemplateExternals::unimplemented("ClientInteriorLayoutManager::applyInteriorLayout: the client only interior layout objects are not created (original)");
    }
    const ClientEffectTemplate *defaultFetchClientEffectTemplate(const CrcLowerString &)
    {
        ClientTemplateExternals::unimplemented("ClientEffectTemplateList::fetch: the client effect templates of a weapon are not fetched (original)");
        return nullptr;
    }
    void defaultReleaseClientEffectTemplate(const ClientEffectTemplate *)
    {
        ClientTemplateExternals::unimplemented("ClientEffectTemplate::release: not available (original)");
    }
    Object *defaultCreateNonTrackingProjectile(const AppearanceTemplate *, const ClientTemplateExternals::ProjectileEffectTemplates &)
    {
        ClientTemplateExternals::unimplemented("NonTrackingProjectile creation: Projectile is not reconstructed, no projectile is created (original)");
        return nullptr;
    }
    Object *defaultCreateTrackingProjectile(const AppearanceTemplate *, const ClientTemplateExternals::ProjectileEffectTemplates &)
    {
        ClientTemplateExternals::unimplemented("TrackingProjectile creation: Projectile is not reconstructed, no projectile is created (original)");
        return nullptr;
    }

    ClientTemplateExternals::Hooks makeDefaultHooks()
    {
        ClientTemplateExternals::Hooks h = {};
        h.applyInteriorLayout = &defaultApplyInteriorLayout;
        h.fetchClientEffectTemplate = &defaultFetchClientEffectTemplate;
        h.releaseClientEffectTemplate = &defaultReleaseClientEffectTemplate;
        h.createNonTrackingProjectile = &defaultCreateNonTrackingProjectile;
        h.createTrackingProjectile = &defaultCreateTrackingProjectile;
        return h;
    }

    ClientTemplateExternals::Hooks s_hooks = makeDefaultHooks();
}

ClientTemplateExternals::Hooks &ClientTemplateExternals::hooks() { return s_hooks; }
void ClientTemplateExternals::resetHooks() { s_hooks = makeDefaultHooks(); }

void ClientTemplateExternals::unimplemented(const char *what)
{
    ++s_unimplementedCount;
    if (s_reported.insert(what).second)
        FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: %s\n", what);
}

int ClientTemplateExternals::getUnimplementedCount() { return s_unimplementedCount; }

void ClientTemplateExternals::resetUnimplementedLog()
{
    s_reported.clear();
    s_unimplementedCount = 0;
}
