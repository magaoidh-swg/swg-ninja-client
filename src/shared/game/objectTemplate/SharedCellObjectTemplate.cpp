// SharedCellObjectTemplate.cpp -- generated from the object template specification; see SharedCellObjectTemplate.h.
#include "SharedCellObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x360; create; registerMe
SharedCellObjectTemplate::SharedCellObjectTemplate(const std::string &filename)
: SharedObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedCellObjectTemplate::~SharedCellObjectTemplate()
{
}

// create function
ObjectTemplate *SharedCellObjectTemplate::create(const std::string &filename)
{
    return new SharedCellObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedCellObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedCellObjectTemplate::tag, create);
}

Tag SharedCellObjectTemplate::getId() const
{
    return tag;
}

Tag SharedCellObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedCellObjectTemplate::getHighestTemplateVersion() const
{
    const SharedCellObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedCellObjectTemplate::load(Iff &file)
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
        TemplateLoadHelpers::unknownParameter(file, "SharedCellObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedCellObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedCellObjectTemplate parameter form");

    SharedObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedCellObjectTemplate");
}

