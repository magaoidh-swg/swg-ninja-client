// ShipObjectEffects.h -- the visual and audible effects of a ship: engine / booster thrusters and their sound, contrails, glows, the fly by sound, the
// target blip / target acquisition effects.
//
// SCOPE: the engine / booster / contrail / glow / flyby / blip creation code of this class is the "particle and sound render half" (it needs ClientEffect,
// SwooshAppearance, InterpolatedSoundRuntime, the target appearance tables).  What is implemented here is the state the rest of the ship code reads
// and writes: the target appearance flags and slot, the acquisition state, the hit range / hardpoint lookup, the engine throttle computation
// and the booster / engine bookkeeping.  Every function that creates or drives an effect object goes through ShipObjectEffects::Backend:
// ShipObjectEffectsBackend (src/client/game/spaceManagers/spaceCombat) implements it and SpaceCombatInstall installs it.  Without a backend each such call
// logs "UNIMPLEMENTED: ..." once (ShipObjectExternals::unimplemented) and never reports success.
#ifndef SWG_CLIENT_GAME_SHIP_SHIPOBJECTEFFECTS_H
#define SWG_CLIENT_GAME_SHIP_SHIPOBJECTEFFECTS_H

#include "ShipTimer.h"
#include "Transform.h"
#include "Watcher.h"

#include <map>
#include <string>
#include <vector>

class ClientObject;
class Object;
class ShipObject;
class TangibleObject;

class ShipObjectEffects
{
public:
    typedef Watcher<Object> ObjectWatcher;
    typedef std::vector<ObjectWatcher> WatcherVector;

    // The effect creating half of the class.  A backend replaces the UNIMPLEMENTED paths; every call receives the values the original computed.
    struct Backend
    {
        virtual ~Backend() {}
        virtual void initialize(ShipObject &ship) = 0;                                                      // fly by sound template of the chassis
        virtual void updateComponentState(ShipObject &ship, TangibleObject &component, int slot, float oldDamageLevel, float currentDamageLevel) = 0;
        virtual void updateEngineEffects(ShipObject &ship, float elapsedTime, float throttle, bool engineOn) = 0;
        virtual void resetEngineEffects(ShipObject &ship, ClientObject &child, int slot) = 0;
        virtual void removeThrusterEffects(ShipObject &ship) = 0;
        virtual void removeBoosterEffect(ShipObject &ship) = 0;
        virtual void resetContrails(ShipObject &ship) = 0;
        virtual void updateFlybySounds(ShipObject &ship, float elapsedTime) = 0;
        virtual void updateGlowLists(ShipObject &ship) = 0;
        virtual void releaseEffectsForSlot(ShipObject &ship, int slot) = 0;
        // target blip objects (appearance templates of the chassis target appearance tables): created attached to the ship
        virtual Object *createTargetAppearanceObject(ShipObject &ship, bool wholeShip) = 0;
        virtual Object *createTargetAcquiredObject(ShipObject &ship, bool wholeShip) = 0;
        virtual bool createAcquiringEffect(ShipObject &ship) = 0;                                           // a ClientEffect on the ship
        virtual void destroyAcquiringEffect(ShipObject &ship) = 0;
        virtual void playTargetAppearanceEffect(ShipObject &ship, bool active, bool wholeShip) = 0;         // on / off ClientEffect of the chassis, debug flag gated
        // the target sounds of the chassis target appearance table (ShipTargetAppearanceManager, record lookup, Audio::playSound)
        // the original plays them unconditionally (no debug flag): TS_targetOn when the target appearance switches on (record +0x70)
        // TS_acquiring on every setTargetAcquiringActive(true), TS_acquired on every setTargetAcquiredActive(true)
        enum TargetSound { TS_targetOn, TS_acquiring, TS_acquired };
        virtual void playTargetSound(ShipObject &ship, TargetSound sound) = 0;
        // a blip for one component hardpoint / attachment of a capital ship: parent object, scale, either a hardpoint transform or the
        // appearance sphere center of the parent
        virtual Object *createComponentBlip(ShipObject &ship, Object &parent, const Transform *hardpointTransform, float scale) = 0;
        // the silhouette distance (+0x2c) and the parent orientation flag (+0x28) of the chassis' target appearance, which reads right after it made
        // the object (ShipTargetAppearanceManager times the ship's sphere radius).  The default keeps the values.
        virtual void getTargetAppearanceParameters(ShipObject &ship, float &silhouetteDistance, bool &useParentOrientation)
        {
            (void)ship;
            (void)silhouetteDistance;
            (void)useParentOrientation;
        }
        // the destructor -- the backend releases what it keeps for the ship (called first, while the ship is still known)
        virtual void destroy(ShipObject &ship) { (void)ship; }
        // test support: a key=value description of the ship's effects for the reports of the test hosts ("" without one)
        virtual std::string describe(const ShipObject &ship) const { (void)ship; return std::string(); }
    };
    static void setBackend(Backend *backend);
    static Backend *getBackend();

    explicit ShipObjectEffects(ShipObject &ship);
    ~ShipObjectEffects();

    void initialize();
    void updateComponentState(TangibleObject *tangibleObject, int chassisSlot, float oldDamageLevel, float currentDamageLevel);
    void updateEngineEffects(float elapsedTime);
    void resetEngineEffects(ClientObject *child, int chassisSlot);
    void removeThrusterEffects();
    void removeBoosterEffect();
    void clearContrails();
    void resetContrails();
    void updateFlybySounds(float elapsedTime);
    void updateTargetAppearance(float elapsedTime);
    void updateGlowLists();
    void releaseEffectsForSlot(int chassisSlot);

    // target appearance / acquisition (state is real; the effect objects are created through the backend)
    bool getTargetAppearanceActive() const { return m_targetAppearanceActive; }
    void setTargetAppearanceActive(bool active);
    int getTargetComponentSlot() const { return m_targetComponentSlot; }
    void setTargetAppearanceSlot(int chassisSlot);
    void setTargetAcquiringActive(bool active, float acquisitionTime);
    void setTargetAcquiredActive(bool active);
    void removeAllTargetingEffects();
    bool getTargetAcquiringEffectExists() const { return m_targetAcquiringEffectExists; }
    bool getTargetAcquiredActive() const { return m_targetAcquiredAppearanceObject.getPointer() != 0; }
    Object *getTargetAppearanceObject() const { return m_targetAppearanceObject.getPointer(); }
    Object *getTargetAcquiredObject() const { return m_targetAcquiredAppearanceObject.getPointer(); }
    float getTargetAppearanceSilhouetteDistance() const { return m_targetAppearanceSilhouetteDistance; }
    bool getTargetAppearanceUseParentOrientation() const { return m_targetAppearanceUseParentOrientation; }
    const ShipTimer &getTargetAcquiringEffectTimer() const { return m_targetAcquiringEffectTimer; }

    static void setHideAllTargetEffects(bool hide);                                             // inverse of useTargetAppearanceEffects
    static bool getUseTargetAppearanceEffects();

private:
    ShipObjectEffects(const ShipObjectEffects &);
    ShipObjectEffects &operator=(const ShipObjectEffects &);

    void setTargetAppearanceObjectActive(bool active);

    ShipObject *m_ship;                         // +0x00
    WatcherVector *m_contrails;                 // +0x08
    ObjectWatcher m_targetAppearanceObject;     // +0x14
    WatcherVector *m_targetComponentAppearances;   // +0x1c
    bool m_targetAppearanceActive;              // +0x20
    int m_targetComponentSlot;                  // +0x24
    bool m_targetAppearanceUseParentOrientation;   // +0x28
    float m_targetAppearanceSilhouetteDistance;    // +0x2c
    ObjectWatcher m_targetAcquiredAppearanceObject;   // +0x30
    bool m_targetAcquiringEffectExists;         // +0x38 != 0
    ShipTimer m_targetAcquiringEffectTimer;     // +0x44
};

#endif
