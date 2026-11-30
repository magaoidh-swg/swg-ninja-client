// ManufactureSchematicObject.cpp -- see ManufactureSchematicObject.h.
#include "ManufactureSchematicObject.h"

#include "AppearanceTemplateList.h"
#include "ClientManufactureSchematicSynchronizedUi.h"
#include "ClientObjectExternals.h"
#include "ClientObjectFactory.h"
#include "Controller.h"
#include "CrcString.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "Fatal.h"
#include "ManufactureExternals.h"
#include "MessageQueueCraftFillSlot.h"
#include "ObjectTemplateList.h"
#include "SharedDraftSchematicObjectTemplate.h"
#include "SharedManufactureSchematicObjectTemplate.h"
#include "SharedTangibleObjectTemplate.h"
#include "Transceiver.h"

namespace
{
    // The four notifications (static objects in the original: ChangeSignal, Ingredients, Customization and Ready).
    namespace Transceivers
    {
        MessageDispatch::Transceiver<const ManufactureSchematicObject &, ManufactureSchematicObject::Messages::ChangeSignal> changeSignal;
        MessageDispatch::Transceiver<const ManufactureSchematicObject &, ManufactureSchematicObject::Messages::Ingredients> ingredients;
        MessageDispatch::Transceiver<const ManufactureSchematicObject &, ManufactureSchematicObject::Messages::Customization> customization;
        MessageDispatch::Transceiver<const ManufactureSchematicObject &, ManufactureSchematicObject::Messages::Ready> ready;
    }

    // Game::getPlayer then the player's controller (Object +0x2c); NULL without a player
    Controller *findController()
    {
        Object *const player = ClientObjectExternals::hooks().getPlayer();
        return player ? player->getController() : 0;
    }

    // SharedDraftSchematicObjectTemplate::fetchCraftedSharedObjectTemplate: the template named by craftedSharedTemplate (NULL + a warning if it
    // cannot be fetched)
    const SharedObjectTemplate *fetchCraftedSharedObjectTemplate(const SharedDraftSchematicObjectTemplate &draft)
    {
        const std::string &craftedName = draft.getCraftedSharedTemplate();
        const ObjectTemplate *const t = ObjectTemplateList::fetch(craftedName);
        if (!t)
            Warning("SharedDraftSchematicObjectTemplate [%s] could not load craftedSharedTemplate [%s]", draft.getName() ? draft.getName() : "", craftedName.c_str());
        if (!t)
            return 0;
        const SharedObjectTemplate *const shared = t->asSharedObjectTemplate();
        if (!shared)
            t->releaseReference();   // not a shared object template (the original would use it blindly): give the reference back, do not leak it
        return shared;
    }

    // the appearance file name of the crafted shared object template; ("" when neither exists)
    std::string getCraftedAppearanceFilename(const SharedDraftSchematicObjectTemplate &draft)
    {
        const std::string &own = draft.getAppearanceFilename();
        if (own.empty())
        {
            if (const SharedObjectTemplate *const crafted = fetchCraftedSharedObjectTemplate(draft))
            {
                const std::string name = crafted->getAppearanceFilename();
                crafted->releaseReference();
                return name;
            }
        }
        return own;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// construction

// IntangibleObject constructor, then the members in declaration order of the original, then the vtable and the registrations.
ManufactureSchematicObject::ManufactureSchematicObject(const SharedManufactureSchematicObjectTemplate *newTemplate)
    : IntangibleObject(newTemplate),
      m_creatorName(),
      m_itemsPerContainer(0),
      m_attributes(),
      m_manufactureTime(0.0f),
      m_draftSchematicSharedTemplate(0),
      m_customAppearance(),
      m_appearanceData(),
      m_isCrafting(false),
      m_schematicChangedSignal(0),
      m_customAppearanceSelection(-1)
{
    addSharedVariable(m_attributes);                  // +0x2d8
    addSharedVariable(m_creatorName);                 // +0x2a0
    addSharedVariable(m_itemsPerContainer);           // +0x2c4
    addSharedVariable(m_manufactureTime);             // +0x30c

    addSharedVariable_np(m_appearanceData);           // +0x368
    addSharedVariable_np(m_customAppearance);         // +0x33c
    addSharedVariable_np(m_draftSchematicSharedTemplate);   // +0x320
    addSharedVariable_np(m_isCrafting);               // +0x394
    addSharedVariable_np(m_schematicChangedSignal);   // +0x3a4

    m_schematicChangedSignal.setSourceObject(this);   // +0x3b8
    m_customAppearance.setSourceObject(this);         // +0x364
    m_appearanceData.setSourceObject(this);           // +0x390
    m_draftSchematicSharedTemplate.setSourceObject(this);   // +0x338
}

// the members are destroyed, then IntangibleObject.
ManufactureSchematicObject::~ManufactureSchematicObject() {}

Object *ManufactureSchematicObject::createObject(const SharedObjectTemplate *objectTemplate)
{
    return new ManufactureSchematicObject(dynamic_cast<const SharedManufactureSchematicObjectTemplate *>(objectTemplate));   // 0x3c0 bytes in the original
}

void ManufactureSchematicObject::registerWithObjectFactory()
{
    ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_ManufactureSchematic, &ManufactureSchematicObject::createObject);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// synchronized ui

const ClientManufactureSchematicSynchronizedUi *ManufactureSchematicObject::getSynchronizedUi() const
{
    return static_cast<const ClientManufactureSchematicSynchronizedUi *>(getClientSynchronizedUi());   // +0x164
}

ClientManufactureSchematicSynchronizedUi *ManufactureSchematicObject::getSynchronizedUi()
{
    return static_cast<ClientManufactureSchematicSynchronizedUi *>(getClientSynchronizedUi());
}

// ClientObject::endBaselines; then, when the server says the schematic is in a crafting session, the synchronized ui is created
// (slot 37 -> setSynchronizedUi) and the server is asked for its data with the "synchronizedUiListen" command (crc computed once).
void ManufactureSchematicObject::endBaselines()
{
    IntangibleObject::endBaselines();

    static const uint32_t listen = CrcString::normalizeAndCalculate("synchronizedUiListen");

    if (m_isCrafting.get())
    {
        setSynchronizedUi(createSynchronizedUi());
        ClientObjectExternals::hooks().enqueueCommand(listen, getNetworkId(), Unicode::String());
    }
}

// a new ClientManufactureSchematicSynchronizedUi (0x43c bytes in the original)
ClientSynchronizedUi *ManufactureSchematicObject::createSynchronizedUi()
{
    return new ClientManufactureSchematicSynchronizedUi(*this);
}

// The message is appended to the PLAYER's controller (not this object's), flags 0x83 = send | reliable | to the server.
void ManufactureSchematicObject::transferToSlot(const NetworkId &id, int slot, int option, uint8_t sequence)
{
    if (Controller *const controller = findController())
    {
        MessageQueueCraftFillSlot *const message = new MessageQueueCraftFillSlot(id, slot, option, sequence);
        controller->appendMessage(0x107 /* CM_fillSchematicSlotMessage */, 0.0f, message, 0x83);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// forwarders to the synchronized ui (each tests the pointer at +0x164 first)

int ManufactureSchematicObject::getIngredientCount() const
{
    const ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    return sync ? sync->getIngredientCount() : 0;
}

bool ManufactureSchematicObject::getIngredient(int index, Crafting::IngredientSlot &data) const
{
    const ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    return sync ? sync->getIngredient(index, data) : false;
}

bool ManufactureSchematicObject::getIngredient(const StringId &name, Crafting::IngredientSlot &data) const
{
    const ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    return sync ? sync->getIngredient(name, data) : false;
}

float ManufactureSchematicObject::getExperimentMod() const
{
    const ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    return sync ? sync->getExperimentMod() : 0.0f;
}

int ManufactureSchematicObject::getExperimentAttribCount() const   // the attribute name vector's size (virtual +0x1c of the object at +0x1c8)
{
    const ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    return sync ? sync->getExperimentAttribCount() : 0;
}

bool ManufactureSchematicObject::getExperimentAttribData(int index, StringId &name, float &minValue, float &maxValue, float &resourceMaxValue,
                                                         float &currentValue) const
{
    const ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    return sync ? sync->getExperimentAttribData(index, name, minValue, maxValue, resourceMaxValue, currentValue) : false;
}

// the customization name vector's size
int ManufactureSchematicObject::getCustomizationCount() const
{
    const ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    return sync ? sync->getCustomizationCount() : 0;
}

bool ManufactureSchematicObject::getCustomizationInfo(int n, std::string &name, int &minIndex, int &index, int &maxIndex) const
{
    const ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    return sync ? sync->getCustomizationInfo(n, name, minIndex, index, maxIndex) : false;
}

// the same call with throw-away name / min / max
bool ManufactureSchematicObject::getCustomizationValue(int n, int &index) const
{
    const ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    if (!sync)
        return false;
    std::string name;
    int minIndex = 0;
    int maxIndex = 0;
    return sync->getCustomizationInfo(n, name, minIndex, index, maxIndex);
}

// the size of the synchronized ui's appearance vector (the byte distance of +0x3f8 / +0x3fc divided by the 12 byte string)
int ManufactureSchematicObject::getCustomAppearanceCount() const
{
    const ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    return sync ? static_cast<int>(sync->getAppearances().size()) : 0;
}

// the appearance string n (string assign), false for a negative n, a missing ui or n >= size
bool ManufactureSchematicObject::getCustomAppearanceName(int n, std::string &appearanceName) const
{
    if (n < 0)
        return false;
    const ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    if (!sync)
        return false;
    const std::vector<std::string> &names = sync->getAppearances();
    if (n >= static_cast<int>(names.size()))
        return false;
    appearanceName = names[static_cast<size_t>(n)];
    return true;
}

bool ManufactureSchematicObject::setCustomizationInfo(int n, int value)
{
    if (n < 0)
        return false;
    ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    return sync ? sync->setCustomizationInfo(n, value) : false;
}

// find the variable by name, then set it
bool ManufactureSchematicObject::setCustomizationInfo(const std::string &name, int value)
{
    ClientManufactureSchematicSynchronizedUi *const sync = getSynchronizedUi();
    if (!sync)
        return false;
    const int n = sync->findCustomizationByName(name);
    if (n < 0)
        return false;
    return sync->setCustomizationInfo(n, value);
}

// n must be below the number of offered appearances
bool ManufactureSchematicObject::setCustomizationAppearance(int n)
{
    if (n >= getCustomAppearanceCount())
        return false;
    m_customAppearanceSelection = n;   // +0x3bc
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// notifications from the synchronized ui

void ManufactureSchematicObject::onCustomizationChanged() {}

// the ChangeSignal notification and then the Ingredients one
void ManufactureSchematicObject::onIngredientsChanged()
{
    Transceivers::changeSignal.emitMessage(*this);
    Transceivers::ingredients.emitMessage(*this);
}

// the Ready notification
void ManufactureSchematicObject::onReady()
{
    Transceivers::ready.emitMessage(*this);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// variable callbacks

void ManufactureSchematicObject::Callbacks::ChangeSignal::modified(ManufactureSchematicObject &target, const uint8_t &, const uint8_t &, bool) const
{
    Transceivers::changeSignal.emitMessage(target);
}

// A custom appearance wins over the draft schematic's: nothing happens while one is set, or when the crc did not change.  Otherwise the draft
// schematic template (found by crc through the object template list's crc string table) names the crafted appearance, which replaces the object's
// appearance.  Every failure warns, clears the appearance and still emits the ChangeSignal.
void ManufactureSchematicObject::Callbacks::ChangeDraft::modified(ManufactureSchematicObject &target, const uint32_t &old, const uint32_t &current, bool) const
{
    if (!target.getCustomAppearanceName().empty())
        return;
    if (old == current)
        return;

    const ObjectTemplate *const fetched = ObjectTemplateList::fetch(current);   // lookUp + fetch(CrcString)
    const SharedDraftSchematicObjectTemplate *const draftTemplate = dynamic_cast<const SharedDraftSchematicObjectTemplate *>(fetched);
    if (draftTemplate)
    {
        const std::string appearanceName = getCraftedAppearanceFilename(*draftTemplate);
        Appearance *const appearance = AppearanceTemplateList::createAppearance(appearanceName.c_str());
        draftTemplate->releaseReference();
        if (appearance)
        {
            target.setAppearance(appearance);
            Transceivers::changeSignal.emitMessage(target);
            return;
        }
        Warning("invalid draft schematic appearance for manf schem: %lu", static_cast<unsigned long>(current));
    }
    else
    {
        if (fetched)
            fetched->releaseReference();   // not a draft schematic template: the original would use it blindly, the reference is simply given back here
        Warning("invalid draft schematic for manf schem: %lu", static_cast<unsigned long>(current));
    }

    target.setAppearance(0);
    Transceivers::changeSignal.emitMessage(target);
}

// The custom appearance template (a shared tangible object template) names the new appearance; the object gets a customization data property
// as needed.  After the appearance is replaced the custom colors are re-applied by writing the appearance data string again.
void ManufactureSchematicObject::Callbacks::ChangeAppearance::modified(ManufactureSchematicObject &target, const std::string &old, const std::string &current, bool) const
{
    if (old == current)
        return;

    const ObjectTemplate *const fetched = ObjectTemplateList::fetch(current.c_str());
    const SharedTangibleObjectTemplate *const customTemplate = dynamic_cast<const SharedTangibleObjectTemplate *>(fetched);
    if (customTemplate)
    {
        const std::string appearanceName = customTemplate->getAppearanceFilename();

        // see if the schematic needs a customization data property
        if (!target.getProperty(CustomizationDataProperty::getClassPropertyId()))
            ManufactureExternals::hooks().createCustomizationDataPropertyAsNeeded(target, *customTemplate);   // template vtable +0x44
        customTemplate->releaseReference();

        Appearance *const appearance = AppearanceTemplateList::createAppearance(appearanceName.c_str());
        if (appearance)
        {
            target.setAppearance(appearance);
            Transceivers::changeSignal.emitMessage(target);

            if (!target.m_appearanceData.get().empty())
            {
                // reset the custom colors: clear the variable, then write the saved string back (both go through the callback)
                const std::string tempData(target.m_appearanceData.get());
                target.m_appearanceData.set(std::string());
                target.m_appearanceData.set(tempData);
            }
            return;
        }
        Warning("invalid custom appearance for manf schem: %s", current.c_str());
    }
    else
    {
        if (fetched)
            fetched->releaseReference();   // not a tangible template (see ChangeDraft)
        Warning("invalid custom template for manf schem: %s", current.c_str());
    }

    target.setAppearance(0);
    Transceivers::changeSignal.emitMessage(target);
}

// The appearance data string holds the custom colors: nothing for an unchanged or empty string, or while the object has no customization data
// property yet (the call is repeated when the custom appearance template sets it up); otherwise the string is loaded into the object's CustomizationData.
void ManufactureSchematicObject::Callbacks::ChangeAppearanceData::modified(ManufactureSchematicObject &target, const std::string &old, const std::string &current, bool) const
{
    if (old == current || current.empty())
        return;

    Property *const property = target.getProperty(CustomizationDataProperty::getClassPropertyId());
    if (!property)
        return;

    CustomizationData *const customizationData = static_cast<CustomizationDataProperty *>(property)->getCustomizationData();
    if (customizationData)
    {
        customizationData->loadLocalDataFromString(current);
        customizationData->release();
    }
}
