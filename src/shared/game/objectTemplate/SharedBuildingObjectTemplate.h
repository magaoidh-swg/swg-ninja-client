// SharedBuildingObjectTemplate.h -- generated from the object template specification; hand-written additions live in extra/*.inc.
//
// Original layout:
//   form tag SBOT   operator new size 0x448
//   base class: SharedTangibleObjectTemplate   highest known template version: 0001
//   parameters (name : kind : original offset):
//     terrainModificationFileName              String         +0x408
//     interiorLayoutFileName                   String         +0x424
//   Accessors follow the base-template fallback rules: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   ("+", "-", "=" (percent up), "_" (percent down)) are applied relative to the base value.
#ifndef SWG_SHARED_GAME_SHAREDBUILDINGOBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDBUILDINGOBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include "SharedTangibleObjectTemplate.h"
#include <memory>
#include <string>
#include <vector>

class SharedBuildingObjectTemplate : public SharedTangibleObjectTemplate
{
public:
    static constexpr Tag tag = TAG_STR("SBOT");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x448;   // operator new size in the create function

    explicit SharedBuildingObjectTemplate(const std::string &filename);
    virtual ~SharedBuildingObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)
    const std::string & getTerrainModificationFileName() const;
    const std::string & getInteriorLayoutFileName() const;

protected:
    virtual void load(Iff &file);

private:
    SharedBuildingObjectTemplate(const SharedBuildingObjectTemplate &);
    SharedBuildingObjectTemplate &operator=(const SharedBuildingObjectTemplate &);
    const SharedBuildingObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedBuildingObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
    StringParam m_terrainModificationFileName;  // orig +0x408
    StringParam m_interiorLayoutFileName;  // orig +0x424
};

#endif
