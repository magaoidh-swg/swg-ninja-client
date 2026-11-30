// ClientEffectManager.cpp -- see ClientEffectManager.h.
#include "ClientEffectManager.h"

#include "Appearance.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectExternals.h"
#include "ClientEffectTemplateList.h"
#include "ClientWorld.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Floor.h"
#include "FloorLocator.h"
#include "Light.h"
#include "Object.h"
#include "ParticleEffectAppearance.h"
#include "Plane.h"
#include "Transform.h"
#include "Watcher.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace
{
    const float s_maxAllowedTime = 30.0f;     // -30.0 in the soft terminate test of sendHeartbeat

    // 0x58 bytes in the original (MemoryBlockManager element size)
    struct ManagedParticleSystem
    {
        Watcher<Object> particleSystem;      // +0
        Watcher<Object> owner;               // +8
        CrcLowerString  hardpoint;           // +0x10
        float           time;                // +0x20
        Transform       transform;           // +0x24
        bool            softParticleTerminate;   // +0x54
        ManagedParticleSystem() : time(0.0f), softParticleTerminate(false) {}
    };

    // 0x54 bytes in the original
    struct ManagedLight
    {
        Watcher<Light>  light;               // +0
        Watcher<Object> owner;               // +8
        CrcLowerString  hardpoint;           // +0x10
        float           time;                // +0x20
        Transform       transform;           // +0x24
        ManagedLight() : time(0.0f) {}
    };

    typedef std::vector<ManagedLight *> LightList;
    typedef std::vector<ManagedParticleSystem *> ParticleList;
    typedef std::vector<std::pair<float, Shader *> > ShaderList;

    LightList    s_lights;
    ParticleList s_particleSystems;
    ShaderList   s_shaders;
    bool         s_installed = false;

    // The transform of the hardpoint on the owner, or the stored transform when no hardpoint is named.  Returns false when the named hardpoint is
    // missing (the effect is then left where it is).
    bool resolveHardpointTransform(const Object &owner, const CrcLowerString &hardpoint, const Transform &storedTransform, Transform &out)
    {
        const Appearance *const appearance = owner.getAppearance();
        if (!hardpoint.isEmpty())
        {
            // the original calls through the owner's appearance without a null test (a hardpoint effect needs an appearance on the owner)
            if (!appearance || !appearance->findHardpoint(hardpoint, out))
                return false;
        }
        else
            out = storedTransform;
        return true;
    }

    void deleteParticleObject(Object *particleSystem)
    {
        delete particleSystem;
    }
}

void ClientEffectManager::install()
{
    s_installed = true;     // the Listener of the original is created here: see handlePlayClientEffect*
    ExitChain::add(remove, "ClientEffectManager::remove", 0, false);
}

// the managed records go away, the light / particle objects themselves are left to the world
void ClientEffectManager::remove()
{
    for (LightList::iterator i = s_lights.begin(); i != s_lights.end(); ++i)
        delete *i;
    for (ParticleList::iterator i = s_particleSystems.begin(); i != s_particleSystems.end(); ++i)
        delete *i;
    s_lights.clear();
    s_particleSystems.clear();
    s_shaders.clear();
    s_installed = false;
}

bool ClientEffectManager::isInstalled() { return s_installed; }

bool ClientEffectManager::playClientEffect(const CrcString &clientEffectName, Object *object, const CrcLowerString &hardpoint)
{
    if (object)
    {
        ClientEffect *const effect = ClientEffectTemplateList::createClientEffect(clientEffectName, object, hardpoint);
        if (effect)
        {
            effect->execute();
            delete effect;
            return true;
        }
    }
    return false;
}

bool ClientEffectManager::playClientEffect(const CrcLowerString &clientEffectName, Object *object, const Transform &transform)
{
    if (object)
    {
        ClientEffect *const effect = ClientEffectTemplateList::createClientEffect(clientEffectName, object, transform);
        if (effect)
        {
            effect->execute();
            delete effect;
            return true;
        }
    }
    return false;
}

bool ClientEffectManager::playClientEffect(const CrcLowerString &clientEffectName, const CellProperty *cell, const Vector &location, const Vector &up)
{
    if (cell)
    {
        ClientEffect *const effect = ClientEffectTemplateList::createClientEffect(clientEffectName, cell, location, up);
        if (effect)
        {
            effect->execute();
            delete effect;
            return true;
        }
    }
    return false;
}

void ClientEffectManager::addManagedLight(Light *light, Object *owner, const CrcLowerString &hardpoint, const Transform &transform, float time)
{
    ManagedLight *const ml = new ManagedLight;
    ml->light = light;
    ml->owner = owner;
    ml->hardpoint = hardpoint;
    ml->time = time;
    ml->transform = transform;
    s_lights.push_back(ml);
}

void ClientEffectManager::addManagedParticleSystem(Object *particleSystem, Object *owner, const CrcLowerString &hardpoint, const Transform &transform, float time, bool softParticleTerminate)
{
    ManagedParticleSystem *const mps = new ManagedParticleSystem;
    mps->particleSystem = particleSystem;
    mps->owner = owner;
    mps->hardpoint = hardpoint;
    mps->time = time;
    mps->transform = transform;
    mps->softParticleTerminate = softParticleTerminate;
    s_particleSystems.push_back(mps);
}

void ClientEffectManager::addManagerShader(Shader *shader, float time)
{
    s_shaders.push_back(std::make_pair(time, shader));
}

void ClientEffectManager::sendHeartbeat(float timeElapsed)
{
    //-- manually update each particle system that is attached to an object
    for (ParticleList::iterator it = s_particleSystems.begin(); it != s_particleSystems.end(); ++it)
    {
        ManagedParticleSystem &mps = **it;
        if (!mps.owner.getPointer() || !mps.particleSystem.getPointer())
            continue;

        Transform hardpointToObjectTransform;
        if (!resolveHardpointTransform(*mps.owner.getPointer(), mps.hardpoint, mps.transform, hardpointToObjectTransform))
            continue;

        Object &particle = *mps.particleSystem.getPointer();
        particle.setPosition_p(Vector(0.0f, 0.0f, 0.0f));
        particle.setTransform_o2p(hardpointToObjectTransform);
        particle.setTransform_a2w(hardpointToObjectTransform);
    }

    //-- manually update each light that is attached to an object
    for (LightList::iterator it = s_lights.begin(); it != s_lights.end(); ++it)
    {
        ManagedLight &ml = **it;
        if (!ml.owner.getPointer() || !ml.light.getPointer())
            continue;

        Transform hardpointToObjectTransform;
        if (!resolveHardpointTransform(*ml.owner.getPointer(), ml.hardpoint, ml.transform, hardpointToObjectTransform))
            continue;

        Light &light = *ml.light.getPointer();
        light.setPosition_p(Vector(0.0f, 0.0f, 0.0f));
        light.setTransform_o2p(hardpointToObjectTransform);
    }

    //-- age the lights, remove the expired ones
    {
        size_t n = s_lights.size();
        size_t i = 0;
        while (i < n)
        {
            ManagedLight *const ml = s_lights[i];
            ml->time -= timeElapsed;
            if (!ml->light.getPointer() || ml->time <= 0.0f)
            {
                Light *const light = ml->light.getPointer();
                if (light && light->isInWorld())
                {
                    ClientWorld::removeLight(light, false);
                    delete light;
                }
                delete ml;
                s_lights.erase(s_lights.begin() + static_cast<std::ptrdiff_t>(i));
                --n;
            }
            else
                ++i;
        }
    }

    //-- age the particle systems, remove the expired ones
    {
        size_t n = s_particleSystems.size();
        size_t i = 0;
        while (i < n)
        {
            ManagedParticleSystem *const mps = s_particleSystems[i];
            mps->time -= timeElapsed;

            bool keep = true;
            if (mps->time <= 0.0f)
            {
                keep = false;
                if (mps->softParticleTerminate && mps->particleSystem.getPointer())
                {
                    ParticleEffectAppearance *const pea = ParticleEffectAppearance::asParticleEffectAppearance(mps->particleSystem->getAppearance());
                    if (pea)
                    {
                        if (pea->isEnabled())
                        {
                            //-- disable it first and give the particles time to die out
                            pea->setEnabled(false);
                            keep = true;
                        }
                        else if (mps->time > -s_maxAllowedTime)
                        {
                            if (!pea->isDeletable())
                                keep = true;
                        }
                        // else: killed after 30 seconds (the original also asks isInfiniteLooping for a warning that is compiled out)
                    }
                }
            }

            if (keep)
            {
                ++i;
            }
            else
            {
                Object *const particle = mps->particleSystem.getPointer();
                if (particle)
                    deleteParticleObject(particle);
                delete mps;
                s_particleSystems.erase(s_particleSystems.begin() + static_cast<std::ptrdiff_t>(i));
                --n;
            }
        }
    }
}

void ClientEffectManager::removeAllClientEffectsForObject(const Object *object)
{
    ParticleList::iterator it = s_particleSystems.begin();
    while (it != s_particleSystems.end())
    {
        ManagedParticleSystem *const mps = *it;
        if (!mps || mps->owner.getPointer() != object)
        {
            ++it;
            continue;
        }
        Object *const particle = mps->particleSystem.getPointer();
        if (particle && particle->isInWorld())
        {
            particle->removeFromWorld();              // virtual slot 3
            delete particle;
        }
        delete mps;
        it = s_particleSystems.erase(it);
    }
}

void ClientEffectManager::transferOwnerShipOfAllClientEffects(Object *previousOwner, Object *newOwner, const Plane *partition, bool reparentObjects)
{
    if (newOwner == previousOwner)
        return;

    for (ParticleList::iterator it = s_particleSystems.begin(); it != s_particleSystems.end(); ++it)
    {
        ManagedParticleSystem &mps = **it;
        if (mps.owner.getPointer() != previousOwner || !mps.particleSystem.getPointer())
            continue;
        if (partition && !(0.0f <= partition->computeDistanceTo(mps.transform.getPosition_p())))
            continue;

        mps.owner = newOwner;

        Object *const particle = mps.particleSystem.getPointer();
        if (reparentObjects && particle && particle->getParent() == previousOwner)
        {
            ParticleEffectAppearance *const pea = ParticleEffectAppearance::asParticleEffectAppearance(particle->getAppearance());
            if (pea)
                pea->setRestartOnRemoveFromWorld(false);
            particle->detachFromObjectKeepCell();
            newOwner->addChildObject_o(particle);
            if (pea)
                pea->setRestartOnRemoveFromWorld(true);
        }
    }

    for (LightList::iterator it = s_lights.begin(); it != s_lights.end(); ++it)
    {
        ManagedLight &ml = **it;
        if (ml.owner.getPointer() != previousOwner || !ml.light.getPointer())
            continue;
        if (partition && !(0.0f <= partition->computeDistanceTo(ml.transform.getPosition_p())))
            continue;

        ml.owner = newOwner;

        Light *const light = ml.light.getPointer();
        if (reparentObjects && light && light->getParent() == previousOwner)
        {
            light->detachFromObjectKeepCell();
            newOwner->addChildObject_o(light);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// Listener::receiveMessage

bool ClientEffectManager::handlePlayClientEffectObject(const std::string &effectName, const std::string &hardpoint, Object *object)
{
    const CrcLowerString name(effectName.c_str());
    const CrcLowerString hardpointName(hardpoint.c_str());
    return playClientEffect(name, object, hardpointName);
}

bool ClientEffectManager::handlePlayClientEffectObjectTransform(const std::string &effectName, const Transform &transform, Object *object)
{
    const CrcLowerString name(effectName.c_str());
    return playClientEffect(name, object, transform);
}

bool ClientEffectManager::handlePlayClientEffectLoc(const std::string &effectName, const Vector &location, float terrainDelta, bool cellIsWorld, Object *cellObject)
{
    ClientEffectExternals::Hooks &hooks = ClientEffectExternals::hooks();
    CellProperty *cellProperty = CellProperty::getWorldCellProperty();
    Vector playLoc(0.0f, 0.0f, 0.0f);

    if (cellIsWorld)
    {
        if (hooks.isSpace())
        {
            //-- space: the message position as is (no terrain, no delta)
            playLoc = location;
        }
        else
        {
            //-- exterior: put the effect on the terrain (the original does nothing special when there is no terrain: it plays at the origin)
            float terrainHeight = 0.0f;
            if (hooks.getTerrainHeight(location, terrainHeight))   // TerrainObject::getInstance -> getHeight
            {
                playLoc.x = location.x;
                playLoc.y = terrainDelta + terrainHeight;
                playLoc.z = location.z;
            }
        }
    }
    else
    {
        if (!cellObject)
            return false;
        CellProperty *const objectCell = cellObject->getCellProperty();
        if (!objectCell)
            return false;
        const Floor *const floor = static_cast<const Floor *>(static_cast<const CellProperty *>(objectCell)->getFloor());
        if (!floor)
            return false;
        FloorLocator outLoc;
        floor->dropTest(location, outLoc);
        const Vector ground = outLoc.getPosition_p();
        playLoc.x = location.x;
        playLoc.y = terrainDelta + ground.y;
        playLoc.z = location.z;
        cellProperty = objectCell;
    }

    const CrcLowerString name(effectName.c_str());
    return playClientEffect(name, cellProperty, playLoc, Vector::unitY);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// test support

int ClientEffectManager::getManagedParticleSystemCount() { return static_cast<int>(s_particleSystems.size()); }
int ClientEffectManager::getManagedLightCount() { return static_cast<int>(s_lights.size()); }
int ClientEffectManager::getManagedShaderCount() { return static_cast<int>(s_shaders.size()); }
Object *ClientEffectManager::getManagedParticleSystemObject(int index) { return s_particleSystems[static_cast<size_t>(index)]->particleSystem.getPointer(); }
Light *ClientEffectManager::getManagedLightObject(int index) { return s_lights[static_cast<size_t>(index)]->light.getPointer(); }
float ClientEffectManager::getManagedParticleSystemTime(int index) { return s_particleSystems[static_cast<size_t>(index)]->time; }
float ClientEffectManager::getManagedLightTime(int index) { return s_lights[static_cast<size_t>(index)]->time; }
bool ClientEffectManager::getManagedParticleSystemSoftTerminate(int index) { return s_particleSystems[static_cast<size_t>(index)]->softParticleTerminate; }
