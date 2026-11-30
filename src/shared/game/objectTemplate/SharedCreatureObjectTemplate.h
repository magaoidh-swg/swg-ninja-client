// SharedCreatureObjectTemplate.h -- generated from the object template specification; hand-written additions live in extra/*.inc.
//
// Original layout:
//   form tag SCOT   operator new size 0x788
//   base class: SharedTangibleObjectTemplate   highest known template version: 0013
//   parameters (name : kind : original offset):
//     gender                                   Integer        +0x408
//     niche                                    Integer        +0x420
//     species                                  Integer        +0x438
//     race                                     Integer        +0x450
//     acceleration                             Array<Float>   +0x468  [2]
//     speed                                    Array<Float>   +0x498  [2]
//     turnRate                                 Array<Float>   +0x4c8  [2]
//     animationMapFilename                     String         +0x4f8
//     slopeModAngle                            Float          +0x514
//     slopeModPercent                          Float          +0x52c
//     waterModPercent                          Float          +0x544
//     stepHeight                               Float          +0x55c
//     collisionHeight                          Float          +0x574
//     collisionRadius                          Float          +0x58c
//     movementDatatable                        String         +0x5a4
//     postureAlignToTerrain                    Array<Bool>    +0x5c0  [15]
//     swimHeight                               Float          +0x6ec
//     warpTolerance                            Float          +0x704
//     collisionOffsetX                         Float          +0x71c
//     collisionOffsetZ                         Float          +0x734
//     collisionLength                          Float          +0x74c
//     cameraHeight                             Float          +0x764
//   Accessors follow the base-template fallback rules: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   ("+", "-", "=" (percent up), "_" (percent down)) are applied relative to the base value.
#ifndef SWG_SHARED_GAME_SHAREDCREATUREOBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDCREATUREOBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include "SharedTangibleObjectTemplate.h"
#include <memory>
#include <string>
#include <vector>

class MovementTable;

class SharedCreatureObjectTemplate : public SharedTangibleObjectTemplate
{
public:
    static constexpr Tag tag = TAG_STR("SCOT");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x788;   // operator new size in the create function

    explicit SharedCreatureObjectTemplate(const std::string &filename);
    virtual ~SharedCreatureObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)
    int getGender() const;
    int getNiche() const;
    int getSpecies() const;
    int getRace() const;
    float getAcceleration(int index) const;
    float getAccelerationMin(int index) const;
    float getAccelerationMax(int index) const;
    int getAccelerationCount() const { return 2; }
    float getSpeed(int index) const;
    float getSpeedMin(int index) const;
    float getSpeedMax(int index) const;
    int getSpeedCount() const { return 2; }
    float getTurnRate(int index) const;
    float getTurnRateMin(int index) const;
    float getTurnRateMax(int index) const;
    int getTurnRateCount() const { return 2; }
    const std::string & getAnimationMapFilename() const;
    float getSlopeModAngle() const;
    float getSlopeModAngleMin() const;
    float getSlopeModAngleMax() const;
    float getSlopeModPercent() const;
    float getSlopeModPercentMin() const;
    float getSlopeModPercentMax() const;
    float getWaterModPercent() const;
    float getWaterModPercentMin() const;
    float getWaterModPercentMax() const;
    float getStepHeight() const;
    float getStepHeightMin() const;
    float getStepHeightMax() const;
    float getCollisionHeight() const;
    float getCollisionHeightMin() const;
    float getCollisionHeightMax() const;
    float getCollisionRadius() const;
    float getCollisionRadiusMin() const;
    float getCollisionRadiusMax() const;
    const std::string & getMovementDatatable() const;
    bool getPostureAlignToTerrain(int index) const;
    int getPostureAlignToTerrainCount() const { return 15; }
    float getSwimHeight() const;
    float getSwimHeightMin() const;
    float getSwimHeightMax() const;
    float getWarpTolerance() const;
    float getWarpToleranceMin() const;
    float getWarpToleranceMax() const;
    float getCollisionOffsetX() const;
    float getCollisionOffsetXMin() const;
    float getCollisionOffsetXMax() const;
    float getCollisionOffsetZ() const;
    float getCollisionOffsetZMin() const;
    float getCollisionOffsetZMax() const;
    float getCollisionLength() const;
    float getCollisionLengthMin() const;
    float getCollisionLengthMax() const;
    float getCameraHeight() const;
    float getCameraHeightMin() const;
    float getCameraHeightMax() const;

    // ---- hand-written part (extra/SharedCreatureObjectTemplate.*.inc)
    // vtable slot 17 override: same as the tangible version plus one customization variable per
    // appearance part (loop over count / names). UNIMPLEMENTED.
    virtual void createCustomizationData(Object *object) const;

    // the locomotion table of the creature template (+0x784; built by postLoad, zeroed by the constructor; null: no movement datatable)
    const MovementTable *getMovementTable() const { return m_movementTable; }

protected:
    virtual void load(Iff &file);
    virtual void postLoad();

private:
    SharedCreatureObjectTemplate(const SharedCreatureObjectTemplate &);
    SharedCreatureObjectTemplate &operator=(const SharedCreatureObjectTemplate &);
    const SharedCreatureObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedCreatureObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
    IntegerParam m_gender;  // orig +0x408
    IntegerParam m_niche;  // orig +0x420
    IntegerParam m_species;  // orig +0x438
    IntegerParam m_race;  // orig +0x450
    FloatParam m_acceleration[2];  // orig +0x468
    FloatParam m_speed[2];  // orig +0x498
    FloatParam m_turnRate[2];  // orig +0x4c8
    StringParam m_animationMapFilename;  // orig +0x4f8
    FloatParam m_slopeModAngle;  // orig +0x514
    FloatParam m_slopeModPercent;  // orig +0x52c
    FloatParam m_waterModPercent;  // orig +0x544
    FloatParam m_stepHeight;  // orig +0x55c
    FloatParam m_collisionHeight;  // orig +0x574
    FloatParam m_collisionRadius;  // orig +0x58c
    StringParam m_movementDatatable;  // orig +0x5a4
    BoolParam m_postureAlignToTerrain[15];  // orig +0x5c0
    FloatParam m_swimHeight;  // orig +0x6ec
    FloatParam m_warpTolerance;  // orig +0x704
    FloatParam m_collisionOffsetX;  // orig +0x71c
    FloatParam m_collisionOffsetZ;  // orig +0x734
    FloatParam m_collisionLength;  // orig +0x74c
    FloatParam m_cameraHeight;  // orig +0x764

    MovementTable *m_movementTable = 0;                     // +0x784, built by postLoad from movementDatatable (MovementTable, 0x20 bytes)
};

#endif
