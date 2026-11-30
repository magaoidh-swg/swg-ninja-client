// SharedDraftSchematicObjectTemplate.h -- generated from the object template specification; hand-written additions live in extra/*.inc.
//
// Original layout:
//   form tag SDSC   operator new size 0x3a4
//   base class: SharedIntangibleObjectTemplate   highest known template version: 0003
//   parameters (name : kind : original offset):
//     slots                                    List<Struct>   +0x360
//     attributes                               List<Struct>   +0x370
//     craftedSharedTemplate                    String         +0x380
//   Accessors follow the base-template fallback rules: a parameter that was not loaded is taken from the base template; Integer/Float deltas
//   ("+", "-", "=" (percent up), "_" (percent down)) are applied relative to the base value.
//   nested struct _IngredientSlot: tag SISS ctor load create registerMe size 0x80
//   nested struct _SchematicAttribute: tag DSSA ctor load create registerMe size 0xc4
#ifndef SWG_SHARED_GAME_SHAREDDRAFTSCHEMATICOBJECTTEMPLATE_H
#define SWG_SHARED_GAME_SHAREDDRAFTSCHEMATICOBJECTTEMPLATE_H

#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "StructParam.h"
#include "TemplateAccessors.h"
#include "TemplateParameter.h"
#include "SharedIntangibleObjectTemplate.h"
#include <memory>
#include <string>
#include <vector>

class SharedDraftSchematicObjectTemplate : public SharedIntangibleObjectTemplate
{
public:
    // ---- nested struct template _IngredientSlot
    class _IngredientSlot : public ObjectTemplate
    {
    public:
        static constexpr Tag tag = TAG_STR("SISS");   // getId()
        static void install();                  // registerMe
        static ObjectTemplate *create(const std::string &filename);
        static const unsigned originalObjectSize = 0x80;   // operator new size in the create function

        explicit _IngredientSlot(const std::string &filename);
        virtual ~_IngredientSlot();
        virtual Tag getId() const;

        // ---- parameters (name -> original member offset in comments below)
        TemplateStringId getName() const;
        const std::string & getHardpoint() const;

    protected:
        virtual void load(Iff &file);

    private:
        _IngredientSlot(const _IngredientSlot &);
        _IngredientSlot &operator=(const _IngredientSlot &);
        const _IngredientSlot *baseTemplate() const { return m_baseData ? dynamic_cast<const _IngredientSlot *>(m_baseData) : 0; }
        StringIdParam m_name;  // orig +0x1c
        StringParam m_hardpoint;  // orig +0x64
    };

    // ---- nested struct template _SchematicAttribute
    class _SchematicAttribute : public ObjectTemplate
    {
    public:
        static constexpr Tag tag = TAG_STR("DSSA");   // getId()
        static void install();                  // registerMe
        static ObjectTemplate *create(const std::string &filename);
        static const unsigned originalObjectSize = 0xc4;   // operator new size in the create function

        explicit _SchematicAttribute(const std::string &filename);
        virtual ~_SchematicAttribute();
        virtual Tag getId() const;

        // ---- parameters (name -> original member offset in comments below)
        TemplateStringId getName() const;
        TemplateStringId getExperiment() const;
        int getValue() const;
        int getValueMin() const;
        int getValueMax() const;

    protected:
        virtual void load(Iff &file);

    private:
        _SchematicAttribute(const _SchematicAttribute &);
        _SchematicAttribute &operator=(const _SchematicAttribute &);
        const _SchematicAttribute *baseTemplate() const { return m_baseData ? dynamic_cast<const _SchematicAttribute *>(m_baseData) : 0; }
        StringIdParam m_name;  // orig +0x1c
        StringIdParam m_experiment;  // orig +0x64
        IntegerParam m_value;  // orig +0xac
    };

    static constexpr Tag tag = TAG_STR("SDSC");   // getId()
    static void install();                  // registerMe
    static ObjectTemplate *create(const std::string &filename);
    static const unsigned originalObjectSize = 0x3a4;   // operator new size in the create function

    explicit SharedDraftSchematicObjectTemplate(const std::string &filename);
    virtual ~SharedDraftSchematicObjectTemplate();
    virtual Tag getId() const;
    virtual Tag getTemplateVersion() const;
    virtual Tag getHighestTemplateVersion() const;
    bool isVersionOk() const { return m_versionOk; }

    // ---- parameters (name -> original member offset in comments below)
    const _IngredientSlot *getSlots(int index) const;
    int getSlotsCount() const;
    bool isSlotsAppend() const { return m_slotsAppend; }
    const _SchematicAttribute *getAttributes(int index) const;
    int getAttributesCount() const;
    bool isAttributesAppend() const { return m_attributesAppend; }
    const std::string & getCraftedSharedTemplate() const;

protected:
    virtual void load(Iff &file);

private:
    SharedDraftSchematicObjectTemplate(const SharedDraftSchematicObjectTemplate &);
    SharedDraftSchematicObjectTemplate &operator=(const SharedDraftSchematicObjectTemplate &);
    const SharedDraftSchematicObjectTemplate *baseTemplate() const { return m_baseData ? dynamic_cast<const SharedDraftSchematicObjectTemplate *>(m_baseData) : 0; }

    Tag  m_templateVersion;
    bool m_versionOk;
    std::vector<std::unique_ptr<StructParamOT> > m_slots;  // orig +0x360
    bool m_slotsLoaded;
    bool m_slotsAppend;
    std::vector<std::unique_ptr<StructParamOT> > m_attributes;  // orig +0x370
    bool m_attributesLoaded;
    bool m_attributesAppend;
    StringParam m_craftedSharedTemplate;  // orig +0x380
};

#endif
