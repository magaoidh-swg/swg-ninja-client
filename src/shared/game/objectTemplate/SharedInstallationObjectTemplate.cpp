// SharedInstallationObjectTemplate.cpp -- generated from the object template specification; see SharedInstallationObjectTemplate.h.
#include "SharedInstallationObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x410; create; registerMe
SharedInstallationObjectTemplate::SharedInstallationObjectTemplate(const std::string &filename)
: SharedTangibleObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedInstallationObjectTemplate::~SharedInstallationObjectTemplate()
{
}

// create function
ObjectTemplate *SharedInstallationObjectTemplate::create(const std::string &filename)
{
    return new SharedInstallationObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedInstallationObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedInstallationObjectTemplate::tag, create);
}

Tag SharedInstallationObjectTemplate::getId() const
{
    return tag;
}

Tag SharedInstallationObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedInstallationObjectTemplate::getHighestTemplateVersion() const
{
    const SharedInstallationObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedInstallationObjectTemplate::load(Iff &file)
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
    if (getHighestTemplateVersion() != TAG_STR("0000"))
        m_versionOk = false;   // DataLint warning only; templates of other versions still load

    const int paramCount = TemplateLoadHelpers::enterParamForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        TemplateLoadHelpers::unknownParameter(file, "SharedInstallationObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedInstallationObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedInstallationObjectTemplate parameter form");

    SharedTangibleObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedInstallationObjectTemplate");
}

