// SharedTangibleObjectTemplate.cpp -- generated from the object template specification; see SharedTangibleObjectTemplate.h.
#include "SharedTangibleObjectTemplate.h"
#include "TemplateLoadHelpers.h"

// ctor, vtable via class size 0x408; create; registerMe
SharedTangibleObjectTemplate::SharedTangibleObjectTemplate(const std::string &filename)
: SharedObjectTemplate(filename)
, m_templateVersion(0)
, m_versionOk(true)
, m_paletteColorCustomizationVariablesLoaded(false)
, m_paletteColorCustomizationVariablesAppend(false)
, m_rangedIntCustomizationVariablesLoaded(false)
, m_rangedIntCustomizationVariablesAppend(false)
, m_constStringCustomizationVariablesLoaded(false)
, m_constStringCustomizationVariablesAppend(false)
, m_socketDestinationsLoaded(false)
, m_socketDestinationsAppend(false)
, m_certificationsRequiredLoaded(false)
, m_certificationsRequiredAppend(false)
, m_customizationVariableMappingLoaded(false)
, m_customizationVariableMappingAppend(false)
{
}

SharedTangibleObjectTemplate::~SharedTangibleObjectTemplate()
{
}

// create function
ObjectTemplate *SharedTangibleObjectTemplate::create(const std::string &filename)
{
    return new SharedTangibleObjectTemplate(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedTangibleObjectTemplate::install()
{
    ObjectTemplateList::registerTemplate(SharedTangibleObjectTemplate::tag, create);
}

Tag SharedTangibleObjectTemplate::getId() const
{
    return tag;
}

Tag SharedTangibleObjectTemplate::getTemplateVersion() const
{
    return m_templateVersion;
}

// highest version over the base chain (same-class bases only)
Tag SharedTangibleObjectTemplate::getHighestTemplateVersion() const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (base == 0)
        return m_templateVersion;
    const Tag baseVersion = base->getHighestTemplateVersion();
    return m_templateVersion < baseVersion ? baseVersion : m_templateVersion;
}

// load
void SharedTangibleObjectTemplate::load(Iff &file)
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
    if (getHighestTemplateVersion() != TAG_STR("0009"))
        m_versionOk = false;   // DataLint warning only; templates of other versions still load

    const int paramCount = TemplateLoadHelpers::enterParamForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "paletteColorCustomizationVariables")
        {
            m_paletteColorCustomizationVariables.clear();
            m_paletteColorCustomizationVariablesAppend = file.read_uint8() != 0;
            const int listCount = file.read_int32();
            for (int j = 0; j < listCount; ++j)
            {
                std::unique_ptr<StructParamOT> newData(new StructParamOT);
                newData->loadFromIff(file);
                m_paletteColorCustomizationVariables.push_back(std::move(newData));
            }
            m_paletteColorCustomizationVariablesLoaded = true;
        }
        else if (name == "rangedIntCustomizationVariables")
        {
            m_rangedIntCustomizationVariables.clear();
            m_rangedIntCustomizationVariablesAppend = file.read_uint8() != 0;
            const int listCount = file.read_int32();
            for (int j = 0; j < listCount; ++j)
            {
                std::unique_ptr<StructParamOT> newData(new StructParamOT);
                newData->loadFromIff(file);
                m_rangedIntCustomizationVariables.push_back(std::move(newData));
            }
            m_rangedIntCustomizationVariablesLoaded = true;
        }
        else if (name == "constStringCustomizationVariables")
        {
            m_constStringCustomizationVariables.clear();
            m_constStringCustomizationVariablesAppend = file.read_uint8() != 0;
            const int listCount = file.read_int32();
            for (int j = 0; j < listCount; ++j)
            {
                std::unique_ptr<StructParamOT> newData(new StructParamOT);
                newData->loadFromIff(file);
                m_constStringCustomizationVariables.push_back(std::move(newData));
            }
            m_constStringCustomizationVariablesLoaded = true;
        }
        else if (name == "socketDestinations")
        {
            m_socketDestinations.clear();
            m_socketDestinationsAppend = file.read_uint8() != 0;
            const int listCount = file.read_int32();
            for (int j = 0; j < listCount; ++j)
            {
                std::unique_ptr<IntegerParam> newData(new IntegerParam);
                newData->loadFromIff(file);
                m_socketDestinations.push_back(std::move(newData));
            }
            m_socketDestinationsLoaded = true;
        }
        else if (name == "structureFootprintFileName")
            m_structureFootprintFileName.loadFromIff(file);
        else if (name == "useStructureFootprintOutline")
            m_useStructureFootprintOutline.loadFromIff(file);
        else if (name == "targetable")
            m_targetable.loadFromIff(file);
        else if (name == "certificationsRequired")
        {
            m_certificationsRequired.clear();
            m_certificationsRequiredAppend = file.read_uint8() != 0;
            const int listCount = file.read_int32();
            for (int j = 0; j < listCount; ++j)
            {
                std::unique_ptr<StringParam> newData(new StringParam);
                newData->loadFromIff(file);
                m_certificationsRequired.push_back(std::move(newData));
            }
            m_certificationsRequiredLoaded = true;
        }
        else if (name == "customizationVariableMapping")
        {
            m_customizationVariableMapping.clear();
            m_customizationVariableMappingAppend = file.read_uint8() != 0;
            const int listCount = file.read_int32();
            for (int j = 0; j < listCount; ++j)
            {
                std::unique_ptr<StructParamOT> newData(new StructParamOT);
                newData->loadFromIff(file);
                m_customizationVariableMapping.push_back(std::move(newData));
            }
            m_customizationVariableMappingLoaded = true;
        }
        else
            TemplateLoadHelpers::unknownParameter(file, "SharedTangibleObjectTemplate", name);
        TemplateLoadHelpers::exitParamChunk(file, "SharedTangibleObjectTemplate", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "SharedTangibleObjectTemplate parameter form");

    SharedObjectTemplate::load(file);
    TemplateLoadHelpers::exitFormChecked(file, "SharedTangibleObjectTemplate");
}

int SharedTangibleObjectTemplate::getPaletteColorCustomizationVariablesCount() const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_paletteColorCustomizationVariablesLoaded)
        return base ? base->getPaletteColorCustomizationVariablesCount() : 0;
    int count = (int)m_paletteColorCustomizationVariables.size();
    if (m_paletteColorCustomizationVariablesAppend && base)
        count += base->getPaletteColorCustomizationVariablesCount();
    return count;
}

const SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable * SharedTangibleObjectTemplate::getPaletteColorCustomizationVariables(int index) const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_paletteColorCustomizationVariablesLoaded)
        return base ? base->getPaletteColorCustomizationVariables(index) : 0;
    if (m_paletteColorCustomizationVariablesAppend && base)
    {
        const int baseCount = base->getPaletteColorCustomizationVariablesCount();
        if (index < baseCount)
            return base->getPaletteColorCustomizationVariables(index);
        index -= baseCount;
    }
    if (index < 0 || (size_t)index >= m_paletteColorCustomizationVariables.size())
        return 0;
    return static_cast<const _PaletteColorCustomizationVariable *>(m_paletteColorCustomizationVariables[(size_t)index]->getValue());
}

int SharedTangibleObjectTemplate::getRangedIntCustomizationVariablesCount() const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_rangedIntCustomizationVariablesLoaded)
        return base ? base->getRangedIntCustomizationVariablesCount() : 0;
    int count = (int)m_rangedIntCustomizationVariables.size();
    if (m_rangedIntCustomizationVariablesAppend && base)
        count += base->getRangedIntCustomizationVariablesCount();
    return count;
}

const SharedTangibleObjectTemplate::_RangedIntCustomizationVariable * SharedTangibleObjectTemplate::getRangedIntCustomizationVariables(int index) const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_rangedIntCustomizationVariablesLoaded)
        return base ? base->getRangedIntCustomizationVariables(index) : 0;
    if (m_rangedIntCustomizationVariablesAppend && base)
    {
        const int baseCount = base->getRangedIntCustomizationVariablesCount();
        if (index < baseCount)
            return base->getRangedIntCustomizationVariables(index);
        index -= baseCount;
    }
    if (index < 0 || (size_t)index >= m_rangedIntCustomizationVariables.size())
        return 0;
    return static_cast<const _RangedIntCustomizationVariable *>(m_rangedIntCustomizationVariables[(size_t)index]->getValue());
}

int SharedTangibleObjectTemplate::getConstStringCustomizationVariablesCount() const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_constStringCustomizationVariablesLoaded)
        return base ? base->getConstStringCustomizationVariablesCount() : 0;
    int count = (int)m_constStringCustomizationVariables.size();
    if (m_constStringCustomizationVariablesAppend && base)
        count += base->getConstStringCustomizationVariablesCount();
    return count;
}

const SharedTangibleObjectTemplate::_ConstStringCustomizationVariable * SharedTangibleObjectTemplate::getConstStringCustomizationVariables(int index) const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_constStringCustomizationVariablesLoaded)
        return base ? base->getConstStringCustomizationVariables(index) : 0;
    if (m_constStringCustomizationVariablesAppend && base)
    {
        const int baseCount = base->getConstStringCustomizationVariablesCount();
        if (index < baseCount)
            return base->getConstStringCustomizationVariables(index);
        index -= baseCount;
    }
    if (index < 0 || (size_t)index >= m_constStringCustomizationVariables.size())
        return 0;
    return static_cast<const _ConstStringCustomizationVariable *>(m_constStringCustomizationVariables[(size_t)index]->getValue());
}

int SharedTangibleObjectTemplate::getSocketDestinationsCount() const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_socketDestinationsLoaded)
        return base ? base->getSocketDestinationsCount() : 0;
    int count = (int)m_socketDestinations.size();
    if (m_socketDestinationsAppend && base)
        count += base->getSocketDestinationsCount();
    return count;
}

int SharedTangibleObjectTemplate::getSocketDestinations(int index) const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_socketDestinationsLoaded)
        return base ? base->getSocketDestinations(index) : 0;
    if (m_socketDestinationsAppend && base)
    {
        const int baseCount = base->getSocketDestinationsCount();
        if (index < baseCount)
            return base->getSocketDestinations(index);
        index -= baseCount;
    }
    if (index < 0 || (size_t)index >= m_socketDestinations.size())
        return 0;
    return m_socketDestinations[(size_t)index]->getValue();
}

const std::string &SharedTangibleObjectTemplate::getStructureFootprintFileName() const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_structureFootprintFileName.isLoaded())
        return base ? base->getStructureFootprintFileName() : TemplateAccess::missingString("structureFootprintFileName", DataResource::getName());
    return m_structureFootprintFileName.getValue();
}

bool SharedTangibleObjectTemplate::getUseStructureFootprintOutline() const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_useStructureFootprintOutline.isLoaded())
        return base ? base->getUseStructureFootprintOutline() : TemplateAccess::missing<bool>("useStructureFootprintOutline", DataResource::getName(), false);
    return m_useStructureFootprintOutline.getValue();
}

bool SharedTangibleObjectTemplate::getTargetable() const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_targetable.isLoaded())
        return base ? base->getTargetable() : TemplateAccess::missing<bool>("targetable", DataResource::getName(), false);
    return m_targetable.getValue();
}

int SharedTangibleObjectTemplate::getCertificationsRequiredCount() const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_certificationsRequiredLoaded)
        return base ? base->getCertificationsRequiredCount() : 0;
    int count = (int)m_certificationsRequired.size();
    if (m_certificationsRequiredAppend && base)
        count += base->getCertificationsRequiredCount();
    return count;
}

const std::string & SharedTangibleObjectTemplate::getCertificationsRequired(int index) const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_certificationsRequiredLoaded)
        return base ? base->getCertificationsRequired(index) : TemplateAccess::missingString("certificationsRequired", DataResource::getName());
    if (m_certificationsRequiredAppend && base)
    {
        const int baseCount = base->getCertificationsRequiredCount();
        if (index < baseCount)
            return base->getCertificationsRequired(index);
        index -= baseCount;
    }
    if (index < 0 || (size_t)index >= m_certificationsRequired.size())
        return TemplateAccess::missingString("certificationsRequired", DataResource::getName());
    return m_certificationsRequired[(size_t)index]->getValue();
}

int SharedTangibleObjectTemplate::getCustomizationVariableMappingCount() const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_customizationVariableMappingLoaded)
        return base ? base->getCustomizationVariableMappingCount() : 0;
    int count = (int)m_customizationVariableMapping.size();
    if (m_customizationVariableMappingAppend && base)
        count += base->getCustomizationVariableMappingCount();
    return count;
}

const SharedTangibleObjectTemplate::_CustomizationVariableMapping * SharedTangibleObjectTemplate::getCustomizationVariableMapping(int index) const
{
    const SharedTangibleObjectTemplate *base = baseTemplate();
    if (!m_customizationVariableMappingLoaded)
        return base ? base->getCustomizationVariableMapping(index) : 0;
    if (m_customizationVariableMappingAppend && base)
    {
        const int baseCount = base->getCustomizationVariableMappingCount();
        if (index < baseCount)
            return base->getCustomizationVariableMapping(index);
        index -= baseCount;
    }
    if (index < 0 || (size_t)index >= m_customizationVariableMapping.size())
        return 0;
    return static_cast<const _CustomizationVariableMapping *>(m_customizationVariableMapping[(size_t)index]->getValue());
}

// ctor, vtable via class size 0x54; create; registerMe
SharedTangibleObjectTemplate::_ConstStringCustomizationVariable::_ConstStringCustomizationVariable(const std::string &filename)
: ObjectTemplate(filename)
{
}

SharedTangibleObjectTemplate::_ConstStringCustomizationVariable::~_ConstStringCustomizationVariable()
{
}

// create function
ObjectTemplate *SharedTangibleObjectTemplate::_ConstStringCustomizationVariable::create(const std::string &filename)
{
    return new SharedTangibleObjectTemplate::_ConstStringCustomizationVariable(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedTangibleObjectTemplate::_ConstStringCustomizationVariable::install()
{
    ObjectTemplateList::registerTemplate(SharedTangibleObjectTemplate::_ConstStringCustomizationVariable::tag, create);
}

Tag SharedTangibleObjectTemplate::_ConstStringCustomizationVariable::getId() const
{
    return tag;
}

// load
void SharedTangibleObjectTemplate::_ConstStringCustomizationVariable::load(Iff &file)
{
    // struct templates have no tag check / DERV / version: FORM { PCNT, one chunk per parameter }
    const int paramCount = TemplateLoadHelpers::enterStructForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "variableName")
            m_variableName.loadFromIff(file);
        else if (name == "constValue")
            m_constValue.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "_ConstStringCustomizationVariable", name);
        TemplateLoadHelpers::exitParamChunk(file, "_ConstStringCustomizationVariable", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "_ConstStringCustomizationVariable parameter form");
}

const std::string &SharedTangibleObjectTemplate::_ConstStringCustomizationVariable::getVariableName() const
{
    const _ConstStringCustomizationVariable *base = baseTemplate();
    if (!m_variableName.isLoaded())
        return base ? base->getVariableName() : TemplateAccess::missingString("variableName", DataResource::getName());
    return m_variableName.getValue();
}

const std::string &SharedTangibleObjectTemplate::_ConstStringCustomizationVariable::getConstValue() const
{
    const _ConstStringCustomizationVariable *base = baseTemplate();
    if (!m_constValue.isLoaded())
        return base ? base->getConstValue() : TemplateAccess::missingString("constValue", DataResource::getName());
    return m_constValue.getValue();
}

// ctor, vtable via class size 0x54; create; registerMe
SharedTangibleObjectTemplate::_CustomizationVariableMapping::_CustomizationVariableMapping(const std::string &filename)
: ObjectTemplate(filename)
{
}

SharedTangibleObjectTemplate::_CustomizationVariableMapping::~_CustomizationVariableMapping()
{
}

// create function
ObjectTemplate *SharedTangibleObjectTemplate::_CustomizationVariableMapping::create(const std::string &filename)
{
    return new SharedTangibleObjectTemplate::_CustomizationVariableMapping(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedTangibleObjectTemplate::_CustomizationVariableMapping::install()
{
    ObjectTemplateList::registerTemplate(SharedTangibleObjectTemplate::_CustomizationVariableMapping::tag, create);
}

Tag SharedTangibleObjectTemplate::_CustomizationVariableMapping::getId() const
{
    return tag;
}

// load
void SharedTangibleObjectTemplate::_CustomizationVariableMapping::load(Iff &file)
{
    // struct templates have no tag check / DERV / version: FORM { PCNT, one chunk per parameter }
    const int paramCount = TemplateLoadHelpers::enterStructForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "sourceVariable")
            m_sourceVariable.loadFromIff(file);
        else if (name == "dependentVariable")
            m_dependentVariable.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "_CustomizationVariableMapping", name);
        TemplateLoadHelpers::exitParamChunk(file, "_CustomizationVariableMapping", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "_CustomizationVariableMapping parameter form");
}

const std::string &SharedTangibleObjectTemplate::_CustomizationVariableMapping::getSourceVariable() const
{
    const _CustomizationVariableMapping *base = baseTemplate();
    if (!m_sourceVariable.isLoaded())
        return base ? base->getSourceVariable() : TemplateAccess::missingString("sourceVariable", DataResource::getName());
    return m_sourceVariable.getValue();
}

const std::string &SharedTangibleObjectTemplate::_CustomizationVariableMapping::getDependentVariable() const
{
    const _CustomizationVariableMapping *base = baseTemplate();
    if (!m_dependentVariable.isLoaded())
        return base ? base->getDependentVariable() : TemplateAccess::missingString("dependentVariable", DataResource::getName());
    return m_dependentVariable.getValue();
}

// ctor, vtable via class size 0x6c; create; registerMe
SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::_PaletteColorCustomizationVariable(const std::string &filename)
: ObjectTemplate(filename)
{
}

SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::~_PaletteColorCustomizationVariable()
{
}

// create function
ObjectTemplate *SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::create(const std::string &filename)
{
    return new SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::install()
{
    ObjectTemplateList::registerTemplate(SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::tag, create);
}

Tag SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::getId() const
{
    return tag;
}

// load
void SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::load(Iff &file)
{
    // struct templates have no tag check / DERV / version: FORM { PCNT, one chunk per parameter }
    const int paramCount = TemplateLoadHelpers::enterStructForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "variableName")
            m_variableName.loadFromIff(file);
        else if (name == "palettePathName")
            m_palettePathName.loadFromIff(file);
        else if (name == "defaultPaletteIndex")
            m_defaultPaletteIndex.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "_PaletteColorCustomizationVariable", name);
        TemplateLoadHelpers::exitParamChunk(file, "_PaletteColorCustomizationVariable", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "_PaletteColorCustomizationVariable parameter form");
}

const std::string &SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::getVariableName() const
{
    const _PaletteColorCustomizationVariable *base = baseTemplate();
    if (!m_variableName.isLoaded())
        return base ? base->getVariableName() : TemplateAccess::missingString("variableName", DataResource::getName());
    return m_variableName.getValue();
}

const std::string &SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::getPalettePathName() const
{
    const _PaletteColorCustomizationVariable *base = baseTemplate();
    if (!m_palettePathName.isLoaded())
        return base ? base->getPalettePathName() : TemplateAccess::missingString("palettePathName", DataResource::getName());
    return m_palettePathName.getValue();
}

int SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::getDefaultPaletteIndex() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_defaultPaletteIndex, "defaultPaletteIndex", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const _PaletteColorCustomizationVariable *b) { return b->getDefaultPaletteIndex(); });
}

int SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::getDefaultPaletteIndexMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_defaultPaletteIndex, "defaultPaletteIndex", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const _PaletteColorCustomizationVariable *b) { return b->getDefaultPaletteIndexMin(); });
}

int SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::getDefaultPaletteIndexMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_defaultPaletteIndex, "defaultPaletteIndex", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const _PaletteColorCustomizationVariable *b) { return b->getDefaultPaletteIndexMax(); });
}

// ctor, vtable via class size 0x80; create; registerMe
SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::_RangedIntCustomizationVariable(const std::string &filename)
: ObjectTemplate(filename)
{
}

SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::~_RangedIntCustomizationVariable()
{
}

// create function
ObjectTemplate *SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::create(const std::string &filename)
{
    return new SharedTangibleObjectTemplate::_RangedIntCustomizationVariable(filename);
}

// registerMe: ObjectTemplateList::registerTemplate(tag, create)
void SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::install()
{
    ObjectTemplateList::registerTemplate(SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::tag, create);
}

Tag SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::getId() const
{
    return tag;
}

// load
void SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::load(Iff &file)
{
    // struct templates have no tag check / DERV / version: FORM { PCNT, one chunk per parameter }
    const int paramCount = TemplateLoadHelpers::enterStructForm(file);
    for (int i = 0; i < paramCount; ++i)
    {
        file.enterChunk();
        const std::string name = file.read_string();
        if (name == "variableName")
            m_variableName.loadFromIff(file);
        else if (name == "minValueInclusive")
            m_minValueInclusive.loadFromIff(file);
        else if (name == "defaultValue")
            m_defaultValue.loadFromIff(file);
        else if (name == "maxValueExclusive")
            m_maxValueExclusive.loadFromIff(file);
        else
            TemplateLoadHelpers::unknownParameter(file, "_RangedIntCustomizationVariable", name);
        TemplateLoadHelpers::exitParamChunk(file, "_RangedIntCustomizationVariable", name);
    }
    TemplateLoadHelpers::exitFormChecked(file, "_RangedIntCustomizationVariable parameter form");
}

const std::string &SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::getVariableName() const
{
    const _RangedIntCustomizationVariable *base = baseTemplate();
    if (!m_variableName.isLoaded())
        return base ? base->getVariableName() : TemplateAccess::missingString("variableName", DataResource::getName());
    return m_variableName.getValue();
}

int SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::getMinValueInclusive() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_minValueInclusive, "minValueInclusive", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const _RangedIntCustomizationVariable *b) { return b->getMinValueInclusive(); });
}

int SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::getMinValueInclusiveMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_minValueInclusive, "minValueInclusive", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const _RangedIntCustomizationVariable *b) { return b->getMinValueInclusiveMin(); });
}

int SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::getMinValueInclusiveMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_minValueInclusive, "minValueInclusive", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const _RangedIntCustomizationVariable *b) { return b->getMinValueInclusiveMax(); });
}

int SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::getDefaultValue() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_defaultValue, "defaultValue", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const _RangedIntCustomizationVariable *b) { return b->getDefaultValue(); });
}

int SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::getDefaultValueMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_defaultValue, "defaultValue", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const _RangedIntCustomizationVariable *b) { return b->getDefaultValueMin(); });
}

int SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::getDefaultValueMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_defaultValue, "defaultValue", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const _RangedIntCustomizationVariable *b) { return b->getDefaultValueMax(); });
}

int SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::getMaxValueExclusive() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_maxValueExclusive, "maxValueExclusive", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getValue(); },
        [](const _RangedIntCustomizationVariable *b) { return b->getMaxValueExclusive(); });
}

int SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::getMaxValueExclusiveMin() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_maxValueExclusive, "maxValueExclusive", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMinValue(); },
        [](const _RangedIntCustomizationVariable *b) { return b->getMaxValueExclusiveMin(); });
}

int SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::getMaxValueExclusiveMax() const
{
    return TemplateAccess::resolveNumeric<int>(baseTemplate(), m_baseData != 0, m_maxValueExclusive, "maxValueExclusive", DataResource::getName(),
        [](const IntegerParam &pr) { return pr.getMaxValue(); },
        [](const _RangedIntCustomizationVariable *b) { return b->getMaxValueExclusiveMax(); });
}

// ---------------------------------------------------------------------------------------------------------------------
// hand-written part

// SharedObjectTemplate::postLoad, then, when the structure footprint file name (getStructureFootprintFileName, over the base data chain)
// is not empty, the template creates its StructureFootprint (operator new 0x28 + the constructor, then load(fileName)) into the member at +0x404.
// corrects the earlier note, which took the 0x28 byte object for a customization variable lookup: the footprint is not a member of this template here -- the
// client creates it on first use and keeps one per file name (StructureFootprints::get in src/client/game/structure/ClientLotManagerNotification.cpp, which every user of
// the template's footprint goes through), because this shared library does not link the lot manager.  Nothing is left to do in this function.
void SharedTangibleObjectTemplate::postLoad()
{
    SharedObjectTemplate::postLoad();
}

// vtable slot 17; the name is inferred from the body, there is no symbol
void SharedTangibleObjectTemplate::createCustomizationData(Object *) const
{
    ObjectTemplateSupport::reportUnimplemented("SharedTangibleObjectTemplate::createCustomizationData: needs Object and CustomizationData");
}

