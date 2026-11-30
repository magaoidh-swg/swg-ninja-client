// ClientWeaponObjectTemplate.cpp -- see ClientWeaponObjectTemplate.h.
#include "ClientWeaponObjectTemplate.h"

#include "AppearanceTemplateList.h"
#include "ClientObjectFactory.h"
#include "ClientObjectTemplateTables.h"
#include "ClientTemplateExternals.h"
#include "CrcStrings.h"
#include "Fatal.h"
#include "ObjectTemplateList.h"
#include "WeaponObject.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;

    // the table of postLoad: name used in the warning and the table column of every effect slot
    struct EffectSlot
    {
        const char *name;
        int column;
    };
    const EffectSlot s_effectSlots[ClientWeaponObjectTemplate::E_count] = {
        { "fire", 3 },          { "hitCreature", 4 },     { "hitMetal", 5 },       { "hitStone", 6 },     { "hitWood", 7 },
        { "hitOther", 8 },      { "missHitWater", 9 },    { "missHitTerrain", 10 }, { "missHitCreature", 11 }, { "missHitMetal", 12 },
        { "missHitStone", 13 }, { "missHitWood", 14 },    { "missHitOther", 15 },   { "missHitNothing", 16 },  { "ricochet", 17 },
    };

    // the release order of the destructor: the wood slot before the stone slot (the original reads +0x498 before +0x494)
    const ClientWeaponObjectTemplate::EffectKind s_releaseOrder[ClientWeaponObjectTemplate::E_count] = {
        ClientWeaponObjectTemplate::E_fire,           ClientWeaponObjectTemplate::E_hitCreature,     ClientWeaponObjectTemplate::E_hitMetal,
        ClientWeaponObjectTemplate::E_hitStone,       ClientWeaponObjectTemplate::E_hitWood,         ClientWeaponObjectTemplate::E_hitOther,
        ClientWeaponObjectTemplate::E_missHitWater,   ClientWeaponObjectTemplate::E_missHitTerrain,  ClientWeaponObjectTemplate::E_missHitCreature,
        ClientWeaponObjectTemplate::E_missHitMetal,   ClientWeaponObjectTemplate::E_missHitWood,     ClientWeaponObjectTemplate::E_missHitStone,
        ClientWeaponObjectTemplate::E_missHitOther,   ClientWeaponObjectTemplate::E_missHitNothing,  ClientWeaponObjectTemplate::E_ricochet,
    };
}

ClientWeaponObjectTemplate::ClientWeaponObjectTemplate(const std::string &filename)
    : SharedWeaponObjectTemplate(filename), m_lookUpId(), m_appearanceTemplate(nullptr)
{
    for (int i = 0; i < E_count; ++i)
        m_effectTemplates[i] = nullptr;
}

ClientWeaponObjectTemplate::~ClientWeaponObjectTemplate()
{
    AppearanceTemplateList::release(m_appearanceTemplate);
    m_appearanceTemplate = nullptr;
    for (int i = 0; i < E_count; ++i)
    {
        const EffectKind kind = s_releaseOrder[i];
        if (m_effectTemplates[kind])
        {
            ClientTemplateExternals::hooks().releaseClientEffectTemplate(m_effectTemplates[kind]);
            m_effectTemplates[kind] = nullptr;
        }
    }
}

bool ClientWeaponObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientWeaponObjectTemplate::create(const std::string &filename)
{
    return new ClientWeaponObjectTemplate(filename);
}

void ClientWeaponObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedWeaponObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedWeaponObjectTemplate::tag, create);
    ClientObjectTemplateTables::loadWeaponEffectTable();   // rest of + ExitChain entry of ClientWeaponObjectTemplateNamespace::remove
}

Object *ClientWeaponObjectTemplate::createObject() const
{
    return new WeaponObject(this);   // operator new(0x3e0) + ctor
}

// arguments (nonTracking, useRicochet)
//   nonTracking -> NonTrackingProjectile(appearance, fire, missHitNothing, missHitWater .. missHitOther)
//   tracking  -> TrackingProjectile(appearance, fire, missHitNothing, hitCreature .. hitOther)
//   useRicochet -> every effect but `fire` is the ricochet effect (+0x4a4)
Object *ClientWeaponObjectTemplate::createProjectile(bool nonTracking, bool useRicochet) const
{
    if (!m_appearanceTemplate)
        return nullptr;

    const ClientEffectTemplate *const ricochet = m_effectTemplates[E_ricochet];
    ClientTemplateExternals::ProjectileEffectTemplates effects;
    effects.fire = m_effectTemplates[E_fire];
    effects.missHitNothing = useRicochet ? ricochet : m_effectTemplates[E_missHitNothing];
    effects.hitCreature = useRicochet ? ricochet : m_effectTemplates[E_hitCreature];
    effects.hitMetal = useRicochet ? ricochet : m_effectTemplates[E_hitMetal];
    effects.hitStone = useRicochet ? ricochet : m_effectTemplates[E_hitStone];
    effects.hitWood = useRicochet ? ricochet : m_effectTemplates[E_hitWood];
    effects.hitOther = useRicochet ? ricochet : m_effectTemplates[E_hitOther];
    effects.missHitWater = useRicochet ? ricochet : m_effectTemplates[E_missHitWater];
    effects.missHitTerrain = useRicochet ? ricochet : m_effectTemplates[E_missHitTerrain];
    effects.missHitCreature = useRicochet ? ricochet : m_effectTemplates[E_missHitCreature];
    effects.missHitMetal = useRicochet ? ricochet : m_effectTemplates[E_missHitMetal];
    effects.missHitStone = useRicochet ? ricochet : m_effectTemplates[E_missHitStone];
    effects.missHitWood = useRicochet ? ricochet : m_effectTemplates[E_missHitWood];
    effects.missHitOther = useRicochet ? ricochet : m_effectTemplates[E_missHitOther];

    if (nonTracking)
        return ClientTemplateExternals::hooks().createNonTrackingProjectile(m_appearanceTemplate, effects);
    return ClientTemplateExternals::hooks().createTrackingProjectile(m_appearanceTemplate, effects);
}

void ClientWeaponObjectTemplate::postLoad()
{
    SharedWeaponObjectTemplate::postLoad();

    // lookUpId = weaponEffect + decimal weaponEffectIndex (_itoa)
    const std::string &weaponEffect = getWeaponEffect();
    const int weaponEffectIndex = getWeaponEffectIndex();
    m_lookUpId = weaponEffect + std::to_string(weaponEffectIndex);

    const int row = ClientObjectTemplateTables::findWeaponEffectRow(weaponEffect, weaponEffectIndex);   // the std::map<std::string, int> find
    if (row < 0)
        return;

    std::string projectileAppearanceName;
    if (ClientObjectTemplateTables::getWeaponEffectString(row, 2, projectileAppearanceName))
        m_appearanceTemplate = AppearanceTemplateList::fetch(projectileAppearanceName.c_str());

    for (int i = 0; i < E_count; ++i)
    {
        std::string effectName;
        if (!ClientObjectTemplateTables::getWeaponEffectString(row, s_effectSlots[i].column, effectName))
            continue;
        if (effectName.empty())
        {
            Warning("ClientWeaponObjectTemplate empty cef template name for [%s], cef [%s]", getName(), s_effectSlots[i].name);
        }
        else
        {
            const CrcLowerString effectCrcName(effectName.c_str());
            m_effectTemplates[i] = ClientTemplateExternals::hooks().fetchClientEffectTemplate(effectCrcName);
        }
    }
}
