// DraftSchematicText.cpp -- see DraftSchematicText.h.
#include "DraftSchematicText.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "CraftingData.h"
#include "CuiStringIdsCraft.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "DraftSchematicManager.h"
#include "ExamineText.h"
#include "Fatal.h"
#include "GameObjectTypeNames.h"
#include "GameObjectTypes.h"
#include "ManufactureSchematicObject.h"
#include "ObjectAttributeManager.h"
#include "ObjectTemplateList.h"
#include "ResourceClassObject.h"
#include "ResourceContainerObject.h"
#include "ResourceTypeManager.h"
#include "SharedObjectTemplate.h"
#include "StringId.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"
#include "Universe.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

namespace
{
    typedef Unicode::String WString;

    WString wide(const char *s) { return Unicode::narrowToWide(std::string(s)); }

    // the string statics of the translation unit (initialisers ..)
    const WString &keyColor() { static const WString s = wide("\\#pcontrast1 "); return s; }
    const WString &keyColor2() { static const WString s = wide("\\#pcontrast3 "); return s; }
    const WString &indent() { static const WString s = wide(":   \\>024\\#."); return s; }
    const WString &indentBig() { static const WString s = wide(":   \\>128\\#."); return s; }
    const WString &frontIndentSmall() { static const WString s = wide("\\>012\\#."); return s; }
    const WString &frontIndentBig() { static const WString s = wide("\\>024\\#."); return s; }
    const WString &unindent() { static const WString s = wide("\\>000\n"); return s; }
    const WString &redColor() { static const WString s = wide("\\#ff0000"); return s; }
    const WString &greenColor() { static const WString s = wide("\\#00ff00"); return s; }
    const WString &yellowColor() { static const WString s = wide("\\#ffff00"); return s; }
    const WString &colorSlotName() { static const WString s = wide("\\#ffff88"); return s; }
    const WString &colorWhite() { static const WString s = wide("\\#ffffff"); return s; }
    const WString &colorZero() { static const WString s = wide("\\#."); return s; }
    const WString &slotIndent() { static const WString s = wide("\\>012"); return s; }
    const WString &optionIndent() { static const WString s = wide("\\>024"); return s; }
    const WString &zeroIndent() { static const WString s = wide("\\>000"); return s; }

    const char16_t cms_magicEndingChar = 0x4000;

    // the 11 resource attribute ids and their localised names (stride 0x18: std::string, Unicode::String), built by the first
    struct TypeToAttrib
    {
        std::string id;
        WString localName;
    };
    const int s_numTypes = 11;
    TypeToAttrib s_typeToAttrib[s_numTypes];
    bool s_typesInstalled = false;

    const char *const s_attributeIds[s_numTypes] = { "entangle_resistance", "res_cold_resist", "res_conductivity", "res_decay_resist", "res_flavor", "res_heat_resist",
                                                     "res_malleability", "res_potential_energy", "res_quality", "res_shock_resistance", "res_toughness" };

    void installTypes()
    {
        if (s_typesInstalled)
            return;
        for (int i = 0; i < s_numTypes; ++i)
        {
            s_typeToAttrib[i].id = s_attributeIds[i];
            s_typeToAttrib[i].localName = StringId(ObjectAttributeManager::ms_nameStringTable, s_typeToAttrib[i].id).localize();
        }
        s_typesInstalled = true;
    }

    bool equalNoCase(const WString &a, const WString &b)      // _wcsicmp == 0
    {
        return _wcsicmp(reinterpret_cast<const wchar_t *>(a.c_str()), reinterpret_cast<const wchar_t *>(b.c_str())) == 0;
    }

    // the id of the resource attribute whose localised name is `name` (the last table entry that matches, "" when none)
    std::string mapAttributeName(const WString &name)
    {
        std::string mapped;
        for (int i = 0; i < s_numTypes; ++i)
            if (equalNoCase(s_typeToAttrib[i].localName, name))
                mapped = s_typeToAttrib[i].id;
        return mapped;
    }

    // the loop over the attribute list of the resource: the value of the (last) pair whose id equals `mapped`, -1 when none (atoi of the narrowed text)
    int findAttributeValue(const ObjectAttributeManager::AttributeVector &attribs, const std::string &mapped)
    {
        int value = -1;
        for (const ObjectAttributeManager::AttributePair &pair : attribs)
            if (pair.first == mapped)
                value = std::atoi(Unicode::wideToNarrow(pair.second).c_str());
        return value;
    }

    void append(WString &out, const WString &text) { out.append(text); }
    void appendNarrow(WString &out, const char *text) { out.append(Unicode::narrowToWide(std::string(text))); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
float DraftSchematicText::calculateResourceMatch(const DraftSchematicInfo &info, const NetworkId &resourceType)
{
    if (!info.areWeightsReceived())
        return 0.0f;

    float result = 0.0f;
    float count = 0.0f;
    const DraftSchematicInfo::CachedExpAttribWeightMap &experiments = info.getCachedExpAttribWeights();
    for (DraftSchematicInfo::CachedExpAttribWeightMap::const_iterator it = experiments.begin(); it != experiments.end(); ++it)
    {
        const DraftSchematicInfo::CachedAttribWeightMap &attributes = it->second;
        if (attributes.empty())
            continue;

        ObjectAttributeManager::AttributeVector resourceAttribs;
        ObjectAttributeManager::getAttributes(resourceType, resourceAttribs, false, false);

        for (DraftSchematicInfo::CachedAttribWeightMap::const_iterator cit = attributes.begin(); cit != attributes.end(); ++cit)
        {
            const DraftSchematicInfo::CachedAttribWeights &caw = cit->second;
            if (caw.attribMin == caw.attribMax)
                continue;
            for (DraftSchematicInfo::CachedAttribWeights::LocalWeightMap::const_iterator lit = caw.weights.begin(); lit != caw.weights.end(); ++lit)
            {
                const std::string mapped = mapAttributeName(lit->first);
                if (resourceAttribs.empty())
                    continue;
                const int value = findAttributeValue(resourceAttribs, mapped);
                if (value == -1)
                    continue;
                // fild of the int product / percent (exact), fmul by the FLOAT constants (1e-05f) and (0.01f), fadd of the float
                // accumulator, fstp to float (the products and sums are exact in double, only the store rounds)
                const int percent = lit->second.second;
                const int product = percent * value;
                result = static_cast<float>(static_cast<double>(product) * static_cast<double>(1e-05f) + static_cast<double>(result));
                count = static_cast<float>(static_cast<double>(percent) * static_cast<double>(0.01f) + static_cast<double>(count));
            }
        }
    }
    if (count != 0.0f)
        return static_cast<float>(static_cast<long double>(result) / static_cast<long double>(count));
    return 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
bool DraftSchematicText::formatDraftAttribWeights(const DraftSchematicInfo &info, WString &draftAttribs, const WString &expNameFilter, bool showWeights,
                                                  ResourceContainerObject *considerResource)
{
    installTypes();

    if (!info.areWeightsReceived())
    {
        draftAttribs = CuiStringIdsCraft::draft_attribs_waiting_data().localize();
        return false;
    }

    static const WString s_emptyString;
    const DraftSchematicInfo::CachedExpAttribWeightMap &experiments = info.getCachedExpAttribWeights();
    for (DraftSchematicInfo::CachedExpAttribWeightMap::const_iterator it = experiments.begin(); it != experiments.end(); ++it)
    {
        const WString &expAttribName = it->first;
        const DraftSchematicInfo::CachedAttribWeightMap &attributes = it->second;
        if (attributes.empty())
            continue;
        if (!expNameFilter.empty() && expNameFilter != expAttribName)
            continue;

        draftAttribs.append(keyColor2());
        if (expAttribName.empty() || expAttribName[0] != cms_magicEndingChar)
            draftAttribs.append(expAttribName);
        else
            draftAttribs.append(CuiStringIdsCraft::draft_attrib_misc().localize());
        draftAttribs.append(unindent());

        ObjectAttributeManager::AttributeVector resourceAttribs;
        const WString *resourceName = &s_emptyString;
        if (considerResource)
        {
            ObjectAttributeManager::getAttributes(considerResource->getResourceType(), resourceAttribs, false, false);
            resourceName = &considerResource->getResourceName();
        }

        for (DraftSchematicInfo::CachedAttribWeightMap::const_iterator cit = attributes.begin(); cit != attributes.end(); ++cit)
        {
            const WString &attribName = cit->first;
            const DraftSchematicInfo::CachedAttribWeights &caw = cit->second;
            if (caw.attribMin == caw.attribMax)
                continue;

            draftAttribs.append(frontIndentSmall());
            draftAttribs.append(keyColor());
            draftAttribs.append(attribName);
            draftAttribs.append(unindent());

            if (!showWeights)
                continue;
            for (DraftSchematicInfo::CachedAttribWeights::LocalWeightMap::const_iterator lit = caw.weights.begin(); lit != caw.weights.end(); ++lit)
            {
                const WString &resourceAttribName = lit->first;
                const int percent = lit->second.second;

                char buf[64];
                std::snprintf(buf, sizeof(buf), "%d%%", percent);
                draftAttribs.append(frontIndentBig());
                draftAttribs.append(resourceAttribName);
                draftAttribs.append(indentBig());
                appendNarrow(draftAttribs, buf);
                draftAttribs.append(unindent());

                if (!considerResource)
                    continue;

                const std::string mapped = mapAttributeName(resourceAttribName);
                draftAttribs.append(frontIndentBig());
                draftAttribs.append(*resourceName);
                draftAttribs.append(indentBig());
                if (resourceAttribs.empty())
                {
                    appendNarrow(draftAttribs, "Loading...");
                }
                else
                {
                    const int value = findAttributeValue(resourceAttribs, mapped);
                    if (value == -1)
                    {
                        appendNarrow(draftAttribs, "-- x --% = ----");
                    }
                    else
                    {
                        char text[256];
                        // _snprintf(buf, 0x100, "%d x %d%% = %4.0f", value, percent, (double)(percent * value) * 0.01f) -- fild of the int
                        // product, fmul by the float constant, fstp qword (not value * percent / 100: 5 x 70% prints 3, not 4)
                        const double contribution = static_cast<double>(percent * value) * static_cast<double>(0.01f);
                        std::snprintf(text, sizeof(text), "%d x %d%% = %4.0f", value, percent, contribution);
                        if (value <= 332)
                            draftAttribs.append(redColor());
                        else if (value < 666)
                            draftAttribs.append(yellowColor());
                        else
                            draftAttribs.append(greenColor());
                        appendNarrow(draftAttribs, text);
                    }
                }
                draftAttribs.append(unindent());
            }
        }
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
void DraftSchematicText::formatAttribs(const DraftSchematicInfo &info, WString &attribs, bool minimal, ResourceContainerObject *considerResource)
{
    if (!info.areSlotsReceived())
    {
        attribs = CuiStringIdsCraft::draft_slots_waiting_data().localize();
    }
    else
    {
        WString one, two, three;

        // complexity
        attribs.append(keyColor());
        attribs.append(StringId(ObjectAttributeManager::ms_nameStringTable, "complexity").localize());
        UIUtils::FormatInteger(one, info.getComplexity());
        attribs.append(indent());
        attribs.append(one);
        attribs.append(unindent());

        const float complexity = static_cast<float>(info.getComplexity());
        if (complexity <= 15.0f)
            attribs.append(CuiStringIdsCraft::complexity_level_0().localize());
        else if (complexity <= 20.0f)
            attribs.append(CuiStringIdsCraft::complexity_level_1().localize());
        else
            attribs.append(CuiStringIdsCraft::complexity_level_2().localize());
        attribs.push_back(static_cast<Unicode::unicode_char_t>(10));

        // volume
        attribs.append(keyColor());
        attribs.append(StringId(ObjectAttributeManager::ms_nameStringTable, "manufacture_schematic_volume").localize());
        UIUtils::FormatInteger(one, info.getManufactureSchematicVolume());
        attribs.append(indent());
        attribs.append(one);
        attribs.append(unindent());

        const DraftSchematicInfo::SlotVector &slots = info.getSlots();
        for (DraftSchematicInfo::SlotVector::const_iterator it = slots.begin(); it != slots.end(); ++it)
        {
            createSlotDescription(*it, nullptr, one, two, three);
            attribs.append(one);
            attribs.push_back(static_cast<Unicode::unicode_char_t>(10));
            if (!minimal)
                attribs.append(three);
        }
    }

    if (!minimal)
    {
        attribs.push_back(static_cast<Unicode::unicode_char_t>(10));
        WString draftAttribs;
        formatDraftAttribWeights(info, draftAttribs, WString(), true, considerResource);
        attribs.append(draftAttribs);
    }
}

bool DraftSchematicText::formatDescription(const DraftSchematicInfo &info, WString &header, WString &desc, WString &attribs, bool minimalAttribs,
                                           ResourceContainerObject *considerResource)
{
    const ClientObject *const object = info.getClientObject();          // when it is not created yet
    if (!object)
        return false;
    ExamineText::formatObjectHeaderAndDesc(*object, header, desc);
    header.push_back(static_cast<Unicode::unicode_char_t>(10));
    header.append(GameObjectTypeNames::getLocalizedName(GameObjectTypes::GOT_data));
    formatAttribs(info, attribs, minimalAttribs, considerResource);
    return true;
}

bool DraftSchematicText::formatDescriptionIfNewer(const ClientObject &draftObject, WString &header, WString &desc, WString &attribs, bool minimal, int &frame,
                                                  ResourceContainerObject *considerResource)
{
    const DraftSchematicInfo *const info = DraftSchematicManager::findDraftSchematicForObject(&draftObject);
    if (!info)
        return false;
    if (frame != 0 && info->getLastFrameUpdate() == frame)
        return false;
    frame = info->getLastFrameUpdate();
    header.clear();
    desc.clear();
    attribs.clear();
    info->requestDataIfNeeded();
    return formatDescription(*info, header, desc, attribs, minimal, considerResource);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
bool DraftSchematicText::createOptionDescription(const DraftSlot &slot, const ManufactureSchematicObject *manufactureSchematic, int optionIndex, WString &str,
                                                 bool printName, bool printDescription)
{
    if (optionIndex < 0 || optionIndex >= static_cast<int>(slot.options.size()))
        return false;

    Crafting::IngredientSlot isdata;
    const bool loaded = manufactureSchematic ? manufactureSchematic->getIngredient(slot.name, isdata) : false;

    const DraftSlotOption &option = slot.options[static_cast<size_t>(optionIndex)];

    str.append(slotIndent());
    if (printName)
    {
        str.append(colorWhite());
        str.push_back(static_cast<Unicode::unicode_char_t>('-'));
        str.append(3, static_cast<Unicode::unicode_char_t>(' '));
        str.append(option.name.localize());
        str.append(colorZero());
        str.push_back(static_cast<Unicode::unicode_char_t>(10));
    }
    if (printDescription)
    {
        str.append(4, static_cast<Unicode::unicode_char_t>(' '));
        str.append(DraftSchematicInfo::convertNameStringIdToDescription(option.name).localize());
        str.push_back(static_cast<Unicode::unicode_char_t>(10));
    }

    const StringId *sidRequirement = nullptr;
    const StringId *sidLoaded = nullptr;
    WString strRequirement = option.ingredient;
    switch (option.type)
    {
    case Crafting::IT_item:
        sidRequirement = &CuiStringIdsCraft::draft_slot_option_req_item_prose();
        sidLoaded = &CuiStringIdsCraft::draft_slot_option_loaded_item_prose();
        break;
    case Crafting::IT_template:
    case Crafting::IT_templateGeneric:
    case Crafting::IT_schematic:
    case Crafting::IT_schematicGeneric:
    {
        const ObjectTemplate *const found = ObjectTemplateList::fetch(Unicode::wideToNarrow(strRequirement));
        const SharedObjectTemplate *const shared = dynamic_cast<const SharedObjectTemplate *>(found);
        if (shared)
        {
            const TemplateStringId name = shared->getObjectName();
            strRequirement = StringId(name.table, name.index).localize();
        }
        else if (manufactureSchematic)
        {
            Warning("Received a slot option template ingredient with an invalid template: [%s] for draft schematic [%lu]", Unicode::wideToNarrow(strRequirement).c_str(),
                    static_cast<unsigned long>(manufactureSchematic->getDraftSchematicSharedTemplate()));
        }
        if (found)
            found->releaseReference();
        if (option.amountNeeded < 2)
            sidRequirement = &CuiStringIdsCraft::draft_slot_option_req_item_prose();
        else if (option.type == Crafting::IT_templateGeneric)
            sidRequirement = &CuiStringIdsCraft::draft_slot_option_req_item_generic_prose();
        else
            sidRequirement = &CuiStringIdsCraft::draft_slot_option_req_item_factory_prose();
        sidLoaded = &CuiStringIdsCraft::draft_slot_option_loaded_item_prose();
        break;
    }
    case Crafting::IT_resourceType:
    {
        const NetworkId typeId = ResourceTypeManager::findTypeByName(strRequirement);
        if (typeId != NetworkId::cms_invalid)
            ResourceTypeManager::createTypeDisplayLabel(typeId, strRequirement);
        sidRequirement = &CuiStringIdsCraft::draft_slot_option_req_resclass_prose();
        sidLoaded = &CuiStringIdsCraft::draft_slot_option_loaded_resclass_prose();
        break;
    }
    case Crafting::IT_resourceClass:
    {
        sidRequirement = &CuiStringIdsCraft::draft_slot_option_req_resclass_prose();
        sidLoaded = &CuiStringIdsCraft::draft_slot_option_loaded_resclass_prose();
        const ResourceClassObject *const resourceClass = Universe::getInstance().getResourceClassByName(Unicode::wideToNarrow(strRequirement));
        if (resourceClass)
            strRequirement = Unicode::narrowToWide(resourceClass->getFriendlyName());
        break;
    }
    default:
        break;
    }

    CuiStringVariablesData cvd;
    bool needsReset = true;
    if (sidRequirement)
    {
        str.append(optionIndent());
        cvd.sourceName = strRequirement;
        cvd.digit_i = option.amountNeeded;
        WString tmp;
        CuiStringVariablesManager::process(*sidRequirement, cvd, tmp);
        str.append(tmp);
        str.append(zeroIndent());
        str.push_back(static_cast<Unicode::unicode_char_t>(10));
        needsReset = false;
    }

    if (sidLoaded && loaded && isdata.draftSlotOption == optionIndex && !isdata.ingredients.empty())
    {
        needsReset = true;
        str.append(optionIndent());

        const CachedNetworkId ingredientId(isdata.ingredients.front()->ingredient);
        int ingredientCount = 0;
        for (Crafting::Ingredients::const_iterator it = isdata.ingredients.begin(); it != isdata.ingredients.end(); ++it)
            ingredientCount += (*it)->count;

        WString ingredientName;
        Object *const found = ingredientId.getObject();
        ClientObject *const clientObject = found ? found->asClientObject() : nullptr;
        if (clientObject)
        {
            ingredientName = clientObject->getLocalizedName();
        }
        else if (isdata.ingredientType == Crafting::IT_resourceClass || isdata.ingredientType == Crafting::IT_resourceType)
        {
            if (!ResourceTypeManager::createTypeDisplayLabel(ingredientId, ingredientName))
            {
                Warning("Failed to find ingredient name for [%s]", ingredientId.getValueString().c_str());
                ingredientName = wide("Unknown Resource Type");
            }
        }
        else
        {
            ingredientName = wide("Unknown Object");
        }

        cvd.sourceName = ingredientName;
        cvd.digit_i = ingredientCount;
        WString tmp;
        CuiStringVariablesManager::process(*sidLoaded, cvd, tmp);
        str.append(tmp);

        if (isdata.ingredientType == Crafting::IT_resourceClass || isdata.ingredientType == Crafting::IT_resourceType)
        {
            tmp.clear();
            if (ObjectAttributeManager::formatAttributes(ingredientId, tmp, false))
            {
                str.push_back(static_cast<Unicode::unicode_char_t>(10));
                str.append(tmp);
            }
        }
    }

    if (needsReset)
    {
        str.append(zeroIndent());
        str.push_back(static_cast<Unicode::unicode_char_t>(10));
    }
    return true;
}

void DraftSchematicText::createSlotDescription(const DraftSlot &slot, const ManufactureSchematicObject *manufactureSchematic, WString &slotName, WString &slotDesc,
                                               WString &optionDesc)
{
    // slot name
    slotName = colorSlotName();
    slotName.append(slot.name.localize());
    if (slot.optional)
        appendNarrow(slotName, " (optional)");
    slotName.append(colorZero());

    // slot description: the _n table becomes the _d table; a missing string leaves the description empty
    const StringId slotStringId = DraftSchematicInfo::convertNameStringIdToDescription(slot.name);
    if (!slotStringId.localize(slotDesc) && !slotDesc.empty())
        slotDesc.clear();

    // slot options
    WString str;
    if (slot.options.empty())
    {
        str.append(slotIndent());
        str.append(redColor());
        str.append(CuiStringIdsCraft::draft_slot_no_options().localize());
        str.append(colorZero());
        str.append(unindent());
    }
    else
    {
        const bool printName = slot.options.size() != 1;
        for (size_t i = 0; i < slot.options.size(); ++i)
            createOptionDescription(slot, manufactureSchematic, static_cast<int>(i), str, printName, false);
    }
    optionDesc = str;
}

void DraftSchematicText::resetAttributeTableForTest()
{
    s_typesInstalled = false;
    for (int i = 0; i < s_numTypes; ++i)
    {
        s_typeToAttrib[i].id.clear();
        s_typeToAttrib[i].localName.clear();
    }
}

bool DraftSchematicText::isAttributeTableBuiltForTest() { return s_typesInstalled; }
