// HyperspaceIoWin.h -- HyperspaceIoWin (0x5c bytes in the original) and its stages (HyperspaceIoWin::Stage, CockpitStage,
// CockpitLeaveStage, ThirdPersonStage): the jump to / the arrival from hyperspace of the player's ship: an IoWin on top of the GroundScene that plays a sequence of stages, each
// rendering the world through its own GameCamera (the cockpit with the hyperspace particle and client effect, then a third person "sling shot" of the ship).
//
#ifndef SWG_CLIENT_GAME_CORE_HYPERSPACEIOWIN_H
#define SWG_CLIENT_GAME_CORE_HYPERSPACEIOWIN_H

#include "HyperspaceStages.h"
#include "IoWin.h"
#include "Transform.h"
#include "Watcher.h"

#include <deque>
#include <string>

class CellProperty;
class CockpitCamera;
class Iff;
class Object;
class ShipObject;

class HyperspaceIoWin : public IoWin
{
public:
    enum State
    {
        S_enter = 0,                                                        // the jump: CockpitStage, ThirdPersonStage
        S_leave = 1                                                         // the arrival: CockpitLeaveStage
    };

    // the stage interface and the data of scene/hyperspace.iff (HyperspaceStages)
    typedef HyperspaceStages::Stage Stage;
    typedef HyperspaceStages::CockpitStageData CockpitStageData;
    typedef HyperspaceStages::ThirdPersonStageData ThirdPersonStageData;

    // InstallTimer, the loader, the exit chain entry "HyperspaceIoWinNamespace::remove" (HyperspaceStages::install); first the space environment
    // service of the stages is bound to deactivateSpaceEnvironmentObjects below
    static void install();
    static void remove();
    static bool getPlayHyperspaceBeforeSceneChange();
    static void setPlayHyperspaceBeforeSceneChange(bool play);

    static bool load() { return HyperspaceStages::load(); }
    static bool load(Iff &iff) { return HyperspaceStages::load(iff); }                            // the FORM HYPR part
    static const CockpitStageData &getEnterCockpitStageData() { return HyperspaceStages::getEnterCockpitStageData(); }
    static const CockpitStageData &getLeaveCockpitStageData() { return HyperspaceStages::getLeaveCockpitStageData(); }
    static const ThirdPersonStageData &getThirdPersonStageData() { return HyperspaceStages::getThirdPersonStageData(); }
    static float getSecondsToDisableOtherObjects() { return HyperspaceStages::getSecondsToDisableOtherObjects(); }
    static int getNumberOfCachedSounds() { return HyperspaceStages::getCachedSoundCount(); }
    static Vector getCameraOffsetDirection() { return HyperspaceStages::getCameraOffsetDirection(); }
    static void advanceThirdPersonTransform(Transform &transform, float elapsedTime, float speed, float radianRollsPerSecond)
    {
        HyperspaceStages::advanceThirdPersonTransform(transform, elapsedTime, speed, radianRollsPerSecond);
    }
    static CellProperty *findShipCameraCell(ShipObject &shipObject) { return HyperspaceStages::findShipCameraCell(&shipObject); }
    static Object *findTopMostRootObject(Object *object) { return HyperspaceStages::findTopMostRootObject(object); }
    // TerrainObject::getInstance, its appearance as a ClientSpaceTerrainAppearance, getSpaceEnvironment,
    // disableEnvironmentForHyperspace -- the function the stages reach through HyperspaceStages::Services::deactivateSpaceEnvironment
    static void deactivateSpaceEnvironmentObjects();

    HyperspaceIoWin(CockpitCamera *sourceCamera, ShipObject *playerShip, State state, bool testing);
    virtual ~HyperspaceIoWin();

    virtual IoResult processEvent(IoEvent *event);
    virtual void draw() const;

    void onSceneChanged();

    // what the tests read
    State getState() const { return m_currentState; }
    int getNumberOfStages() const { return static_cast<int>(m_stages.size()); }
    const Stage *getCurrentStageToRender() const { return m_currentStageToRender; }
    int getCameraModeToRestore() const { return m_cameraModeToRestore; }
    float getFieldOfViewToRestore() const { return m_fieldOfView; }

private:
    HyperspaceIoWin();
    HyperspaceIoWin(const HyperspaceIoWin &);
    HyperspaceIoWin &operator=(const HyperspaceIoWin &);

    class SceneChangedReceiver;

    std::deque<Stage *> m_stages;                                           // +0x0c
    Watcher<CockpitCamera> m_sourceCamera;                                  // +0x34
    Watcher<ShipObject> m_playerShip;                                       // +0x3c
    Stage *m_currentStageToRender;                                          // +0x44
    int m_cameraModeToRestore;                                              // +0x48
    bool m_showCockpit;                                                     // +0x4c
    float m_fieldOfView;                                                    // +0x50
    State m_currentState;                                                   // +0x54
    bool m_clampMovementToZoneVolume;                                       // +0x58
    SceneChangedReceiver *m_sceneChangedReceiver;                           // the callback object of the original (0x44 bytes there)
};

#endif
