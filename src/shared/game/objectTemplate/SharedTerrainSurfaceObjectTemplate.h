// SharedTerrainSurfaceObjectTemplate.h -- generated from the object template specification; hand-written additions live in extra/*.inc.
//
// Original layout:
//   form tag STER   operator new size 0x58
//   base class: ObjectTemplate   highest known template version: 0000
//   parameters (name : kind : original offset):
//     cover                                    Float          +0x1c
//     surfaceType                              String         +0x34
//   Accessors follow the base-template fallback rules: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   ("+", "-", "=" (percent up), "_" (percent down)) are applied relative to the base value.
#ifndef SWG_SHARED_GAME_SHAREDTERRAINSURFACEOBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDTERRAINSURFACEOBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include <memory>
#include <string>
#include <vector>

class SharedTerrainSurfaceObjectTemplate : public ObjectTemplate
{
public:
    static constexpr Tag tag = TAG_STR("STER");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x58;   // operator new size in the create function

    explicit SharedTerrainSurfaceObjectTemplate(const std::string &filename);
    virtual ~SharedTerrainSurfaceObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)
    float getCover() const;
    float getCoverMin() const;
    float getCoverMax() const;
    const std::string & getSurfaceType() const;

protected:
    virtual void load(Iff &file);

private:
    SharedTerrainSurfaceObjectTemplate(const SharedTerrainSurfaceObjectTemplate &);
    SharedTerrainSurfaceObjectTemplate &operator=(const SharedTerrainSurfaceObjectTemplate &);
    const SharedTerrainSurfaceObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedTerrainSurfaceObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
    FloatParam m_cover;  // orig +0x1c
    StringParam m_surfaceType;  // orig +0x34
};

#endif
