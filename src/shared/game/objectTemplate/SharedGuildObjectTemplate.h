// SharedGuildObjectTemplate.h -- generated code (every object template class follows one pattern); the
// hand-written additions live in extra/*.inc.
//
// The class in the original:
//   form tag SGLD   operator new size 0x368
//   base class: SharedUniverseObjectTemplate   highest known template version: 0000
//   parameters (name : kind : original offset):
//   accessors: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   "+", "-", "=" (percent up), "_" (percent down) are applied relative to the base value.
#ifndef SWG_SHARED_GAME_SHAREDGUILDOBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDGUILDOBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include "SharedUniverseObjectTemplate.h"
#include <memory>
#include <string>
#include <vector>

class SharedGuildObjectTemplate : public SharedUniverseObjectTemplate
{
public:
    static constexpr Tag tag = TAG_STR("SGLD");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x368;   // operator new size in the create function

    explicit SharedGuildObjectTemplate(const std::string &filename);
    virtual ~SharedGuildObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)

protected:
    virtual void load(Iff &file);

private:
    SharedGuildObjectTemplate(const SharedGuildObjectTemplate &);
    SharedGuildObjectTemplate &operator=(const SharedGuildObjectTemplate &);
    const SharedGuildObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedGuildObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
};

#endif
