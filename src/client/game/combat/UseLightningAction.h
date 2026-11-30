// UseLightningAction.h -- the runtime action of the "ULAT" playback action template: force lightning.  One or two emitter hardpoints of the attacker shoot `level`
// rotating bolts at the defender; the bolts grow out of the attacker for the grow fraction of the total time and die back from the death fraction on.
//
#ifndef SWG_CLIENT_GAME_COMBAT_USELIGHTNINGACTION_H
#define SWG_CLIENT_GAME_COMBAT_USELIGHTNINGACTION_H

#include "AudioTypes.h"
#include "CrcStrings.h"
#include "PlaybackAction.h"
#include "Watcher.h"

#include <vector>

class AppearanceTemplate;
class Object;
class UseLightningActionTemplate;

class UseLightningAction : public PlaybackAction
{
public:
    static void install();

    explicit UseLightningAction(const UseLightningActionTemplate &actionTemplate);
    virtual ~UseLightningAction();

    virtual void cleanup(PlaybackScript &script);
    virtual bool update(float deltaTime, PlaybackScript &script);

    // test support
    bool    isStarted() const { return m_started; }
    float   getCurrentTime() const { return m_currentTime; }
    float   getTotalTime() const { return m_totalTime; }
    float   getGrowEndTime() const { return m_growEndTime; }
    float   getDeathStartTime() const { return m_deathStartTime; }
    int     getLevel() const { return m_level; }
    int     getHardpointCount() const { return m_hardpointCount; }
    Object *getBoltObject() const { return m_boltObject.getPointer(); }
    const std::vector<float> &getBoltAngleOffsets() const { return m_boltAngleOffsets; }
    float   getRotationRate() const { return m_rotationRate; }
    float   getBoltRotationRadius() const { return m_boltRotationRadius; }

private:
    UseLightningAction(const UseLightningAction &);
    UseLightningAction &operator=(const UseLightningAction &);

    const UseLightningActionTemplate &getOurTemplate() const;
    void realCleanup();
    bool initialize(PlaybackScript &script);
    bool updateBolt(int boltIndex, float startFraction, float endFraction);

    bool                m_started;              // +8
    float               m_currentTime;          // +0xc
    float               m_totalTime;            // +0x10
    float               m_growEndTime;          // +0x14
    float               m_deathStartTime;       // +0x18
    int                 m_level;                // +0x1c
    Watcher<Object>     m_attacker;             // +0x20
    Watcher<Object>     m_defender;             // +0x28
    int                 m_hardpointCount;       // +0x30
    int                 m_boltCount;            // +0x34
    TemporaryCrcString  m_emitterHardpoint[2];  // +0x38, +0x240
    Watcher<Object>     m_boltObject;           // +0x448
    float               m_boltRotationRadius;   // +0x450
    std::vector<float>  m_boltAngleOffsets;     // +0x454
    float               m_boltBaseRotation;     // +0x460
    float               m_rotationRate;         // +0x464
    SoundId             m_loopSound;            // +0x468
    const AppearanceTemplate *m_appearanceTemplate;   // +0x674
};

#endif
