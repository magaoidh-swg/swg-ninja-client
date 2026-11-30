// CraftingData.h -- sharedGame crafting data types (Crafting::SimpleIngredient, Crafting::IngredientSlot) and name helpers.
//
#ifndef SWG_SHARED_GAME_RESOURCE_CRAFTINGDATA_H
#define SWG_SHARED_GAME_RESOURCE_CRAFTINGDATA_H

#include "NetworkId.h"
#include "StringId.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Crafting
{
    // attributes associated with resources (order verified: names table, 12 entries)
    enum ResourceAttributes
    {
        RA_bulk, RA_coldResistance, RA_conductivity, RA_decayResistance, RA_heatResistance, RA_flavor, RA_malleability,
        RA_potentialEnergy, RA_quality, RA_shockResistance, RA_toughness, RA_volume,
        RA_numResourceAttributes
    };

    const std::string &getResourceAttributeName(int attr);                   // "" when out of range
    const StringId &getResourceAttributeNameStringId(int attr);              // StringId("obj_attr_n", name), cached per attribute

    enum CraftingStage { CS_none, CS_selectDraftSchematic, CS_assembly, CS_experiment, CS_customize, CS_finish };

    // the order is that of the original's name table (critical_success .. critical_failure), -1 = internal_failure
    enum CraftingResult
    {
        CR_internalFailure = -1,
        CR_criticalSuccess = 0,
        CR_greatSuccess,
        CR_goodSuccess,
        CR_moderateSuccess,
        CR_success,
        CR_failure,
        CR_moderateFailure,
        CR_bigFailure,
        CR_criticalFailure,
        CR_numResults
    };

    // Writes the name of `result` into `name`.  The original indexes its static name table without a range check (an out-of-range value
    // reads adjacent statics); this reconstruction writes an empty string for values outside -1..8.
    void getCraftingResultName(CraftingResult result, std::string &name);

    // bit i of `types` selects name i of a fixed 32 entry table (bit 0 weapon, 1 armor, 2 food, 3 clothing, 4 vehicle, 5 droid, 6 chemical,
    // 7 plant_breeding, 8 animal_breeding, 9 furniture, 10 installation, 11 lightsaber, 12 generic_item, 13 genetics, 14 mandalorian_tailor,
    // 15 mandalorian_armorsmith, 16 mandalorian_droid_engineer, 17 space, 18 reverse_engineering, 19 misc, 20..30 "", 31 mission).  Names of set
    // bits are appended to `names` in bit order (empty names too).
    void getCraftingTypeNames(uint32_t types, std::vector<std::string> &names);

    enum CraftingType
    {
        CT_weapon = 0x00000001, CT_armor = 0x00000002, CT_food = 0x00000004, CT_clothing = 0x00000008, CT_vehicle = 0x00000010,
        CT_droid = 0x00000020, CT_chemical = 0x00000040, CT_plantBreeding = 0x00000080, CT_animalBreeding = 0x00000100,
        CT_furniture = 0x00000200, CT_installation = 0x00000400, CT_lightsaber = 0x00000800, CT_genericItem = 0x00001000,
        CT_genetics = 0x00002000, CT_mission = 0x80000000u
    };

    // IT_invalid (-1) is verified: IngredientSlot stores 0xffffffff.
    enum IngredientType
    {
        IT_invalid = -1, IT_none = 0, IT_item, IT_template, IT_resourceType, IT_resourceClass, IT_templateGeneric, IT_schematic,
        IT_schematicGeneric
    };

    class SimpleIngredient
    {
    public:
        NetworkId ingredient;       // +0x08: resource type id for resources, manufacture schematic id for components
        int       count;            // +0x10
        NetworkId source;           // +0x18: who gets experience for this ingredient
        int       xpType;           // +0x20

        SimpleIngredient() : ingredient(), count(0), source(), xpType(0) {}
        SimpleIngredient(const NetworkId &ingredient, int count, const NetworkId &source, int xpType);
        virtual ~SimpleIngredient() {}
    };

    typedef std::shared_ptr<SimpleIngredient> SimpleIngredientPtr;
    typedef std::vector<SimpleIngredientPtr> Ingredients;

    struct IngredientSlot
    {
        IngredientType ingredientType;      // +0x00
        StringId       name;                // +0x04
        Ingredients    ingredients;         // +0x20
        float          complexity;          // +0x2c
        int            draftSlotOption;     // +0x30
        int            draftSlotIndex;      // +0x34

        IngredientSlot();
        // Builds one SimpleIngredient(slotIngredients[i], slotIngredientsCount[i], NetworkId::cms_invalid, 0) per element of
        // slotIngredients (the original reads slotIngredientsCount without a bounds check; counts missing at the end read as 0 here).
        IngredientSlot(IngredientType ingredientType, const StringId &name, const std::vector<NetworkId> &slotIngredients,
                       const std::vector<int> &slotIngredientsCount, float complexity, int draftSlotOption, int draftSlotIndex);
    };
}

bool operator==(const Crafting::SimpleIngredient &x, const Crafting::SimpleIngredient &y);
bool operator==(const Crafting::IngredientSlot &x, const Crafting::IngredientSlot &y);

#endif
