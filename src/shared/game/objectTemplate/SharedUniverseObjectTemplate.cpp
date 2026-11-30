// SharedUniverseObjectTemplate.cpp -- generated from the object template specification; see SharedUniverseObjectTemplate.h.
#include "SharedUniverseObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x360; create; registerMe
SharedUniverseObjectTemplate::SharedUniverseObjectTemplate(const std::string &filename)
: SharedObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedUniverseObjectTemplate::~SharedUniverseObjectTemplate()
{
}

// create function
ObjectTemplate *SharedUniverseObjectTemplate::create(const std::string &filename)
{
    return new SharedUniverseObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedUniverseObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedUniverseObjectTemplate::tag, create);
}

Tag SharedUniverseObjectTemplate::getId() const
{
    return tag;
}

Tag SharedUniverseObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedUniverseObjectTemplate::getHighestTemplateVersion() const
{
    const SharedUniverseObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedUniverseObjectTemplate::load(Iff &file)
{
    if (file.atEndOfForm() || file.getCurrentName() != tag)
    {
        SharedObjectTemplate::load(file);        // not our form: let the base class try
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
        TemplateLoadHelpers::unknownParameter(file, "SharedUniverseObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedUniverseObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedUniverseObjectTemplate parameter form");

    SharedObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedUniverseObjectTemplate");
}

