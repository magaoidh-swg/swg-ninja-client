// SharedWeaponObjectTemplate.h -- generated from the object template specification; hand-written additions live in extra/*.inc.
//
// Original layout:
//   form tag SWOT   operator new size 0x45c
//   base class: SharedTangibleObjectTemplate   highest known template version: 0004
//   parameters (name : kind : original offset):
//     weaponEffect                             String         +0x408
//     weaponEffectIndex                        Integer        +0x424
//     attackType                               Integer        +0x43c
//   Accessors follow the base-template fallback rules: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   ("+", "-", "=" (percent up), "_" (percent down)) are applied relative to the base value.
#ifndef SWG_SHARED_GAME_SHAREDWEAPONOBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDWEAPONOBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include "SharedTangibleObjectTemplate.h"
#include <memory>
#include <string>
#include <vector>

class SharedWeaponObjectTemplate : public SharedTangibleObjectTemplate
{
public:
    static constexpr Tag tag = TAG_STR("SWOT");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x45c;   // operator new size in the create function

    explicit SharedWeaponObjectTemplate(const std::string &filename);
    virtual ~SharedWeaponObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)
    const std::string & getWeaponEffect() const;
    int getWeaponEffectIndex() const;
    int getWeaponEffectIndexMin() const;
    int getWeaponEffectIndexMax() const;
    int getAttackType() const;

protected:
    virtual void load(Iff &file);

private:
    SharedWeaponObjectTemplate(const SharedWeaponObjectTemplate &);
    SharedWeaponObjectTemplate &operator=(const SharedWeaponObjectTemplate &);
    const SharedWeaponObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedWeaponObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
    StringParam m_weaponEffect;  // orig +0x408
    IntegerParam m_weaponEffectIndex;  // orig +0x424
    IntegerParam m_attackType;  // orig +0x43c
};

#endif
