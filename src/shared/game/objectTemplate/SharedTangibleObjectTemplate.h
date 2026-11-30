// SharedTangibleObjectTemplate.h -- generated from the object template specification; hand-written additions live in extra/*.inc.
//
// Original layout:
//   form tag STOT   operator new size 0x408
//   base class: SharedObjectTemplate   highest known template version: 0009
//   parameters (name : kind : original offset):
//     paletteColorCustomizationVariables       List<Struct>   +0x358
//     rangedIntCustomizationVariables          List<Struct>   +0x368
//     constStringCustomizationVariables        List<Struct>   +0x378
//     socketDestinations                       List<Integer>  +0x388
//     structureFootprintFileName               String         +0x398
//     useStructureFootprintOutline             Bool           +0x3b4
//     targetable                               Bool           +0x3c8
//     certificationsRequired                   List<String>   +0x3dc
//     customizationVariableMapping             List<Struct>   +0x3ec
//   Accessors follow the base-template fallback rules: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   ("+", "-", "=" (percent up), "_" (percent down)) are applied relative to the base value.
//   nested struct _ConstStringCustomizationVariable: tag CSCV ctor load create registerMe size 0x54
//   nested struct _CustomizationVariableMapping: tag CVMM ctor load create registerMe size 0x54
//   nested struct _PaletteColorCustomizationVariable: tag PCCV ctor load create registerMe size 0x6c
//   nested struct _RangedIntCustomizationVariable: tag RICV ctor load create registerMe size 0x80
#ifndef SWG_SHARED_GAME_SHAREDTANGIBLEOBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDTANGIBLEOBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include "SharedObjectTemplate.h"
#include <memory>
#include <string>
#include <vector>

class SharedTangibleObjectTemplate : public SharedObjectTemplate
{
public:
    // ---- nested struct template _ConstStringCustomizationVariable
    class _ConstStringCustomizationVariable : public ObjectTemplate
    {
    public:
        static constexpr Tag tag = TAG_STR("CSCV");   // getId()
        static void install();                  // registerMe
        static ObjectTemplate *create(const std::string &filename);
        static const unsigned originalObjectSize = 0x54;   // operator new size in the create function

        explicit _ConstStringCustomizationVariable(const std::string &filename);
        virtual ~_ConstStringCustomizationVariable();
        virtual Tag getId() const;

        // ---- parameters (name -> original member offset in comments below)
        const std::string & getVariableName() const;
        const std::string & getConstValue() const;

    protected:
        virtual void load(Iff &file);

    private:
        _ConstStringCustomizationVariable(const _ConstStringCustomizationVariable &);
        _ConstStringCustomizationVariable &operator=(const _ConstStringCustomizationVariable &);
        const _ConstStringCustomizationVariable *baseTemplate() const { return m_baseData ? dynamic_cast<const _ConstStringCustomizationVariable *>(m_baseData) : 0; }
        StringParam m_variableName;  // orig +0x1c
        StringParam m_constValue;  // orig +0x38
    };

    // ---- nested struct template _CustomizationVariableMapping
    class _CustomizationVariableMapping : public ObjectTemplate
    {
    public:
        static constexpr Tag tag = TAG_STR("CVMM");   // getId()
        static void install();                  // registerMe
        static ObjectTemplate *create(const std::string &filename);
        static const unsigned originalObjectSize = 0x54;   // operator new size in the create function

        explicit _CustomizationVariableMapping(const std::string &filename);
        virtual ~_CustomizationVariableMapping();
        virtual Tag getId() const;

        // ---- parameters (name -> original member offset in comments below)
        const std::string & getSourceVariable() const;
        const std::string & getDependentVariable() const;

    protected:
        virtual void load(Iff &file);

    private:
        _CustomizationVariableMapping(const _CustomizationVariableMapping &);
        _CustomizationVariableMapping &operator=(const _CustomizationVariableMapping &);
        const _CustomizationVariableMapping *baseTemplate() const { return m_baseData ? dynamic_cast<const _CustomizationVariableMapping *>(m_baseData) : 0; }
        StringParam m_sourceVariable;  // orig +0x1c
        StringParam m_dependentVariable;  // orig +0x38
    };

    // ---- nested struct template _PaletteColorCustomizationVariable
    class _PaletteColorCustomizationVariable : public ObjectTemplate
    {
    public:
        static constexpr Tag tag = TAG_STR("PCCV");   // getId()
        static void install();                  // registerMe
        static ObjectTemplate *create(const std::string &filename);
        static const unsigned originalObjectSize = 0x6c;   // operator new size in the create function

        explicit _PaletteColorCustomizationVariable(const std::string &filename);
        virtual ~_PaletteColorCustomizationVariable();
        virtual Tag getId() const;

        // ---- parameters (name -> original member offset in comments below)
        const std::string & getVariableName() const;
        const std::string & getPalettePathName() const;
        int getDefaultPaletteIndex() const;
        int getDefaultPaletteIndexMin() const;
        int getDefaultPaletteIndexMax() const;

    protected:
        virtual void load(Iff &file);

    private:
        _PaletteColorCustomizationVariable(const _PaletteColorCustomizationVariable &);
        _PaletteColorCustomizationVariable &operator=(const _PaletteColorCustomizationVariable &);
        const _PaletteColorCustomizationVariable *baseTemplate() const { return m_baseData ? dynamic_cast<const _PaletteColorCustomizationVariable *>(m_baseData) : 0; }
        StringParam m_variableName;  // orig +0x1c
        StringParam m_palettePathName;  // orig +0x38
        IntegerParam m_defaultPaletteIndex;  // orig +0x54
    };

    // ---- nested struct template _RangedIntCustomizationVariable
    class _RangedIntCustomizationVariable : public ObjectTemplate
    {
    public:
        static constexpr Tag tag = TAG_STR("RICV");   // getId()
        static void install();                  // registerMe
        static ObjectTemplate *create(const std::string &filename);
        static const unsigned originalObjectSize = 0x80;   // operator new size in the create function

        explicit _RangedIntCustomizationVariable(const std::string &filename);
        virtual ~_RangedIntCustomizationVariable();
        virtual Tag getId() const;

        // ---- parameters (name -> original member offset in comments below)
        const std::string & getVariableName() const;
        int getMinValueInclusive() const;
        int getMinValueInclusiveMin() const;
        int getMinValueInclusiveMax() const;
        int getDefaultValue() const;
        int getDefaultValueMin() const;
        int getDefaultValueMax() const;
        int getMaxValueExclusive() const;
        int getMaxValueExclusiveMin() const;
        int getMaxValueExclusiveMax() const;

    protected:
        virtual void load(Iff &file);

    private:
        _RangedIntCustomizationVariable(const _RangedIntCustomizationVariable &);
        _RangedIntCustomizationVariable &operator=(const _RangedIntCustomizationVariable &);
        const _RangedIntCustomizationVariable *baseTemplate() const { return m_baseData ? dynamic_cast<const _RangedIntCustomizationVariable *>(m_baseData) : 0; }
        StringParam m_variableName;  // orig +0x1c
        IntegerParam m_minValueInclusive;  // orig +0x38
        IntegerParam m_defaultValue;  // orig +0x50
        IntegerParam m_maxValueExclusive;  // orig +0x68
    };

    static constexpr Tag tag = TAG_STR("STOT");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x408;   // operator new size in the create function

    explicit SharedTangibleObjectTemplate(const std::string &filename);
    virtual ~SharedTangibleObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)
    const _PaletteColorCustomizationVariable *getPaletteColorCustomizationVariables(int index) const;
    int getPaletteColorCustomizationVariablesCount() const;
    bool isPaletteColorCustomizationVariablesAppend() const { return m_paletteColorCustomizationVariablesAppend; }
    const _RangedIntCustomizationVariable *getRangedIntCustomizationVariables(int index) const;
    int getRangedIntCustomizationVariablesCount() const;
    bool isRangedIntCustomizationVariablesAppend() const { return m_rangedIntCustomizationVariablesAppend; }
    const _ConstStringCustomizationVariable *getConstStringCustomizationVariables(int index) const;
    int getConstStringCustomizationVariablesCount() const;
    bool isConstStringCustomizationVariablesAppend() const { return m_constStringCustomizationVariablesAppend; }
    int getSocketDestinations(int index) const;
    int getSocketDestinationsCount() const;
    bool isSocketDestinationsAppend() const { return m_socketDestinationsAppend; }
    const std::string & getStructureFootprintFileName() const;
    bool getUseStructureFootprintOutline() const;
    bool getTargetable() const;
    const std::string & getCertificationsRequired(int index) const;
    int getCertificationsRequiredCount() const;
    bool isCertificationsRequiredAppend() const { return m_certificationsRequiredAppend; }
    const _CustomizationVariableMapping *getCustomizationVariableMapping(int index) const;
    int getCustomizationVariableMappingCount() const;
    bool isCustomizationVariableMappingAppend() const { return m_customizationVariableMappingAppend; }

    // ---- hand-written part (extra/SharedTangibleObjectTemplate.*.inc)
    // vtable slot 17, inferred name: allocates the 0x10-byte CustomizationDataProperty for the
    // object, attaches it and registers the customization variables of the template's appearance
    // appearanceFilename accessor. UNIMPLEMENTED: needs Object / CustomizationData.
    virtual void createCustomizationData(Object *object) const;

protected:
    virtual void load(Iff &file);
    virtual void postLoad();

private:
    SharedTangibleObjectTemplate(const SharedTangibleObjectTemplate &);
    SharedTangibleObjectTemplate &operator=(const SharedTangibleObjectTemplate &);
    const SharedTangibleObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedTangibleObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
    std::vector<std::unique_ptr<StructParamOT> > m_paletteColorCustomizationVariables;  // orig +0x358
    bool m_paletteColorCustomizationVariablesLoaded;
    bool m_paletteColorCustomizationVariablesAppend;
    std::vector<std::unique_ptr<StructParamOT> > m_rangedIntCustomizationVariables;  // orig +0x368
    bool m_rangedIntCustomizationVariablesLoaded;
    bool m_rangedIntCustomizationVariablesAppend;
    std::vector<std::unique_ptr<StructParamOT> > m_constStringCustomizationVariables;  // orig +0x378
    bool m_constStringCustomizationVariablesLoaded;
    bool m_constStringCustomizationVariablesAppend;
    std::vector<std::unique_ptr<IntegerParam> > m_socketDestinations;  // orig +0x388
    bool m_socketDestinationsLoaded;
    bool m_socketDestinationsAppend;
    StringParam m_structureFootprintFileName;  // orig +0x398
    BoolParam m_useStructureFootprintOutline;  // orig +0x3b4
    BoolParam m_targetable;  // orig +0x3c8
    std::vector<std::unique_ptr<StringParam> > m_certificationsRequired;  // orig +0x3dc
    bool m_certificationsRequiredLoaded;
    bool m_certificationsRequiredAppend;
    std::vector<std::unique_ptr<StructParamOT> > m_customizationVariableMapping;  // orig +0x3ec
    bool m_customizationVariableMappingLoaded;
    bool m_customizationVariableMappingAppend;
};

#endif
