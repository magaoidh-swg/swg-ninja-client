// SetupClientParticle.cpp -- see SetupClientParticle.h for the order of the installs.
#include "SetupClientParticle.h"

#include "ConfigClientParticle.h"
#include "LightningAppearanceTemplate.h"
#include "LightningAppearance.h"
#include "ParticleAttachment.h"
#include "ParticleEffectAppearance.h"
#include "ParticleEffectAppearanceTemplate.h"
#include "ParticleEmitter.h"
#include "ParticleEmitterGroup.h"
#include "ParticleManager.h"
#include "ParticleMesh.h"
#include "ParticleQuad.h"
#include "SwooshAppearance.h"
#include "SwooshAppearanceTemplate.h"

namespace
{
    SetupClientParticle::AddNotificationsFunction s_addNotificationsFunction = nullptr;
    bool s_installed = false;
}

void SetupClientParticle::install(const ConfigFile *config)
{
    ParticleEffectAppearanceTemplate::install();
    ParticleEmitterGroup::install();
    ParticleEmitter::install();
    ParticleMesh::install();
    ParticleQuad::install();
    ParticleAttachment::install();
    ConfigClientParticle::setParticlesEnabledHook(&ParticleManager::setParticlesEnabled);   // reached from ConfigClientParticle::install
    ConfigClientParticle::install(config);
    ParticleManager::install();
    ParticleEffectAppearance::install();
    LightningAppearanceTemplate::install();
    LightningAppearance::install();
    SwooshAppearanceTemplate::install();
    SwooshAppearance::install();
    s_installed = true;
}

void SetupClientParticle::remove()
{
    ParticleManager::remove();
    s_installed = false;
}

bool SetupClientParticle::isInstalled() { return s_installed; }

// the default function (itself) is not stored
void SetupClientParticle::setAddNotificationsFunction(AddNotificationsFunction function) { s_addNotificationsFunction = function; }

void SetupClientParticle::addNotifications(Object &object)
{
    if (s_addNotificationsFunction)
        s_addNotificationsFunction(object);
}
