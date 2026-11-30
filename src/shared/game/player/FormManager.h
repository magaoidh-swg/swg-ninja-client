// FormManager.h -- data driven "form" definitions (datatables/form/filelist.iff, one datatable per form, datatables/form/formmap.iff).
//
#ifndef SWG_SHARED_GAME_PLAYER_FORMMANAGER_H
#define SWG_SHARED_GAME_PLAYER_FORMMANAGER_H

#include "Unicode.h"

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class DataTable;

class FormManager
{
public:
    typedef Unicode::String PackedFormData;
    typedef std::map<std::string, std::vector<std::string> > UnpackedFormData;

    enum FieldType { INT, FLOAT, STRING, INTARRAY, FLOATARRAY, STRINGARRAY };
    enum OtherValidationRules { NOT_EMPTY };
    enum Command { CREATE_OBJECT, EDIT_OBJECT, REQUEST_EDIT_OBJECT };

    class Form;

    class Field
    {
        friend class Form;
        friend class FormManager;
    public:
        explicit Field(const Form *parent);
        ~Field();

        bool isIntType() const;
        bool isFloatType() const;
        bool isStringType() const;
        bool isArrayType() const;
        bool isValidValue(const std::string &value, const std::map<std::string, std::string> &pendingData, std::string &errorString) const;
        bool isValidValue(int value, const std::map<std::string, std::string> &pendingData, std::string &errorString) const;
        bool isValidValue(float value, const std::map<std::string, std::string> &pendingData, std::string &errorString) const;
        int getMinimumIntValue(const std::map<std::string, std::string> &pendingData, std::string &validationField) const;
        int getMaximumIntValue(const std::map<std::string, std::string> &pendingData, std::string &validationField) const;
        float getMinimumFloatValue(const std::map<std::string, std::string> &pendingData, std::string &validationField) const;
        float getMaximumFloatValue(const std::map<std::string, std::string> &pendingData, std::string &validationField) const;

        const std::string &getName() const { return m_name; }
        FieldType getType() const { return m_type; }
        const std::string &getExternalName() const { return m_externalName; }
        const std::vector<OtherValidationRules> &getOtherValidationRules() const { return *m_otherValidationRules; }
        const std::string &getDefaultValue() const { return m_defaultValue; }
        const std::string &getObjvarBinding() const { return m_objvarBinding; }
        const std::string &getMinimumValue() const { return m_minimumValue; }
        const std::string &getMaximumValue() const { return m_maximumValue; }
        bool isMinimumValueSet() const { return m_minimumValueSet; }
        bool isMaximumValueSet() const { return m_maximumValueSet; }
        bool getMustUseList() const { return m_mustUseList; }
        const std::string &getValidationFilename() const { return m_validationFilename; }
        int getValidationFilenameColumn() const { return m_validationFilenameColumn; }
        const std::vector<std::string> &getChoices() const { return *m_choices; }
        const Form *getParentForm() const { return m_parentForm; }

    private:
        Field();
        Field(const Field &);
        Field &operator=(const Field &);

        std::string m_name;                                      // +0x00
        FieldType m_type;                                        // +0x0c
        std::string m_externalName;                              // +0x10
        std::string m_defaultValue;                              // +0x1c
        std::string m_minimumValue;                              // +0x28
        std::string m_maximumValue;                              // +0x34
        bool m_minimumValueSet;                                  // +0x40
        bool m_maximumValueSet;                                  // +0x41
        std::vector<std::string> *m_choices;                     // +0x44
        bool m_mustUseList;                                      // +0x48
        std::string m_validationFilename;                        // +0x4c
        int m_validationFilenameColumn;                          // +0x58
        std::vector<OtherValidationRules> *m_otherValidationRules; // +0x5c
        const Form *m_parentForm;                                // +0x60
        std::string m_objvarBinding;                             // +0x64
    };

    class Form
    {
        friend class FormManager;
    public:
        Form();
        virtual ~Form();

        bool isNameOfField(const std::string &fieldName) const;
        const Field *getField(const std::string &fieldName) const;
        const std::string &getName() const { return m_name; }
        const std::vector<const Field *> &getOrderedFieldList() const { return *m_orderedFieldList; }

    private:
        Form(const Form &);
        Form &operator=(const Form &);

        std::string m_name;                                      // +0x04
        std::map<std::string, Field *> *m_fields;                // +0x10
        std::vector<const Field *> *m_orderedFieldList;          // +0x14
        // Every Field ever created by loadTable. The binary leaks the Field that a later row of the same name replaces in the map; the ordered list still
        // points at it, so the reconstruction keeps it alive here instead of leaking (no observable difference).
        std::vector<std::unique_ptr<Field> > m_ownedFields;
    };

    static void install();
    static void remove();
    static bool isInstalled();
    static void reloadData();                                    // clearData(); loadData();
    static const Form *getFormByName(const std::string &formName);
    static const Form *getFormForServerObjectTemplate(const std::string &serverObjectTemplate);
    static const Form *getFormForSharedObjectTemplate(const std::string &sharedObjectTemplate);
    static bool getAutomaticallyCreateObject(const std::string &serverObjectTemplate);
    static const std::string &getEmptyStringPlaceholder();
    static PackedFormData packFormData(const UnpackedFormData &unpackedData);
    static UnpackedFormData unpackFormData(const PackedFormData &packedData);
    static const std::string &getFormCommandName();

    // test support
    static size_t getFormCount();
    static std::vector<std::string> getFormNames();
    static std::vector<std::string> getServerObjectTemplateNames();
    static std::vector<std::string> getSharedObjectTemplateNames();
    static std::vector<std::pair<std::string, bool> > getAutomaticallyCreateObjectEntries();

private:
    static void clearData();
    static void loadData();
    static void loadTable(const DataTable &table, const std::string &tableName, const std::string &formName);
};

#endif
