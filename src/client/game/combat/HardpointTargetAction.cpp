// HardpointTargetAction.cpp -- see HardpointTargetAction.h.
#include "HardpointTargetAction.h"

#include "CombatActionSupport.h"
#include "CreatureController.h"
#include "CrcStrings.h"
#include "HardpointObject.h"
#include "HardpointTargetActionTemplate.h"
#include "Object.h"
#include "PlaybackScript.h"

HardpointTargetAction::HardpointTargetAction(const HardpointTargetActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_targetCreated(false), m_target(), m_hasCreatureController(false)
{
}

HardpointTargetAction::~HardpointTargetAction()
{
    killTarget();
}

const HardpointTargetActionTemplate &HardpointTargetAction::getOurTemplate() const
{
    return *static_cast<const HardpointTargetActionTemplate *>(getPlaybackActionTemplate());
}

Object *HardpointTargetAction::getAttacker(PlaybackScript &script) const
{
    return script.getActor(getOurTemplate().getAttackerActorIndex());
}

Object *HardpointTargetAction::getDefender(PlaybackScript &script) const
{
    return script.getActor(getOurTemplate().getDefenderActorIndex());
}

// the attacker's controller, only when update found a CreatureController on it
CreatureController *HardpointTargetAction::getAttackerController(PlaybackScript &script) const
{
    if (!m_hasCreatureController)
        return nullptr;
    Object *const attacker = getAttacker(script);
    if (!attacker)
        return nullptr;
    return static_cast<CreatureController *>(attacker->getController());
}

// a HardpointObject on the script's hardpoint name variable (empty when the script does not set it), a child object of the defender
Object *HardpointTargetAction::createTarget(PlaybackScript &script) const
{
    Object *const defender = getDefender(script);
    if (!defender)
        return nullptr;
    const std::string hardpointName = CombatActionSupport::getString(script, getOurTemplate().getHardpointNameVariable());
    PersistentCrcString crcHardpointName(hardpointName.c_str(), false);
    Object *const target = new HardpointObject(crcHardpointName);
    defender->addChildObject_o(target);
    return target;
}

void HardpointTargetAction::killTarget()
{
    if (!m_targetCreated)
        return;
    Object *const target = m_target.getPointer();
    if (!target)
        return;
    target->kill();                  // vtable slot 6
    target->scheduleForAlter();      // vtable slot 15
    m_target = nullptr;
}

bool HardpointTargetAction::update(float, PlaybackScript &script)
{
    if (!m_targetCreated)
    {
        m_target = createTarget(script);
        m_targetCreated = true;
        if (Object *const attacker = getAttacker(script))
            m_hasCreatureController = dynamic_cast<CreatureController *>(attacker->getController()) != nullptr;
    }
    if (Object *const target = m_target.getPointer())
        if (CreatureController *const controller = getAttackerController(script))
            controller->setLookAtOverride(target, true);
    return m_target.getPointer() != nullptr;
}

void HardpointTargetAction::stop(PlaybackScript &) { killTarget(); }

void HardpointTargetAction::cleanup(PlaybackScript &) { killTarget(); }
