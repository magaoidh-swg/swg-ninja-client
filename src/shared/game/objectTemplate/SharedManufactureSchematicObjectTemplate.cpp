// SharedManufactureSchematicObjectTemplate.cpp -- generated from the object template specification; see SharedManufactureSchematicObjectTemplate.h.
#include "SharedManufactureSchematicObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x368; create; registerMe
SharedManufactureSchematicObjectTemplate::SharedManufactureSchematicObjectTemplate(const std::string &filename)
: SharedIntangibleObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedManufactureSchematicObjectTemplate::~SharedManufactureSchematicObjectTemplate()
{
}

// create function
ObjectTemplate *SharedManufactureSchematicObjectTemplate::create(const std::string &filename)
{
    return new SharedManufactureSchematicObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedManufactureSchematicObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedManufactureSchematicObjectTemplate::tag, create);
}

Tag SharedManufactureSchematicObjectTemplate::getId() const
{
    return tag;
}

Tag SharedManufactureSchematicObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedManufactureSchematicObjectTemplate::getHighestTemplateVersion() const
{
    const SharedManufactureSchematicObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedManufactureSchematicObjectTemplate::load(Iff &file)
{
    if (file.atEndOfForm() || file.getCurrentName() != tag)
    {
        SharedIntangibleObjectTemplate::load(file);        // not our form: let the base class try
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
    if (getHighestTemplateVersion() != TAG_STR("0000"))
        m_versionOk = false;   // DataLint warning only; templates of other versions still load

    const int paramCount = TemplateLoadHelpers::enterParamForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        TemplateLoadHelpers::unknownParameter(file, "SharedManufactureSchematicObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedManufactureSchematicObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedManufactureSchematicObjectTemplate parameter form");

    SharedIntangibleObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedManufactureSchematicObjectTemplate");
}

