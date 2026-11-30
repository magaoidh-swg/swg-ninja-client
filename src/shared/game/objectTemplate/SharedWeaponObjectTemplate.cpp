// SharedWeaponObjectTemplate.cpp -- generated from the object template specification; see SharedWeaponObjectTemplate.h.
#include "SharedWeaponObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x45c; create; registerMe
SharedWeaponObjectTemplate::SharedWeaponObjectTemplate(const std::string &filename)
: SharedTangibleObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
{
}

SharedWeaponObjectTemplate::~SharedWeaponObjectTemplate()
{
}

// create function
ObjectTemplate *SharedWeaponObjectTemplate::create(const std::string &filename)
{
    return new SharedWeaponObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedWeaponObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedWeaponObjectTemplate::tag, create);
}

Tag SharedWeaponObjectTemplate::getId() const
{
    return tag;
}

Tag SharedWeaponObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedWeaponObjectTemplate::getHighestTemplateVersion() const
{
    const SharedWeaponObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedWeaponObjectTemplate::load(Iff &file)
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
        if (name == "weaponEffect")
            m_weaponEffect.loadFromIff(file);
        else if (name == "weaponEffectIndex")
            m_weaponEffectIndex.loadFromIff(file);
        else if (name == "attackType")
            m_attackType.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "SharedWeaponObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedWeaponObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedWeaponObjectTemplate parameter form");

    SharedTangibleObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedWeaponObjectTemplate");
}

const std::string &SharedWeaponObjectTemplate::getWeaponEffect() const
{
    const SharedWeaponObjectTemplate *base = baseTemplate();
    if (!m_weaponEffect.isLoaded())
        return base ? base->getWeaponEffect() : TemplateAccess::missingString("weaponEffect", DataResource::getName());
    return m_weaponEffect.getValue();
}

int SharedWeaponObjectTemplate::getWeaponEffectIndex() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_weaponEffectIndex, "weaponEffectIndex", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const SharedWeaponObjectTemplate *b) { return b->getWeaponEffectIndex(); });
}

int SharedWeaponObjectTemplate::getWeaponEffectIndexMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_weaponEffectIndex, "weaponEffectIndex", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const SharedWeaponObjectTemplate *b) { return b->getWeaponEffectIndexMin(); });
}

int SharedWeaponObjectTemplate::getWeaponEffectIndexMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_weaponEffectIndex, "weaponEffectIndex", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const SharedWeaponObjectTemplate *b) { return b->getWeaponEffectIndexMax(); });
}

// enum getter, no delta / Min / Max in the original
int SharedWeaponObjectTemplate::getAttackType() const
{
    const SharedWeaponObjectTemplate *base = baseTemplate();
    if (!m_attackType.isLoaded())
        return base ? base->getAttackType() : TemplateAccess::missing<int>("attackType", DataResource::getName(), 0);
    return m_attackType.getValue();
}

