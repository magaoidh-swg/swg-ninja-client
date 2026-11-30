// SharedStaticObjectTemplate.cpp -- generated from the object template specification; see SharedStaticObjectTemplate.h.
#include "SharedStaticObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x360; create; registerMe
SharedStaticObjectTemplate::SharedStaticObjectTemplate(const std::string &filename)
: SharedObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedStaticObjectTemplate::~SharedStaticObjectTemplate()
{
}

// create function
ObjectTemplate *SharedStaticObjectTemplate::create(const std::string &filename)
{
    return new SharedStaticObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedStaticObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedStaticObjectTemplate::tag, create);
}

Tag SharedStaticObjectTemplate::getId() const
{
    return tag;
}

Tag SharedStaticObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedStaticObjectTemplate::getHighestTemplateVersion() const
{
    const SharedStaticObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedStaticObjectTemplate::load(Iff &file)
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
        TemplateLoadHelpers::unknownParameter(file, "SharedStaticObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedStaticObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedStaticObjectTemplate parameter form");

    SharedObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedStaticObjectTemplate");
}

