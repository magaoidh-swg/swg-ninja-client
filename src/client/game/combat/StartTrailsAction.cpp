// StartTrailsAction.cpp -- see StartTrailsAction.h.
#include "StartTrailsAction.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "Colors.h"
#include "ConfigClientGame.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "RenderWorld.h"
#include "StartTrailsActionTemplate.h"
#include "SwooshAppearance.h"
#include "SwooshAppearanceTemplate.h"
#include "Tag.h"
#include "Transform.h"

namespace
{
    bool s_installed = false;
    const Tag TAG_AWPN = TAG(A, W, P, N);                       // 0x4157504e: the attacker's weapon object variable

    // the four skeleton hardpoints of trail bits 0..3 (raw CRC ConstCharCrcStrings)
    const ConstCharCrcString &bodyHardpoint(int index)
    {
        static const ConstCharCrcString s_lankle("lankle");
        static const ConstCharCrcString s_rankle("rankle");
        static const ConstCharCrcString s_holdL("hold_l");
        static const ConstCharCrcString s_holdR("hold_r");
        const ConstCharCrcString *const names[4] = { &s_lankle, &s_rankle, &s_holdL, &s_holdR };
        return *names[index];
    }
    // the weapon trail hardpoint pairs of bit 4
    const ConstCharCrcString &weaponHardpoint(int pair, bool end)
    {
        static const ConstCharCrcString s_tr1s("tr1s"), s_tr1e("tr1e");
        static const ConstCharCrcString s_tr2s("tr2s"), s_tr2e("tr2e");
        if (pair == 0)
            return end ? s_tr1e : s_tr1s;
        return end ? s_tr2e : s_tr2s;
    }

    // the swoosh template of a trail: the default one (AppearanceTemplateList::fetch(SwooshAppearanceTemplate::getDefaultTemplate) -- that
    // reference is not given back, as in the original) or the named one (released once the appearance holds it)
    SwooshAppearance *createSwoosh(const std::string &swooshName, Appearance *appearance, const CrcString &startHardpoint, const CrcString *endHardpoint)
    {
        if (swooshName.empty())
        {
            const SwooshAppearanceTemplate *const defaultTemplate = static_cast<const SwooshAppearanceTemplate *>(AppearanceTemplateList::fetch(SwooshAppearanceTemplate::getDefaultTemplate()));
            return endHardpoint ? new SwooshAppearance(defaultTemplate, appearance, startHardpoint, *endHardpoint)
                                : new SwooshAppearance(defaultTemplate, appearance, startHardpoint);
        }
        const AppearanceTemplate *const namedTemplate = AppearanceTemplateList::fetch(swooshName.c_str());
        SwooshAppearance *const swoosh = endHardpoint
            ? new SwooshAppearance(static_cast<const SwooshAppearanceTemplate *>(namedTemplate), appearance, startHardpoint, *endHardpoint)
            : new SwooshAppearance(static_cast<const SwooshAppearanceTemplate *>(namedTemplate), appearance, startHardpoint);
        AppearanceTemplateList::release(namedTemplate);
        return swoosh;
    }

    // one trail object: a new Object with the RenderWorld notifications, the swoosh as its appearance, a child of the actor, watched
    void addTrail(std::vector<std::unique_ptr<Watcher<Object> > > &trails, Object &actor, SwooshAppearance *swoosh, Object *trailObject)
    {
        trailObject->setAppearance(swoosh);
        actor.addChildObject_o(trailObject);
        trails.push_back(std::unique_ptr<Watcher<Object> >(new Watcher<Object>(trailObject)));
    }
}

void StartTrailsAction::install()
{
    ExitChain::add(remove, "StartTrailsActionNamespace::install", 0, false);   // InstallTimer "StartTrailsAction::install" around it
    s_installed = true;
}

void StartTrailsAction::remove() { s_installed = false; }

bool StartTrailsAction::isInstalled() { return s_installed; }

StartTrailsAction::StartTrailsAction(const StartTrailsActionTemplate &actionTemplate) : PlaybackAction(&actionTemplate), m_hasTrails(false), m_trails() {}

StartTrailsAction::~StartTrailsAction()
{
    if (m_hasTrails)
        stopTrails();
}

const StartTrailsActionTemplate &StartTrailsAction::getOurTemplate() const
{
    return *static_cast<const StartTrailsActionTemplate *>(getPlaybackActionTemplate());
}

void StartTrailsAction::cleanup(PlaybackScript &)
{
    if (m_hasTrails)
        stopTrails();
}

void StartTrailsAction::stopTrails()
{
    if (!m_hasTrails)
        return;
    for (size_t i = 0; i < m_trails.size(); ++i)
    {
        Object *const trailObject = m_trails[i]->getPointer();
        if (!trailObject)
            continue;
        if (Appearance *const appearance = trailObject->getAppearance())
            static_cast<SwooshAppearance *>(appearance)->kill();   // the swoosh runs out and goes away with its object
        else
            trailObject->kill();                                   // vtable slot 6
        trailObject->scheduleForAlter();                           // vtable slot 15
    }
    m_trails.clear();                                              // the watchers (vtable slot 0 (1)), the vector
    m_hasTrails = false;
}

void StartTrailsAction::createTrails(unsigned trailBits, std::vector<std::unique_ptr<Watcher<Object> > > &trails, Object &actor, const std::string &swooshName,
                                     const VectorArgb &color)
{
    // bits 0..3: single point swooshes on the skeleton hardpoints (no colour)
    unsigned bit = 1;
    for (int i = 0; i < 4; ++i, bit <<= 1)
    {
        if ((bit & trailBits) == 0)
            continue;
        Object *const trailObject = new Object();
        RenderWorld::addObjectNotifications(*trailObject);
        SwooshAppearance *const swoosh = createSwoosh(swooshName, actor.getAppearance(), bodyHardpoint(i), nullptr);
        addTrail(trails, actor, swoosh, trailObject);
    }

    // bit 4: the weapon trails of the actor's appearance
    if ((trailBits & TB_weapon) == 0)
        return;
    Appearance *const appearance = actor.getAppearance();
    if (!appearance)
        return;
    for (int pair = 0; pair < 2; ++pair)
    {
        Transform scratch;
        const ConstCharCrcString &start = weaponHardpoint(pair, false);
        if (!appearance->findHardpoint(start, scratch))           // vtable slot 14
            continue;
        const ConstCharCrcString &end = weaponHardpoint(pair, true);
        const bool hasEnd = appearance->findHardpoint(end, scratch);
        Object *const trailObject = new Object();
        RenderWorld::addObjectNotifications(*trailObject);
        SwooshAppearance *const swoosh = createSwoosh(swooshName, appearance, start, hasEnd ? &end : nullptr);
        swoosh->setColorModifier(color);
        addTrail(trails, actor, swoosh, trailObject);
    }
}

// the trails start and the action is done at once
bool StartTrailsAction::update(float, PlaybackScript &script)
{
    const StartTrailsActionTemplate &actionTemplate = getOurTemplate();
    int trailBits = 0;
    if (ConfigClientGame::getForceTrailsOnAllActions())
        trailBits = -1;
    else if (!script.getIntVariable(actionTemplate.getTrailBitfieldVariable(), trailBits) || trailBits == 0)
        return false;
    Object *const actor = script.getActor(actionTemplate.getActorIndex());
    if (!actor)
        return false;
    m_trails.clear();
    m_hasTrails = true;                                            // new std::vector (0xc bytes)

    VectorArgb color = VectorArgb::solidWhite;
    // reads the script's swoosh filename variable into a std::string it receives BY VALUE, so the name stays empty here (retail quirk); the weapon's
    // swoosh table entry decides
    std::string swooshName;
    if (swooshName.empty())
        if (Object *const weapon = script.getObjectVariable(TAG_AWPN))
            SwooshAppearanceTemplate::getWeaponSwooshInfo(*weapon, swooshName, color);
    createTrails(static_cast<unsigned>(trailBits), m_trails, *actor, swooshName, color);
    return false;
}
