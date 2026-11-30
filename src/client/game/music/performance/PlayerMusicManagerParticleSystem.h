// PlayerMusicManagerParticleSystem.h -- PlayerMusicManager::ParticleSystem: one particle effect (a child object with a ParticleEffectAppearance) that follows a musician.
//
#ifndef SWG_CLIENT_GAME_MUSIC_PERFORMANCE_PLAYERMUSICMANAGERPARTICLESYSTEM_H
#define SWG_CLIENT_GAME_MUSIC_PERFORMANCE_PLAYERMUSICMANAGERPARTICLESYSTEM_H

#include "PlayerMusicManager.h"
#include "Watcher.h"

#include <string>

class CreatureObject;
class Object;
class ParticleEffectAppearance;

class PlayerMusicManager::ParticleSystem
{
public:
    ParticleSystem();
    ~ParticleSystem();

    void create(CreatureObject *parentObject, const std::string &path);
    void setEnabled(bool enabled);
    void setAllowDelete(bool allowDelete);

    bool isEnabled() const;
    bool isDeletable() const;
    bool isAllowDelete() const { return m_allowDelete; }
    std::string getParticleSystemPath() const;

    Object *getParticleObject() const { return m_particleObject.getPointer(); }
    ParticleEffectAppearance *getParticleEffectAppearance() const { return m_particleEffectAppearance; }

private:
    ParticleSystem(const ParticleSystem &);
    ParticleSystem &operator=(const ParticleSystem &);

    Watcher<CreatureObject> m_parentObject;                                 // +0x00
    Watcher<Object> m_particleObject;                                       // +0x08
    ParticleEffectAppearance *m_particleEffectAppearance;                   // +0x10
    bool m_allowDelete;                                                     // +0x14
};

#if defined(_M_IX86)
static_assert(sizeof(PlayerMusicManager::ParticleSystem) == 0x18, "ParticleSystem is 0x18 bytes (allocates 0x18)");
#endif

#endif
