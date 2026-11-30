// PlayerMusicManagerMusician.cpp -- see PlayerMusicManagerMusician.h.
#include "PlayerMusicManagerMusician.h"

#include "CreatureObject.h"
#include "PerformanceExternals.h"

#include <cstdio>
#include <utility>
#include <string>

namespace
{
    const float s_boringAfterSeconds = 60.0f;       // the main loop effect is the "boring" one after a minute without a flourish
    const float s_lowerVolume = 0.8f;               // 0x3f4ccccd
    const char s_skillMod[] = "healing_music_ability";

    PerformanceExternals::AudioHooks &audio() { return PerformanceExternals::audio(); }
}

PlayerMusicManager::Musician::Musician()
    : m_creatureObject(), m_queuedFlourishes(new Flourishes), m_soundId(), m_playingIntro(false), m_playingOutro(false), m_timeSinceFlourish(0.0f),
      m_consecutiveFlourishCount(0), m_particleSystem1(), m_particleSystem2()
{
}

PlayerMusicManager::Musician::Musician(CreatureObject *creatureObject)
    : m_creatureObject(creatureObject), m_queuedFlourishes(new Flourishes), m_soundId(), m_playingIntro(false), m_playingOutro(false), m_timeSinceFlourish(0.0f),
      m_consecutiveFlourishCount(0), m_particleSystem1(), m_particleSystem2()
{
}

// the sound stops (no fade), the flourish list goes away, the watcher is released, the particle systems are destroyed (second one first)
PlayerMusicManager::Musician::~Musician()
{
    audio().stopSound(m_soundId, 0.0f);
    delete m_queuedFlourishes;
    m_queuedFlourishes = nullptr;
    m_creatureObject = nullptr;
    m_playingIntro = false;
    m_playingOutro = false;
}

void PlayerMusicManager::Musician::startParticleSystem(const std::string &path)
{
    if (m_creatureObject.getPointer() == nullptr || path.empty())
        return;

    if (!m_particleSystem1.isEnabled() || m_particleSystem1.getParticleSystemPath() == path)
    {
        m_particleSystem2.setEnabled(false);
        m_particleSystem1.create(m_creatureObject.getPointer(), path);
    }
    else if (!m_particleSystem2.isEnabled() || m_particleSystem2.getParticleSystemPath() == path)
    {
        m_particleSystem1.setEnabled(false);
        m_particleSystem2.create(m_creatureObject.getPointer(), path);
    }
    // both enabled with other effects: nothing changes
}

bool PlayerMusicManager::Musician::isParticleSystemEnabled() const
{
    return m_particleSystem1.isEnabled() || m_particleSystem2.isEnabled();
}

void PlayerMusicManager::Musician::startPlaying()
{
    if (m_creatureObject.getPointer() == nullptr || isPlayingOutro())
        return;

    m_playingIntro = true;

    startParticleSystem(PlayerMusicManager::getMusicParticleSystemPath(PlayerMusicManager::PT_musicLoopEntertaining));

    if (audio().isSoundValid(m_soundId))
    {
        audio().setAutoDelete(m_soundId, true);
        audio().stopSound(m_soundId, 0.0f);
    }

    const std::string music = PlayerMusicManager::getIntroSoundPath(getSongPlaying());
    if (!music.empty())
    {
        m_soundId = audio().attachSound(music.c_str(), m_creatureObject.getPointer());
        audio().setAutoDelete(m_soundId, true);
    }
}

void PlayerMusicManager::Musician::alter(float deltaTime)
{
    if (m_creatureObject->getPerformanceType() == 0)
    {
        m_playingOutro = true;
        stopPlaying();
    }

    if (getQueuedFlourishCount() < 1)
        m_timeSinceFlourish = deltaTime + m_timeSinceFlourish;
    else
        m_timeSinceFlourish = 0.0f;

    // the outro sample is over: the particles are switched off
    if (isPlayingOutro() && !audio().isSoundValid(m_soundId) && isParticleSystemEnabled())
        stopPlaying();

    // everything is over: the musician lets go of the creature (the manager then removes it)
    if (isPlayingOutro() && m_particleSystem1.isDeletable() && m_particleSystem2.isDeletable())
    {
        if (m_creatureObject.getPointer() != nullptr && m_creatureObject->getPerformanceType() == 0)
            m_creatureObject = nullptr;
    }
}

void PlayerMusicManager::Musician::nextFrame(bool lowerVolume)
{
    if (m_creatureObject.getPointer() == nullptr)
        return;
    if (isPlayingOutro())
        return;

    if (m_queuedFlourishes->empty())
    {
        // no flourish queued: the main loop
        --m_consecutiveFlourishCount;
        if (m_consecutiveFlourishCount < 1)
            m_consecutiveFlourishCount = 1;
        m_playingIntro = false;

        if (m_timeSinceFlourish >= s_boringAfterSeconds)
            startParticleSystem(PlayerMusicManager::getMusicParticleSystemPath(PlayerMusicManager::PT_musicLoopBoring));
        else
            startParticleSystem(PlayerMusicManager::getMusicParticleSystemPath(PlayerMusicManager::PT_musicLoopEntertaining));

        if (audio().isSoundValid(m_soundId))
        {
            audio().setAutoDelete(m_soundId, true);
            audio().stopSound(m_soundId, 0.0f);
        }

        const std::string music = PlayerMusicManager::getMainLoopSoundPath(getSongPlaying());
        if (!music.empty())
        {
            m_soundId = audio().attachSound(music.c_str(), m_creatureObject.getPointer());
            if (lowerVolume)
                audio().setSoundVolume(m_soundId, s_lowerVolume);
            audio().setAutoDelete(m_soundId, false);
        }
    }
    else
    {
        const int flourishIndex = m_queuedFlourishes->front();
        m_queuedFlourishes->pop_front();
        const bool audioEnabled = audio().isEnabled();

        if (flourishIndex == -1)
        {
            if (!audioEnabled)
            {
                stopPlaying();
                audio().setCurrentSoundTime(m_soundId, 0);
                return;
            }

            // the outro
            m_playingOutro = true;
            startParticleSystem(PlayerMusicManager::getMusicParticleSystemPath(PlayerMusicManager::PT_musicLoopEntertaining));
            audio().setAutoDelete(m_soundId, true);
            audio().stopSound(m_soundId, 0.0f);

            const std::string music = PlayerMusicManager::getOutroSoundPath(getSongPlaying());
            if (!music.empty())
            {
                m_soundId = audio().attachSound(music.c_str(), m_creatureObject.getPointer());
                audio().setAutoDelete(m_soundId, true);
            }
        }
        else if (!audioEnabled || flourishIndex != 0)
        {
            // a flourish (1 .. the maximum; the binary lets every other index through the upper test only)
            if (audioEnabled && flourishIndex <= PlayerMusicManager::getMaximumFlourishCount())
            {
                ++m_consecutiveFlourishCount;

                // the musician's skill decides which flourish effect set is used: base + modifier of "healing_music_ability"
                int skillMod = 0;
                const std::string key(s_skillMod);
                const auto &skillMods = m_creatureObject->getSkillMods();
                const auto found = skillMods.find(key);
                if (found != skillMods.end())
                    skillMod = found->second.first + found->second.second;

                startParticleSystem(PlayerMusicManager::getFlourishParticleSystemPath(skillMod, m_consecutiveFlourishCount));

                char actionName[256];
                std::snprintf(actionName, sizeof(actionName), "skill_action_%d", flourishIndex);
                PerformanceExternals::hooks().playSkillAction(*m_creatureObject.getPointer(), actionName);

                audio().setAutoDelete(m_soundId, true);
                audio().stopSound(m_soundId, 0.0f);

                const std::string music = PlayerMusicManager::getFlourishSoundPath(getSongPlaying(), flourishIndex);
                if (!music.empty())
                    m_soundId = audio().attachSound(music.c_str(), m_creatureObject.getPointer());
            }
        }
        else
        {
            // flourish 0 with audio: a pause (a silent main loop)
            --m_consecutiveFlourishCount;
            if (m_consecutiveFlourishCount < 1)
                m_consecutiveFlourishCount = 1;

            startParticleSystem(PlayerMusicManager::getMusicParticleSystemPath(PlayerMusicManager::PT_musicPaused));

            audio().setAutoDelete(m_soundId, true);
            audio().stopSound(m_soundId, 0.0f);

            const std::string music = PlayerMusicManager::getMainLoopSoundPath(getSongPlaying());
            if (!music.empty())
            {
                m_soundId = audio().attachSound(music.c_str(), m_creatureObject.getPointer());
                audio().setSoundVolume(m_soundId, 0.0f);
            }
        }
    }

    audio().setCurrentSoundTime(m_soundId, 0);
}

// something is queued and the first entry is a real flourish
bool PlayerMusicManager::Musician::isAboutToPerformFlourish() const
{
    return !m_queuedFlourishes->empty() && m_queuedFlourishes->front() > 0;
}

bool PlayerMusicManager::Musician::isPerforming() const
{
    return m_creatureObject.getPointer() != nullptr && m_creatureObject->getPerformanceType() != 0;
}

int PlayerMusicManager::Musician::getQueuedFlourishCount() const
{
    return static_cast<int>(m_queuedFlourishes->size());
}

int PlayerMusicManager::Musician::getSongPlaying() const
{
    return m_creatureObject->getPerformanceType() - 1;
}

bool PlayerMusicManager::Musician::isStartingPerformance() const
{
    if (isPlayingOutro() || !isPerforming() || isParticleSystemEnabled())
        return false;
    return PlayerMusicManager::getInstrumentId(m_creatureObject->getPerformanceType()) > 0;
}

int PlayerMusicManager::Musician::getSampleTime() const
{
    int milliSecond = 0;
    audio().getCurrentSoundTime(m_soundId, milliSecond);
    return milliSecond;
}

CreatureObject *PlayerMusicManager::Musician::getCreatureObject() const
{
    return m_creatureObject.getPointer();
}

const SoundId &PlayerMusicManager::Musician::getSoundId() const
{
    return m_soundId;
}

// 1 (the outro) clears the queue first; nothing is queued once the outro plays
void PlayerMusicManager::Musician::addFlourish(int flourishIndex)
{
    if (flourishIndex == -1)
        m_queuedFlourishes->clear();
    if (!isPlayingOutro())
        m_queuedFlourishes->push_back(flourishIndex);
}

void PlayerMusicManager::Musician::stopPlaying()
{
    m_playingOutro = true;
    audio().setAutoDelete(m_soundId, true);
    audio().stopSound(m_soundId, 0.0f);

    m_particleSystem1.setAllowDelete(true);
    m_particleSystem2.setAllowDelete(true);
    m_particleSystem1.setEnabled(false);
    m_particleSystem2.setEnabled(false);

    m_queuedFlourishes->clear();

    if (CreatureObject *const creature = m_creatureObject.getPointer())
    {
        creature->setVisualPosture(CreatureObject::P_upright);
        if (PerformanceExternals::hooks().getPlayerCreature() == creature)               // Game::getPlayerCreature
            creature->setServerPosture(CreatureObject::P_upright);
    }
}

bool PlayerMusicManager::Musician::isPlayingOutro() const
{
    return m_playingOutro;
}
