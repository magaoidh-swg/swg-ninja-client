// ShipObjectEffectsBackend.h -- the effect making half of ShipObjectEffects: the thruster particles of the
// engines and their scale with the throttle, the engine sound state machines (undamaged / damaged) and the interpolated sounds of the engines' client data files, the
// booster sound, the engine and booster glows, the contrails (swooshes between two hardpoints), the fly by sounds of passing ships and the camera shake of the
// booster.  It also holds the two sound helpers of the ship effects: InterpolatedSoundRuntime and ShipEngineSounds.
//
// ShipObjectEffects (src/client/game/ship, the "state half") keeps the target appearance state and calls ShipObjectEffects::Backend for everything that needs
// the client data files, the particles, the swooshes and the audio, which the ship library cannot link.  This backend is the production one: SpaceCombatInstall::install
// sets it.  The state the original keeps in ShipObjectEffects (+0x04 the engine effects map, +0x08 the contrails, +0x0c the booster sound, +0x10 the fly by sound
// template, +0x3c / +0x40 the engine / booster glows) is kept here per ship, created on the first call and destroyed by Backend::destroy.
//
// Engine effects (the value of the map +0x04, keyed by the engine object's id, 0x1528 bytes in the original): +0x20 the thruster objects (watchers), +0x2c the undamaged
// and +0xaa0 the damaged engine sounds (ShipEngineSounds), +0x1514 the interpolated sounds (pairs of the damage fraction they start at and the runtime).
//
// The target appearance half: the object around a targeted ship, the acquired object, the acquiring ClientEffect, the on / off
// ClientEffect of the debug flag useTargetAppearanceEffects, the component blips and the target sounds, all from the chassis' rows of
// ShipTargetAppearanceManager (datatables/space/ship_target_appearance.iff).
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SHIPOBJECTEFFECTSBACKEND_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SHIPOBJECTEFFECTSBACKEND_H

#include "AudioTypes.h"
#include "NetworkId.h"
#include "ShipObjectEffects.h"
#include "Watcher.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

class InterpolatedSound;
class Object;
class ShipObject;
class SoundTemplate;
class VehicleThrusterSoundData;

// 0x14 bytes: one interpolated sound of a client data file played on an object; its value follows a target (the engine's speed fraction, the
// booster throttle) at the up / down rates of the data and gives the volume and the pitch delta between the limits of the data
class InterpolatedSoundRuntime
{
public:
    InterpolatedSoundRuntime();
    ~InterpolatedSoundRuntime();
    void setObject(Object *object, const InterpolatedSound &sound);
    void setObjectFromClientData(Object *object);                       // ClientDataFile::getInterpolatedSound of the object
    void alter(bool playing, float target, float elapsedTime);
    bool isActive() const;                                              // an object and data
    void setEnabled(bool enabled) { m_enabled = enabled; }

    float getValue() const { return m_value; }
    bool isEnabled() const { return m_enabled; }
    const SoundId &getSoundId() const { return m_soundId; }
    const Object *getObject() const { return m_object.getPointer(); }

private:
    InterpolatedSoundRuntime(const InterpolatedSoundRuntime &);
    InterpolatedSoundRuntime &operator=(const InterpolatedSoundRuntime &);

    Watcher<Object> m_object;                                           // 0x00 (a heap watcher in the original, vtable)
    InterpolatedSound *m_data;                                          // +0x04 (a copy of the data, 0x30 bytes)
    float m_value;                                                      // +0x08
    SoundId m_soundId;                                                  // +0x0c (a heap SoundId, 0x20c bytes)
    bool m_enabled;                                                     // +0x10 (true)
};

// 0xa74 bytes: the engine sound state machine of one engine -- idle, accelerating, decelerating and running samples of the client data file's
// thruster sounds, cross faded as the ship's speed fraction passes the running threshold.  It is the code of VehicleHoverDynamicsClient's engine sound set
// with these differences in the ship copy: the sounds are attached to an owner object (a watcher, +0xa60) at the hardpoint of the data (+0xa68) and only
// while the owner exists; the running threshold is a tenth of +0xa5c (setMaxSpeed sets it; nothing calls that, so it stays 0: any speed fraction above 0 runs); a
// transition ends when less than a quarter of the transition sample (clamped to 0.5 .. 2 s) is left; a reversal whose sample does not play starts the reverse sample at
// once.
class ShipEngineSounds
{
public:
    enum State { S_idle = 0, S_accelerating = 1, S_decelerating = 2, S_running = 3 };

    ShipEngineSounds();
    void setOwner(Object *owner);
    void setMaxSpeed(float maxSpeed) { m_maxSpeed = maxSpeed; }         // never called
    void copySoundNames(const VehicleThrusterSoundData &sounds, bool damaged);
    void update(float elapsedTime, float speed);
    void stop();

    int getState() const { return m_state; }
    int getTargetState() const { return m_targetState; }
    const SoundId &getSound(int slot) const { return m_sound[slot]; }   // 0 idle (+0), 1 run (+0x20c), 2 accel (+0x418), 3 decel (+0x624)
    const std::string &getHardpointName() const { return m_hardpointName; }

private:
    enum Slot { SLOT_idle = 0, SLOT_run = 1, SLOT_accel = 2, SLOT_decel = 3 };
    SoundId &ownSound(int state);
    SoundId &oppositeSound(int state);
    int &cachedLength(int state);
    void setSoundName(SoundId &slot, const std::string &name);
    void startSound(SoundId &slot, float fadeInTime, int startOffsetMilliseconds);
    void beginTransition();
    void finishTransition();
    void reverseTransition();

    SoundId m_sound[4];                                                 // +0 idle, +0x20c run, +0x418 accel, +0x624 decel
    float m_fadeProgress;                                               // +0x830 (1)
    float m_fadeRate;                                                   // +0x834 (1)
    float m_startOffsetSeconds;                                         // +0x838
    bool m_synced;                                                      // +0x83c
    SoundId m_fadingIn;                                                 // +0x840
    int m_state;                                                        // +0xa4c
    int m_targetState;                                                  // +0xa50
    int m_length[2];                                                    // +0xa54 (the accelerating sample), +0xa58 (any other)
    float m_maxSpeed;                                                   // +0xa5c
    Watcher<Object> m_owner;                                            // +0xa60
    std::string m_hardpointName;                                        // +0xa68
};

class ShipObjectEffectsBackend : public ShipObjectEffects::Backend
{
public:
    static void install();                                              // ShipObjectEffects::setBackend (SpaceCombatInstall::install)
    static void remove();
    static ShipObjectEffectsBackend *getInstance();

    // what the reports and the tests read of one ship's effects
    struct Census
    {
        int engineEntries = 0;
        int thrusters = 0;
        int thrustersVisible = 0;                                       // thruster objects whose particle effect appearance exists
        float thrusterScale = 0.0f;                                     // the scale of the first thruster particle effect
        int interpolatedSounds = 0;
        int engineSoundState = -1;                                      // the undamaged engine sounds of the first engine
        int glowsEngine = 0, glowsEngineActive = 0;
        int glowsBooster = 0, glowsBoosterActive = 0;
        int contrails = 0;
        bool boosterSound = false;
        bool flyByTemplate = false;
        float lastEngineFraction = 0.0f;                                // the speed fraction of the last updateEngineEffects
        bool lastEngineOn = false;
        int flyBySoundsPlayed = 0;                                      // fly by sounds attached since the install
    };
    bool getCensus(const ShipObject &ship, Census &census) const;

    // ---- ShipObjectEffects::Backend
    virtual void initialize(ShipObject &ship);
    virtual void updateComponentState(ShipObject &ship, TangibleObject &component, int slot, float oldDamageLevel, float currentDamageLevel);
    virtual void updateEngineEffects(ShipObject &ship, float elapsedTime, float throttle, bool engineOn);
    virtual void resetEngineEffects(ShipObject &ship, ClientObject &child, int slot);
    virtual void removeThrusterEffects(ShipObject &ship);
    virtual void removeBoosterEffect(ShipObject &ship);
    virtual void resetContrails(ShipObject &ship);
    virtual void updateFlybySounds(ShipObject &ship, float elapsedTime);
    virtual void updateGlowLists(ShipObject &ship);
    virtual void releaseEffectsForSlot(ShipObject &ship, int slot);
    virtual void destroy(ShipObject &ship);
    virtual std::string describe(const ShipObject &ship) const;                                                         // the census as key=value text
    virtual Object *createTargetAppearanceObject(ShipObject &ship, bool wholeShip);
    virtual Object *createTargetAcquiredObject(ShipObject &ship, bool wholeShip);
    virtual bool createAcquiringEffect(ShipObject &ship);
    virtual void destroyAcquiringEffect(ShipObject &ship);
    virtual void playTargetAppearanceEffect(ShipObject &ship, bool active, bool wholeShip);
    virtual void playTargetSound(ShipObject &ship, TargetSound sound);
    virtual Object *createComponentBlip(ShipObject &ship, Object &parent, const Transform *hardpointTransform, float scale);
    virtual void getTargetAppearanceParameters(ShipObject &ship, float &silhouetteDistance, bool &useParentOrientation);

    struct EngineEffects;
    struct ShipState;

private:
    ShipState &stateOf(const ShipObject &ship);
    ShipState *findState(const ShipObject &ship) const;
    void collectGlows(ShipState &state, Object &object);
    void addContrails(ShipState &state, Object &object, std::vector<std::pair<std::string, int> > &overrides,
                      std::vector<Watcher<Object> > &existing);

    std::map<const ShipObject *, ShipState *> m_states;
};

#endif
