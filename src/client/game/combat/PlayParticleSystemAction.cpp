// PlayParticleSystemAction.cpp -- see PlayParticleSystemAction.h.
#include "PlayParticleSystemAction.h"

#include "AppearanceTemplateList.h"
#include "CombatActionSupport.h"
#include "CrcStrings.h"
#include "HardpointObject.h"
#include "Object.h"
#include "ParticleEffectAppearance.h"
#include "PlayParticleSystemActionTemplate.h"
#include "PlaybackScript.h"
#include "RenderWorld.h"

#include <string>

PlayParticleSystemAction::PlayParticleSystemAction(const PlayParticleSystemActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_startupWaitTime(0.25f), m_startupElapsed(0.0f), m_initialized(false), m_duration(0.0f), m_elapsed(0.0f), m_object(), m_loopSound()
{
}

PlayParticleSystemAction::~PlayParticleSystemAction() {}

const PlayParticleSystemActionTemplate &PlayParticleSystemAction::getOurTemplate() const
{
    return *static_cast<const PlayParticleSystemActionTemplate *>(getPlaybackActionTemplate());
}

bool PlayParticleSystemAction::update(float deltaTime, PlaybackScript &script)
{
    if (!m_initialized)
    {
        m_startupElapsed = deltaTime + m_startupElapsed;
        if (!(m_startupElapsed < m_startupWaitTime))
        {
            // the duration variable, 3 seconds when the script does not set it
            m_duration = CombatActionSupport::getFloat(script, getOurTemplate().getTimeDurationTag(), 3.0f);
            if (!startup(script))
                return false;
        }
    }
    else
    {
        m_elapsed = deltaTime + m_elapsed;
        if (!(m_elapsed < m_duration))
        {
            shutdown(script);
            return false;
        }
    }
    return true;
}

void PlayParticleSystemAction::cleanup(PlaybackScript &script) { shutdown(script); }

void PlayParticleSystemAction::stop(PlaybackScript &script) { shutdown(script); }

bool PlayParticleSystemAction::startup(PlaybackScript &script)
{
    const PlayParticleSystemActionTemplate &actionTemplate = getOurTemplate();
    m_initialized = true;

    Object *const emitterObject = script.getActor(actionTemplate.getEmittingActorIndex());
    if (!emitterObject)
        return false;

    const std::string appearanceName = CombatActionSupport::getString(script, actionTemplate.getAppearanceNameTag());
    Appearance *const appearance = AppearanceTemplateList::createAppearance(appearanceName.c_str());
    if (!appearance)
        return false;

    const std::string hardpointName = CombatActionSupport::getString(script, actionTemplate.getHardpointNameTag(), "muzzle");
    if (hardpointName.empty())
    {
        delete appearance;      // the original returns here without freeing the appearance (a leak); nothing can reach it
        return false;
    }

    TemporaryCrcString crcHardpointName(hardpointName.c_str(), true);
    HardpointObject *const hardpointObject = new HardpointObject(crcHardpointName);
    hardpointObject->setAppearance(appearance);
    RenderWorld::addObjectNotifications(*hardpointObject);
    hardpointObject->attachToObject_p(emitterObject, true);
    m_object = hardpointObject;

    const std::string beginSound = CombatActionSupport::getString(script, actionTemplate.getStartSoundNameTag());
    if (!beginSound.empty())
        CombatActionSupport::attachSound(beginSound.c_str(), emitterObject, hardpointName.c_str());
    const std::string loopSound = CombatActionSupport::getString(script, actionTemplate.getLoopSoundNameTag());
    if (!loopSound.empty())
        m_loopSound = CombatActionSupport::attachSound(loopSound.c_str(), emitterObject, hardpointName.c_str());
    return true;
}

void PlayParticleSystemAction::shutdown(PlaybackScript &script)
{
    if (!m_initialized)
        return;

    Object *const hardpointObject = m_object.getPointer();
    Appearance *const appearance = hardpointObject ? hardpointObject->getAppearance() : nullptr;
    ParticleEffectAppearance *const particleAppearance = appearance ? ParticleEffectAppearance::asParticleEffectAppearance(appearance) : nullptr;
    if (!particleAppearance)
    {
        if (hardpointObject)
            hardpointObject->kill();                       // vtable slot 6
    }
    else
        particleAppearance->setEnabled(false);             // the particles die out, then the effect removes the object
    m_object = nullptr;

    CombatActionSupport::stopSound(m_loopSound, 0.0f);

    if (const Object *const emitterObject = script.getActor(getOurTemplate().getEmittingActorIndex()))
    {
        const std::string hardpointName = CombatActionSupport::getString(script, getOurTemplate().getHardpointNameTag(), "muzzle");
        if (!hardpointName.empty())
        {
            const std::string endSound = CombatActionSupport::getString(script, getOurTemplate().getStopSoundNameTag());
            if (!endSound.empty())
                CombatActionSupport::attachSound(endSound.c_str(), const_cast<Object *>(emitterObject), hardpointName.c_str());
        }
    }
    m_initialized = false;
}
