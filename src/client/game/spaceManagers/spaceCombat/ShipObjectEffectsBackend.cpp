// ShipObjectEffectsBackend.cpp -- see ShipObjectEffectsBackend.h.
#include "ShipObjectEffectsBackend.h"

#include "Appearance.h"
#include "Audio.h"
#include "AppearanceTemplate.h"
#include "CachedNetworkId.h"
#include "Camera.h"
#include "Capsule.h"
#include "CellProperty.h"
#include "ClientDataFile.h"
#include "ClientDataFileParts.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectExternals.h"
#include "ClientObject.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "Controller.h"
#include "CrcStrings.h"
#include "Game.h"
#include "GameCamera.h"
#include "GlowAppearance.h"
#include "Object.h"
#include "ObjectAudioAdapter.h"
#include "ParticleEffectAppearance.h"
#include "Random.h"
#include "RenderWorld.h"
#include "ShipChassis.h"
#include "ShipChassisSlotType.h"
#include "ShipController.h"
#include "ShipObject.h"
#include "ShipObjectExternals.h"
#include "ShipTargetAppearanceManager.h"
#include "Sound2d.h"
#include "SoundTemplateList.h"
#include "SpatialDatabase.h"
#include "SwooshAppearance.h"
#include "SwooshAppearanceTemplate.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "Vector.h"
#include "X87Precision.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
    typedef double D;
    inline float F(double v) { return static_cast<float>(v); }
    inline double di(int v) { return static_cast<double>(v); }   // fild

    const char *const cs_booster = "booster";
    const char *const cs_engine = "engine";
    const float cs_flyByRadius = 50.0f;
    const float cs_flyByForward = 25.0f;
    const float cs_flyByHoldSeconds = 5.0f;                       // 0x40a00000 (the map value)

    ShipObjectEffectsBackend *s_instance = nullptr;
    int s_flyBySoundsPlayed = 0;
    // the ships whose fly by sound played, and the seconds before it may play again (shared by every ship, like the original's static map)
    std::map<NetworkId, float> s_flyByTimers;

    Object *parentOf(Object *object) { return object && object->isChildObject() ? object->getAttachedTo() : nullptr; }   // the child flag (+0xc & 0x10) and +0x34
    const ClientDataFile *clientDataOf(Object &object)                                       // on the object's ClientObject (vtable +0x44)
    {
        const ClientObject *const clientObject = object.asClientObject();
        return clientObject ? clientObject->getClientData() : nullptr;
    }
    bool isEmpty(const std::string &s) { return s.empty(); }
}

// ======================================================================================================================================================
// InterpolatedSoundRuntime

InterpolatedSoundRuntime::InterpolatedSoundRuntime() : m_object(), m_data(nullptr), m_value(0.0f), m_soundId(), m_enabled(true) {}

InterpolatedSoundRuntime::~InterpolatedSoundRuntime()
{
    setObjectFromClientData(nullptr);
    delete m_data;
    m_data = nullptr;
}

bool InterpolatedSoundRuntime::isActive() const { return m_object.getPointer() != nullptr && m_data != nullptr; }

// a new object takes the data; the sound of the old object fades out over a second
void InterpolatedSoundRuntime::setObject(Object *object, const InterpolatedSound &sound)
{
    if (object == m_object.getPointer())
        return;
    if (Audio::isSoundValid(m_soundId))
        Audio::stopSound(m_soundId, 1.0f);
    if (!m_data)
        m_data = new InterpolatedSound;                                                      // operator new(0x30)
    m_object = object;
    m_data->m_hardpointName = sound.m_hardpointName;                                         // +0x00
    m_data->m_soundTemplateName = sound.m_soundTemplateName;                                 // +0x0c
    m_data->m_volumeMin = sound.m_volumeMin;                                                 // +0x18 .. +0x2c
    m_data->m_volumeMax = sound.m_volumeMax;
    m_data->m_pitchDeltaMin = sound.m_pitchDeltaMin;
    m_data->m_pitchDeltaMax = sound.m_pitchDeltaMax;
    m_data->m_interpolationRateUp = sound.m_interpolationRateUp;
    m_data->m_interpolationRateDown = sound.m_interpolationRateDown;
}

// the interpolated sound of the object's client data file (the booster); null (or an object without one) stops it
void InterpolatedSoundRuntime::setObjectFromClientData(Object *object)
{
    if (object == m_object.getPointer())
        return;
    delete m_data;                                                                           // operator delete
    m_data = nullptr;
    m_object = static_cast<Object *>(nullptr);
    if (Audio::isSoundValid(m_soundId))
        Audio::stopSound(m_soundId, 1.0f);
    if (!object)
        return;
    const ClientDataFile *const clientData = clientDataOf(*object);
    if (!clientData)
        return;
    m_object = object;
    if (const InterpolatedSound *const sound = clientData->getInterpolatedSound())
    {
        m_data = new InterpolatedSound;
        m_data->m_hardpointName = sound->m_hardpointName;
        m_data->m_soundTemplateName = sound->m_soundTemplateName;
        m_data->m_volumeMin = sound->m_volumeMin;
        m_data->m_volumeMax = sound->m_volumeMax;
        m_data->m_pitchDeltaMin = sound->m_pitchDeltaMin;
        m_data->m_pitchDeltaMax = sound->m_pitchDeltaMax;
        m_data->m_interpolationRateUp = sound->m_interpolationRateUp;
        m_data->m_interpolationRateDown = sound->m_interpolationRateDown;
    }
}

// the value moves towards the target (up at the up rate, down at the down rate, never past it); a sound that should not play fades out over 1 / the down
// rate seconds (2 s without one); one that should and does not exist starts on the hardpoint of the data, looked for on the object and up its parents; the volume and
// the pitch delta follow the value
void InterpolatedSoundRuntime::alter(bool playing, float target, float elapsedTime)
{
    Object *const object = m_object.getPointer();
    if (!object)
        return;
    X87::Rounder r;
    if (target <= m_value)
    {
        if (target < m_value)
        {
            const float down = F(r(D(m_value) - r(D(elapsedTime) * m_data->m_interpolationRateDown)));
            m_value = down <= target ? target : down;
        }
    }
    else
    {
        const float up = F(r(r(D(elapsedTime) * m_data->m_interpolationRateUp) + m_value));
        m_value = target <= up ? target : up;
    }

    if (!playing || !m_enabled)
    {
        const float fadeOut = m_data->m_interpolationRateDown <= 0.0f ? 2.0f : F(r(1.0 / D(m_data->m_interpolationRateDown)));
        Audio::stopSound(m_soundId, fadeOut);
    }
    else if (!Audio::isSoundValid(m_soundId))
    {
        const std::string &hardpointName = m_data->m_hardpointName;
        Object *soundObject = object;
        const char *hardpoint = nullptr;
        if (!hardpointName.empty())
        {
            const TemporaryCrcString crc(hardpointName.c_str(), true);
            Object *walk = object;
            bool found = false;
            do
            {
                Transform hardpointTransform;
                if (walk->getAppearance() && walk->getAppearance()->findHardpoint(crc, hardpointTransform))   // vtable +0x38
                {
                    soundObject = walk;
                    found = true;
                    break;
                }
                walk = parentOf(walk);
            } while (walk);
            if (!found)
            {
                Warning("ClientDataFile_InterpolatedSoundRuntime setObject attempt to find hardpoint [%s] on object & parents failed.", hardpointName.c_str());
                soundObject = object;
            }
            hardpoint = hardpointName.c_str();
        }
        m_soundId = Audio::attachSound(m_data->m_soundTemplateName.c_str(), ObjectAudio::adapterFor(soundObject), hardpoint);
    }

    if (Audio::isSoundValid(m_soundId))
    {
        const float pitch = F(r(r(r(D(m_data->m_pitchDeltaMax) - m_data->m_pitchDeltaMin) * m_value) + m_data->m_pitchDeltaMin));
        float volume = F(r(r(r(D(m_data->m_volumeMax) - m_data->m_volumeMin) * m_value) + m_data->m_volumeMin));
        if (volume < 0.0f)
            volume = 0.0f;
        else if (1.0f < volume)
            volume = 1.0f;
        Audio::setSoundPitchDelta(m_soundId, pitch);
        Audio::setSoundVolume(m_soundId, volume);
    }
}

// ======================================================================================================================================================
// ShipEngineSounds

ShipEngineSounds::ShipEngineSounds()
    : m_fadeProgress(1.0f), m_fadeRate(1.0f), m_startOffsetSeconds(0.0f), m_synced(false), m_fadingIn(), m_state(S_idle), m_targetState(S_idle), m_maxSpeed(0.0f),
      m_owner(), m_hardpointName()
{
    m_length[0] = 0;
    m_length[1] = 0;
}

SoundId &ShipEngineSounds::ownSound(int state)
{
    switch (state)
    {
    case S_idle: return m_sound[SLOT_idle];
    case S_accelerating: return m_sound[SLOT_accel];
    case S_decelerating: return m_sound[SLOT_decel];
    default: return m_sound[SLOT_run];
    }
}

SoundId &ShipEngineSounds::oppositeSound(int state)
{
    switch (state)
    {
    case S_idle: return m_sound[SLOT_run];
    case S_accelerating: return m_sound[SLOT_decel];
    case S_decelerating: return m_sound[SLOT_accel];
    default: return m_sound[SLOT_idle];
    }
}

// +0xa54 for the accelerating sample, +0xa58 for every other state
int &ShipEngineSounds::cachedLength(int state) { return m_length[state == S_accelerating ? 0 : 1]; }

void ShipEngineSounds::setOwner(Object *owner) { m_owner = owner; }

void ShipEngineSounds::stop()
{
    Audio::stopSound(m_sound[SLOT_idle], 1.0f);
    Audio::stopSound(m_sound[SLOT_run], 1.0f);
    Audio::stopSound(m_sound[SLOT_accel], 1.0f);
    Audio::stopSound(m_sound[SLOT_decel], 1.0f);
}

// a sound of the slot that is still fading out hands its fade on; the new sound is attached to the owner at the hardpoint of the data and fades in
void ShipEngineSounds::startSound(SoundId &slot, float fadeInTime, int startOffsetMilliseconds)
{
    if (slot.getPath().isEmpty())
        return;
    X87::Rounder r;
    m_startOffsetSeconds = F(r(di(startOffsetMilliseconds) * D(0.001f)));                  // fild; fmul
    m_synced = false;
    m_fadeProgress = 0.0f;
    if (Sound2d *const sound2d = dynamic_cast<Sound2d *>(Audio::getSoundById(slot)))        // RTTI Sound2 -> Sound2d
    {
        double value;
        if (!sound2d->isManualFadeOutStarted() || sound2d->getFadeOutTime() <= 0.0f)        // +0x4a0 / +0x474
            value = 1.0;
        else if (sound2d->getFadeOutTime() > 0.0f)
        {
            value = r(D(sound2d->getFadeOutTimer()) / D(sound2d->getFadeOutTime()));        // +0x49c / +0x474
            if (value < 0.0)
                value = 0.0;
        }
        else
            value = 0.0;
        m_fadeProgress = F(value);
        fadeInTime = F(r(r(1.0 - value) * D(fadeInTime)));
    }
    Object *const owner = m_owner.getPointer();                                             // +0xa64
    if (!owner)
        return;
    const char *const hardpoint = m_hardpointName.empty() ? nullptr : m_hardpointName.c_str();   // +0xa68 (null when empty)
    slot = Audio::attachSound(slot.getPath().getString(), ObjectAudio::adapterFor(owner), hardpoint);
    m_fadingIn = slot;                                                                       // +0x840
    float volume;
    if (fadeInTime <= 0.0f)
    {
        m_fadeRate = 0.0f;
        m_fadeProgress = 1.0f;
        volume = 1.0f;
    }
    else
    {
        volume = 0.0f;
        m_fadeRate = F(r(1.0 / D(fadeInTime)));
    }
    Audio::setSoundVolume(m_fadingIn, volume);
}

// a slot gets the sample of another damage level; a playing sample is replaced in step (the sample position carried over)
void ShipEngineSounds::setSoundName(SoundId &slot, const std::string &name)
{
    if (slot.isValid() && m_fadingIn.getPath() == slot.getPath())
    {
        if (m_synced && Audio::isSoundPlaying(m_fadingIn))                                   // +0x83c
        {
            int total = 0;
            int current = 0;
            if (!Audio::getCurrentSoundTime(m_fadingIn, total, current) || total <= 0)
                current = 0;
            Audio::stopSound(slot, 3.0f);
            slot = SoundId(0, name.c_str());
            startSound(slot, 1.0f, current);
            return;
        }
        X87::Rounder r;
        const int offset = static_cast<int>(r(D(m_startOffsetSeconds) * D(1000.0f)));       // fld +0x838; fmul; __ftol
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

// the hardpoint of the data, then idle, accelerating, decelerating and running of the undamaged (the first four) or damaged (the last four) samples
void ShipEngineSounds::copySoundNames(const VehicleThrusterSoundData &sounds, bool damaged)
{
    m_hardpointName = sounds.m_hardpointName;
    if (!damaged)
    {
        setSoundName(m_sound[SLOT_idle], sounds.m_idle);
        setSoundName(m_sound[SLOT_accel], sounds.m_accel);
        setSoundName(m_sound[SLOT_decel], sounds.m_decel);
        setSoundName(m_sound[SLOT_run], sounds.m_run);
        return;
    }
    setSoundName(m_sound[SLOT_idle], sounds.m_damageIdle);
    setSoundName(m_sound[SLOT_accel], sounds.m_damageAccel);
    setSoundName(m_sound[SLOT_decel], sounds.m_damageDecel);
    setSoundName(m_sound[SLOT_run], sounds.m_damageRun);
}

// idle -> accelerating, running -> decelerating, accelerating / decelerating -> running
void ShipEngineSounds::beginTransition()
{
    Audio::stopSound(oppositeSound(m_state), 0.0f);
    Audio::stopSound(ownSound(m_state), 3.0f);
    int next;
    SoundId *slot;
    if (m_state == S_idle)
    {
        next = S_accelerating;
        slot = &m_sound[SLOT_accel];
    }
    else if (m_state == S_running)
    {
        next = S_decelerating;
        slot = &m_sound[SLOT_decel];
    }
    else
    {
        next = S_running;
        slot = &m_sound[SLOT_run];
    }
    startSound(*slot, 1.0f, 0);
    m_state = next;
}

// the transition sample is nearly over -- less than a quarter of it (0.5 .. 2 s) left: cross fade into the state the speed asks for
void ShipEngineSounds::finishTransition()
{
    int remaining = 0;
    SoundId &own = ownSound(m_state);
    Sound2 *const sound = Audio::getSoundById(own);
    if (Audio::isSoundValid(own) && (!sound || !sound->isInfiniteLooping()))
    {
        if (!Audio::isSoundPlaying(own))
            return;
        int total = 0;
        int current = 0;
        if (!Audio::getCurrentSoundTime(own, total, current))
            return;
        if (total < 1)
            return;
        cachedLength(m_state) = total;
        remaining = total - current;
        int quarter = total / 4;                                                             // cdq; and edx, 3; add; sar 2
        if (quarter < 500)
            quarter = 500;
        else if (2000 < quarter)
            quarter = 2000;
        if (quarter <= remaining)
            return;
    }
    X87::Rounder r;
    SoundId &target = ownSound(m_targetState);
    const float seconds = F(r(di(remaining) * D(0.001f)));
    Audio::stopSound(oppositeSound(m_targetState), 0.0f);
    Audio::stopSound(own, seconds);
    startSound(target, F(r(r(di(remaining) * D(0.001f)) * D(0.7f))), 0);
    m_state = m_targetState;
}

// the speed turned around during a transition: the reverse sample starts at the equivalent position (a sample that does not play: at once)
void ShipEngineSounds::reverseTransition()
{
    const int state = m_state;
    SoundId &own = ownSound(state);
    const int reverse = 3 - state;
    SoundId &reverseSlot = ownSound(reverse);
    int total = 0;
    int current = 0;
    if (Audio::isSoundPlaying(own) && Audio::getCurrentSoundTime(own, total, current) && 0 < total)
    {
        X87::Rounder r;
        cachedLength(state) = total;
        const float fraction = F(r(di(current) / di(total)));                                // fild; fidiv; fstp
        int &cached = cachedLength(reverse);
        if (cached == 0)
            Audio::getTotalSoundTime(reverseSlot, cached);
        const int length = cached;
        const int played = static_cast<int>(r(D(fraction) * di(length)));                   // __ftol
        const int cap = static_cast<int>(r(di(length) * D(0.75f)));                          // __ftol
        int half = length - played;
        half = half / 2;
        const int startOffset = (half < cap) ? half : cap;
        const float scaled = F(r(D(fraction) * D(1.5f)));
        const float fadeIn = (scaled < 1.0f) ? scaled : 1.0f;
        const float twice = F(r(D(fadeIn) + D(fadeIn)));
        const float fadeOut = (1.0f < twice) ? twice : 1.0f;
        Audio::stopSound(m_sound[SLOT_idle], fadeOut);
        Audio::stopSound(m_sound[SLOT_run], fadeOut);
        Audio::stopSound(own, fadeOut);
        startSound(reverseSlot, fadeIn, startOffset);
        m_state = reverse;
        return;
    }
    Audio::stopSound(m_sound[SLOT_idle], 1.0f);
    Audio::stopSound(m_sound[SLOT_run], 1.0f);
    Audio::stopSound(own, 1.0f);
    startSound(reverseSlot, 1.0f, 0);
    m_state = reverse;
}

// the fade in of the newest sound (its sample position synchronised once), then the state the speed asks for: running above a tenth of +0xa5c
void ShipEngineSounds::update(float elapsedTime, float speed)
{
    X87::Rounder r;
    if (m_fadingIn.isValid())
    {
        if (!m_synced)
        {
            int total = 0;
            int current = 0;
            if (Audio::isSoundPlaying(m_fadingIn) && Audio::getCurrentSoundTime(m_fadingIn, total, current) && 0 < total)
            {
                const int offset = static_cast<int>(r(D(m_startOffsetSeconds) * D(1000.0f)));   // __ftol
                Audio::setCurrentSoundTime(m_fadingIn, offset < total ? offset : total);
                m_synced = true;
            }
        }
        const float sum = F(r(r(D(elapsedTime) * m_fadeRate) + m_fadeProgress));             // fld; fmul +0x834; fadd +0x830; fst
        m_fadeProgress = (sum < 1.0f) ? sum : 1.0f;
        Audio::setSoundVolume(m_fadingIn, m_fadeProgress);
        if (!(m_fadeProgress < 1.0f))
            m_fadingIn.invalidate();
    }

    m_targetState = (r(D(m_maxSpeed) * D(0.1f)) < D(speed)) ? S_running : S_idle;            // fld +0xa5c; fmul; fcomp speed
    if (m_targetState == S_running)
    {
        switch (m_state)
        {
        case S_idle: beginTransition(); return;
        case S_accelerating: finishTransition(); return;
        case S_decelerating: reverseTransition(); return;
        default:
            if (!m_sound[SLOT_run].getPath().isEmpty() && !Audio::isSoundValid(m_sound[SLOT_run]))
                startSound(m_sound[SLOT_run], 1.0f, 0);
            return;
        }
    }
    switch (m_state)
    {
    case S_running: beginTransition(); return;
    case S_decelerating: finishTransition(); return;
    case S_accelerating: reverseTransition(); return;
    default:
        if (!m_sound[SLOT_idle].getPath().isEmpty() && !Audio::isSoundValid(m_sound[SLOT_idle]))
            startSound(m_sound[SLOT_idle], 1.0f, 0);
        return;
    }
}

// ======================================================================================================================================================
// the per ship state (the members of ShipObjectEffects +0x04 .. +0x40 that hold effect objects)

struct ShipObjectEffectsBackend::EngineEffects
{
    std::vector<Watcher<Object> > thrusters;                                                 // +0x20
    ShipEngineSounds sounds;                                                                 // +0x2c
    ShipEngineSounds damagedSounds;                                                          // +0xaa0
    std::vector<std::pair<float, InterpolatedSoundRuntime *> > interpolatedSounds;           // +0x1514
};

struct ShipObjectEffectsBackend::ShipState
{
    ShipState() : flyByTemplate(nullptr), glowsEngine(nullptr), glowsBooster(nullptr), lastEngineFraction(0.0f), lastEngineOn(false) {}
    std::map<NetworkId, EngineEffects *> engineEffects;                                      // +0x04 (map<CachedNetworkId, EngineEffects>)
    std::vector<Watcher<Object> > contrails;                                                 // +0x08
    InterpolatedSoundRuntime boosterSound;                                                   // +0x0c
    const SoundTemplate *flyByTemplate;                                                      // +0x10
    std::vector<Watcher<Object> > *glowsEngine;                                              // +0x3c
    std::vector<Watcher<Object> > *glowsBooster;                                             // +0x40
    float lastEngineFraction;
    bool lastEngineOn;
    ClientEffect *acquiringEffect = nullptr;                                                 // +0x38
};

void ShipObjectEffectsBackend::install()
{
    if (!s_instance)
        s_instance = new ShipObjectEffectsBackend;
    ShipObjectEffects::setBackend(s_instance);
}

void ShipObjectEffectsBackend::remove()
{
    if (ShipObjectEffects::getBackend() == s_instance)
        ShipObjectEffects::setBackend(nullptr);
}

ShipObjectEffectsBackend *ShipObjectEffectsBackend::getInstance() { return s_instance; }

ShipObjectEffectsBackend::ShipState &ShipObjectEffectsBackend::stateOf(const ShipObject &ship)
{
    ShipState *&state = m_states[&ship];
    if (!state)
        state = new ShipState;
    return *state;
}

ShipObjectEffectsBackend::ShipState *ShipObjectEffectsBackend::findState(const ShipObject &ship) const
{
    const std::map<const ShipObject *, ShipState *>::const_iterator i = m_states.find(&ship);
    return i == m_states.end() ? nullptr : i->second;
}

// the interpolated sounds of an engine by its damage: walking back from the last, those that start above the damage are off, the first one at or below it
// is on and the ones before it are off; the first is on in any case
static void enableInterpolatedSoundsForDamage(ShipObjectEffectsBackend::EngineEffects &effects, float damageLevel)
{
    std::vector<std::pair<float, InterpolatedSoundRuntime *> > &sounds = effects.interpolatedSounds;
    if (sounds.empty())
        return;
    bool found = false;
    for (size_t i = sounds.size(); i > 0; --i)
    {
        if (found || damageLevel < sounds[i - 1].first)
            sounds[i - 1].second->setEnabled(false);
        else
        {
            sounds[i - 1].second->setEnabled(true);
            found = true;
        }
    }
    sounds.front().second->setEnabled(true);
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------
// the fly by sound template of the chassis (ShipChassis +0x1c, SoundTemplateList::fetch)
void ShipObjectEffectsBackend::initialize(ShipObject &ship)
{
    const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(ship.getChassisType());
    if (chassis && !chassis->getFlyBySound().empty())
        stateOf(ship).flyByTemplate = SoundTemplateList::fetch(chassis->getFlyBySound().c_str());
}

// an engine whose damage crossed a level of its client data file gets the thrusters and the sounds of the new level
void ShipObjectEffectsBackend::updateComponentState(ShipObject &ship, TangibleObject &component, int, float oldDamageLevel, float currentDamageLevel)
{
    const ClientDataFile *const clientData = clientDataOf(component);
    if (!clientData)
        return;
    ShipState &state = stateOf(ship);
    const std::map<NetworkId, EngineEffects *>::iterator found = state.engineEffects.find(component.getNetworkId());
    if (found == state.engineEffects.end())
        return;
    EngineEffects &effects = *found->second;
    ClientDataFile::ObjectVector thrusters;
    for (size_t i = 0; i < effects.thrusters.size(); ++i)
        if (Object *const thruster = effects.thrusters[i].getPointer())
            thrusters.push_back(thruster);
    VehicleThrusterSoundData sounds;
    if (clientData->updateVehicleThrusters(component, oldDamageLevel, currentDamageLevel, thrusters, sounds))
    {
        effects.sounds.setOwner(&ship);
        effects.sounds.copySoundNames(sounds, false);
        effects.damagedSounds.setOwner(&ship);
        effects.damagedSounds.copySoundNames(sounds, true);
        effects.thrusters.clear();
        for (size_t i = 0; i < thrusters.size(); ++i)
            effects.thrusters.push_back(Watcher<Object>(thrusters[i]));
    }
    enableInterpolatedSoundsForDamage(effects, currentDamageLevel);
}

// the effects half; ShipObjectEffects::updateEngineEffects has computed the throttle -- the speed over the engine's maximum, [0, 1] -- and the engine state
void ShipObjectEffectsBackend::updateEngineEffects(ShipObject &ship, float elapsedTime, float throttle, bool engineOn)
{
    X87::Rounder r;
    ShipState &state = stateOf(ship);
    // the maximum the state half divided by: the engine's efficiency times the chassis modifier, times the engine's speed maximum
    const float efficiency = ship.getComponentEfficiencyGeneral(ShipChassisSlotType::SCST_engine);
    const float modifier = F(r(D(ship.getChassisSpeedMaximumModifier()) * efficiency));            // fmul; fstp
    const float maximum = F(r(D(ship.getEngineSpeedMaximum()) * modifier));                         // fmul; fst
    const float scale = F(r(r(D(throttle) * D(0.9f)) + D(0.1f)));                                    // fld; fmul st(1); fadd

    // the engine fraction: the throttle, or with a working engine and a ship controller the length of the controller's velocity over the maximum
    float fraction = throttle;
    if (engineOn)
    {
        const ShipController *const controller = dynamic_cast<const ShipController *>(ship.getController());   // +0x2c, vtable +0xc
        if (controller)
        {
            if (maximum <= 0.0f)
                fraction = 0.0f;
            else
            {
                const Vector &v = controller->getVelocity_p();
                // (z * z + y * y) + x * x, fsqrt (rounded by the precision control), fdiv by the stored maximum
                const double length = r.sqrt(r.e(r(r(r(D(v.z) * v.z) + r(D(v.y) * v.y)) + r(D(v.x) * v.x)))).v;
                const double ratio = r(length / maximum);
                fraction = ratio >= 0.0 ? (ratio > 1.0 ? 1.0f : F(ratio)) : 0.0f;
            }
        }
    }
    state.lastEngineFraction = fraction;
    state.lastEngineOn = engineOn;

    // the engine glows follow the engine
    if (state.glowsEngine)
        for (size_t i = 0; i < state.glowsEngine->size(); ++i)
            if (Object *const glow = (*state.glowsEngine)[i].getPointer())
                glow->setActive(engineOn);                                                   // vtable +0x30

    // every engine: the thruster particles scale with the throttle, the two sound machines and the interpolated sounds follow the fraction
    for (std::map<NetworkId, EngineEffects *>::iterator i = state.engineEffects.begin(); i != state.engineEffects.end(); ++i)
    {
        EngineEffects &effects = *i->second;
        for (size_t t = 0; t < effects.thrusters.size(); ++t)
        {
            Object *const thruster = effects.thrusters[t].getPointer();
            if (!thruster)
                continue;
            if (ParticleEffectAppearance *const particles = dynamic_cast<ParticleEffectAppearance *>(thruster->getAppearance()))
                particles->setScale(Vector(scale, scale, scale));                            // vtable +0x48
        }
        effects.sounds.update(elapsedTime, fraction);
        effects.damagedSounds.update(elapsedTime, fraction);
        for (size_t s = 0; s < effects.interpolatedSounds.size(); ++s)
        {
            InterpolatedSoundRuntime *const runtime = effects.interpolatedSounds[s].second;
            if (runtime->isActive())
                runtime->alter(true, fraction, elapsedTime);
        }
    }

    // the booster
    const int booster = ShipChassisSlotType::SCST_booster;                                   // 7
    if (!ship.isSlotInstalled(booster))
        return;
    const bool boosterOn = !ship.isComponentDemolished(booster) && !ship.isComponentDisabled(booster) && ship.isBoosterActive();
    if (state.boosterSound.isActive())
    {
        const float value = (ship.isBoosterActive() && !ship.isComponentDisabled(booster)) ? throttle : 0.0f;
        state.boosterSound.alter(ship.isBoosterActive(), value, elapsedTime);
    }
    if (state.glowsBooster)
        for (size_t i = 0; i < state.glowsBooster->size(); ++i)
            if (Object *const glow = (*state.glowsBooster)[i].getPointer())
            {
                glow->setActive(boosterOn);
                if (!boosterOn)
                    if (GlowAppearance *const appearance = static_cast<GlowAppearance *>(glow->getAppearance()))   // +0x28 (a glow object: the list holds GlowAppearance objects only)
                        appearance->resetFade();
            }
    for (size_t i = 0; i < state.contrails.size(); ++i)
    {
        Object *const contrail = state.contrails[i].getPointer();
        if (!contrail || !contrail->getDebugName() || std::strncmp(contrail->getDebugName(), cs_booster, 7) != 0)
            continue;
        if (boosterOn && !contrail->isActive())
            if (SwooshAppearance *const swoosh = SwooshAppearance::asSwooshAppearance(contrail->getAppearance()))
                swoosh->restart();
        contrail->setActive(boosterOn);
    }

    // the player's own boosting ship shakes the camera (CuiPreferences::getScreenShake)
    if (boosterOn && ShipObject::getPlayerContainingShip() == &ship)
    {
        GameCamera *const camera = dynamic_cast<GameCamera *>(Game::getCamera());
        if (camera && ClientEffectExternals::hooks().getScreenShake && ClientEffectExternals::hooks().getScreenShake())
        {
            const Transform &transform = camera->getTransform_o2w();
            const Vector k(transform.matrix[0][2], transform.matrix[1][2], transform.matrix[2][2]);   // +8 / +0x18 / +0x28
            const float duration = F(r(r(di(Random::random()) * D(1.3504178e-09f)) + D(0.1f)));     // * 1.35e-9 + 0.1
            camera->shake(k, duration, 0.01f, 1.0f);
        }
    }
}

// an engine (component type 1) gets the thrusters of its client data file and the sounds of the first damage level, the interpolated sounds of the file
// (each starting at index / count of the damage); a booster (type 6) gets the booster sound
void ShipObjectEffectsBackend::resetEngineEffects(ShipObject &ship, ClientObject &child, int slot)
{
    const ClientDataFile *const clientData = child.getClientData();
    if (!clientData)
        return;
    ShipState &state = stateOf(ship);
    const int type = ShipChassisSlotType::getComponentTypeForSlot(static_cast<ShipChassisSlotType::Type>(slot));
    if (type == 1)
    {
        EngineEffects *&slotEffects = state.engineEffects[child.getNetworkId()];             // lower_bound; insert when absent
        if (!slotEffects)
            slotEffects = new EngineEffects;
        EngineEffects &effects = *slotEffects;
        ClientDataFile::ObjectVector thrusters;
        VehicleThrusterSoundData sounds;
        if (clientData->initVehicleThrusters(child, thrusters, sounds))
        {
            effects.thrusters.clear();
            effects.sounds.setOwner(&ship);
            effects.sounds.copySoundNames(sounds, false);
            effects.damagedSounds.setOwner(&ship);
            effects.damagedSounds.copySoundNames(sounds, true);
            for (size_t i = 0; i < thrusters.size(); ++i)
                effects.thrusters.push_back(Watcher<Object>(thrusters[i]));
        }
        if (const ClientDataFile::InterpolatedSoundVector *const interpolated = clientData->getInterpolatedSoundVector())
        {
            // the entries of an earlier reset are dropped from the list without being deleted, as the original does
            effects.interpolatedSounds.clear();
            const size_t count = interpolated->size();
            for (size_t i = 0; i < count; ++i)
            {
                X87::Rounder r;
                const float start = F(r(di(static_cast<int>(i)) / di(static_cast<int>(count))));   // fild i; fdiv (float)count
                InterpolatedSoundRuntime *const runtime = new InterpolatedSoundRuntime;     // operator new(0x14)
                runtime->setObject(&child, (*interpolated)[i]);
                effects.interpolatedSounds.push_back(std::make_pair(start, runtime));
            }
            if (const TangibleObject *const tangible = child.asTangibleObject())             // vtable +0x70
                enableInterpolatedSoundsForDamage(effects, tangible->getDamageLevel());
        }
    }
    if (type == 6)
        state.boosterSound.setObjectFromClientData(&child);
}

// every thruster object is killed, the engine sounds stop, the interpolated sounds are deleted, the map is emptied
void ShipObjectEffectsBackend::removeThrusterEffects(ShipObject &ship)
{
    ShipState *const state = findState(ship);
    if (!state)
        return;
    for (std::map<NetworkId, EngineEffects *>::iterator i = state->engineEffects.begin(); i != state->engineEffects.end(); ++i)
    {
        EngineEffects *const effects = i->second;
        for (size_t t = 0; t < effects->thrusters.size(); ++t)
            if (Object *const thruster = effects->thrusters[t].getPointer())
                thruster->kill();                                                            // vtable +0x18
        effects->sounds.stop();
        effects->damagedSounds.stop();
        effects->thrusters.clear();
        for (size_t s = 0; s < effects->interpolatedSounds.size(); ++s)
            delete effects->interpolatedSounds[s].second;                                    // operator delete
        effects->interpolatedSounds.clear();
        delete effects;
    }
    state->engineEffects.clear();
}

void ShipObjectEffectsBackend::removeBoosterEffect(ShipObject &ship)
{
    if (ShipState *const state = findState(ship))
        state->boosterSound.setObjectFromClientData(nullptr);
}

// ContrailData::createAppearance: a swoosh between the two hardpoints of the data, or behind the one when there is only one; none without a template
static Appearance *createContrailAppearance(const ContrailData &data, Appearance *appearance)
{
    const SwooshAppearanceTemplate *const swooshTemplate = dynamic_cast<const SwooshAppearanceTemplate *>(data.m_swooshAppearanceTemplate);   // +0x40
    if (!swooshTemplate)
        return nullptr;
    if (!data.m_hardpointName1.empty())                                                      // +0x18
        return new SwooshAppearance(swooshTemplate, appearance, ConstCharCrcString(data.m_hardpointName0.c_str()), ConstCharCrcString(data.m_hardpointName1.c_str()));
    return new SwooshAppearance(swooshTemplate, appearance, ConstCharCrcString(data.m_hardpointName0.c_str()));
}

// the contrails of an object and of its children (depth first, the children first): a contrail of the client data file whose hardpoints the appearance has
// unless an earlier contrail named it as overridden, becomes a child object with the swoosh (named after the contrail, attached to the object)
void ShipObjectEffectsBackend::addContrails(ShipState &state, Object &object, std::vector<std::pair<std::string, int> > &overrides, std::vector<Watcher<Object> > &existing)
{
    for (int i = 0; i < object.getNumberOfChildObjects(); ++i)
    {
        Object *const child = object.getChildObject(i);
        if (child && !child->getKill())
            addContrails(state, *child, overrides, existing);
    }
    Appearance *const appearance = object.getAppearance();
    const ClientDataFile *const clientData = appearance ? clientDataOf(object) : nullptr;
    const std::vector<ContrailData *> *const contrails = clientData ? clientData->getContrailDataVector() : nullptr;
    if (!contrails)
        return;
    for (size_t c = 0; c < contrails->size(); ++c)
    {
        const ContrailData &data = *(*contrails)[c];
        Transform hardpoint;
        const ConstCharCrcString hardpoint0(data.m_hardpointName0.c_str());
        const ConstCharCrcString hardpoint1(data.m_hardpointName1.c_str());
        if (!appearance->findHardpoint(hardpoint0, hardpoint))
            continue;
        if (!hardpoint1.isEmpty() && !appearance->findHardpoint(hardpoint1, hardpoint))
            continue;
        if (!data.m_overrideName.empty())                                                    // +0x30: the named contrail is not made any more
            overrides.push_back(std::make_pair(data.m_overrideName, 0));
        bool overridden = false;
        for (size_t o = 0; o < overrides.size() && !overridden; ++o)
            overridden = overrides[o].first == data.m_name;
        if (overridden)
            continue;
        // looks for a contrail of the old list on this object with the same hardpoint, comparing the CrcString at +0xa0 of the plain Object (0xa0 bytes)
        // past the end of the object, so it does not find one in practice -- a new contrail is made every time and the old ones are killed by resetContrails
        Appearance *const swoosh = createContrailAppearance(data, appearance);
        if (!swoosh)
            continue;
        Object *const contrail = new Object;                                                 // operator new(0xa0)
        contrail->setDebugName(data.m_name.c_str());
        contrail->setAppearance(swoosh);
        RenderWorld::addObjectNotifications(*contrail);
        object.addChildObject_o(contrail);
        if (SwooshAppearance *const swooshAppearance = SwooshAppearance::asSwooshAppearance(swoosh))
            swooshAppearance->setWidth(data.m_width);
        swoosh->useRenderEffectsFlag(true);
        state.contrails.push_back(Watcher<Object>(contrail));
    }
    (void)existing;
}

// the contrails are made again for the ship's object tree; the old contrail objects that are not in the new list are killed
void ShipObjectEffectsBackend::resetContrails(ShipObject &ship)
{
    ShipState &state = stateOf(ship);
    std::vector<Watcher<Object> > old(state.contrails);
    state.contrails.clear();
    std::vector<std::pair<std::string, int> > overrides;                                     // the std::set<std::string>
    addContrails(state, ship, overrides, old);
    for (size_t i = 0; i < old.size(); ++i)
    {
        Object *const contrail = old[i].getPointer();
        if (!contrail)
            continue;
        bool kept = false;
        for (size_t n = 0; n < state.contrails.size() && !kept; ++n)
            kept = state.contrails[n].getPointer() == contrail;
        if (!kept)
            contrail->kill();                                                                // vtable +0x18
    }
}

// the player's ship hears the ships that pass it.  The timers of the ships that played run down (a ship plays again 5 s after its last fly by); the
// collision world is asked for the ships within 50 m of the point 25 m ahead; a ship that is not the player's and has no running timer plays its chassis' fly by sound
// when it comes head on (the two forward vectors at more than 120 degrees) faster than 60 % of its maximum, or when the player is slower than a quarter of its own
// maximum and the other ship faster than 60 % of its maximum
void ShipObjectEffectsBackend::updateFlybySounds(ShipObject &ship, float elapsedTime)
{
    X87::Rounder r;
    for (std::map<NetworkId, float>::iterator i = s_flyByTimers.begin(); i != s_flyByTimers.end();)
    {
        const float left = F(r(D(i->second) - elapsedTime));
        if (0.0f <= left)
        {
            i->second = left;
            ++i;
        }
        else
            i = s_flyByTimers.erase(i);
    }
    SpatialDatabase *const database = CollisionWorld::getDatabase();
    if (!database)
        return;
    const Transform &transform = ship.getTransform_o2w();
    const Vector k(transform.matrix[0][2], transform.matrix[1][2], transform.matrix[2][2]);
    const Vector position(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
    // K * 25 (each product stored), then the position plus it (each sum stored): the point 25 m ahead
    const float kx = F(r(D(k.x) * cs_flyByForward));
    const float ky = F(r(D(k.y) * cs_flyByForward));
    const float kz = F(r(D(k.z) * cs_flyByForward));
    const Vector center(F(r(D(position.x) + kx)), F(r(D(position.y) + ky)), F(r(D(position.z) + kz)));
    // the capsule from the point to the point plus Vector::zero of radius 50: its length is 0, so its normal is the zero vector (fsqrt)
    const Capsule capsule(center, center, cs_flyByRadius, Vector::zero, 0.0f);
    ColliderList results;
    database->queryFor(2, ship.getParentCell(), true, capsule, results);
    for (size_t i = 0; i < results.size(); ++i)
    {
        const CollisionProperty *const collision = results[i];
        if (!collision || !collision->isShip())                                              // +0x7c
            continue;
        Object &owner = const_cast<Object &>(collision->getOwner());                         // +4
        ClientObject *const clientObject = owner.asClientObject();                           // vtable +0x40
        ShipObject *const other = clientObject ? clientObject->asShipObject() : nullptr;     // vtable +0x74
        if (!other || other == &ship)
            continue;
        if (s_flyByTimers.find(other->getNetworkId()) != s_flyByTimers.end())
            continue;
        const Transform &otherTransform = other->getTransform_o2w();
        // the two forward vectors: z * z' + y * y' + x * x' on the stack
        const double dot = r(r(r(D(otherTransform.matrix[2][2]) * k.z) + r(D(otherTransform.matrix[1][2]) * k.y)) + r(D(otherTransform.matrix[0][2]) * k.x));
        bool headOn = false;
        if (dot < -0.5)
            headOn = r(D(other->getShipActualSpeedMaximum()) * D(0.6f)) < D(other->getCurrentSpeed());
        const bool slowPlayer = D(ship.getCurrentSpeed()) < r(D(ship.getShipActualSpeedMaximum()) * D(0.25f));
        const bool fastOther = r(D(other->getShipActualSpeedMaximum()) * D(0.6f)) < D(other->getCurrentSpeed());
        if (!(slowPlayer && fastOther) && !headOn)
            continue;
        const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(other->getChassisType());
        if (chassis && !chassis->getFlyBySound().empty())
        {
            Audio::attachSound(chassis->getFlyBySound().c_str(), ObjectAudio::adapterFor(other), nullptr);
            ++s_flyBySoundsPlayed;
        }
        s_flyByTimers[other->getNetworkId()] = cs_flyByHoldSeconds;
    }
}

// the glows of the object tree whose objects are named "booster" / "engine" (the whole name) and carry a GlowAppearance
void ShipObjectEffectsBackend::collectGlows(ShipState &state, Object &object)
{
    const char *const name = object.getDebugName();                                          // +0x18
    if (name && object.getAppearance() && dynamic_cast<GlowAppearance *>(object.getAppearance()))
    {
        if (std::strcmp(name, cs_booster) == 0)
        {
            if (!state.glowsBooster)
                state.glowsBooster = new std::vector<Watcher<Object> >;
            state.glowsBooster->push_back(Watcher<Object>(&object));
        }
        if (std::strcmp(name, cs_engine) == 0)
        {
            if (!state.glowsEngine)
                state.glowsEngine = new std::vector<Watcher<Object> >;
            state.glowsEngine->push_back(Watcher<Object>(&object));
        }
    }
    for (int i = 0; i < object.getNumberOfChildObjects(); ++i)
    {
        Object *const child = object.getChildObject(i);
        if (child && !child->getKill())
            collectGlows(state, *child);
    }
}

void ShipObjectEffectsBackend::updateGlowLists(ShipObject &ship)
{
    ShipState &state = stateOf(ship);
    if (state.glowsEngine)
        state.glowsEngine->clear();
    if (state.glowsBooster)
        state.glowsBooster->clear();
    collectGlows(state, ship);
}

// an engine slot loses the thruster effects and the engine glows, a booster slot the booster glows
void ShipObjectEffectsBackend::releaseEffectsForSlot(ShipObject &ship, int slot)
{
    const int type = ShipChassisSlotType::getComponentTypeForSlot(static_cast<ShipChassisSlotType::Type>(slot));
    if (type == 1)
    {
        removeThrusterEffects(ship);
        if (ShipState *const state = findState(ship))
            if (state->glowsEngine)
                state->glowsEngine->clear();
    }
    else if (type == 6)
    {
        if (ShipState *const state = findState(ship))
            if (state->glowsBooster)
                state->glowsBooster->clear();
    }
}

// the destructor's effect half: the thrusters go, the contrail and glow watchers are dropped (their objects stay with the ship), the booster sound stops, the
// fly by sound template is released
void ShipObjectEffectsBackend::destroy(ShipObject &ship)
{
    const std::map<const ShipObject *, ShipState *>::iterator found = m_states.find(&ship);
    if (found == m_states.end())
        return;
    removeThrusterEffects(ship);
    ShipState *const state = found->second;
    m_states.erase(found);
    state->contrails.clear();
    state->boosterSound.setObjectFromClientData(nullptr);
    if (state->flyByTemplate)
        SoundTemplateList::release(state->flyByTemplate);
    delete state->acquiringEffect;                                                           // vtable slot 0 (1) of +0x38
    state->acquiringEffect = nullptr;
    delete state->glowsEngine;
    delete state->glowsBooster;
    delete state;
}

// ---- the target appearance half ------------------------------------------------------------------------------------------------------------------

// the scale factor of the whole ship's target objects: the ship's sphere radius over 7.5 (fdiv, stored as a float); 1.0 for a component
static float targetScaleFactor(const ShipObject &ship, bool wholeShip)
{
    if (!wholeShip)
        return 1.0f;
    X87::Rounder r;
    return F(r(D(ship.getAppearanceSphereRadius()) / 7.5));
}

// the creating half: an object attached to the ship with the target appearance of the chassis (the targetable variant: vtable +0x84), scaled by the
// table's scale times the factor when that is a normal float
Object *ShipObjectEffectsBackend::createTargetAppearanceObject(ShipObject &ship, bool wholeShip)
{
    Object *const object = new Object;                                                       // operator new(0xa0)
    if (const AppearanceTemplate *const appearanceTemplate = ShipTargetAppearanceManager::getAppearanceTemplate(ship.getChassisType(), ship.isTargettable()))
    {
        Appearance *const appearance = appearanceTemplate->createAppearance();               // vtable +4
        object->setAppearance(appearance);
        appearance->useRenderEffectsFlag(true);
        X87::Rounder r;
        const double scale = r(D(ShipTargetAppearanceManager::getScale(ship.getChassisType())) * targetScaleFactor(ship, wholeShip));
        if (FLT_MIN < scale)
            object->setScale(Vector(F(scale), F(scale), F(scale)));
    }
    RenderWorld::addObjectNotifications(*object);
    object->attachToObject_p(&ship, true);
    return object;
}

// the rest: the silhouette distance (times the ship's sphere radius when it is a normal float) and the orientation flag
void ShipObjectEffectsBackend::getTargetAppearanceParameters(ShipObject &ship, float &silhouetteDistance, bool &useParentOrientation)
{
    X87::Rounder r;
    const float distance = ShipTargetAppearanceManager::getSilhouetteDistance(ship.getChassisType());
    silhouetteDistance = distance;
    if (FLT_MIN < distance)
        silhouetteDistance = F(r(D(ship.getAppearanceSphereRadius()) * distance));
    useParentOrientation = ShipTargetAppearanceManager::useParentOrientation(ship.getChassisType());
}

// the creating half: the acquired appearance of the chassis at the ship's intercept point, attached to the ship keeping its world transform
Object *ShipObjectEffectsBackend::createTargetAcquiredObject(ShipObject &ship, bool wholeShip)
{
    Object *const object = new Object;                                                       // operator new(0xa0)
    if (const AppearanceTemplate *const appearanceTemplate = ShipTargetAppearanceManager::getAcquiredAppearanceTemplate(ship.getChassisType()))
    {
        Appearance *const appearance = appearanceTemplate->createAppearance();
        object->setAppearance(appearance);
        appearance->useRenderEffectsFlag(true);
        X87::Rounder r;
        const double scale = r(D(ShipTargetAppearanceManager::getScale(ship.getChassisType())) * targetScaleFactor(ship, wholeShip));
        if (FLT_MIN < scale)
            object->setScale(Vector(F(scale), F(scale), F(scale)));
        const Vector intercept_w = ShipObject::getTargetInterceptPosition_w(0.0f, ship);
        if (const Object *const parent = object->getAttachedTo())                            // +0x34 (a new object has none)
            object->setPosition_p(parent->getTransform_o2w().rotateTranslate_p2l(intercept_w));
        else
            object->setPosition_p(intercept_w);
    }
    RenderWorld::addObjectNotifications(*object);
    object->attachToObject_w(&ship, true);
    return object;
}

// the creating half: the acquiring ClientEffect of the chassis at its target hardpoint, scaled by the table's scale times the ship's radius / 7.5
bool ShipObjectEffectsBackend::createAcquiringEffect(ShipObject &ship)
{
    const ClientEffectTemplate *const effectTemplate = ShipTargetAppearanceManager::getAcquiringEffectTemplate(ship.getChassisType());
    if (!effectTemplate)
        return false;
    ShipState &state = stateOf(ship);
    const CrcLowerString hardpoint(ShipTargetAppearanceManager::getHardpointName(ship.getChassisType()).getString());
    ClientEffect *const effect = effectTemplate->createClientEffect(&ship, hardpoint);
    state.acquiringEffect = effect;                                                          // +0x38
    effect->setUseRenderEnableFlags(true);
    X87::Rounder r;
    const double scale = r(D(ShipTargetAppearanceManager::getScale(ship.getChassisType())) * targetScaleFactor(ship, true));
    if (0.0 < scale)
        effect->setUniformScale(F(scale));
    effect->execute();                                                                       // vtable +4
    return true;
}

// inactive: the effect is deleted
void ShipObjectEffectsBackend::destroyAcquiringEffect(ShipObject &ship)
{
    if (ShipState *const state = findState(ship))
    {
        delete state->acquiringEffect;                                                       // vtable slot 0 (1)
        state->acquiringEffect = nullptr;
    }
}

// the debug flag part: the on / off ClientEffect of the chassis (the enemy variant by TangibleObject::isEnemyFlagSet) at its hardpoint
void ShipObjectEffectsBackend::playTargetAppearanceEffect(ShipObject &ship, bool active, bool wholeShip)
{
    const ClientEffectTemplate *const effectTemplate = ShipTargetAppearanceManager::getClientEffectTemplate(ship.getChassisType(), active, ship.isEnemyFlagSet());
    if (!effectTemplate)
        return;
    const CrcLowerString hardpoint(ShipTargetAppearanceManager::getHardpointName(ship.getChassisType()).getString());
    ClientEffect *const effect = effectTemplate->createClientEffect(&ship, hardpoint);
    effect->setUseRenderEnableFlags(true);
    X87::Rounder r;
    const double scale = r(D(ShipTargetAppearanceManager::getScale(ship.getChassisType())) * targetScaleFactor(ship, wholeShip));
    if (0.0 < scale)
        effect->setUniformScale(F(scale));
    effect->execute();
    delete effect;
}

void ShipObjectEffectsBackend::playTargetSound(ShipObject &ship, TargetSound sound)
{
    if (sound == TS_targetOn)
        ShipTargetAppearanceManager::playActivateSound(ship.getChassisType());
    else if (sound == TS_acquiring)
        ShipTargetAppearanceManager::playTargetAcquiringSoundName(ship.getChassisType());
    else
        ShipTargetAppearanceManager::playTargetAcquiredSoundName(ship.getChassisType());
}

// one blip: the component appearance of the chassis (the targetable variant), attached to the parent, scaled, at the hardpoint when there is one
Object *ShipObjectEffectsBackend::createComponentBlip(ShipObject &ship, Object &parent, const Transform *hardpointTransform, float scale)
{
    const AppearanceTemplate *const appearanceTemplate = ShipTargetAppearanceManager::getAppearanceTemplateForComponent(ship.getChassisType(), ship.isTargettable());
    if (!appearanceTemplate)
        return nullptr;
    Object *const blip = new Object;
    Appearance *const appearance = appearanceTemplate->createAppearance();
    blip->setAppearance(appearance);
    appearance->useRenderEffectsFlag(true);
    RenderWorld::addObjectNotifications(*blip);
    blip->attachToObject_p(&parent, true);
    blip->setScale(Vector(scale, scale, scale));
    if (hardpointTransform)
        blip->setTransform_o2p(*hardpointTransform);                                         // the 12 floats, positionAndRotationChanged (+0x58)
    return blip;
}

std::string ShipObjectEffectsBackend::describe(const ShipObject &ship) const
{
    Census c;
    const bool known = getCensus(ship, c);
    char text[512];
    std::snprintf(text, sizeof(text), "known=%d;engines=%d;thrusters=%d;thrusters_visible=%d;thruster_scale=%.3f;interpolated_sounds=%d;engine_sound_state=%d;"
                  "glows_engine=%d;glows_engine_active=%d;glows_booster=%d;glows_booster_active=%d;contrails=%d;booster_sound=%d;flyby_template=%d;"
                  "engine_fraction=%.3f;engine_on=%d;flyby_played=%d", known ? 1 : 0, c.engineEntries, c.thrusters, c.thrustersVisible, static_cast<double>(c.thrusterScale),
                  c.interpolatedSounds, c.engineSoundState, c.glowsEngine, c.glowsEngineActive, c.glowsBooster, c.glowsBoosterActive, c.contrails, c.boosterSound ? 1 : 0,
                  c.flyByTemplate ? 1 : 0, static_cast<double>(c.lastEngineFraction), c.lastEngineOn ? 1 : 0, c.flyBySoundsPlayed);
    return text;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------
bool ShipObjectEffectsBackend::getCensus(const ShipObject &ship, Census &census) const
{
    census = Census();
    census.flyBySoundsPlayed = s_flyBySoundsPlayed;
    const ShipState *const state = findState(ship);
    if (!state)
        return false;
    census.engineEntries = static_cast<int>(state->engineEffects.size());
    bool first = true;
    for (std::map<NetworkId, EngineEffects *>::const_iterator i = state->engineEffects.begin(); i != state->engineEffects.end(); ++i)
    {
        const EngineEffects &effects = *i->second;
        if (first)
            census.engineSoundState = effects.sounds.getState();
        first = false;
        census.interpolatedSounds += static_cast<int>(effects.interpolatedSounds.size());
        for (size_t t = 0; t < effects.thrusters.size(); ++t)
        {
            const Object *const thruster = effects.thrusters[t].getPointer();
            if (!thruster)
                continue;
            ++census.thrusters;
            const ParticleEffectAppearance *const particles = dynamic_cast<const ParticleEffectAppearance *>(thruster->getAppearance());
            if (particles)
            {
                if (census.thrustersVisible == 0)
                    census.thrusterScale = particles->getScale().x;
                ++census.thrustersVisible;
            }
        }
    }
    if (state->glowsEngine)
        for (size_t i = 0; i < state->glowsEngine->size(); ++i)
            if (const Object *const glow = (*state->glowsEngine)[i].getPointer())
            {
                ++census.glowsEngine;
                census.glowsEngineActive += glow->isActive() ? 1 : 0;
            }
    if (state->glowsBooster)
        for (size_t i = 0; i < state->glowsBooster->size(); ++i)
            if (const Object *const glow = (*state->glowsBooster)[i].getPointer())
            {
                ++census.glowsBooster;
                census.glowsBoosterActive += glow->isActive() ? 1 : 0;
            }
    for (size_t i = 0; i < state->contrails.size(); ++i)
        census.contrails += state->contrails[i].getPointer() ? 1 : 0;
    census.boosterSound = state->boosterSound.isActive();
    census.flyByTemplate = state->flyByTemplate != nullptr;
    census.lastEngineFraction = state->lastEngineFraction;
    census.lastEngineOn = state->lastEngineOn;
    return true;
}
