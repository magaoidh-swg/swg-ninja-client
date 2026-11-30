// SharedShipObjectTemplate.h -- generated from the object template specification; hand-written additions live in extra/*.inc.
//
// Original layout:
//   form tag SSHP   operator new size 0x470
//   base class: SharedTangibleObjectTemplate   highest known template version: 0004
//   parameters (name : kind : original offset):
//     cockpitFilename                          String         +0x408
//     hasWings                                 Bool           +0x424
//     playerControlled                         Bool           +0x438
//     interiorLayoutFileName                   String         +0x44c
//   Accessors follow the base-template fallback rules: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   ("+", "-", "=" (percent up), "_" (percent down)) are applied relative to the base value.
#ifndef SWG_SHARED_GAME_SHAREDSHIPOBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDSHIPOBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include "SharedTangibleObjectTemplate.h"
#include <memory>
#include <string>
#include <vector>

class SharedShipObjectTemplate : public SharedTangibleObjectTemplate
{
public:
    static constexpr Tag tag = TAG_STR("SSHP");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x470;   // operator new size in the create function

    explicit SharedShipObjectTemplate(const std::string &filename);
    virtual ~SharedShipObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)
    const std::string & getCockpitFilename() const;
    bool getHasWings() const;
    bool getPlayerControlled() const;
    const std::string & getInteriorLayoutFileName() const;

protected:
    virtual void load(Iff &file);

private:
    SharedShipObjectTemplate(const SharedShipObjectTemplate &);
    SharedShipObjectTemplate &operator=(const SharedShipObjectTemplate &);
    const SharedShipObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedShipObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
    StringParam m_cockpitFilename;  // orig +0x408
    BoolParam m_hasWings;  // orig +0x424
    BoolParam m_playerControlled;  // orig +0x438
    StringParam m_interiorLayoutFileName;  // orig +0x44c
};

#endif
