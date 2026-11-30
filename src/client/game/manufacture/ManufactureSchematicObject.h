// ManufactureSchematicObject.h -- the client object of a manufacture schematic (the crafting session's work piece): an intangible object that carries the
// attributes of the item being crafted, the draft schematic it comes from and a custom appearance.  During a crafting session it also owns the
// ClientManufactureSchematicSynchronizedUi with the ingredient / experiment / customization state.
//
#ifndef SWG_CLIENT_GAME_MANUFACTURE_MANUFACTURESCHEMATICOBJECT_H
#define SWG_CLIENT_GAME_MANUFACTURE_MANUFACTURESCHEMATICOBJECT_H

#include "AutoDeltaMap.h"
#include "AutoDeltaVariableCallback.h"
#include "CraftingData.h"
#include "IntangibleObject.h"
#include "StringIdArchive.h"

#include <cstdint>
#include <string>
#include <vector>

class SharedManufactureSchematicObjectTemplate;
class ClientManufactureSchematicSynchronizedUi;

class ManufactureSchematicObject : public IntangibleObject
{
public:
    // MessageDispatch::Transceiver<const ManufactureSchematicObject &, Messages::X> carry the notifications (the transceivers themselves are file statics
    // of the .cpp, like the original's ChangeSignal, Ingredients, Ready (Customization, never emitted)).
    struct Messages
    {
        struct ChangeSignal;
        struct Ingredients;
        struct Customization;
        struct Ready;
    };

    explicit ManufactureSchematicObject(const SharedManufactureSchematicObjectTemplate *newTemplate);
    virtual ~ManufactureSchematicObject();

    virtual void endBaselines();
    virtual ClientSynchronizedUi *createSynchronizedUi();

    // The create function that ClientManufactureSchematicObjectTemplate::createObject reaches through ClientObjectFactory (kind K_ManufactureSchematic,
    // operator new(0x3c0), constructor).
    static Object *createObject(const SharedObjectTemplate *objectTemplate);
    static void registerWithObjectFactory();

    bool isReadyToCraft() const { return getIngredientCount() > 0; }                                     // inline in the callers
    void transferToSlot(const NetworkId &id, int slot, int option, uint8_t sequence);

    int getIngredientCount() const;
    bool getIngredient(int index, Crafting::IngredientSlot &data) const;
    bool getIngredient(const StringId &name, Crafting::IngredientSlot &data) const;

    float getExperimentMod() const;
    int getExperimentAttribCount() const;
    bool getExperimentAttribData(int index, StringId &name, float &minValue, float &maxValue, float &resourceMaxValue, float &currentValue) const;

    int getCustomizationCount() const;
    bool getCustomizationInfo(int n, std::string &name, int &minIndex, int &index, int &maxIndex) const;
    bool getCustomizationValue(int n, int &index) const;
    int getCustomAppearanceCount() const;
    bool getCustomAppearanceName(int n, std::string &appearanceName) const;

    bool setCustomizationInfo(int n, int value);
    bool setCustomizationInfo(const std::string &name, int value);
    bool setCustomizationAppearance(int n);
    int getCustomizationAppearance() const { return m_customAppearanceSelection; }                       // +0x3bc

    void onCustomizationChanged();
    void onIngredientsChanged();
    void onReady();

    uint32_t getDraftSchematicSharedTemplate() const { return m_draftSchematicSharedTemplate.get(); }
    const std::string &getCustomAppearanceName() const { return m_customAppearance.get(); }
    const std::string &getCustomAppearanceData() const { return m_appearanceData.get(); }                // +0x374

    // read access to the baseline-delivered variables (no function of the original reads them in this build; the crafting UI shows them through the
    // object's attribute strings)
    const Unicode::String &getCreatorName() const { return m_creatorName.get(); }
    int getItemsPerContainer() const { return m_itemsPerContainer.get(); }
    float getManufactureTime() const { return m_manufactureTime.get(); }
    const std::map<StringId, float> &getAttributes() const { return m_attributes.getMap(); }
    bool isCrafting() const { return m_isCrafting.get(); }
    uint8_t getSchematicChangedSignal() const { return m_schematicChangedSignal.get(); }

private:
    ManufactureSchematicObject();
    ManufactureSchematicObject(const ManufactureSchematicObject &);
    ManufactureSchematicObject &operator=(const ManufactureSchematicObject &);

    const ClientManufactureSchematicSynchronizedUi *getSynchronizedUi() const;   // the object's ClientSynchronizedUi (+0x164) as this class' kind
    ClientManufactureSchematicSynchronizedUi *getSynchronizedUi();

    // AutoDeltaVariableCallback callbacks.  The original instantiates them as ManufactureSchematicObject::Callbacks::DefaultCallback<uint8> (ChangeSignal),
    // DefaultCallback<uint32> (ChangeDraft), AppearanceCallback<string> and AppearanceDataCallback<string>.
    struct Callbacks
    {
        struct ChangeSignal
        {
            void modified(ManufactureSchematicObject &target, const uint8_t &old, const uint8_t &current, bool isLocal) const;
        };
        struct ChangeDraft
        {
            void modified(ManufactureSchematicObject &target, const uint32_t &old, const uint32_t &current, bool isLocal) const;
        };
        struct ChangeAppearance
        {
            void modified(ManufactureSchematicObject &target, const std::string &old, const std::string &current, bool isLocal) const;
        };
        struct ChangeAppearanceData
        {
            void modified(ManufactureSchematicObject &target, const std::string &old, const std::string &current, bool isLocal) const;
        };
    };

    // persisted variables (shared package 3)
    Archive::AutoDeltaVariable<Unicode::String> m_creatorName;                                                       // +0x2a0
    Archive::AutoDeltaVariable<int> m_itemsPerContainer;                                                             // +0x2c4
    Archive::AutoDeltaMap<StringId, float> m_attributes;                                                             // +0x2d8
    Archive::AutoDeltaVariable<float> m_manufactureTime;                                                             // +0x30c

    // not persisted variables (shared package 6)
    Archive::AutoDeltaVariableCallback<uint32_t, Callbacks::ChangeDraft, ManufactureSchematicObject> m_draftSchematicSharedTemplate;             // +0x320
    Archive::AutoDeltaVariableCallback<std::string, Callbacks::ChangeAppearance, ManufactureSchematicObject> m_customAppearance;                 // +0x33c
    Archive::AutoDeltaVariableCallback<std::string, Callbacks::ChangeAppearanceData, ManufactureSchematicObject> m_appearanceData;               // +0x368
    Archive::AutoDeltaVariable<bool> m_isCrafting;                                                                   // +0x394
    Archive::AutoDeltaVariableCallback<uint8_t, Callbacks::ChangeSignal, ManufactureSchematicObject> m_schematicChangedSignal;                   // +0x3a4

    int m_customAppearanceSelection;                                                                                 // +0x3bc
};

#endif
