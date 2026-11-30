// SharedDraftSchematicObjectTemplate.cpp -- generated from the object template specification; see SharedDraftSchematicObjectTemplate.h.
#include "SharedDraftSchematicObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x3a4; create; registerMe
SharedDraftSchematicObjectTemplate::SharedDraftSchematicObjectTemplate(const std::string &filename)
: SharedIntangibleObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
, m_slotsLoaded(false)
, m_slotsAppend(false)
, m_attributesLoaded(false)
, m_attributesAppend(false)
{
}

SharedDraftSchematicObjectTemplate::~SharedDraftSchematicObjectTemplate()
{
}

// create function
ObjectTemplate *SharedDraftSchematicObjectTemplate::create(const std::string &filename)
{
    return new SharedDraftSchematicObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedDraftSchematicObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedDraftSchematicObjectTemplate::tag, create);
}

Tag SharedDraftSchematicObjectTemplate::getId() const
{
    return tag;
}

Tag SharedDraftSchematicObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedDraftSchematicObjectTemplate::getHighestTemplateVersion() const
{
    const SharedDraftSchematicObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedDraftSchematicObjectTemplate::load(Iff &file)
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
    if (getHighestTemplateVersion() != TAG_STR("0003"))
        m_versionOk = false;   // DataLint warning only; templates of other versions still load

    const int paramCount = TemplateLoadHelpers::enterParamForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "slots")
        {
            m_slots.clear();
            m_slotsAppend = file.read_uint8() != 0;
            const int listCount = file.read_int32();
            for (int j = 0; j < listCount; ++j)
            {
                std::unique_ptr<StructParamOT> newData(new StructParamOT);
                newData->loadFromIff(file);
                m_slots.push_back(std::move(newData));
            }
            m_slotsLoaded = true;
        }
        else if (name == "attributes")
        {
            m_attributes.clear();
            m_attributesAppend = file.read_uint8() != 0;
            const int listCount = file.read_int32();
            for (int j = 0; j < listCount; ++j)
            {
                std::unique_ptr<StructParamOT> newData(new StructParamOT);
                newData->loadFromIff(file);
                m_attributes.push_back(std::move(newData));
            }
            m_attributesLoaded = true;
        }
        else if (name == "craftedSharedTemplate")
            m_craftedSharedTemplate.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "SharedDraftSchematicObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedDraftSchematicObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedDraftSchematicObjectTemplate parameter form");

    SharedIntangibleObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedDraftSchematicObjectTemplate");
}

int SharedDraftSchematicObjectTemplate::getSlotsCount() const
{
    const SharedDraftSchematicObjectTemplate *base = baseTemplate();
    if (!m_slotsLoaded)
        return base ? base->getSlotsCount() : 0;
    int count = (int)m_slots.size();
    if (m_slotsAppend && base)
        count += base->getSlotsCount();
    return count;
}

const SharedDraftSchematicObjectTemplate::_IngredientSlot * SharedDraftSchematicObjectTemplate::getSlots(int index) const
{
    const SharedDraftSchematicObjectTemplate *base = baseTemplate();
    if (!m_slotsLoaded)
        return base ? base->getSlots(index) : 0;
    if (m_slotsAppend && base)
    {
        const int baseCount = base->getSlotsCount();
        if (index < baseCount)
            return base->getSlots(index);
        index -= baseCount;
    }
    if (index < 0 || (size_t)index >= m_slots.size())
        return 0;
    return static_cast<const _IngredientSlot *>(m_slots[(size_t)index]->getValue());
}

int SharedDraftSchematicObjectTemplate::getAttributesCount() const
{
    const SharedDraftSchematicObjectTemplate *base = baseTemplate();
    if (!m_attributesLoaded)
        return base ? base->getAttributesCount() : 0;
    int count = (int)m_attributes.size();
    if (m_attributesAppend && base)
        count += base->getAttributesCount();
    return count;
}

const SharedDraftSchematicObjectTemplate::_SchematicAttribute * SharedDraftSchematicObjectTemplate::getAttributes(int index) const
{
    const SharedDraftSchematicObjectTemplate *base = baseTemplate();
    if (!m_attributesLoaded)
        return base ? base->getAttributes(index) : 0;
    if (m_attributesAppend && base)
    {
        const int baseCount = base->getAttributesCount();
        if (index < baseCount)
            return base->getAttributes(index);
        index -= baseCount;
    }
    if (index < 0 || (size_t)index >= m_attributes.size())
        return 0;
    return static_cast<const _SchematicAttribute *>(m_attributes[(size_t)index]->getValue());
}

const std::string &SharedDraftSchematicObjectTemplate::getCraftedSharedTemplate() const
{
    const SharedDraftSchematicObjectTemplate *base = baseTemplate();
    if (!m_craftedSharedTemplate.isLoaded())
        return base ? base->getCraftedSharedTemplate() : TemplateAccess::missingString("craftedSharedTemplate", DataResource::getName());
    return m_craftedSharedTemplate.getValue();
}

// ctor, vtable via class size 0x80; create; registerMe
SharedDraftSchematicObjectTemplate::_IngredientSlot::_IngredientSlot(const std::string &filename)
: ObjectTemplate(filename)
{
}

SharedDraftSchematicObjectTemplate::_IngredientSlot::~_IngredientSlot()
{
}

// create function
ObjectTemplate *SharedDraftSchematicObjectTemplate::_IngredientSlot::create(const std::string &filename)
{
    return new SharedDraftSchematicObjectTemplate::_IngredientSlot(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedDraftSchematicObjectTemplate::_IngredientSlot::install()
{
    ObjectTemplateList::registerTemplate(SharedDraftSchematicObjectTemplate::_IngredientSlot::tag, create);
}

Tag SharedDraftSchematicObjectTemplate::_IngredientSlot::getId() const
{
    return tag;
}

// load
void SharedDraftSchematicObjectTemplate::_IngredientSlot::load(Iff &file)
{
    // struct templates have no tag check / DERV / version: FORM { PCNT, one chunk per parameter }
    const int paramCount = TemplateLoadHelpers::enterStructForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "name")
            m_name.loadFromIff(file);
        else if (name == "hardpoint")
            m_hardpoint.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "_IngredientSlot", name);
        TemplateLoadHelpers::exitParamChunk(file, "_IngredientSlot", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "_IngredientSlot parameter form");
}

TemplateStringId SharedDraftSchematicObjectTemplate::_IngredientSlot::getName() const
{
    const _IngredientSlot *base = baseTemplate();
    if (!m_name.isLoaded())
        return base ? base->getName() : TemplateAccess::missing<TemplateStringId>("name", DataResource::getName(), TemplateStringId());
    return m_name.getStringIdValue();
}

const std::string &SharedDraftSchematicObjectTemplate::_IngredientSlot::getHardpoint() const
{
    const _IngredientSlot *base = baseTemplate();
    if (!m_hardpoint.isLoaded())
        return base ? base->getHardpoint() : TemplateAccess::missingString("hardpoint", DataResource::getName());
    return m_hardpoint.getValue();
}

// ctor, vtable via class size 0xc4; create; registerMe
SharedDraftSchematicObjectTemplate::_SchematicAttribute::_SchematicAttribute(const std::string &filename)
: ObjectTemplate(filename)
{
}

SharedDraftSchematicObjectTemplate::_SchematicAttribute::~_SchematicAttribute()
{
}

// create function
ObjectTemplate *SharedDraftSchematicObjectTemplate::_SchematicAttribute::create(const std::string &filename)
{
    return new SharedDraftSchematicObjectTemplate::_SchematicAttribute(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedDraftSchematicObjectTemplate::_SchematicAttribute::install()
{
    ObjectTemplateList::registerTemplate(SharedDraftSchematicObjectTemplate::_SchematicAttribute::tag, create);
}

Tag SharedDraftSchematicObjectTemplate::_SchematicAttribute::getId() const
{
    return tag;
}

// load
void SharedDraftSchematicObjectTemplate::_SchematicAttribute::load(Iff &file)
{
    // struct templates have no tag check / DERV / version: FORM { PCNT, one chunk per parameter }
    const int paramCount = TemplateLoadHelpers::enterStructForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "name")
            m_name.loadFromIff(file);
        else if (name == "experiment")
            m_experiment.loadFromIff(file);
        else if (name == "value")
            m_value.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "_SchematicAttribute", name);
        TemplateLoadHelpers::exitParamChunk(file, "_SchematicAttribute", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "_SchematicAttribute parameter form");
}

TemplateStringId SharedDraftSchematicObjectTemplate::_SchematicAttribute::getName() const
{
    const _SchematicAttribute *base = baseTemplate();
    if (!m_name.isLoaded())
        return base ? base->getName() : TemplateAccess::missing<TemplateStringId>("name", DataResource::getName(), TemplateStringId());
    return m_name.getStringIdValue();
}

TemplateStringId SharedDraftSchematicObjectTemplate::_SchematicAttribute::getExperiment() const
{
    const _SchematicAttribute *base = baseTemplate();
    if (!m_experiment.isLoaded())
        return base ? base->getExperiment() : TemplateAccess::missing<TemplateStringId>("experiment", DataResource::getName(), TemplateStringId());
    return m_experiment.getStringIdValue();
}

int SharedDraftSchematicObjectTemplate::_SchematicAttribute::getValue() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_value, "value", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const _SchematicAttribute *b) { return b->getValue(); });
}

int SharedDraftSchematicObjectTemplate::_SchematicAttribute::getValueMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_value, "value", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const _SchematicAttribute *b) { return b->getValueMin(); });
}

int SharedDraftSchematicObjectTemplate::_SchematicAttribute::getValueMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_value, "value", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const _SchematicAttribute *b) { return b->getValueMax(); });
}

