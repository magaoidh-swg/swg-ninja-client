// SharedBuildingObjectTemplate.cpp -- generated from the object template specification; see SharedBuildingObjectTemplate.h.
#include "SharedBuildingObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x448; create; registerMe
SharedBuildingObjectTemplate::SharedBuildingObjectTemplate(const std::string &filename)
: SharedTangibleObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedBuildingObjectTemplate::~SharedBuildingObjectTemplate()
{
}

// create function
ObjectTemplate *SharedBuildingObjectTemplate::create(const std::string &filename)
{
    return new SharedBuildingObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedBuildingObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedBuildingObjectTemplate::tag, create);
}

Tag SharedBuildingObjectTemplate::getId() const
{
    return tag;
}

Tag SharedBuildingObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedBuildingObjectTemplate::getHighestTemplateVersion() const
{
    const SharedBuildingObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedBuildingObjectTemplate::load(Iff &file)
{
    if (file.atEndOfForm() || file.getCurrentName() != tag)
    {
        SharedTangibleObjectTemplate::load(file);        // not our form: let the base class try
        return;
    }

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
    if (getHighestTemplateVersion() != TAG_STR("0001"))
        m_versionOk = false;   // DataLint warning only; templates of other versions still load

    const int paramCount = TemplateLoadHelpers::enterParamForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "terrainModificationFileName")
            m_terrainModificationFileName.loadFromIff(file);
        else if (name == "interiorLayoutFileName")
            m_interiorLayoutFileName.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "SharedBuildingObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedBuildingObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedBuildingObjectTemplate parameter form");

    SharedTangibleObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedBuildingObjectTemplate");
}

const std::string &SharedBuildingObjectTemplate::getTerrainModificationFileName() const
{
    const SharedBuildingObjectTemplate *base = baseTemplate();
    if (!m_terrainModificationFileName.isLoaded())
        return base ? base->getTerrainModificationFileName() : TemplateAccess::missingString("terrainModificationFileName", DataResource::getName());
    return m_terrainModificationFileName.getValue();
}

const std::string &SharedBuildingObjectTemplate::getInteriorLayoutFileName() const
{
    const SharedBuildingObjectTemplate *base = baseTemplate();
    if (!m_interiorLayoutFileName.isLoaded())
        return base ? base->getInteriorLayoutFileName() : TemplateAccess::missingString("interiorLayoutFileName", DataResource::getName());
    return m_interiorLayoutFileName.getValue();
}

