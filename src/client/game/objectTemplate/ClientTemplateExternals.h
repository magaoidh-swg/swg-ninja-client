// ClientTemplateExternals.h -- the seams between the client object templates with real client side state (ClientBuildingObjectTemplate, ClientShipObjectTemplate,
// ClientWeaponObjectTemplate) and the classes of other libraries they reach into.
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTTEMPLATEEXTERNALS_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTTEMPLATEEXTERNALS_H

class AppearanceTemplate;
class ClientEffectTemplate;
class CrcLowerString;
class InteriorLayoutReaderWriter;
class Object;

namespace ClientTemplateExternals
{
    // The effect templates a projectile is created with (ClientWeaponObjectTemplate::createProjectile picks them from the template members +0x46c .. +0x4a4
    // for a ricochet projectile all of them but `fire` are the ricochet effect).  A TrackingProjectile uses fire, missHitNothing and the five hit effects, a
    // NonTrackingProjectile uses fire, missHitNothing and the seven miss effects.
    struct ProjectileEffectTemplates
    {
        const ClientEffectTemplate *fire;             // template +0x46c
        const ClientEffectTemplate *missHitNothing;   // +0x4a0 (ricochet +0x4a4 for a ricochet projectile)
        const ClientEffectTemplate *hitCreature;      // +0x470
        const ClientEffectTemplate *hitMetal;         // +0x474
        const ClientEffectTemplate *hitStone;         // +0x478
        const ClientEffectTemplate *hitWood;          // +0x47c
        const ClientEffectTemplate *hitOther;         // +0x480
        const ClientEffectTemplate *missHitWater;     // +0x484
        const ClientEffectTemplate *missHitTerrain;   // +0x488
        const ClientEffectTemplate *missHitCreature;  // +0x48c
        const ClientEffectTemplate *missHitMetal;     // +0x490
        const ClientEffectTemplate *missHitStone;     // +0x494
        const ClientEffectTemplate *missHitWood;      // +0x498
        const ClientEffectTemplate *missHitOther;     // +0x49c
    };

    struct Hooks
    {
        // ClientInteriorLayoutManager::applyInteriorLayout(Object *building or ship, InteriorLayoutReaderWriter const *layout): creates the client only interior
        // objects of the layout.  Default: UNIMPLEMENTED log, nothing.
        void (*applyInteriorLayout)(Object &object, const InteriorLayoutReaderWriter *layout);
        // ClientEffectTemplateList::fetch(CrcLowerString const &) (a reference is added for the caller; NULL when the effect cannot be loaded) and
        // ClientEffectTemplate::release.  Default: UNIMPLEMENTED log, NULL / nothing.
        const ClientEffectTemplate *(*fetchClientEffectTemplate)(const CrcLowerString &name);
        void (*releaseClientEffectTemplate)(const ClientEffectTemplate *effectTemplate);
        // new NonTrackingProjectile(appearanceTemplate, fire, missHitNothing, 7 miss effects) (operator new from the MemoryBlockManager + ctor) and
        // new TrackingProjectile(appearanceTemplate, fire, missHitNothing, 5 hit effects) (operator new + ctor).  The constructors add a reference to
        // every non-NULL effect template.  Default: UNIMPLEMENTED log, NULL.
        Object *(*createNonTrackingProjectile)(const AppearanceTemplate *appearanceTemplate, const ProjectileEffectTemplates &effects);
        Object *(*createTrackingProjectile)(const AppearanceTemplate *appearanceTemplate, const ProjectileEffectTemplates &effects);
    };

    Hooks &hooks();
    void resetHooks();
    void unimplemented(const char *what);            // logs "UNIMPLEMENTED: <what>" once per distinct text
    int  getUnimplementedCount();
    void resetUnimplementedLog();
}

#endif
