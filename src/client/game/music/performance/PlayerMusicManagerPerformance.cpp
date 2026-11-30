// PlayerMusicManagerPerformance.cpp -- see PlayerMusicManagerPerformance.h.
#include "PlayerMusicManagerPerformance.h"

#include "CreatureObject.h"
#include "MusicExternals.h"
#include "NetworkIdManager.h"
#include "PerformanceExternals.h"
#include "PerformanceTimer.h"
#include "PlayerMusicManagerMusician.h"
#include "PlayerMusicManagerParticleSystem.h"
#include "X87Precision.h"

#include <map>
#include <set>

namespace
{
    typedef PlayerMusicManager::Musician Musician;
    typedef std::set<Musician *> Musicians;
    typedef std::map<const CreatureObject *, PlayerMusicManager::ParticleSystem *> PerformanceParticleSystems;

    Musicians s_musicians;
    Musicians s_removeMusicians;
    PerformanceParticleSystems s_performanceParticleSystem;
    std::set<CreatureObject *> s_listenerGroupMembers;
    bool s_sampleFinished = true;
    PerformanceTimer *s_sampleFinishedTime = nullptr;
    float s_startPerformanceTimer = 0.0f;
    bool s_installed = false;

    PerformanceExternals::AudioHooks &audio() { return PerformanceExternals::audio(); }

    PerformanceTimer &timer()
    {
        if (!s_sampleFinishedTime)
            s_sampleFinishedTime = new PerformanceTimer;
        return *s_sampleFinishedTime;
    }

    // PerformanceTimer::getSplitTime: the seconds since start without stopping the timer, compared unrounded (float10 in ST0) with 5.0 / 10.0
    double splitTime()
    {
        return timer().getSplitTime();
    }

    void destroyMusician(Musician *musician)
    {
        delete musician;
    }

    void addMusician(CreatureObject *creature)
    {
        if (creature == nullptr)
            return;
        for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
            if ((*i)->getCreatureObject() == creature)
                return;
        s_musicians.insert(new Musician(creature));
        // the "not listening" effect is switched off for a musician we listen to
        const PerformanceParticleSystems::iterator found = s_performanceParticleSystem.find(creature);
        if (found != s_performanceParticleSystem.end())
            found->second->setEnabled(false);
    }

    void startMusic()
    {
        CreatureObject *const player = PerformanceExternals::hooks().getPlayerCreature();
        SoundId silentSoundId;
        if (player != nullptr)
        {
            // a silent sound lets clientAudio settle before the band starts
            silentSoundId = audio().attachSound("player_music/sound/no_sound.snd", player);
            audio().setSoundVolume(silentSoundId, 0.0f);
            audio().alterListener();
        }
        for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
        {
            Musician &musician = **i;
            if (musician.isPerforming())
            {
                musician.startPlaying();
                audio().setEndOfSampleCallBack(musician.getSoundId(), &PlayerMusicManagerPerformance::sampleFinished);
            }
        }
        audio().alterListener();
        audio().stopSound(silentSoundId, 0.0f);
    }

    void nextFrame()
    {
        bool musicianIsFlourishing = false;
        for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
        {
            if ((*i)->isAboutToPerformFlourish())
            {
                musicianIsFlourishing = true;
                break;
            }
        }

        CreatureObject *const player = PerformanceExternals::hooks().getPlayerCreature();
        SoundId silentSoundId;
        if (player != nullptr)
        {
            silentSoundId = audio().attachSound("player_music/sound/no_sound.snd", player);
            audio().setSoundVolume(silentSoundId, 0.0f);
            audio().alterListener();
        }
        for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
        {
            Musician &musician = **i;
            if (musician.isPerforming())
            {
                musician.nextFrame(musicianIsFlourishing);
                if (!musician.isPlayingOutro())
                    audio().setEndOfSampleCallBack(musician.getSoundId(), &PlayerMusicManagerPerformance::sampleFinished);
            }
        }
        audio().alterListener();
        audio().stopSound(silentSoundId, 0.0f);
    }

    // PlayerMusicManager::remove
    void removePerformance()
    {
        PlayerMusicManagerPerformance::sampleFinished();
        while (!s_musicians.empty())
        {
            Musician *const musician = *s_musicians.begin();
            s_musicians.erase(s_musicians.begin());
            destroyMusician(musician);
        }
        s_removeMusicians.clear();
        while (!s_performanceParticleSystem.empty())
        {
            PlayerMusicManager::ParticleSystem *const particleSystem = s_performanceParticleSystem.begin()->second;
            s_performanceParticleSystem.erase(s_performanceParticleSystem.begin());
            delete particleSystem;
        }
        s_listenerGroupMembers.clear();
        delete s_sampleFinishedTime;
        s_sampleFinishedTime = nullptr;
        s_sampleFinished = true;
        s_startPerformanceTimer = 0.0f;
        s_installed = false;
    }

    // the common tail of checkStatus: erase the musician, its creature gets the "not listening" effect back
    void removeFromBand(Musician *musician)
    {
        const PerformanceParticleSystems::iterator found = s_performanceParticleSystem.find(musician->getCreatureObject());
        if (found != s_performanceParticleSystem.end())
            found->second->setEnabled(true);
        s_musicians.erase(musician);
        destroyMusician(musician);
    }
}

void PlayerMusicManagerPerformance::install()
{
    if (s_installed)
        return;
    s_installed = true;
    MusicExternals::setPerformanceRemoveHook(&removePerformance);
    delete s_sampleFinishedTime;
    s_sampleFinishedTime = new PerformanceTimer;
    s_sampleFinishedTime->start();
}

PlayerMusicManagerPerformance::State PlayerMusicManagerPerformance::getState()
{
    State state;
    state.musicianCount = static_cast<int>(s_musicians.size());
    state.performanceParticleSystemCount = static_cast<int>(s_performanceParticleSystem.size());
    state.listenerGroupMemberCount = static_cast<int>(s_listenerGroupMembers.size());
    state.sampleFinished = s_sampleFinished;
    state.startPerformanceTimer = s_startPerformanceTimer;
    return state;
}

const PlayerMusicManager::Musician *PlayerMusicManagerPerformance::findMusician(const CreatureObject *creature)
{
    for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
        if ((*i)->getCreatureObject() == creature)
            return *i;
    return nullptr;
}

const PlayerMusicManager::ParticleSystem *PlayerMusicManagerPerformance::findPerformanceParticleSystem(const CreatureObject *creature)
{
    const PerformanceParticleSystems::const_iterator found = s_performanceParticleSystem.find(creature);
    return found != s_performanceParticleSystem.end() ? found->second : nullptr;
}

void PlayerMusicManagerPerformance::sampleFinished()
{
    s_sampleFinished = true;
    timer().start();
}

void PlayerMusicManager::queueFlourish(const CreatureObject *creatureObject, int flourishIndex)
{
    for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
    {
        if (creatureObject == (*i)->getCreatureObject())
        {
            (*i)->addFlourish(flourishIndex);
            return;
        }
    }
}

void PlayerMusicManager::alter(float deltaTime)
{
    // the musicians whose creature is gone
    s_removeMusicians.clear();
    for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
        if ((*i)->getCreatureObject() == nullptr)
            s_removeMusicians.insert(*i);
    for (Musicians::const_iterator i = s_removeMusicians.begin(); i != s_removeMusicians.end(); ++i)
    {
        s_musicians.erase(*i);
        destroyMusician(*i);
    }

    if (!s_removeMusicians.empty() && s_musicians.empty())
    {
        // the last musician is gone
        s_startPerformanceTimer = 0.0f;
        PlayerMusicManagerPerformance::sampleFinished();
    }
    else if (!s_musicians.empty() && s_sampleFinished)
    {
        s_sampleFinished = false;

        // the other end of sample callbacks are not wanted: one musician finished already
        for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
            audio().setEndOfSampleCallBack((*i)->getSoundId(), nullptr);

        // a musician that plays already (not just starting) means the band is going
        bool bandIsStartingPerformance = true;
        for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
        {
            if ((*i)->isPerforming() && !(*i)->isStartingPerformance())
            {
                bandIsStartingPerformance = false;
                break;
            }
        }

        // the first performing musician decides what the whole band does
        for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
        {
            if ((*i)->isPerforming())
            {
                if (bandIsStartingPerformance)
                {
                    // two seconds for all the clients to get in sync.  The original does fld timer; fadd dt; fst timer; fcomp 2.0 -- the register sum (rounded to the
                    // precision control: 24 bits in the retail client, 53 in the unit tests) is compared, the float is only what is stored
                    const X87::Rounder q;
                    const double sum = q(static_cast<double>(s_startPerformanceTimer) + static_cast<double>(deltaTime));
                    s_startPerformanceTimer = static_cast<float>(sum);
                    if (sum <= 2.0)
                        s_sampleFinished = true;
                    else
                        startMusic();
                }
                else
                {
                    s_startPerformanceTimer = 0.0f;
                    nextFrame();
                }
                break;
            }
        }
    }

    for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
        if ((*i)->isPerforming())
            (*i)->alter(deltaTime);

    // one finished performance particle system per call is removed
    for (PerformanceParticleSystems::iterator i = s_performanceParticleSystem.begin(); i != s_performanceParticleSystem.end(); ++i)
    {
        if (i->second->isDeletable())
        {
            PlayerMusicManager::ParticleSystem *const particleSystem = i->second;
            s_performanceParticleSystem.erase(i);
            delete particleSystem;
            break;
        }
    }

    // an end of sample that never came: without clientAudio after 5 seconds, with musicians after 10
    if ((!audio().isEnabled() && splitTime() > 5.0) || (!s_musicians.empty() && splitTime() > 10.0))
    {
        timer().start();
        s_sampleFinished = true;
    }
}

void PlayerMusicManager::startPerformance(CreatureObject &musician)
{
    const int performanceType = musician.getPerformanceType();
    if (performanceType > 0 && performanceType <= getNumberOfSongs())
    {
        // every musician gets the "playing, but not listened to" effect
        if (s_performanceParticleSystem.find(&musician) == s_performanceParticleSystem.end())
        {
            ParticleSystem *const particleSystem = new ParticleSystem;
            particleSystem->create(&musician, getMusicParticleSystemPath(PT_musicNotListening));
            particleSystem->setAllowDelete(false);
            particleSystem->setEnabled(true);
            s_performanceParticleSystem.insert(std::make_pair(static_cast<const CreatureObject *>(&musician), particleSystem));
        }

        // does the local player hear it?
        if (CreatureObject *const player = PerformanceExternals::hooks().getPlayerCreature())
            checkStatus(player);
    }
}

void PlayerMusicManager::stopPerformance(CreatureObject &musician)
{
    if (CreatureObject *const player = PerformanceExternals::hooks().getPlayerCreature())
        checkStatus(player);

    const PerformanceParticleSystems::iterator found = s_performanceParticleSystem.find(&musician);
    if (found != s_performanceParticleSystem.end())
    {
        found->second->setAllowDelete(true);
        found->second->setEnabled(false);
    }
}

void PlayerMusicManager::checkStatus(const CreatureObject *creatureObject)
{
    if (creatureObject == nullptr)
        return;

    const NetworkId &listenTarget = creatureObject->getPerformanceListenTarget();
    if (!listenTarget.isValid())
    {
        // not listening to anyone: the whole band goes away
        const bool musiciansExisted = !s_musicians.empty();
        while (!s_musicians.empty())
            removeFromBand(*s_musicians.begin());
        if (musiciansExisted)
            PlayerMusicManagerPerformance::sampleFinished();
        s_listenerGroupMembers.clear();
        return;
    }

    CreatureObject *const target = dynamic_cast<CreatureObject *>(NetworkIdManager::getObjectById(listenTarget));
    if (target == nullptr)
        return;

    CreatureObject::getGroupMembers(*target, s_listenerGroupMembers);

    // the musicians that left the group, stopped or have no creature any more
    s_removeMusicians.clear();
    const int songCount = getNumberOfSongs();
    for (Musicians::const_iterator i = s_musicians.begin(); i != s_musicians.end(); ++i)
    {
        CreatureObject *const musicianCreature = (*i)->getCreatureObject();
        if (musicianCreature != nullptr)
        {
            if (s_listenerGroupMembers.find(musicianCreature) == s_listenerGroupMembers.end() || musicianCreature->getPerformanceType() > songCount || !(*i)->isPerforming())
                s_removeMusicians.insert(*i);
        }
        else
            s_removeMusicians.insert(*i);
    }
    for (Musicians::const_iterator i = s_removeMusicians.begin(); i != s_removeMusicians.end(); ++i)
        removeFromBand(*i);

    if (!s_removeMusicians.empty() && s_musicians.empty())
        PlayerMusicManagerPerformance::sampleFinished();

    // new musicians of the group
    for (std::set<CreatureObject *>::const_iterator i = s_listenerGroupMembers.begin(); i != s_listenerGroupMembers.end(); ++i)
    {
        CreatureObject *const groupMember = *i;
        if (groupMember != nullptr)
        {
            const int performanceType = groupMember->getPerformanceType();
            if (performanceType > 0 && performanceType <= songCount)
                addMusician(groupMember);
        }
    }
}
