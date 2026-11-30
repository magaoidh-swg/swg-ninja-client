// HyperspaceStages.h -- the stages of the hyperspace cut scene (HyperspaceIoWin): the base class Stage (HyperspaceIoWin::Stage), CockpitStage (the cockpit view while the ship jumps),
// CockpitLeaveStage (the same view when the ship arrives) and ThirdPersonStage (the ship seen from behind while it flies away), with the stage data of "scene/hyperspace.iff"
// and the helpers the stages share.
//
//
//   Stage  vtable: [0] deleting destructor (body; the constructor only stores the vtable)
//   CockpitStage  vtable (7 slots): 0 deleting destructor, 1 begin, 2 alter, 3 draw, 4 isDone, 5 finish
//                    6 getStageData, 7 hideOtherObjects (a constant true)  constructor (sizeof 0x28)
//   CockpitLeaveStage vtable: the same slots, 0, 6 getStageData (the leave data), 7 false  constructor
//   ThirdPersonStage vtable: 0 deleting destructor, 1 begin, 2 alter, 3 draw, 4 isDone, 5 finish
//                    constructor (sizeof 0x1c)
//   the loader reads scene/hyperspace.iff (form HYPR, version 0000: load_0000) and fetches the three sound templates; HyperspaceIoWin::install
//   calls it and registers the exit chain entry that releases them.
//   helpers: findShipCameraCell, findTopMostRootObject, deactivateSpaceEnvironmentObjects, disableOtherObjectsThisFrame, letterBoxCamera.
//
// Original layouts: CockpitStage (0x28): +0 vptr | +4 Watcher<CockpitCamera> (target +8) | +0xc GameCamera * | +0x10 Watcher<ShipObject> (target +0x14) | +0x18 float elapsedTime |
// +0x1c Watcher<Object> particleObject (target +0x20) | +0x24 bool deactivatedEnvironment.  ThirdPersonStage (0x1c): the same up to +0x18.
//
// This is the one implementation of the translation unit.  Its x87 operation order follows the original's (the loader bit for
// bit, ThirdPersonStage::alter at 24 / 53 bits): load(Iff &), advanceThirdPersonTransform, the camera offset of ThirdPersonStage::begin and the particle
// offset of CockpitStage::begin through the copy of the rotation.  HyperspaceIoWin (src/client/game/core) owns the queue of these stages and binds the space
// environment service.
#ifndef SWG_CLIENT_GAME_SPACECONTROL_HYPERSPACESTAGES_H
#define SWG_CLIENT_GAME_SPACECONTROL_HYPERSPACESTAGES_H

#include "ShipObject.h"   // first: ShipBitArray.h needs std::numeric_limits<>::max() before windows.h defines the max macro (the Watcher members need complete types)

#include "CockpitCamera.h"
#include "Object.h"
#include "Vector.h"
#include "Watcher.h"

#include <string>
#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Appearance;
class CellProperty;
class ClientEffectTemplate;
class GameCamera;
class Iff;
class SoundTemplate;

namespace HyperspaceStages
{
    // the stage data of "scene/hyperspace.iff" (the statics)
    struct CockpitStageData
    {
        CockpitStageData() : cockpitStageTime(0.0f), particleOffset(0.0f) {}
        float cockpitStageTime;                    // +0   the seconds the stage lasts
        std::string particleAppearancePath;        // +4   the particle effect that is hung in front of the camera
        std::string clientEffectTemplatePath;      // +0x10 the client effect played at the camera
        float particleOffset;                      // +0x1c the particle's distance in front of the camera
        std::string hyperspaceCockpitSoundPath;    // +0x20 the sound played when the stage begins
    };
    struct ThirdPersonStageData
    {
        ThirdPersonStageData() : thirdPersonStageTime(0.0f), hyperspaceSpeed(0.0f), hyperspaceRadianRollsPerSecond(0.0f) {}
        float thirdPersonStageTime;                // +0
        float hyperspaceSpeed;                     // +4   metres per second the ship is moved along its z axis
        float hyperspaceRadianRollsPerSecond;      // +8
        std::string hyperspaceSoundPath;           // +0xc
    };

    const CockpitStageData &getEnterCockpitStageData();
    const CockpitStageData &getLeaveCockpitStageData();
    const ThirdPersonStageData &getThirdPersonStageData();
    float getSecondsToDisableOtherObjects();                  // the DATA chunk; 5.0 until the file is read
    void setStageDataForTesting(const CockpitStageData &enter, const ThirdPersonStageData &thirdPerson, const CockpitStageData &leave, float secondsToDisableOtherObjects);

    // opens scene/hyperspace.iff; a missing file keeps the defaults.  Only a HYPR form of version 0000 is read (any other version only formats the file location into a buffer the image never uses)
    // afterwards a sound template is fetched for every non-empty sound path (the references are held until remove).  Returns false when the file could not be opened.
    bool load();
    // the FORM HYPR part (Iff::enterForm(HYPR, optional) whose answer is not used, the version test, exitForm): true when the version 0000 was read
    bool load(Iff &iff);
    void load_0000(Iff &iff);                                // DATA / STG1 / STG2 / STG3
    void install();                                          // InstallTimer "HyperspaceIoWin::install", load, ExitChain "HyperspaceIoWinNamespace::remove"
    void remove();                                           // the cached sound templates are released
    bool isInstalled();
    int getCachedSoundCount();

    // ---- the seams ---------------------------------------------------------------------------------------------------------------------------------------
    struct Services
    {
        // TerrainObject::getInstance->getAppearance as a ClientSpaceTerrainAppearance (__RTDynamicCast against RTTI), then
        // getSpaceEnvironment and disableEnvironmentForHyperspace: the distance objects of the space environment are no longer drawn.
        // HyperspaceIoWin (src/client/game/core) binds it; the default logs UNIMPLEMENTED once and does nothing.
        void (*deactivateSpaceEnvironment)();
        // Game::getPlayer: the object the non piloted stage hides from its camera.  Default: Game::getPlayer.
        Object *(*getPlayer)();
        // SoundTemplateList::fetch / release of the cached sounds.  Defaults: SoundTemplateList.
        const SoundTemplate *(*fetchSoundTemplate)(const char *path);
        void (*releaseSoundTemplate)(const SoundTemplate *soundTemplate);
        // Audio::playSound(path).  Default: Audio::playSound.
        void (*playSound)(const char *path);
        // AppearanceTemplateList::createAppearance(path): the particle effect of the cockpit stage.  Default: AppearanceTemplateList::createAppearance.
        Appearance *(*createAppearance)(const char *path);
        // ClientEffectTemplateList::fetch(CrcLowerString(path)) (the caller owns one reference: ClientEffectTemplate::release).  Default: ClientEffectTemplateList::fetch.
        const ClientEffectTemplate *(*fetchClientEffectTemplate)(const char *path);
    };
    Services &services();
    void resetServices();

    // ---- the helpers ---------------------------------------------------------------------------------------------------------------------------------------
    // the first of "cockpit", "bridge" that is a cell of the ship's portal property; else the ship's parent cell
    CellProperty *findShipCameraCell(ShipObject *shipObject);
    // the object at the top of the parent / container chain (null for null)
    Object *findTopMostRootObject(Object *object);
    void deactivateSpaceEnvironmentObjects();
    // of the objects of the world lists 0 (tangible) and 1 (tangible, not targetable) every root object that is neither the ship nor the camera is hidden for this render
    void disableOtherObjectsThisFrame(const ShipObject *playerShip, const Object *currentCamera);
    // the camera viewport is narrowed to a wide screen band (the original never calls it)
    void letterBoxCamera(GameCamera *camera);
    const char *const *cockpitCellNames();                   // {"cockpit", "bridge", null}

    // ---- the stages ---------------------------------------------------------------------------------------------------------------------------------------
    class Stage
    {
    public:
        virtual ~Stage();
        virtual void begin() = 0;
        virtual void alter(float time) = 0;
        virtual void draw() = 0;
        virtual bool isDone() const = 0;
        virtual void finish() = 0;
        virtual const char *getName() const = 0;             // not in the original (for the reports and tests): "CockpitStage", "CockpitLeaveStage", "ThirdPersonStage"
    protected:
        Stage();
    private:
        Stage(const Stage &);
        Stage &operator=(const Stage &);
    };

    class CockpitStage : public Stage
    {
    public:
        CockpitStage(CockpitCamera *sourceCamera, ShipObject *playerShip);
        virtual ~CockpitStage();
        virtual void begin();
        virtual void alter(float time);
        virtual void draw();
        virtual bool isDone() const;
        virtual void finish();
        virtual const char *getName() const;

        float getElapsedTime() const { return m_elapsedTime; }
        GameCamera *getCamera() const { return m_camera; }
        Object *getParticleObject() const { return m_particleObject.getPointer(); }
        bool hasDeactivatedEnvironment() const { return m_deactivatedEnvironment; }

    private:
        CockpitStage();
        CockpitStage(const CockpitStage &);
        CockpitStage &operator=(const CockpitStage &);

        virtual const CockpitStageData &getStageData() const;
        virtual bool hideOtherObjects() const;                                   // slot 7: true

        Watcher<CockpitCamera> m_sourceCamera;                                   // +4 (target +8)
        GameCamera *const m_camera;                                              // +0xc
        Watcher<ShipObject> m_playerShip;                                        // +0x10 (target +0x14)
        float m_elapsedTime;                                                     // +0x18
        Watcher<Object> m_particleObject;                                        // +0x1c (target +0x20)
        bool m_deactivatedEnvironment;                                           // +0x24

        friend class CockpitLeaveStage;
    };

    class CockpitLeaveStage : public CockpitStage
    {
    public:
        CockpitLeaveStage(CockpitCamera *sourceCamera, ShipObject *playerShip);
        virtual ~CockpitLeaveStage();
        virtual const char *getName() const;
    private:
        CockpitLeaveStage();
        CockpitLeaveStage(const CockpitLeaveStage &);
        CockpitLeaveStage &operator=(const CockpitLeaveStage &);

        virtual const CockpitStageData &getStageData() const;
        virtual bool hideOtherObjects() const;                                   // slot 7: false
    };

    class ThirdPersonStage : public Stage
    {
    public:
        ThirdPersonStage(CockpitCamera *sourceCamera, ShipObject *playerShip);
        virtual ~ThirdPersonStage();
        virtual void begin();
        virtual void alter(float time);
        virtual void draw();
        virtual bool isDone() const;
        virtual void finish();
        virtual const char *getName() const;

        float getElapsedTime() const { return m_elapsedTime; }
        GameCamera *getCamera() const { return m_camera; }

    private:
        ThirdPersonStage();
        ThirdPersonStage(const ThirdPersonStage &);
        ThirdPersonStage &operator=(const ThirdPersonStage &);

        Watcher<CockpitCamera> m_sourceCamera;                                   // +4 (target +8)
        GameCamera *const m_camera;                                              // +0xc
        Watcher<ShipObject> m_playerShip;                                        // +0x10 (target +0x14)
        float m_elapsedTime;                                                     // +0x18
    };

    // the direction (from the ship) the third person camera is placed in, scaled by the camera's maximum zoom (the statics)
    Vector getCameraOffsetDirection();

    // the per frame move of the ship in the third person stage: along its own z axis by speed * time -- the rotation of (0, 0, distance) written out as
    // the original does ((m20 + m21) * 0 + m22 * distance per row) -- added to the translation, then a roll by radian rolls per second * time (Transform::roll_l);
    // every x87 operation is rounded to the precision control
    void advanceThirdPersonTransform(Transform &transform, float elapsedTime, float speed, float radianRollsPerSecond);
}

SWG_ORIGINAL_LAYOUT(sizeof(HyperspaceStages::Stage) == 0x4, "Stage is the vtable pointer (constructor)");
SWG_ORIGINAL_LAYOUT(sizeof(HyperspaceStages::CockpitStage) == 0x28, "CockpitStage is 0x28 bytes (constructor: members up to +0x24)");
SWG_ORIGINAL_LAYOUT(sizeof(HyperspaceStages::CockpitLeaveStage) == 0x28, "CockpitLeaveStage adds nothing to CockpitStage (constructor)");
SWG_ORIGINAL_LAYOUT(sizeof(HyperspaceStages::ThirdPersonStage) == 0x1c, "ThirdPersonStage is 0x1c bytes (constructor: members up to +0x18)");

#endif
