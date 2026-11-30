// SharedVehicleObjectTemplate.h -- generated from the object template specification; hand-written additions live in extra/*.inc.
//
// Original layout:
//   form tag SVOT   operator new size 0x518
//   base class: SharedTangibleObjectTemplate   highest known template version: 0000
//   parameters (name : kind : original offset):
//     speed                                    Array<Float>   +0x408  [5]
//     slopeAversion                            Float          +0x480
//     hoverValue                               Float          +0x498
//     turnRate                                 Float          +0x4b0
//     maxVelocity                              Float          +0x4c8
//     acceleration                             Float          +0x4e0
//     braking                                  Float          +0x4f8
//   Accessors follow the base-template fallback rules: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   ("+", "-", "=" (percent up), "_" (percent down)) are applied relative to the base value.
#ifndef SWG_SHARED_GAME_SHAREDVEHICLEOBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDVEHICLEOBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include "SharedTangibleObjectTemplate.h"
#include <memory>
#include <string>
#include <vector>

class SharedVehicleObjectTemplate : public SharedTangibleObjectTemplate
{
public:
    static constexpr Tag tag = TAG_STR("SVOT");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x518;   // operator new size in the create function

    explicit SharedVehicleObjectTemplate(const std::string &filename);
    virtual ~SharedVehicleObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)
    float getSpeed(int index) const;
    float getSpeedMin(int index) const;
    float getSpeedMax(int index) const;
    int getSpeedCount() const { return 5; }
    float getSlopeAversion() const;
    float getSlopeAversionMin() const;
    float getSlopeAversionMax() const;
    float getHoverValue() const;
    float getHoverValueMin() const;
    float getHoverValueMax() const;
    float getTurnRate() const;
    float getTurnRateMin() const;
    float getTurnRateMax() const;
    float getMaxVelocity() const;
    float getMaxVelocityMin() const;
    float getMaxVelocityMax() const;
    float getAcceleration() const;
    float getAccelerationMin() const;
    float getAccelerationMax() const;
    float getBraking() const;
    float getBrakingMin() const;
    float getBrakingMax() const;

protected:
    virtual void load(Iff &file);

private:
    SharedVehicleObjectTemplate(const SharedVehicleObjectTemplate &);
    SharedVehicleObjectTemplate &operator=(const SharedVehicleObjectTemplate &);
    const SharedVehicleObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedVehicleObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
    FloatParam m_speed[5];  // orig +0x408
    FloatParam m_slopeAversion;  // orig +0x480
    FloatParam m_hoverValue;  // orig +0x498
    FloatParam m_turnRate;  // orig +0x4b0
    FloatParam m_maxVelocity;  // orig +0x4c8
    FloatParam m_acceleration;  // orig +0x4e0
    FloatParam m_braking;  // orig +0x4f8
};

#endif
