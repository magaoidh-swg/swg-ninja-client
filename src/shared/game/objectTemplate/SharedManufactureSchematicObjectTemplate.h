// SharedManufactureSchematicObjectTemplate.h -- generated code (every object template class follows one pattern); the
// hand-written additions live in extra/*.inc.
//
// The class in the original:
//   form tag SMSC   operator new size 0x368
//   base class: SharedIntangibleObjectTemplate   highest known template version: 0000
//   parameters (name : kind : original offset):
//   accessors: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   "+", "-", "=" (percent up), "_" (percent down) are applied relative to the base value.
#ifndef SWG_SHARED_GAME_SHAREDMANUFACTURESCHEMATICOBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDMANUFACTURESCHEMATICOBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include "SharedIntangibleObjectTemplate.h"
#include <memory>
#include <string>
#include <vector>

class SharedManufactureSchematicObjectTemplate : public SharedIntangibleObjectTemplate
{
public:
    static constexpr Tag tag = TAG_STR("SMSC");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x368;   // operator new size in the create function

    explicit SharedManufactureSchematicObjectTemplate(const std::string &filename);
    virtual ~SharedManufactureSchematicObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)

protected:
    virtual void load(Iff &file);

private:
    SharedManufactureSchematicObjectTemplate(const SharedManufactureSchematicObjectTemplate &);
    SharedManufactureSchematicObjectTemplate &operator=(const SharedManufactureSchematicObjectTemplate &);
    const SharedManufactureSchematicObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedManufactureSchematicObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
};

#endif
