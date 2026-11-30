// VehicleHoverDynamicsClient.cpp -- see VehicleHoverDynamicsClient.h.  Transcribed from the assembly.
#include "VehicleHoverDynamicsClient.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "Audio.h"
#include "AudioTypes.h"
#include "BoxExtent.h"
#include "ClientController.h"
#include "ClientObjectExternals.h"
#include "ContainedByProperty.h"
#include "CreatureController.h"
#include "ClientDataFile.h"
#include "ClientDataFileParts.h"
#include "ClientDataTemplateList.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "CrcStrings.h"
#include "ObjectAudioAdapter.h"
#include "Object.h"
#include "ParticleEffectAppearance.h"
#include "RenderWorld.h"
#include "SkeletalAppearance2.h"
#include "Sound2d.h"
#include "TangibleObject.h"
#include "TerrainObject.h"
#include "Vector.h"
#include "X87Math.h"

#include <cmath>
#include <string>

using X87Math::d;
using X87Math::f;

namespace { inline double di(int v) { return static_cast<double>(v); } }   // fild

namespace
{
    CreatureObject *asCreature(Object *object)
    {
        ClientObject *const clientObject = object ? object->asClientObject() : 0;
        return clientObject ? clientObject->asCreatureObject() : 0;
    }

    // the container of an object as a ClientObject
    Object *containedByObject(const Object &object)
    {
        const ContainedByProperty *const property = object.getContainedByProperty();
        return property ? property->getContainedBy() : 0;
    }

    ParticleEffectAppearance *particlesOf(Object *object)
    {
        return object ? ParticleEffectAppearance::asParticleEffectAppearance(object->getAppearance()) : 0;   // NULL for a NULL appearance
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// EngineSoundSet

VehicleHoverDynamicsClient::EngineSoundSet::EngineSoundSet()
    : m_fadeProgress(1.0f), m_fadeRate(1.0f), m_startOffsetSeconds(0.0f), m_synced(false), m_state(ES_idle), m_targetState(ES_idle), m_owner(0)
{
    m_length[0] = 0;
    m_length[1] = 0;
}

SoundId &VehicleHoverDynamicsClient::EngineSoundSet::ownSound(int state)
{
    switch (state)
    {
    case ES_idle: return m_sound[SLOT_idle];
    case ES_accelerating: return m_sound[SLOT_accel];
    case ES_decelerating: return m_sound[SLOT_decel];
    default: return m_sound[SLOT_run];
    }
}

SoundId &VehicleHoverDynamicsClient::EngineSoundSet::oppositeSound(int state)
{
    switch (state)
    {
    case ES_idle: return m_sound[SLOT_run];
    case ES_accelerating: return m_sound[SLOT_decel];
    case ES_decelerating: return m_sound[SLOT_accel];
    default: return m_sound[SLOT_idle];
    }
}

// starts the sound of the slot: a fresh sound attached to the vehicle (hardpoint "engine_sound_0"), fading in over fadeInTime seconds, `startOffset` ms into the sample
void VehicleHoverDynamicsClient::EngineSoundSet::startSound(SoundId &slot, float fadeInTime, int startOffsetMilliseconds)
{
    if (slot.getPath().isEmpty())
        return;
    m_synced = false;
    m_startOffsetSeconds = f(di(startOffsetMilliseconds) * d(0.001f));   // fild; fmul
    m_fadeProgress = 0.0f;
    if (Sound2 *const sound = Audio::getSoundById(slot))
    {
        if (Sound2d *const sound2d = dynamic_cast<Sound2d *>(sound))
        {
            // a sound of this slot that is still fading out: the new one continues where its fade stood
            double value;
            if (!sound2d->isManualFadeOutStarted() || !(sound2d->getFadeOutTime() > 0.0f))
                value = 1.0;
            else
            {
                value = d(sound2d->getFadeOutTimer()) / d(sound2d->getFadeOutTime());
                if (value < 0.0)
                    value = 0.0;
            }
            m_fadeProgress = f(value);
            fadeInTime = f((1.0 - value) * d(fadeInTime));
        }
    }
    Object *const object = m_owner->getOwner();
    slot = Audio::attachSound(slot.getPath().getString(), ObjectAudio::adapterFor(object), "engine_sound_0");   // DAT
    m_fadingIn = slot;
    if (fadeInTime > 0.0f)
    {
        m_fadeRate = f(1.0 / d(fadeInTime));
        Audio::setSoundVolume(m_fadingIn, 0.0f);
    }
    else
    {
        m_fadeRate = 0.0f;
        m_fadeProgress = 1.0f;
        Audio::setSoundVolume(m_fadingIn, 1.0f);
    }
}

// the sample of a slot changes (the damage level of the vehicle changed the engine sounds)
void VehicleHoverDynamicsClient::EngineSoundSet::setSoundName(SoundId &slot, const std::string &name)
{
    if (slot.isValid() && m_fadingIn.getPath() == slot.getPath())
    {
        if (m_synced && Audio::isSoundPlaying(m_fadingIn))
        {
            int total = 0, current = 0;
            if (!Audio::getCurrentSoundTime(m_fadingIn, total, current) || total <= 0)
                current = 0;
            Audio::stopSound(slot, 3.0f);
            slot = SoundId(0, name.c_str());
            startSound(slot, 1.0f, current);
            return;
        }
        const int offset = static_cast<int>(d(m_startOffsetSeconds) * d(1000.0f));   // __ftol
        Audio::stopSound(slot, 3.0f);
        slot = SoundId(0, name.c_str());
        startSound(slot, 1.0f, offset);
        return;
    }
    if (Audio::isSoundPlaying(slot))
    {
        Audio::stopSound(slot, 3.0f);
        slot = SoundId(0, name.c_str());
        startSound(slot, 1.0f, 0);
        return;
    }
    Audio::stopSound(slot, 2.0f);
    slot = SoundId(0, name.c_str());
}

// idle -> accelerating or running -> decelerating
void VehicleHoverDynamicsClient::EngineSoundSet::beginTransition()
{
    Audio::stopSound(oppositeSound(m_state), 0.0f);
    Audio::stopSound(ownSound(m_state), 3.0f);
    int next;
    SoundId *slot;
    if (m_state == ES_idle)
    {
        next = ES_accelerating;
        slot = &m_sound[SLOT_accel];
    }
    else if (m_state == ES_running)
    {
        next = ES_decelerating;
        slot = &m_sound[SLOT_decel];
    }
    else
    {
        next = ES_running;
        slot = &m_sound[SLOT_run];
    }
    startSound(*slot, 1.0f, 0);
    m_state = next;
}

// the accelerating (decelerating) sound is nearly over (less than two seconds left): crossfade into the state that the speed asks for
void VehicleHoverDynamicsClient::EngineSoundSet::finishTransition()
{
    int remaining = 0;
    SoundId &own = ownSound(m_state);
    Sound2 *const sound = Audio::getSoundById(own);
    if (Audio::isSoundValid(own) && (!sound || !sound->isInfiniteLooping()))
    {
        if (!Audio::isSoundPlaying(own))
            return;
        int total = 0, current = 0;
        if (!Audio::getCurrentSoundTime(own, total, current))
            return;
        if (total <= 0)
            return;
        m_length[m_state == ES_accelerating ? 0 : 1] = total;
        remaining = total - current;
        if (remaining >= 2000)
            return;
    }
    SoundId &target = ownSound(m_targetState);
    const float seconds = f(di(remaining) * d(0.001f));
    Audio::stopSound(oppositeSound(m_targetState), 0.0f);
    Audio::stopSound(own, seconds);
    startSound(target, f(d(seconds) * d(0.7f)), 0);
    m_state = m_targetState;
}

// the speed changed again while the accelerating (decelerating) sound plays: turn around, starting the opposite sound at the equivalent position
void VehicleHoverDynamicsClient::EngineSoundSet::reverseTransition()
{
    const int state = m_state;
    SoundId &own = ownSound(state);
    const int reverse = 3 - state;
    SoundId &reverseSlot = ownSound(reverse);
    if (!Audio::isSoundPlaying(own))
        return;
    int total = 0, current = 0;
    if (!Audio::getCurrentSoundTime(own, total, current))
        return;
    if (total <= 0)
        return;
    m_length[state == ES_accelerating ? 0 : 1] = total;
    const float fraction = f(di(current) / di(total));                       // fild; fidiv; fstp
    int &cached = m_length[reverse == ES_accelerating ? 0 : 1];
    if (cached == 0)
        Audio::getTotalSoundTime(reverseSlot, cached);
    const int length = cached;
    const int played = static_cast<int>(d(fraction) * di(length));          // __ftol
    const int cap = static_cast<int>(di(length) * d(0.75f));                // __ftol of the unrounded length * 0.75
    int half = length - played;
    half = half / 2;                                                       // cdq; sub eax, edx; sar eax, 1
    const int startOffset = (half < cap) ? half : cap;
    const float scaled = f(d(fraction) * d(1.5f));
    const float fadeIn = (scaled < 1.0f) ? scaled : 1.0f;
    const float twice = f(d(fadeIn) + d(fadeIn));
    const float fadeOut = (1.0f < twice) ? twice : 1.0f;
    Audio::stopSound(m_sound[SLOT_idle], fadeOut);
    Audio::stopSound(m_sound[SLOT_run], fadeOut);
    Audio::stopSound(own, fadeOut);
    startSound(reverseSlot, fadeIn, startOffset);
    m_state = reverse;
}

// one frame of the engine sound state machine: the fade in of the newest sound, then the transitions towards the state that the speed asks for
void VehicleHoverDynamicsClient::EngineSoundSet::update(float time, float speed)
{
    if (m_fadingIn.isValid())
    {
        if (!m_synced && Audio::isSoundPlaying(m_fadingIn))
        {
            int total = 0, current = 0;
            if (Audio::getCurrentSoundTime(m_fadingIn, total, current) && total > 0)
            {
                const int offset = static_cast<int>(d(m_startOffsetSeconds) * d(1000.0f));   // __ftol
                Audio::setCurrentSoundTime(m_fadingIn, (offset < total) ? offset : total);
                m_synced = true;
            }
        }
        const float sum = f(d(time) * d(m_fadeRate) + d(m_fadeProgress));
        m_fadeProgress = (sum < 1.0f) ? sum : 1.0f;
        Audio::setSoundVolume(m_fadingIn, m_fadeProgress);
        if (!(m_fadeProgress < 1.0f))
            m_fadingIn.invalidate();
    }

    m_targetState = (d(m_owner->getSpeedMax()) * d(0.1f) < d(speed)) ? ES_running : ES_idle;
    if (m_targetState == ES_running)
    {
        switch (m_state)
        {
        case ES_idle: beginTransition(); return;
        case ES_accelerating: finishTransition(); return;
        case ES_decelerating: reverseTransition(); return;
        default:
            {
                SoundId &run = m_sound[SLOT_run];
                if (!run.getPath().isEmpty() && !Audio::isSoundValid(run))
                    startSound(run, 1.0f, 0);
                return;
            }
        }
    }
    else if (m_targetState == ES_idle)
    {
        switch (m_state)
        {
        case ES_running: beginTransition(); return;
        case ES_decelerating: finishTransition(); return;
        case ES_accelerating: reverseTransition(); return;
        default:
            {
                SoundId &idle = m_sound[SLOT_idle];
                if (!idle.getPath().isEmpty() && !Audio::isSoundValid(idle))
                    startSound(idle, 1.0f, 0);
                return;
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// GroundEffect

VehicleHoverDynamicsClient::GroundEffect::GroundEffect(Object *owner, const VehicleGroundEffectData *data)
    : m_object(0), m_transform(Transform::identity), m_particles(0), m_cachedObject(0), m_cachedParticles(0), m_scale(1.0f), m_data(data)
{
    if (!data->m_hardpointName.empty())
    {
        const TemporaryCrcString hardpoint(data->m_hardpointName.c_str(), true);
        if (Appearance *const appearance = owner->getAppearance())
            appearance->findHardpoint(hardpoint, m_transform);                     // vtable +0x38
    }
}

void VehicleHoverDynamicsClient::GroundEffect::setActive(Object *owner, bool active)
{
    if (m_cachedObject && m_cachedParticles && m_cachedParticles->isDeletable())
    {
        m_cachedObject->kill();                                                      // vtable +0x18
        m_cachedObject = 0;
        m_cachedParticles = 0;
    }
    if (!active)
    {
        if (m_object)
        {
            Audio::stopSound(m_sound, 3.0f);
            if (m_particles)
                m_particles->setEnabled(false);
            m_cachedObject = m_object;
            m_cachedParticles = m_particles;
            m_object = 0;
            m_particles = 0;
        }
    }
    else if (!m_object)
    {
        if (!m_cachedObject)
        {
            m_object = new Object();                                                 // operator new(0xa0)
            if (const AppearanceTemplate *const appearanceTemplate = m_data->m_appearanceTemplate)
            {
                Appearance *const appearance = appearanceTemplate->createAppearance();
                m_particles = ParticleEffectAppearance::asParticleEffectAppearance(appearance);
                if (m_particles)
                {
                    m_particles->setAutoDelete(false);
                    if (const Appearance *const ownerAppearance = owner->getAppearance())
                    {
                        if (const BoxExtent *const box = dynamic_cast<const BoxExtent *>(ownerAppearance->getExtent()))
                        {
                            const float half = f((d(box->getMax().x) - d(box->getMin().x)) * 0.5);   // extent + 0x28 - extent + 0x1c, * 0.5
                            const float lower = (half <= 1.5f) ? half : 1.5f;
                            m_scale = (lower <= 0.5f) ? 0.5f : lower;
                            m_particles->setScale(Vector(m_scale, m_scale, m_scale));
                        }
                    }
                }
                if (appearance)
                    m_object->setAppearance(appearance);
            }
            RenderWorld::addObjectNotifications(*m_object);
            owner->addChildObject_o(m_object);
        }
        else
        {
            m_object = m_cachedObject;
            m_particles = m_cachedParticles;
            if (m_particles)
                m_particles->setEnabled(true);
        }
        if (!m_data->m_soundTemplateName.empty())
            m_sound = Audio::attachSound(m_data->m_soundTemplateName.c_str(), ObjectAudio::adapterFor(m_object), 0);
    }
}

// the effect follows its hardpoint to the ground (dust over land, splash over water), stronger the closer to the ground and the faster
void VehicleHoverDynamicsClient::GroundEffect::alter(Object *owner, float speedFraction)
{
    TerrainObject *const terrain = TerrainObject::getInstance();
    if (!terrain)
        return;   // (the original calls itself again with speed 0 and so never returns)
    Transform effect = owner->getTransform_o2w().rotateTranslate_l2p(m_transform);
    Vector position(effect.matrix[0][3], effect.matrix[1][3], effect.matrix[2][3]);
    float height = 0.0f;
    if (!terrain->getHeight(position, height))
        return;
    bool onWater = false;
    float water = 0.0f;
    if (terrain->getWaterHeight(position, water) && height < water)
    {
        onWater = true;
        height = water;
    }
    const float above = f(d(position.y) - d(height));
    const float radius = owner->getAppearanceSphereRadius();
    const float denominator = (1.0f < radius) ? radius : 1.0f;
    const float raw = f((3.0 - d(above) / d(denominator)) * d(0.33f));
    const float intensity = (0.0f < raw) ? ((raw < 1.0f) ? raw : 1.0f) : 0.0f;
    const bool active = (m_data->m_isWaterEffect == onWater);
    setActive(owner, active);
    if (m_object)
    {
        const double offset = d(0.05f) - d(above);
        const float dx = f(d(Vector::unitY.x) * offset);
        const float dy = f(d(Vector::unitY.y) * offset);
        const float dz = f(d(Vector::unitY.z) * offset);
        effect.matrix[0][3] = f(d(effect.matrix[0][3]) + d(dx));
        effect.matrix[1][3] = f(d(effect.matrix[1][3]) + d(dy));
        effect.matrix[2][3] = f(d(effect.matrix[2][3]) + d(dz));
        const Transform local = owner->getTransform_o2w().rotateTranslate_p2l(effect);
        m_object->setTransform_o2p(local);                                               // the 12 dword copy + vtable +0x58
        Audio::setSoundVolume(m_sound, f(d(intensity) * d(speedFraction)));
        if (m_particles)
        {
            m_particles->setLodBias(intensity);
            const float scale = f((d(speedFraction) * d(0.5f) + d(0.5f)) * d(m_scale));
            m_particles->setScale(Vector(scale, scale, scale));
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// VehicleHoverDynamicsClient

VehicleHoverDynamicsClient::VehicleHoverDynamicsClient(Object *owner, float yaw, float hoverHeight, const char *clientDataFilename)
    : VehicleHoverDynamics(owner, yaw, hoverHeight), m_lastHealthFraction(0.0f), m_clientData(0), m_alterCount(0), m_speedFraction(0.0f), m_riderLean(0.0f)
{
    m_engineA.m_owner = this;
    m_engineB.m_owner = this;
    if (clientDataFilename && clientDataFilename[0] != '\0')
    {
        m_clientData = ClientDataTemplateList::fetch(clientDataFilename);
        if (m_clientData)
        {
            m_clientData->apply(owner);
            VehicleThrusterSoundData sounds;
            ClientDataFile::ObjectVector thrusters;
            m_clientData->initVehicleThrusters(*owner, thrusters, sounds);
            copySoundNames(sounds);
            for (size_t i = 0; i < thrusters.size(); ++i)
                if (ParticleEffectAppearance *const particles = particlesOf(thrusters[i]))
                    m_thrusterParticles.push_back(particles);
            if (const std::vector<VehicleGroundEffectData *> *const groundEffects = m_clientData->getVehicleGroundEffectsData())   // +0x64
                for (size_t i = 0; i < groundEffects->size(); ++i)
                    m_groundEffects.push_back(GroundEffect(owner, (*groundEffects)[i]));
        }
    }
}

VehicleHoverDynamicsClient::~VehicleHoverDynamicsClient()
{
    if (m_clientData)
    {
        ClientDataTemplateList::release(*m_clientData);                                  // vtable +8 (releaseReference)
        m_clientData = 0;
    }
}

void VehicleHoverDynamicsClient::showDebugBoxHoverPlane(const Vector &) const {}
void VehicleHoverDynamicsClient::showDebugBoxHeight(const Vector &) const {}
void VehicleHoverDynamicsClient::updateCrumbTrail() const {}

// the engine sound names of the data: the undamaged ones into set A, the damaged ones into set B
void VehicleHoverDynamicsClient::copySoundNames(const VehicleThrusterSoundData &sounds)
{
    m_engineA.setSoundName(m_engineA.m_sound[SLOT_idle], sounds.m_idle);
    m_engineA.setSoundName(m_engineA.m_sound[SLOT_accel], sounds.m_accel);
    m_engineA.setSoundName(m_engineA.m_sound[SLOT_decel], sounds.m_decel);
    m_engineA.setSoundName(m_engineA.m_sound[SLOT_run], sounds.m_run);
    m_engineB.setSoundName(m_engineB.m_sound[SLOT_idle], sounds.m_damageIdle);
    m_engineB.setSoundName(m_engineB.m_sound[SLOT_accel], sounds.m_damageAccel);
    m_engineB.setSoundName(m_engineB.m_sound[SLOT_decel], sounds.m_damageDecel);
    m_engineB.setSoundName(m_engineB.m_sound[SLOT_run], sounds.m_damageRun);
}

void VehicleHoverDynamicsClient::updateEngineSounds(float targetSpeed, float time)
{
    m_engineA.update(time, targetSpeed);       // this + 0xc4, time, speed
    m_engineB.update(time, targetSpeed);       // this + 0xb24, time, speed
}

void VehicleHoverDynamicsClient::alterGroundEffects(float, float speedFraction)
{
    for (size_t i = 0; i < m_groundEffects.size(); ++i)
        m_groundEffects[i].alter(getOwner(), speedFraction);
}

float VehicleHoverDynamicsClient::alter(float time)
{
    Object *const owner = getOwner();
    Object *const parent = owner->isChildObject() ? owner->getAttachedTo() : 0;     // the vehicle the saddle object belongs to
    CreatureObject *const parentCreature = asCreature(parent);

    // the vehicle parameters come from the creature after two frames
    if (m_alterCount == 2 && parent)
    {
        m_speedMax = parentCreature->getMinimumMovementSpeed(true);
        m_accelMin = f(parentCreature->getAccelerationExact(0.0f, true));
        m_accelMax = f(parentCreature->getAccelerationExact(m_speedMax, true));
        m_turnRateMin = f(parentCreature->getTurnRateExact(0.0f, true) * d(3.1415927f) * d(0.0055555557f));   // * pi * (1 / 180)
        m_turnRateMax = f(parentCreature->getTurnRateExact(m_speedMax, true) * d(3.1415927f) * d(0.0055555557f));
    }
    ++m_alterCount;

    // the controller that knows the speed: the vehicle's, or the local player's while the player rides this vehicle
    Controller *controller = parent ? parent->getController() : 0;
    if (CreatureObject *const player = asCreature(ClientObjectExternals::hooks().getPlayer()))
    {
        Object *const playerParent = player->isChildObject() ? player->getAttachedTo() : 0;
        if (playerParent == owner || containedByObject(*player) == owner || containedByObject(*player) == parent)
            controller = player->getController();
    }
    ClientController *const clientController = dynamic_cast<ClientController *>(controller);
    if (clientController)
        setCurrentSpeed(clientController->getTransformSendSpeed());                // vtable +0x30

    // the damage level of the vehicle changes the thruster effects and the engine sounds
    if (parent)
    {
        TangibleObject *const tangible = dynamic_cast<TangibleObject *>(parent);
        const int maxHitPoints = tangible ? tangible->getMaxHitPoints() : 0;
        const int damage = tangible ? tangible->getDamageTaken() : 0;
        if (maxHitPoints > 0)
        {
            const float fraction = f(1.0 - di(maxHitPoints - damage) / di(maxHitPoints));
            if (!(fraction == m_lastHealthFraction))
            {
                if (m_clientData)
                    m_clientData->applyDamage(owner, (tangible->getCondition() & 1u) != 0, m_lastHealthFraction, fraction);
                ClientDataFile::ObjectVector thrusters;
                for (size_t i = 0; i < m_thrusterParticles.size(); ++i)
                    thrusters.push_back(m_thrusterParticles[i]->getOwner());
                VehicleThrusterSoundData sounds;
                if (m_clientData && m_clientData->updateVehicleThrusters(*owner, m_lastHealthFraction, fraction, thrusters, sounds))
                {
                    copySoundNames(sounds);
                    m_thrusterParticles.clear();
                    for (size_t i = 0; i < thrusters.size(); ++i)
                        if (ParticleEffectAppearance *const particles = particlesOf(thrusters[i]))
                            m_thrusterParticles.push_back(particles);
                }
                m_lastHealthFraction = fraction;
            }
        }
    }

    const float result = VehicleHoverDynamics::alter(time);

    // the thrusters scale with the speed
    float speedFraction = 0.0f;
    if (0.0f < m_speedMax)
    {
        const float ratio = f(d(m_currentSpeed) / d(m_speedMax));
        speedFraction = (ratio < 1.0f) ? ratio : 1.0f;
    }
    if (!m_thrusterParticles.empty())
    {
        const float scale = f(d(speedFraction) * d(0.9f) + d(0.1f));
        for (size_t i = 0; i < m_thrusterParticles.size(); ++i)
            m_thrusterParticles[i]->setScale(Vector(scale, scale, scale));         // vtable +0x48
    }
    if (controller)
    {
        CreatureController *const creatureController = dynamic_cast<CreatureController *>(controller);
        const float targetSpeed = creatureController ? creatureController->getTargetSpeed() : 0.0f;   // vtable +0x40
        updateEngineSounds(targetSpeed, time);
    }
    m_speedFraction = speedFraction;
    alterGroundEffects(time, speedFraction);

    // the rider leans into the turn: a point beside the rider that the skeletal appearance aims at
    if (parentCreature)
    {
        if (CreatureObject *const rider = parentCreature->getRider())
        {
            if (SkeletalAppearance2 *const skeletal = rider->getAppearance() ? static_cast<SkeletalAppearance2 *>(rider->getAppearance()->asSkeletalAppearance2()) : 0)
            {
                const float t = (time < 1.0f) ? time : 1.0f;
                const float lean = f((d(getTurnRatePercentLastFrame()) - d(m_riderLean)) * d(t) + d(m_riderLean));
                const Vector offset(f(-d(lean)), Vector::unitX.y, Vector::unitX.z);
                const float (&m)[3][4] = rider->getTransform_o2w().matrix;
                const float rx = f((d(offset.z) * d(m[0][2]) + d(offset.y) * d(m[0][1])) + d(offset.x) * d(m[0][0]));
                const float ry = f((d(offset.x) * d(m[1][0]) + d(offset.z) * d(m[1][2])) + d(offset.y) * d(m[1][1]));
                const float rz = f((d(offset.x) * d(m[2][0]) + d(offset.z) * d(m[2][2])) + d(offset.y) * d(m[2][1]));
                const float (&w)[3][4] = rider->getTransform_o2w().matrix;
                const Vector target(f(d(w[0][3]) + d(rx)), f(d(w[1][3]) + d(ry)), f(d(w[2][3]) + d(rz)));
                skeletal->setTargetPosition_w(target);
                m_riderLean = lean;
            }
        }
    }
    return result;
}
