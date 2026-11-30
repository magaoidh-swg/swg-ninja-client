// SharedGuildObjectTemplate.cpp -- generated from the object template specification; see SharedGuildObjectTemplate.h.
#include "SharedGuildObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x368; create; registerMe
SharedGuildObjectTemplate::SharedGuildObjectTemplate(const std::string &filename)
: SharedUniverseObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedGuildObjectTemplate::~SharedGuildObjectTemplate()
{
}

// create function
ObjectTemplate *SharedGuildObjectTemplate::create(const std::string &filename)
{
    return new SharedGuildObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedGuildObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedGuildObjectTemplate::tag, create);
}

Tag SharedGuildObjectTemplate::getId() const
{
    return tag;
}

Tag SharedGuildObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedGuildObjectTemplate::getHighestTemplateVersion() const
{
    const SharedGuildObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedGuildObjectTemplate::load(Iff &file)
{
    if (file.atEndOfForm() || file.getCurrentName() != tag)
    {
        SharedUniverseObjectTemplate::load(file);        // not our form: let the base class try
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
        TemplateLoadHelpers::unknownParameter(file, "SharedGuildObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedGuildObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedGuildObjectTemplate parameter form");

    SharedUniverseObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedGuildObjectTemplate");
}

