// VehicleHoverDynamicsClient.h -- the client side of the hover vehicle (speeder bike) physics: the shared VehicleHoverDynamics plus the vehicle parameters from the
// creature, the engine sounds, the thruster particles and the ground (dust / splash) effects of the client data file, and the lean of the rider.
//
#ifndef SWG_CLIENT_GAME_VEHICLE_VEHICLEHOVERDYNAMICSCLIENT_H
#define SWG_CLIENT_GAME_VEHICLE_VEHICLEHOVERDYNAMICSCLIENT_H

#include "AudioTypes.h"
#include "Transform.h"
#include "VehicleHoverDynamics.h"

#include <vector>

class ClientDataFile;
class Object;
class ParticleEffectAppearance;
class VehicleGroundEffectData;
class VehicleThrusterSoundData;

class VehicleHoverDynamicsClient : public VehicleHoverDynamics
{
public:
    // the engine sound state machine of one sound set
    enum EngineState { ES_idle = 0, ES_accelerating = 1, ES_decelerating = 2, ES_running = 3 };
    enum EngineSlot { SLOT_idle = 0, SLOT_run = 1, SLOT_accel = 2, SLOT_decel = 3 };   // memory order +0, +0x20c, +0x418, +0x624

    class EngineSoundSet
    {
    public:
        EngineSoundSet();
        void setSoundName(SoundId &slot, const std::string &name);
        void startSound(SoundId &slot, float fadeInTime, int startOffsetMilliseconds);
        void update(float time, float speed);
        void beginTransition();
        void finishTransition();
        void reverseTransition();
        SoundId &ownSound(int state);                                               // the sound a state plays (idle: idle, 1: accel, 2: decel, 3: run)
        SoundId &oppositeSound(int state);                                          // the sound of state (3 - state)

        SoundId m_sound[4];            // +0 idle, +0x20c run, +0x418 accel, +0x624 decel
        float m_fadeProgress;          // +0x830
        float m_fadeRate;              // +0x834
        float m_startOffsetSeconds;    // +0x838
        bool m_synced;                 // +0x83c
        SoundId m_fadingIn;            // +0x840
        int m_state;                   // +0xa4c
        int m_targetState;             // +0xa50
        VehicleHoverDynamicsClient *m_owner;   // +0xa54
        int m_length[2];               // +0xa58 (sound length cached while the accel sound runs), +0xa5c (any other)
    };

    // one ground (dust or splash) effect
    class GroundEffect
    {
    public:
        GroundEffect(Object *owner, const VehicleGroundEffectData *data);
        void setActive(Object *owner, bool active);
        void alter(Object *owner, float speedFraction);

        Object *m_object;                      // +0x000 the child object that carries the particle effect (NULL while inactive)
        SoundId m_sound;                       // +0x004
        Transform m_transform;                 // +0x210 the hardpoint of the effect in the vehicle frame
        ParticleEffectAppearance *m_particles; // +0x240
        Object *m_cachedObject;                // +0x244 the object of the last deactivation (reused while its particles still live)
        ParticleEffectAppearance *m_cachedParticles;   // +0x248
        float m_scale;                         // +0x24c
        const VehicleGroundEffectData *m_data; // +0x250
    };

    VehicleHoverDynamicsClient(Object *owner, float yaw, float hoverHeight, const char *clientDataFilename);
    virtual ~VehicleHoverDynamicsClient();
    virtual float alter(float time);

    // test / diagnostics access
    const std::vector<ParticleEffectAppearance *> &getThrusterParticles() const { return m_thrusterParticles; }
    std::vector<GroundEffect> &getGroundEffects() { return m_groundEffects; }
    EngineSoundSet &getEngineSounds() { return m_engineA; }            // +0xc4
    EngineSoundSet &getDamagedEngineSounds() { return m_engineB; }     // +0xb24
    float getLastHealthFraction() const { return m_lastHealthFraction; }
    float getLastSpeedFraction() const { return m_speedFraction; }
    float getRiderLean() const { return m_riderLean; }
    int getAlterCount() const { return m_alterCount; }
    const ClientDataFile *getClientData() const { return m_clientData; }

protected:
    virtual void showDebugBoxHoverPlane(const Vector &lookAhead) const;
    virtual void showDebugBoxHeight(const Vector &lookAhead) const;
    virtual void updateCrumbTrail() const;

private:
    VehicleHoverDynamicsClient(const VehicleHoverDynamicsClient &);
    VehicleHoverDynamicsClient &operator=(const VehicleHoverDynamicsClient &);

    void copySoundNames(const VehicleThrusterSoundData &sounds);
    void updateEngineSounds(float targetSpeed, float time);
    void alterGroundEffects(float time, float speedFraction);

    std::vector<ParticleEffectAppearance *> m_thrusterParticles;                     // +0xc0
    EngineSoundSet m_engineA;                                                        // +0xc4
    EngineSoundSet m_engineB;                                                        // +0xb24
    float m_lastHealthFraction;                                                      // +0x1584
    const ClientDataFile *m_clientData;                                              // +0x1588
    int m_alterCount;                                                                // +0x158c
    std::vector<GroundEffect> m_groundEffects;                                       // +0x1590
    float m_speedFraction;                                                           // +0x1594
    float m_riderLean;                                                               // +0x1598
};

#endif
