// PlayerMusicManagerParticleSystem.cpp -- see PlayerMusicManagerParticleSystem.h.
#include "PlayerMusicManagerParticleSystem.h"

#include "Appearance.h"
#include "CreatureObject.h"
#include "Object.h"
#include "ParticleEffectAppearance.h"
#include "PerformanceExternals.h"

#include <cstring>

PlayerMusicManager::ParticleSystem::ParticleSystem()
    : m_parentObject(), m_particleObject(), m_particleEffectAppearance(nullptr), m_allowDelete(true)
{
}

// the particle object leaves its parent, is deleted through its virtual destructor, the watchers are released
PlayerMusicManager::ParticleSystem::~ParticleSystem()
{
    if (m_parentObject.getPointer() != nullptr && m_particleObject.getPointer() != nullptr)
        m_particleObject->detachFromObjectKeepCell();
    if (Object *const particleObject = m_particleObject.getPointer())
    {
        m_particleObject = nullptr;
        delete particleObject;
    }
    m_parentObject = nullptr;
    m_particleEffectAppearance = nullptr;
}

void PlayerMusicManager::ParticleSystem::create(CreatureObject *parentObject, const std::string &path)
{
    m_parentObject = parentObject;
    if (m_parentObject.getPointer() == nullptr)
        return;

    setAllowDelete(false);

    if (m_particleObject.getPointer() == nullptr)
    {
        Object *const particleObject = new Object();                                    // operator new(0xa0)
        m_particleObject = particleObject;
        PerformanceExternals::hooks().addObjectNotifications(*particleObject);          // RenderWorld::addObjectNotifications
        m_parentObject->addChildObject_o(particleObject);
    }

    // the same effect again is only switched back on: the template name is compared with the requested path (length, then bytes)
    const char *const currentName = m_particleEffectAppearance ? m_particleEffectAppearance->getAppearanceTemplateName() : nullptr;
    if (m_particleEffectAppearance != nullptr && currentName != nullptr && path.size() == std::strlen(currentName) && std::memcmp(currentName, path.data(), path.size()) == 0)
    {
        m_particleEffectAppearance->setEnabled(true);
    }
    else
    {
        Appearance *const appearance = PerformanceExternals::hooks().createParticleAppearance(path.c_str());
        m_particleEffectAppearance = ParticleEffectAppearance::asParticleEffectAppearance(appearance);
        m_particleObject->setAppearance(m_particleEffectAppearance);
    }

    if (m_particleEffectAppearance != nullptr)
    {
        m_particleEffectAppearance->setAutoDelete(false);
        m_particleEffectAppearance->setEnabled(true);
    }
}

// only with a particle object and an effect
void PlayerMusicManager::ParticleSystem::setEnabled(bool enabled)
{
    if (m_particleObject.getPointer() != nullptr && m_particleEffectAppearance != nullptr)
        m_particleEffectAppearance->setEnabled(enabled);
}

bool PlayerMusicManager::ParticleSystem::isEnabled() const
{
    if (m_particleObject.getPointer() != nullptr && m_particleEffectAppearance != nullptr)
        return m_particleEffectAppearance->isEnabled();
    return false;
}

// the template name of the effect, empty without one
std::string PlayerMusicManager::ParticleSystem::getParticleSystemPath() const
{
    std::string result;
    if (m_particleObject.getPointer() != nullptr && m_particleEffectAppearance != nullptr)
    {
        const char *const name = m_particleEffectAppearance->getAppearanceTemplateName();
        if (name != nullptr)
            result = name;
    }
    return result;
}

// true without an effect; with one only when deletion is allowed and the effect says so
bool PlayerMusicManager::ParticleSystem::isDeletable() const
{
    if (m_particleObject.getPointer() != nullptr && m_particleEffectAppearance != nullptr)
        return m_allowDelete ? m_particleEffectAppearance->isDeletable() : false;
    return true;
}

void PlayerMusicManager::ParticleSystem::setAllowDelete(bool allowDelete)
{
    m_allowDelete = allowDelete;
}
