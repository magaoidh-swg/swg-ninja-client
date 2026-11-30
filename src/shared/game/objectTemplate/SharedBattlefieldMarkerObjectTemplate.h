// SharedBattlefieldMarkerObjectTemplate.h -- generated from the object template specification; hand-written additions live in extra/*.inc.
//
// Original layout:
//   form tag SBMK   operator new size 0x440
//   base class: SharedTangibleObjectTemplate   highest known template version: 0001
//   parameters (name : kind : original offset):
//     numberOfPoles                            Integer        +0x408
//     radius                                   Float          +0x420
//   Accessors follow the base-template fallback rules: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   ("+", "-", "=" (percent up), "_" (percent down)) are applied relative to the base value.
#ifndef SWG_SHARED_GAME_SHAREDBATTLEFIELDMARKEROBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDBATTLEFIELDMARKEROBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include "SharedTangibleObjectTemplate.h"
#include <memory>
#include <string>
#include <vector>

class SharedBattlefieldMarkerObjectTemplate : public SharedTangibleObjectTemplate
{
public:
    static constexpr Tag tag = TAG_STR("SBMK");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x440;   // operator new size in the create function

    explicit SharedBattlefieldMarkerObjectTemplate(const std::string &filename);
    virtual ~SharedBattlefieldMarkerObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)
    int getNumberOfPoles() const;
    int getNumberOfPolesMin() const;
    int getNumberOfPolesMax() const;
    float getRadius() const;
    float getRadiusMin() const;
    float getRadiusMax() const;

protected:
    virtual void load(Iff &file);

private:
    SharedBattlefieldMarkerObjectTemplate(const SharedBattlefieldMarkerObjectTemplate &);
    SharedBattlefieldMarkerObjectTemplate &operator=(const SharedBattlefieldMarkerObjectTemplate &);
    const SharedBattlefieldMarkerObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedBattlefieldMarkerObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
    IntegerParam m_numberOfPoles;  // orig +0x408
    FloatParam m_radius;  // orig +0x420
};

#endif
