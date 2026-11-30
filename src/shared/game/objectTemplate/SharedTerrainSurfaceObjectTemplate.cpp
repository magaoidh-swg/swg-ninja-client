// SharedTerrainSurfaceObjectTemplate.cpp -- generated from the object template specification; see SharedTerrainSurfaceObjectTemplate.h.
#include "SharedTerrainSurfaceObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x58; create; registerMe
SharedTerrainSurfaceObjectTemplate::SharedTerrainSurfaceObjectTemplate(const std::string &filename)
: ObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedTerrainSurfaceObjectTemplate::~SharedTerrainSurfaceObjectTemplate()
{
}

// create function
ObjectTemplate *SharedTerrainSurfaceObjectTemplate::create(const std::string &filename)
{
    return new SharedTerrainSurfaceObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedTerrainSurfaceObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedTerrainSurfaceObjectTemplate::tag, create);
}

Tag SharedTerrainSurfaceObjectTemplate::getId() const
{
    return tag;
}

Tag SharedTerrainSurfaceObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedTerrainSurfaceObjectTemplate::getHighestTemplateVersion() const
{
    const SharedTerrainSurfaceObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedTerrainSurfaceObjectTemplate::load(Iff &file)
{
    if (file.atEndOfForm() || file.getCurrentName() != tag)
        return;                 // root of the chain: nothing to do for a foreign form

    file.enterForm();
    m_templateVersion = file.getCurrentName();
    if (m_templateVersion == TemplateLoadHelpers::TAG_DERV)
    {
        const std::string baseFilename = TemplateLoadHelpers::readDerv(file);
        const ObjectTemplate *base = ObjectTemplateList::fetch(baseFilename);
        if (base == 0)
            TemplateLoadHelpers::missingBase(DataResource::getName(), baseFilename);
        setBaseTemplateFromFetch(base);
        m_templateVersion = file.getCurrentName();
    }
    // virtual call: the MOST DERIVED class answers (as in the binary), see header comment
    if (getHighestTemplateVersion() != TAG_STR("0000"))
        m_versionOk = false;   // DataLint warning only; templates of other versions still load

    const int paramCount = TemplateLoadHelpers::enterParamForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "cover")
            m_cover.loadFromIff(file);
        else if (name == "surfaceType")
            m_surfaceType.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "SharedTerrainSurfaceObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedTerrainSurfaceObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedTerrainSurfaceObjectTemplate parameter form");
    TemplateLoadHelpers::exitFormChecked(file, "SharedTerrainSurfaceObjectTemplate");
}

float SharedTerrainSurfaceObjectTemplate::getCover() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_cover, "cover", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedTerrainSurfaceObjectTemplate *b) { return b->getCover(); });
}

float SharedTerrainSurfaceObjectTemplate::getCoverMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_cover, "cover", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedTerrainSurfaceObjectTemplate *b) { return b->getCoverMin(); });
}

float SharedTerrainSurfaceObjectTemplate::getCoverMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_cover, "cover", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedTerrainSurfaceObjectTemplate *b) { return b->getCoverMax(); });
}

const std::string &SharedTerrainSurfaceObjectTemplate::getSurfaceType() const
{
    const SharedTerrainSurfaceObjectTemplate *base = baseTemplate();
    if (!m_surfaceType.isLoaded())
        return base ? base->getSurfaceType() : TemplateAccess::missingString("surfaceType", DataResource::getName());
    return m_surfaceType.getValue();
}

