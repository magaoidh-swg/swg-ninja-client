// SharedPlayerObjectTemplate.h -- generated from the object template specification; hand-written additions live in extra/*.inc.
//
// Original layout:
//   form tag SPLY   operator new size 0x368
//   base class: SharedIntangibleObjectTemplate   highest known template version: 0000
//   parameters: none of its own
//   Accessors follow the base-template fallback rules: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   ("+", "-", "=" (percent up), "_" (percent down)) are applied relative to the base value.
#ifndef SWG_SHARED_GAME_SHAREDPLAYEROBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDPLAYEROBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include "SharedIntangibleObjectTemplate.h"
#include <memory>
#include <string>
#include <vector>

class SharedPlayerObjectTemplate : public SharedIntangibleObjectTemplate
{
public:
    static constexpr Tag tag = TAG_STR("SPLY");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x368;   // operator new size in the create function

    explicit SharedPlayerObjectTemplate(const std::string &filename);
    virtual ~SharedPlayerObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)

protected:
    virtual void load(Iff &file);

private:
    SharedPlayerObjectTemplate(const SharedPlayerObjectTemplate &);
    SharedPlayerObjectTemplate &operator=(const SharedPlayerObjectTemplate &);
    const SharedPlayerObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedPlayerObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
};

#endif
