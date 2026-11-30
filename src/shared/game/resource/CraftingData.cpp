// CraftingData.cpp -- see CraftingData.h for the layouts.
#include "CraftingData.h"

#include <map>

Crafting::SimpleIngredient::SimpleIngredient(const NetworkId &_ingredient, int _count, const NetworkId &_source, int _xpType)
    : ingredient(_ingredient), count(_count), source(_source), xpType(_xpType)
{
}

Crafting::IngredientSlot::IngredientSlot()
    : ingredientType(IT_invalid), name(), ingredients(), complexity(-1.0f), draftSlotOption(-1), draftSlotIndex(-1)
{
}

Crafting::IngredientSlot::IngredientSlot(IngredientType _ingredientType, const StringId &_name,
                                         const std::vector<NetworkId> &slotIngredients, const std::vector<int> &slotIngredientsCount,
                                         float _complexity, int _draftSlotOption, int _draftSlotIndex)
    : ingredientType(_ingredientType), name(_name), ingredients(), complexity(_complexity), draftSlotOption(_draftSlotOption),
      draftSlotIndex(_draftSlotIndex)
{
    const int count = static_cast<int>(slotIngredients.size());       // (end - begin) >> 3
    for (int i = 0; i < count; ++i)
    {
        const int c = i < static_cast<int>(slotIngredientsCount.size()) ? slotIngredientsCount[static_cast<size_t>(i)] : 0;
        ingredients.push_back(SimpleIngredientPtr(new SimpleIngredient(slotIngredients[static_cast<size_t>(i)], c, NetworkId::cms_invalid, 0)));
    }
}

bool operator==(const Crafting::SimpleIngredient &x, const Crafting::SimpleIngredient &y)
{
    return x.ingredient == y.ingredient && x.count == y.count;
}

bool operator==(const Crafting::IngredientSlot &x, const Crafting::IngredientSlot &y)
{
    if (!(x.name == y.name))
        return false;
    if (x.draftSlotOption != y.draftSlotOption)
        return false;
    if (!(x.complexity == y.complexity))
        return false;

    Crafting::Ingredients::const_iterator xi = x.ingredients.begin();
    Crafting::Ingredients::const_iterator yi = y.ingredients.begin();
    for (; xi != x.ingredients.end(); ++xi, ++yi)
    {
        if (yi == y.ingredients.end())
            return false;
        if (!(**xi == **yi))
            return false;
    }
    return yi == y.ingredients.end();
}

// ---------------------------------------------------------------------------------------------------------------------
namespace
{
    // a static table built by an initialiser in the original; entries 20..30 are empty strings
    const char *const s_craftingTypeNames[32] =
    {
        "weapon", "armor", "food", "clothing", "vehicle", "droid", "chemical", "plant_breeding", "animal_breeding", "furniture",
        "installation", "lightsaber", "generic_item", "genetics", "mandalorian_tailor", "mandalorian_armorsmith",
        "mandalorian_droid_engineer", "space", "reverse_engineering", "misc", "", "", "", "", "", "", "", "", "", "", "", "mission"
    };

    // the 9 result names, and "internal_failure"
    const char *const s_craftingResultNames[Crafting::CR_numResults] =
    {
        "critical_success", "great_success", "good_success", "moderate_success", "success", "failure", "moderate_failure", "big_failure",
        "critical_failure"
    };

    // 12 names, 0xc bytes apart
    const char *const s_resourceAttributeNames[Crafting::RA_numResourceAttributes] =
    {
        "res_bulk", "res_cold_resist", "res_conductivity", "res_decay_resist", "res_heat_resist", "res_flavor", "res_malleability",
        "res_potential_energy", "res_quality", "res_shock_resistance", "res_toughness", "res_volume"
    };
}

void Crafting::getCraftingTypeNames(uint32_t types, std::vector<std::string> &names)
{
    for (int i = 0; i < 32; ++i)
        if ((types & (1u << i)) != 0)
            names.push_back(s_craftingTypeNames[i]);
}

void Crafting::getCraftingResultName(CraftingResult result, std::string &name)
{
    if (result == CR_internalFailure)
        name = "internal_failure";
    else if (result >= 0 && result < CR_numResults)
        name = s_craftingResultNames[result];
    else
        name.clear();     // original: unchecked read of the static table
}

const std::string &Crafting::getResourceAttributeName(int attr)
{
    static const std::string empty;
    static std::string names[RA_numResourceAttributes];
    static bool initialised = false;
    if (attr < 0 || attr > 0xb)
        return empty;
    if (!initialised)
    {
        for (int i = 0; i < RA_numResourceAttributes; ++i)
            names[i] = s_resourceAttributeNames[i];
        initialised = true;
    }
    return names[attr];
}

const StringId &Crafting::getResourceAttributeNameStringId(int attr)
{
    static std::map<int, StringId> cache;
    std::map<int, StringId>::iterator i = cache.find(attr);
    if (i != cache.end())
        return i->second;
    // table "obj_attr_n" (static string), text = getResourceAttributeName(attr)
    return cache.insert(std::make_pair(attr, StringId("obj_attr_n", getResourceAttributeName(attr)))).first->second;
}
