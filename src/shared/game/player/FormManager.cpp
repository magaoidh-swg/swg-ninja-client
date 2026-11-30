// FormManager.cpp -- see FormManager.h.
#include "FormManager.h"

#include "ConfigSharedGame.h"
#include "CrcStrings.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "ObjectTemplateList.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstdlib>

namespace
{
    bool s_installed = false;
    bool s_fatalOnBadFormData = false;                          // written by install, never read by the binary -- loadData
                                                                // asks ConfigSharedGame::getFatalOnBadFormData again for every row
    bool s_tablesLoaded = false;

    const std::string cs_baseDir("datatables/form/");
    const std::string cs_fileTableName("datatables/form/filelist.iff");
    const std::string cs_formMapTableName("datatables/form/formmap.iff");
    const std::string cs_commandName("sendFormObjectData");
    const std::string cs_emptyStringPlaceholder("<none>");
    const Unicode::String cs_space(Unicode::narrowToWide(" "));
    const Unicode::String cs_comma(Unicode::narrowToWide(","));

    typedef std::map<std::string, FormManager::Form *> FormMap;
    typedef std::map<std::string, const FormManager::Form *> ConstFormMap;
    FormMap *ms_forms = nullptr;
    ConstFormMap *ms_serverObjectTemplateToForms = nullptr;
    ConstFormMap *ms_sharedObjectTemplateToForms = nullptr;
    std::map<std::string, bool> *ms_automaticallyCreateObjectForServerObjectTemplate = nullptr;

    void removeAtExit() { FormManager::remove(); }

    int parseInt(const std::string &s) { return std::atoi(s.c_str()); }
    float parseFloat(const std::string &s) { return static_cast<float>(std::atof(s.c_str())); } // a double in the original, narrowed to float by the callers
}

// ======================================================================
// Field
// ======================================================================

FormManager::Field::Field(const Form *parent)
    : m_name(), m_type(INT), m_externalName(), m_defaultValue(), m_minimumValue(), m_maximumValue(), m_minimumValueSet(false), m_maximumValueSet(false),
      m_choices(new std::vector<std::string>), m_mustUseList(false), m_validationFilename(), m_validationFilenameColumn(-1),
      m_otherValidationRules(new std::vector<OtherValidationRules>), m_parentForm(parent), m_objvarBinding()
{
}

FormManager::Field::~Field()
{
    delete m_choices;
    m_choices = nullptr;
    delete m_otherValidationRules;
    m_otherValidationRules = nullptr;
    m_parentForm = nullptr;
}

bool FormManager::Field::isIntType() const { return m_type == INT || m_type == INTARRAY; }
bool FormManager::Field::isFloatType() const { return m_type == FLOAT || m_type == FLOATARRAY; }
bool FormManager::Field::isStringType() const { return m_type == STRING || m_type == STRINGARRAY; }
bool FormManager::Field::isArrayType() const { return m_type == INTARRAY || m_type == FLOATARRAY || m_type == STRINGARRAY; }

// The four limit getters share one shape.  The maximum getters test isNameOfField against the MINIMUM
int FormManager::Field::getMinimumIntValue(const std::map<std::string, std::string> &pendingData, std::string &validationField) const
{
    if (!isIntType() || !m_minimumValueSet)
        return 0;
    int result = parseInt(m_minimumValue);
    if (m_parentForm->isNameOfField(m_minimumValue))
    {
        std::map<std::string, std::string>::const_iterator i = pendingData.find(m_minimumValue);
        if (i == pendingData.end())
            return 0;
        result = parseInt(i->second);
        validationField = i->first;
    }
    return result;
}

int FormManager::Field::getMaximumIntValue(const std::map<std::string, std::string> &pendingData, std::string &validationField) const
{
    if (!isIntType() || !m_maximumValueSet)
        return 0;
    int result = parseInt(m_maximumValue);
    if (m_parentForm->isNameOfField(m_minimumValue))
    {
        std::map<std::string, std::string>::const_iterator i = pendingData.find(m_maximumValue);
        if (i == pendingData.end())
            return 0;
        result = parseInt(i->second);
        validationField = i->first;
    }
    return result;
}

float FormManager::Field::getMinimumFloatValue(const std::map<std::string, std::string> &pendingData, std::string &validationField) const
{
    if (!isFloatType() || !m_minimumValueSet)
        return 0.0f;
    float result = parseFloat(m_minimumValue);
    if (m_parentForm->isNameOfField(m_minimumValue))
    {
        std::map<std::string, std::string>::const_iterator i = pendingData.find(m_minimumValue);
        if (i == pendingData.end())
            return 0.0f;
        result = parseFloat(i->second);
        validationField = i->first;
    }
    return result;
}

float FormManager::Field::getMaximumFloatValue(const std::map<std::string, std::string> &pendingData, std::string &validationField) const
{
    if (!isFloatType() || !m_maximumValueSet)
        return 0.0f;
    float result = parseFloat(m_maximumValue);
    if (m_parentForm->isNameOfField(m_minimumValue))
    {
        std::map<std::string, std::string>::const_iterator i = pendingData.find(m_maximumValue);
        if (i == pendingData.end())
            return 0.0f;
        result = parseFloat(i->second);
        validationField = i->first;
    }
    return result;
}

// One `validationField` is shared by the minimum and the maximum check (one local): a name left behind by a passed minimum check
// that referenced another field is still there when a numeric maximum fails, and then selects the "<= \"field\"" wording.
bool FormManager::Field::isValidValue(int value, const std::map<std::string, std::string> &pendingData, std::string &errorString) const
{
    if (!isIntType())
        return false;

    std::string validationField;
    std::string displayField;
    if (m_minimumValueSet)
    {
        const int minimumValue = getMinimumIntValue(pendingData, validationField);
        if (!(minimumValue <= value))
        {
            if (validationField.empty())
            {
                char buf[256];
                std::snprintf(buf, sizeof(buf), "%d", minimumValue);                       // _itoa(v, buf, 10)
                errorString = std::string("Field: \"") + m_externalName + std::string("\" must be >= ") + buf + std::string(".");
            }
            else
            {
                const Field *otherField = m_parentForm->getField(validationField);
                displayField = otherField ? otherField->m_externalName : validationField;
                errorString = std::string("Field: \"") + m_externalName + std::string("\" must be >= \"") + displayField + std::string("\".");
            }
            return false;
        }
    }
    if (m_maximumValueSet)
    {
        const int maximumValue = getMaximumIntValue(pendingData, validationField);
        if (maximumValue < value)
        {
            if (validationField.empty())
            {
                char buf[256];
                std::snprintf(buf, sizeof(buf), "%d", maximumValue);
                errorString = std::string("Field: \"") + m_externalName + std::string("\" must <= ") + buf + std::string(".");
            }
            else
            {
                const Field *otherField = m_parentForm->getField(validationField);
                displayField = otherField ? otherField->m_externalName : validationField;
                errorString = std::string("Field: \"") + m_externalName + std::string("\" must be <= \"") + displayField + std::string("\".");
            }
            return false;
        }
    }
    return true;
}

bool FormManager::Field::isValidValue(float value, const std::map<std::string, std::string> &pendingData, std::string &errorString) const
{
    if (!isFloatType())
        return false;

    std::string validationField;
    std::string displayField;
    if (m_minimumValueSet)
    {
        const float minimumValue = getMinimumFloatValue(pendingData, validationField);
        if (value < minimumValue)       // passes unless value < min (an unordered compare passes, as in the original's x87 compare)
        {
            if (validationField.empty())
            {
                char buf[1024];
                std::snprintf(buf, sizeof(buf), "%f", static_cast<double>(minimumValue));
                errorString = std::string("Field: \"") + m_externalName + std::string("\" must be >= ") + buf + std::string(".");
            }
            else
            {
                const Field *otherField = m_parentForm->getField(validationField);
                displayField = otherField ? otherField->m_externalName : validationField;
                errorString = std::string("Field: \"") + m_externalName + std::string("\" must be >= \"") + displayField + std::string("\".");
            }
            return false;
        }
    }
    if (m_maximumValueSet)
    {
        const float maximumValue = getMaximumFloatValue(pendingData, validationField);
        if (maximumValue < value)       // passes unless value > max (an unordered compare passes, as in the original's x87 compare)
        {
            if (validationField.empty())
            {
                char buf[1024];
                std::snprintf(buf, sizeof(buf), "%f", static_cast<double>(maximumValue));
                errorString = std::string("Field: \"") + m_externalName + std::string("\" must be <= ") + buf + std::string(".");
            }
            else
            {
                const Field *otherField = m_parentForm->getField(validationField);
                displayField = otherField ? otherField->m_externalName : validationField;
                errorString = std::string("Field: \"") + m_externalName + std::string("\" must be <= \"") + displayField + std::string("\".");
            }
            return false;
        }
    }
    return true;
}

bool FormManager::Field::isValidValue(const std::string &, const std::map<std::string, std::string> &, std::string &) const
{
    return isStringType();
}

// ======================================================================
// Form
// ======================================================================

FormManager::Form::Form()
    : m_name(), m_fields(new std::map<std::string, Field *>), m_orderedFieldList(new std::vector<const Field *>)
{
}

FormManager::Form::~Form()
{
    delete m_orderedFieldList;                                  // does not own the pointers
    m_orderedFieldList = nullptr;
    delete m_fields;                                            // the binary deletes every mapped Field here; m_ownedFields owns them in the reconstruction
    m_fields = nullptr;
}

bool FormManager::Form::isNameOfField(const std::string &fieldName) const
{
    return m_fields->find(fieldName) != m_fields->end();
}

const FormManager::Field *FormManager::Form::getField(const std::string &fieldName) const
{
    std::map<std::string, Field *>::const_iterator i = m_fields->find(fieldName);
    return i == m_fields->end() ? nullptr : i->second;
}

// ======================================================================
// FormManager
// ======================================================================

void FormManager::install()
{
    if (s_installed)
        return;
    s_installed = true;
    s_fatalOnBadFormData = ConfigSharedGame::getFatalOnBadFormData();
    ExitChain::add(removeAtExit, "FormManager::remove");
    ms_forms = new FormMap;
    ms_serverObjectTemplateToForms = new ConstFormMap;
    ms_sharedObjectTemplateToForms = new ConstFormMap;
    ms_automaticallyCreateObjectForServerObjectTemplate = new std::map<std::string, bool>;
    s_tablesLoaded = false;
    loadData();
}

void FormManager::remove()
{
    if (!s_installed)
        return;
    clearData();
    delete ms_forms;
    ms_forms = nullptr;
    delete ms_serverObjectTemplateToForms;
    ms_serverObjectTemplateToForms = nullptr;
    delete ms_sharedObjectTemplateToForms;
    ms_sharedObjectTemplateToForms = nullptr;
    delete ms_automaticallyCreateObjectForServerObjectTemplate;
    ms_automaticallyCreateObjectForServerObjectTemplate = nullptr;
    s_tablesLoaded = false;
    s_installed = false;
}

bool FormManager::isInstalled() { return s_installed; }

void FormManager::reloadData()
{
    if (!s_installed)
        return;
    clearData();
    loadData();
}

void FormManager::clearData()
{
    if (!s_installed)
        return;
    ms_serverObjectTemplateToForms->clear();                    // the maps point at Forms, they do not own them
    ms_sharedObjectTemplateToForms->clear();
    ms_automaticallyCreateObjectForServerObjectTemplate->clear();
    for (FormMap::iterator i = ms_forms->begin(); i != ms_forms->end(); ++i)
        delete i->second;
    ms_forms->clear();
    s_tablesLoaded = false;
}

void FormManager::loadData()
{
    if (!s_installed)
        return;

    if (s_tablesLoaded)
        DataTableManager::reload(cs_fileTableName);

    const DataTable *fileTable = DataTableManager::getTable(cs_fileTableName, true);
    if (fileTable)
    {
        const int numRows = fileTable->getNumRows();
        for (int i = 0; i < numRows; ++i)
        {
            const std::string &formName = fileTable->getStringValue(0, i);
            const std::string &filename = fileTable->getStringValue(1, i);
            const std::string tableName = cs_baseDir + filename;
            if (s_tablesLoaded)
                DataTableManager::reload(tableName);
            const DataTable *table = DataTableManager::getTable(tableName, true);
            if (table)
                loadTable(*table, tableName, formName);
        }
    }

    const DataTable *formMapTable = DataTableManager::getTable(cs_formMapTableName, true);   // not reloaded: only the file list and the form files are
    if (formMapTable)
    {
        const int numRows = formMapTable->getNumRows();
        for (int i = 0; i < numRows; ++i)
        {
            const std::string &serverTemplateName = formMapTable->getStringValue(0, i);
            const std::string &sharedTemplateName = formMapTable->getStringValue(1, i);
            const uint32_t sharedCrc = ObjectTemplateList::lookUp(sharedTemplateName.c_str()).crc;
            if (sharedCrc == 0 && ConfigSharedGame::getFatalOnBadFormData())                    // read live (not the install-time copy)
                continue;       // DEBUG_FATAL is compiled out; the row is skipped

            const std::string &form = formMapTable->getStringValue(2, i);
            const int autoCreateObject = formMapTable->getIntValue(3, i);
            if (autoCreateObject == 0)
                (*ms_automaticallyCreateObjectForServerObjectTemplate)[serverTemplateName] = false;
            else if (autoCreateObject == 1)
                (*ms_automaticallyCreateObjectForServerObjectTemplate)[serverTemplateName] = true;
            else if (ConfigSharedGame::getFatalOnBadFormData())                                 // read live
                (*ms_automaticallyCreateObjectForServerObjectTemplate)[serverTemplateName] = false;

            if (ms_serverObjectTemplateToForms->find(serverTemplateName) != ms_serverObjectTemplateToForms->end())
                continue;
            if (ms_sharedObjectTemplateToForms->find(sharedTemplateName) != ms_sharedObjectTemplateToForms->end())
                continue;

            const Form *foundForm = getFormByName(form);
            if (foundForm)
            {
                (*ms_serverObjectTemplateToForms)[serverTemplateName] = foundForm;
                (*ms_sharedObjectTemplateToForms)[sharedTemplateName] = foundForm;
            }
        }
    }

    if (!s_tablesLoaded)
        s_tablesLoaded = true;
}

void FormManager::loadTable(const DataTable &table, const std::string &, const std::string &formName)
{
    if (!s_installed)
        return;

    Form *form = new Form();
    form->m_name = formName;

    const int numRows = table.getNumRows();
    for (int i = 0; i < numRows; ++i)
    {
        const std::string &entryName = table.getStringValue(0, i);
        const int entryType = table.getIntValue(1, i);
        const std::string &externalName = table.getStringValue(2, i);
        const std::string &defaultValue = table.getStringValue(3, i);
        const std::string &minValue = table.getStringValue(4, i);
        const std::string &maxValue = table.getStringValue(5, i);
        table.getStringValue(6, i);                             // choice list: read and ignored ("TODO parse choices")
        const int mustUseList = table.getIntValue(7, i);
        const std::string &validationFilename = table.getStringValue(8, i);
        const int validationFilenameColumn = table.getIntValue(9, i);
        const std::string &otherValidationRules = table.getStringValue(10, i);
        const std::string &objvarBinding = table.getStringValue(11, i);

        std::unique_ptr<Field> owned(new Field(form));
        Field *field = owned.get();
        field->m_name = entryName;
        field->m_type = static_cast<FieldType>(entryType);
        field->m_defaultValue = defaultValue;
        field->m_externalName = externalName;
        field->m_minimumValue = minValue;
        field->m_maximumValue = maxValue;
        if (!minValue.empty())
            field->m_minimumValueSet = true;
        if (!maxValue.empty())
            field->m_maximumValueSet = true;
        field->m_mustUseList = mustUseList != 0;
        field->m_validationFilename = validationFilename;
        field->m_validationFilenameColumn = validationFilenameColumn;
        if (otherValidationRules == "NOT_EMPTY")
            field->m_otherValidationRules->push_back(NOT_EMPTY);
        field->m_objvarBinding = objvarBinding;

        (*form->m_fields)[entryName] = field;                   // a later row of the same name replaces the earlier map entry (the ordered list keeps both)
        form->m_orderedFieldList->push_back(field);
        form->m_ownedFields.push_back(std::move(owned));
    }

    Form *&slot = (*ms_forms)[formName];
    delete slot;                                                // the binary leaks the previous Form of the same name
    slot = form;
}

const FormManager::Form *FormManager::getFormByName(const std::string &formName)
{
    if (!s_installed)
        return nullptr;
    FormMap::const_iterator i = ms_forms->find(formName);
    return i == ms_forms->end() ? nullptr : i->second;
}

const FormManager::Form *FormManager::getFormForServerObjectTemplate(const std::string &serverTemplateName)
{
    if (!s_installed)
        return nullptr;
    ConstFormMap::const_iterator i = ms_serverObjectTemplateToForms->find(serverTemplateName);
    return i == ms_serverObjectTemplateToForms->end() ? nullptr : i->second;
}

const FormManager::Form *FormManager::getFormForSharedObjectTemplate(const std::string &sharedTemplateName)
{
    if (!s_installed)
        return nullptr;
    ConstFormMap::const_iterator i = ms_sharedObjectTemplateToForms->find(sharedTemplateName);
    return i == ms_sharedObjectTemplateToForms->end() ? nullptr : i->second;
}

bool FormManager::getAutomaticallyCreateObject(const std::string &serverObjectTemplate)                       // no installed check in the binary
{
    if (!ms_automaticallyCreateObjectForServerObjectTemplate)
        return false;           // the binary would dereference its null map pointer here; the reconstruction fails closed
    std::map<std::string, bool>::const_iterator i = ms_automaticallyCreateObjectForServerObjectTemplate->find(serverObjectTemplate);
    return i == ms_automaticallyCreateObjectForServerObjectTemplate->end() ? false : i->second;
}

const std::string &FormManager::getEmptyStringPlaceholder() { return cs_emptyStringPlaceholder; }
const std::string &FormManager::getFormCommandName() { return cs_commandName; }

// "key1 value1,value2,value3 key2 value1 key3 value1,value2" -- a key is followed by a space and its comma separated values; an empty value is written
// as the placeholder.
FormManager::PackedFormData FormManager::packFormData(const UnpackedFormData &unpackedData)
{
    PackedFormData result;
    bool first = true;
    for (UnpackedFormData::const_iterator i = unpackedData.begin(); i != unpackedData.end(); ++i)
    {
        if (first)
            first = false;
        else
            result += cs_space;
        result += Unicode::narrowToWide(i->first) + cs_space;
        bool firstInList = true;
        for (std::vector<std::string>::const_iterator i2 = i->second.begin(); i2 != i->second.end(); ++i2)
        {
            if (firstInList)
                firstInList = false;
            else
                result += cs_comma;
            result += i2->empty() ? Unicode::narrowToWide(getEmptyStringPlaceholder()) : Unicode::narrowToWide(*i2);
        }
    }
    return result;
}

FormManager::UnpackedFormData FormManager::unpackFormData(const PackedFormData &packedData)
{
    UnpackedFormData result;
    Unicode::UnicodeStringVector tokens;
    Unicode::tokenize(packedData, tokens);
    if (tokens.size() % 2 != 0)
        return result;

    std::string key;
    std::string value;
    std::vector<std::string> values;
    for (size_t i = 0; i + 1 < tokens.size(); i += 2)
    {
        key = Unicode::wideToNarrow(tokens[i]);
        value = Unicode::wideToNarrow(tokens[i + 1]);
        if (value == getEmptyStringPlaceholder())
            value.clear();
        values.clear();
        values.push_back(value);                                                        // comma lists are not split ("TODO parse out comma lists here")
        result[key] = values;
    }
    return result;
}

size_t FormManager::getFormCount() { return ms_forms ? ms_forms->size() : 0; }

std::vector<std::string> FormManager::getFormNames()
{
    std::vector<std::string> names;
    if (ms_forms)
        for (FormMap::const_iterator i = ms_forms->begin(); i != ms_forms->end(); ++i)
            names.push_back(i->first);
    return names;
}

std::vector<std::string> FormManager::getServerObjectTemplateNames()
{
    std::vector<std::string> names;
    if (ms_serverObjectTemplateToForms)
        for (ConstFormMap::const_iterator i = ms_serverObjectTemplateToForms->begin(); i != ms_serverObjectTemplateToForms->end(); ++i)
            names.push_back(i->first);
    return names;
}

std::vector<std::string> FormManager::getSharedObjectTemplateNames()
{
    std::vector<std::string> names;
    if (ms_sharedObjectTemplateToForms)
        for (ConstFormMap::const_iterator i = ms_sharedObjectTemplateToForms->begin(); i != ms_sharedObjectTemplateToForms->end(); ++i)
            names.push_back(i->first);
    return names;
}

std::vector<std::pair<std::string, bool> > FormManager::getAutomaticallyCreateObjectEntries()
{
    std::vector<std::pair<std::string, bool> > entries;
    if (ms_automaticallyCreateObjectForServerObjectTemplate)
        for (std::map<std::string, bool>::const_iterator i = ms_automaticallyCreateObjectForServerObjectTemplate->begin(); i != ms_automaticallyCreateObjectForServerObjectTemplate->end(); ++i)
            entries.push_back(*i);
    return entries;
}
