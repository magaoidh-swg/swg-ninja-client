// SharedShipObjectTemplate.cpp -- generated from the object template specification; see SharedShipObjectTemplate.h.
#include "SharedShipObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x470; create; registerMe
SharedShipObjectTemplate::SharedShipObjectTemplate(const std::string &filename)
: SharedTangibleObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedShipObjectTemplate::~SharedShipObjectTemplate()
{
}

// create function
ObjectTemplate *SharedShipObjectTemplate::create(const std::string &filename)
{
    return new SharedShipObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedShipObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedShipObjectTemplate::tag, create);
}

Tag SharedShipObjectTemplate::getId() const
{
    return tag;
}

Tag SharedShipObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedShipObjectTemplate::getHighestTemplateVersion() const
{
    const SharedShipObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedShipObjectTemplate::load(Iff &file)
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
    if (getHighestTemplateVersion() != TAG_STR("0004"))
        m_versionOk = false;   // DataLint warning only; templates of other versions still load

    const int paramCount = TemplateLoadHelpers::enterParamForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "cockpitFilename")
            m_cockpitFilename.loadFromIff(file);
        else if (name == "hasWings")
            m_hasWings.loadFromIff(file);
        else if (name == "playerControlled")
            m_playerControlled.loadFromIff(file);
        else if (name == "interiorLayoutFileName")
            m_interiorLayoutFileName.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "SharedShipObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedShipObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedShipObjectTemplate parameter form");

    SharedTangibleObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedShipObjectTemplate");
}

const std::string &SharedShipObjectTemplate::getCockpitFilename() const
{
    const SharedShipObjectTemplate *base = baseTemplate();
    if (!m_cockpitFilename.isLoaded())
        return base ? base->getCockpitFilename() : TemplateAccess::missingString("cockpitFilename", DataResource::getName());
    return m_cockpitFilename.getValue();
}

bool SharedShipObjectTemplate::getHasWings() const
{
    const SharedShipObjectTemplate *base = baseTemplate();
    if (!m_hasWings.isLoaded())
        return base ? base->getHasWings() : TemplateAccess::missing<bool>("hasWings", DataResource::getName(), false);
    return m_hasWings.getValue();
}

bool SharedShipObjectTemplate::getPlayerControlled() const
{
    const SharedShipObjectTemplate *base = baseTemplate();
    if (!m_playerControlled.isLoaded())
        return base ? base->getPlayerControlled() : TemplateAccess::missing<bool>("playerControlled", DataResource::getName(), false);
    return m_playerControlled.getValue();
}

const std::string &SharedShipObjectTemplate::getInteriorLayoutFileName() const
{
    const SharedShipObjectTemplate *base = baseTemplate();
    if (!m_interiorLayoutFileName.isLoaded())
        return base ? base->getInteriorLayoutFileName() : TemplateAccess::missingString("interiorLayoutFileName", DataResource::getName());
    return m_interiorLayoutFileName.getValue();
}

