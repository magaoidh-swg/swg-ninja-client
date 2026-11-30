// ClientWeaponObjectTemplate.h -- the client object template of weapons.  Hand written from on (it was generated with only
// createObject before); no longer writes this file.
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTWEAPONOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTWEAPONOBJECTTEMPLATE_H

#include "SharedWeaponObjectTemplate.h"

class AppearanceTemplate;
class ClientEffectTemplate;

class ClientWeaponObjectTemplate : public SharedWeaponObjectTemplate
{
public:
    // the effect template slots, in member order (+0x46c .. +0x4a4); the table column of slot k is k + 3 (weapon.iff: column 2 projectile, 3 fire, 4 hitCreature ...)
    enum EffectKind
    {
        E_fire = 0,           // +0x46c, column 3
        E_hitCreature,        // +0x470, column 4
        E_hitMetal,           // +0x474
        E_hitStone,           // +0x478
        E_hitWood,            // +0x47c
        E_hitOther,           // +0x480
        E_missHitWater,       // +0x484
        E_missHitTerrain,     // +0x488
        E_missHitCreature,    // +0x48c
        E_missHitMetal,       // +0x490
        E_missHitStone,       // +0x494
        E_missHitWood,        // +0x498
        E_missHitOther,       // +0x49c
        E_missHitNothing,     // +0x4a0
        E_ricochet,           // +0x4a4, column 17
        E_count
    };

    explicit ClientWeaponObjectTemplate(const std::string &filename);
    virtual ~ClientWeaponObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install stored
    static const unsigned originalTemplateSize = 0x4a8;

    // nonTracking -> NonTrackingProjectile (miss effects), otherwise TrackingProjectile (hit effects); useRicochet substitutes the ricochet effect for every
    // effect but `fire`.  NULL when the template has no projectile appearance (not in the weapon table).  The projectile classes belong to another library
    // (ClientTemplateExternals::hooks().createNonTrackingProjectile / createTrackingProjectile).
    Object *createProjectile(bool nonTracking, bool useRicochet) const;

    const std::string &getLookUpId() const { return m_lookUpId; }
    const AppearanceTemplate *getProjectileAppearanceTemplate() const { return m_appearanceTemplate; }                 // +0x468
    const ClientEffectTemplate *getClientEffectTemplate(EffectKind kind) const { return m_effectTemplates[kind]; }
    const ClientEffectTemplate *getFireClientEffectTemplate() const { return m_effectTemplates[E_fire]; }               // +0x46c

protected:
    virtual void postLoad();

private:
    ClientWeaponObjectTemplate(const ClientWeaponObjectTemplate &);
    ClientWeaponObjectTemplate &operator=(const ClientWeaponObjectTemplate &);

    std::string m_lookUpId;                                       // +0x45c
    const AppearanceTemplate *m_appearanceTemplate;               // +0x468
    const ClientEffectTemplate *m_effectTemplates[E_count];       // +0x46c .. +0x4a4
};

#endif
