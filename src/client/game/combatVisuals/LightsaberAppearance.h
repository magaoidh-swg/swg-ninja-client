// LightsaberAppearance.h -- the appearance of a lightsaber: the hilt, one blade per .lsb blade description that extends and retracts, the glow light and the
// humming sound while the blade is lit, and the clash events (with LightsaberCollisionManager).
//
#ifndef SWG_CLIENT_GAME_COMBATVISUALS_LIGHTSABERAPPEARANCE_H
#define SWG_CLIENT_GAME_COMBATVISUALS_LIGHTSABERAPPEARANCE_H

#include "AudioTypes.h"
#include "Appearance.h"
#include "BoxExtent.h"
#include "Object.h"
#include "Watcher.h"

#include <vector>

class CrcString;
class LightsaberAppearanceTemplate;

namespace DPVS { class Object; }

class LightsaberAppearance : public Appearance
{
public:
    enum BladeState { BS_off = 0, BS_on = 1, BS_retracting = 2, BS_extending = 3 };

    static void install();
    static void remove();
    static bool isInstalled();

    // the static hardpoint names: blade i start "tr1s".."tr3s", middle "tr1m".."tr3m", end
    // "tr1e".."tr3e", the single hilt "hold_r", the events "bladeon" / "bladeoff", the customization variable "/private/index_color_blade"
    static const CrcString &getStartHardpoint(int bladeIndex);
    static const CrcString &getMiddleHardpoint(int bladeIndex);
    static const CrcString &getEndHardpoint(int bladeIndex);
    static const CrcString &getHiltHardpoint();
    static const CrcString &getBladeOnEvent();
    static const CrcString &getBladeOffEvent();
    static const char *getBladeColorVariable();

    explicit LightsaberAppearance(const LightsaberAppearanceTemplate *appearanceTemplate);
    virtual ~LightsaberAppearance();

    virtual bool collide(const Vector &start_o, const Vector &end_o, const void *collideParameters, void *collisionInfo) const;
    virtual const Extent *getExtent() const;
    virtual float alter(float time);
    virtual void setOwner(Object *newOwner);
    virtual void setCustomizationData(CustomizationData *customizationData);
    virtual void addCustomizationVariables(CustomizationData &customizationData) const;
    virtual bool findHardpoint(const CrcString &hardpointName, Transform &hardpointTransform) const;
    virtual void onEvent(uint32_t eventId);
    virtual DPVS::Object *getDpvsObject() const;

    const LightsaberAppearanceTemplate *getLightsaberAppearanceTemplate() const;
    int  getBladeCount() const;
    int  getBladeState(int bladeIndex) const;
    float getBladeLength(int bladeIndex) const { return m_bladeLength[static_cast<size_t>(bladeIndex)]; }
    void setBladeOn(int bladeIndex, bool on, bool instant);
    void setWatchedCreature(const Object *creature);                     // the wielder while in combat
    const Object *getWatchedCreature() const { return m_wielder.getPointer(); }
    Object *getWielder() const;                                          // the object that holds the saber, else the saber itself
    void getBladeEndpoints(int bladeIndex, float *segment) const;        // base xyz, tip xyz in world space (zeros without hardpoints)
    float computeBladeLength(int bladeIndex, float elapsedTime, int *newState) const;
    // the pure parts, exposed for the tests
    static float computeBladeLength(const LightsaberAppearanceTemplate &appearanceTemplate, int bladeIndex, int state, float currentLength, float elapsedTime, int *newState);
    static void  computeExtentPoints(const Transform &bladeToParent, float width, float length, Vector *points);   // the four corners (points[0..3])
    static Vector transformStartPoint(const Transform &objectToWorld, const Vector &hardpointPosition);
    static Vector transformEndPoint(const Transform &objectToWorld, const Vector &hardpointPosition);
    Object *getBladeObject(int bladeIndex) const { return m_bladeObjects[static_cast<size_t>(bladeIndex)]; }
    Appearance *getBladeAppearance(int bladeIndex) const { return m_bladeAppearances[static_cast<size_t>(bladeIndex)]; }
    Appearance *getCoreAppearance() const { return m_coreAppearance; }
    Object *getCoreObject() const { return m_coreObject; }
    Object *getGlowHolder() const { return m_glowHolder.getPointer(); }
    bool getAmbientSoundPlaying() const { return m_ambientSoundPlaying; }
    bool getExtentDirty() const { return m_extentDirty; }
    bool getHardpointsDirty() const { return m_hardpointsDirty; }

private:
    LightsaberAppearance(const LightsaberAppearance &);
    LightsaberAppearance &operator=(const LightsaberAppearance &);

    Object                     *m_coreObject;          // +0x54
    Appearance                 *m_coreAppearance;      // +0x58
    SoundId                     m_ambientSound;        // +0x5c
    bool                        m_ambientSoundPlaying; // +0x268
    std::vector<Object *>       m_bladeObjects;        // +0x26c
    std::vector<Appearance *>   m_bladeAppearances;    // +0x278
    std::vector<float>          m_bladeLength;         // +0x284
    std::vector<int>            m_bladeState;          // +0x290
    mutable BoxExtent           m_extent;              // +0x29c
    mutable bool                m_extentDirty;         // +0x2d0
    bool                        m_hardpointsDirty;     // +0x2d1
    DPVS::Object               *m_dpvsObject;          // +0x2d4
    ConstWatcher<Object>        m_wielder;             // +0x2d8
    Watcher<Object>             m_glowHolder;          // +0x2e0
};

#endif
