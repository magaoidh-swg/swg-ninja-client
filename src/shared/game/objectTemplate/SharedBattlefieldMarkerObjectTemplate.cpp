// SharedBattlefieldMarkerObjectTemplate.cpp -- generated from the object template specification; see SharedBattlefieldMarkerObjectTemplate.h.
#include "SharedBattlefieldMarkerObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x440; create; registerMe
SharedBattlefieldMarkerObjectTemplate::SharedBattlefieldMarkerObjectTemplate(const std::string &filename)
: SharedTangibleObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedBattlefieldMarkerObjectTemplate::~SharedBattlefieldMarkerObjectTemplate()
{
}

// create function
ObjectTemplate *SharedBattlefieldMarkerObjectTemplate::create(const std::string &filename)
{
    return new SharedBattlefieldMarkerObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedBattlefieldMarkerObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedBattlefieldMarkerObjectTemplate::tag, create);
}

Tag SharedBattlefieldMarkerObjectTemplate::getId() const
{
    return tag;
}

Tag SharedBattlefieldMarkerObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedBattlefieldMarkerObjectTemplate::getHighestTemplateVersion() const
{
    const SharedBattlefieldMarkerObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedBattlefieldMarkerObjectTemplate::load(Iff &file)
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
        if (name == "numberOfPoles")
            m_numberOfPoles.loadFromIff(file);
        else if (name == "radius")
            m_radius.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "SharedBattlefieldMarkerObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedBattlefieldMarkerObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedBattlefieldMarkerObjectTemplate parameter form");

    SharedTangibleObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedBattlefieldMarkerObjectTemplate");
}

int SharedBattlefieldMarkerObjectTemplate::getNumberOfPoles() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_numberOfPoles, "numberOfPoles", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const SharedBattlefieldMarkerObjectTemplate *b) { return b->getNumberOfPoles(); });
}

int SharedBattlefieldMarkerObjectTemplate::getNumberOfPolesMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_numberOfPoles, "numberOfPoles", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const SharedBattlefieldMarkerObjectTemplate *b) { return b->getNumberOfPolesMin(); });
}

int SharedBattlefieldMarkerObjectTemplate::getNumberOfPolesMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_numberOfPoles, "numberOfPoles", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const SharedBattlefieldMarkerObjectTemplate *b) { return b->getNumberOfPolesMax(); });
}

float SharedBattlefieldMarkerObjectTemplate::getRadius() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_radius, "radius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getValue(); },
        [](const SharedBattlefieldMarkerObjectTemplate *b) { return b->getRadius(); });
}

float SharedBattlefieldMarkerObjectTemplate::getRadiusMin() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_radius, "radius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMinValue(); },
        [](const SharedBattlefieldMarkerObjectTemplate *b) { return b->getRadiusMin(); });
}

float SharedBattlefieldMarkerObjectTemplate::getRadiusMax() const
{
    return TemplateAccess::resolveNumeric<float>(baseTemplate(), m_baseData != 0, m_radius, "radius", DataResource::getName(),
        [](const FloatParam &pr) { return pr.getMaxValue(); },
        [](const SharedBattlefieldMarkerObjectTemplate *b) { return b->getRadiusMax(); });
}

