// SharedGroupObjectTemplate.cpp -- generated from the object template specification; see SharedGroupObjectTemplate.h.
#include "SharedGroupObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x368; create; registerMe
SharedGroupObjectTemplate::SharedGroupObjectTemplate(const std::string &filename)
: SharedUniverseObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedGroupObjectTemplate::~SharedGroupObjectTemplate()
{
}

// create function
ObjectTemplate *SharedGroupObjectTemplate::create(const std::string &filename)
{
    return new SharedGroupObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedGroupObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedGroupObjectTemplate::tag, create);
}

Tag SharedGroupObjectTemplate::getId() const
{
    return tag;
}

Tag SharedGroupObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedGroupObjectTemplate::getHighestTemplateVersion() const
{
    const SharedGroupObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedGroupObjectTemplate::load(Iff &file)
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
        TemplateLoadHelpers::unknownParameter(file, "SharedGroupObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedGroupObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedGroupObjectTemplate parameter form");

    SharedUniverseObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedGroupObjectTemplate");
}

