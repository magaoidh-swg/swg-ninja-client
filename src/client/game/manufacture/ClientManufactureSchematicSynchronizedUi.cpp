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
// package in the order of the addToUiPackage calls below and finally hands the three callback variables their source object.
ClientManufactureSchematicSynchronizedUi::ClientManufactureSchematicSynchronizedUi(ManufactureSchematicObject &owner)
    : ClientSynchronizedUi(&m_uiPackage),     // +4 owner, +8 the AutoDeltaByteStream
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
    addToUiPackage(m_slotName);                 // +0x028
    addToUiPackage(m_slotType);                 // +0x060
    addToUiPackage(m_slotIngredient);           // +0x098
    addToUiPackage(m_slotIngredientCount);      // +0x0d0
    addToUiPackage(m_slotComplexity);           // +0x108
    addToUiPackage(m_slotDraftOption);          // +0x140
    addToUiPackage(m_slotDraftIndex);           // +0x178
    addToUiPackage(m_slotIngredientsChanged);   // +0x1b0
    addToUiPackage(m_attributeName);            // +0x1c8
    addToUiPackage(m_attributeValue);           // +0x200
    addToUiPackage(m_minAttribute);             // +0x238
    addToUiPackage(m_maxAttribute);             // +0x270
    addToUiPackage(m_resourceMaxAttribute);     // +0x2a8
    addToUiPackage(m_customName);               // +0x2e0
    addToUiPackage(m_customIndex);              // +0x318
    addToUiPackage(m_customMinIndex);           // +0x350
    addToUiPackage(m_customMaxIndex);           // +0x388
    addToUiPackage(m_customChanged);            // +0x3c0
    addToUiPackage(m_experimentMod);            // +0x3d8
    addToUiPackage(m_appearance);               // +0x3ec
    addToUiPackage(m_ready);                    // +0x424

    m_ready.setSourceObject(this);                    // +0x438
    m_slotIngredientsChanged.setSourceObject(this);   // +0x1c4
    m_customChanged.setSourceObject(this);            // +0x3d4
}

// the members are destroyed in reverse order, then the base.  Nothing else happens.
ClientManufactureSchematicSynchronizedUi::~ClientManufactureSchematicSynchronizedUi() {}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the three callbacks -- each tests the owner first, exactly like the original (`if (*(this + 4) != 0)`)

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

// inline in ManufactureSchematicObject: the size of the attribute name vector (+0x1c8, vtable +0x1c)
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
    minValue = valueAt(m_minAttribute, i);               // +0x244 vector
    maxValue = valueAt(m_maxAttribute, i);               // +0x27c
    resourceMaxValue = valueAt(m_resourceMaxAttribute, i);   // +0x2b4
    currentValue = valueAt(m_attributeValue, i);         // +0x20c
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// customization

// the size of the customization name vector (+0x2e0, vtable +0x1c)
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
    currentIndex = valueAt(m_customIndex, i);    // +0x324
    minIndex = valueAt(m_customMinIndex, i);     // +0x35c
    maxIndex = valueAt(m_customMaxIndex, i);     // +0x394
    return true;
}

// the value goes to the index vector through its virtual set (vtable +0x38), which records the delta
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
