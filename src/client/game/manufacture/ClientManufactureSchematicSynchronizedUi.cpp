// ClientManufactureSchematicSynchronizedUi.cpp -- see ClientManufactureSchematicSynchronizedUi.h.
#include "ClientManufactureSchematicSynchronizedUi.h"

#include "ManufactureSchematicObject.h"

namespace
{
    // The original indexes the parallel vectors with the primary vector's index and no bounds check (reads past a shorter vector return heap garbage).
    // A parallel vector the server sent short reads as the default value here instead.
    template <class Vec>
    typename Vec::VectorType::value_type valueAt(const Vec &vector, unsigned int index)
    {
        return index < vector.size() ? vector.get(index) : typename Vec::VectorType::value_type();
    }
}

// The constructor initialises the 21 members in declaration order (the callback variables with 0 / false), then registers them with the
// package in the order of the calls below and finally hands the three callback variables their source object.
ClientManufactureSchematicSynchronizedUi::ClientManufactureSchematicSynchronizedUi(ManufactureSchematicObject &owner)
    : ClientSynchronizedUi(&m_uiPackage),     // 4 owner, +8 the AutoDeltaByteStream
      m_owner(&owner),
      m_uiPackage(),
      m_slotName(), m_slotType(), m_slotIngredient(), m_slotIngredientCount(), m_slotComplexity(), m_slotDraftOption(), m_slotDraftIndex(),
      m_slotIngredientsChanged(0),
      m_attributeName(), m_attributeValue(), m_minAttribute(), m_maxAttribute(), m_resourceMaxAttribute(),
      m_customName(), m_customIndex(), m_customMinIndex(), m_customMaxIndex(),
      m_customChanged(0),
      m_experimentMod(0.0f),
      m_appearance(),
      m_ready(false)
{
    addToUiPackage(m_slotName);
    addToUiPackage(m_slotType);
    addToUiPackage(m_slotIngredient);
    addToUiPackage(m_slotIngredientCount);
    addToUiPackage(m_slotComplexity);
    addToUiPackage(m_slotDraftOption);
    addToUiPackage(m_slotDraftIndex);
    addToUiPackage(m_slotIngredientsChanged);
    addToUiPackage(m_attributeName);
    addToUiPackage(m_attributeValue);
    addToUiPackage(m_minAttribute);
    addToUiPackage(m_maxAttribute);
    addToUiPackage(m_resourceMaxAttribute);
    addToUiPackage(m_customName);
    addToUiPackage(m_customIndex);
    addToUiPackage(m_customMinIndex);
    addToUiPackage(m_customMaxIndex);
    addToUiPackage(m_customChanged);
    addToUiPackage(m_experimentMod);
    addToUiPackage(m_appearance);
    addToUiPackage(m_ready);

    m_ready.setSourceObject(this);
    m_slotIngredientsChanged.setSourceObject(this);
    m_customChanged.setSourceObject(this);
}

// the members are destroyed in reverse order, then the base.  Nothing else happens.
ClientManufactureSchematicSynchronizedUi::~ClientManufactureSchematicSynchronizedUi() {}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the three callbacks -- each tests the owner first, exactly like the original

void ClientManufactureSchematicSynchronizedUi::Callbacks::Ready::modified(ClientManufactureSchematicSynchronizedUi &target, const bool &, const bool &, bool) const
{
    if (ManufactureSchematicObject *const manf = static_cast<ManufactureSchematicObject *>(target.getOwner()))
        manf->onReady();
}

void ClientManufactureSchematicSynchronizedUi::Callbacks::Ingredients::modified(ClientManufactureSchematicSynchronizedUi &target, const uint8_t &, const uint8_t &, bool) const
{
    if (ManufactureSchematicObject *const manf = static_cast<ManufactureSchematicObject *>(target.getOwner()))
        manf->onIngredientsChanged();
}

void ClientManufactureSchematicSynchronizedUi::Callbacks::Customization::modified(ClientManufactureSchematicSynchronizedUi &target, const uint8_t &, const uint8_t &, bool) const
{
    if (ManufactureSchematicObject *const manf = static_cast<ManufactureSchematicObject *>(target.getOwner()))
        manf->onCustomizationChanged();
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// ingredients

// m_slotName.size
int ClientManufactureSchematicSynchronizedUi::getIngredientCount() const
{
    return static_cast<int>(m_slotName.size());
}

// index < 0 or >= size -> false.  Otherwise the slot is read from the parallel arrays: type, name (StringId copy), complexity, draft slot
// option and index; the ingredient list is rebuilt from the slot's NetworkId list and count list, one SimpleIngredient(id, count, NetworkId::cms_invalid,
// 0) per id (wrapped in a shared pointer).  The original reads the count list with the id list's length and without a bounds
// check; counts the server did not send read as 0 here (the same rule as Crafting::IngredientSlot's constructor).
bool ClientManufactureSchematicSynchronizedUi::getIngredient(int index, Crafting::IngredientSlot &data) const
{
    if (index < 0 || index >= static_cast<int>(m_slotName.size()))
        return false;

    const unsigned int i = static_cast<unsigned int>(index);
    const NetworkIdList ingredientIds = valueAt(m_slotIngredient, i);
    const IntList ingredientCounts = valueAt(m_slotIngredientCount, i);

    data.ingredientType = static_cast<Crafting::IngredientType>(valueAt(m_slotType, i));
    data.name = m_slotName.get(i);
    data.complexity = valueAt(m_slotComplexity, i);
    data.draftSlotOption = valueAt(m_slotDraftOption, i);
    data.draftSlotIndex = valueAt(m_slotDraftIndex, i);

    data.ingredients.clear();   // the shared pointer releases
    for (size_t n = 0; n < ingredientIds.size(); ++n)
    {
        const int count = n < ingredientCounts.size() ? ingredientCounts[n] : 0;
        data.ingredients.push_back(Crafting::SimpleIngredientPtr(new Crafting::SimpleIngredient(ingredientIds[n], count, NetworkId::cms_invalid, 0)));
    }
    return true;
}

// the first slot whose name equals `name` (StringId operator==: table and text equal, and the text index too when the text is empty)
bool ClientManufactureSchematicSynchronizedUi::getIngredient(const StringId &name, Crafting::IngredientSlot &data) const
{
    const int index = m_slotName.find(name);
    if (index < 0)
        return false;
    return getIngredient(index, data);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// experimentation

// inline in ManufactureSchematicObject: the size of the attribute name vector
int ClientManufactureSchematicSynchronizedUi::getExperimentAttribCount() const
{
    return static_cast<int>(m_attributeName.size());
}

bool ClientManufactureSchematicSynchronizedUi::getExperimentAttribData(int index, StringId &name, float &minValue, float &maxValue, float &resourceMaxValue,
                                                                       float &currentValue) const
{
    if (index < 0 || index >= static_cast<int>(m_attributeName.size()))
        return false;

    const unsigned int i = static_cast<unsigned int>(index);
    name = m_attributeName.get(i);
    minValue = valueAt(m_minAttribute, i);
    maxValue = valueAt(m_maxAttribute, i);
    resourceMaxValue = valueAt(m_resourceMaxAttribute, i);
    currentValue = valueAt(m_attributeValue, i);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// customization

// the size of the customization name vector
int ClientManufactureSchematicSynchronizedUi::getCustomizationCount() const
{
    return static_cast<int>(m_customName.size());
}

bool ClientManufactureSchematicSynchronizedUi::getCustomizationInfo(int n, std::string &name, int &minIndex, int &currentIndex, int &maxIndex) const
{
    if (n < 0 || n >= static_cast<int>(m_customName.size()))
        return false;

    const unsigned int i = static_cast<unsigned int>(n);
    name = m_customName.get(i);
    currentIndex = valueAt(m_customIndex, i);
    minIndex = valueAt(m_customMinIndex, i);
    maxIndex = valueAt(m_customMaxIndex, i);
    return true;
}

// the value goes to the index vector through its virtual set, which records the delta
bool ClientManufactureSchematicSynchronizedUi::setCustomizationInfo(int n, int value)
{
    if (n < 0 || n >= static_cast<int>(m_customName.size()))
        return false;

    m_customIndex.set(static_cast<unsigned int>(n), value);
    return true;
}

// index of the first customization variable called `name`, -1 when there is none
int ClientManufactureSchematicSynchronizedUi::findCustomizationByName(const std::string &name) const
{
    const int count = static_cast<int>(m_customName.size());
    for (int i = 0; i < count; ++i)
        if (m_customName.get(static_cast<unsigned int>(i)) == name)
            return i;
    return -1;
}
