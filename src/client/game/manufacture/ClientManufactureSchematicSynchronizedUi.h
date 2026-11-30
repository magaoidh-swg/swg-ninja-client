// ClientManufactureSchematicSynchronizedUi.h -- the synchronized UI package of a manufacture schematic that is used in a crafting session: the
// ingredient slots, the experimentation attributes, the customization variables and the appearance choices the server sends while the player crafts.
//
#ifndef SWG_CLIENT_GAME_MANUFACTURE_CLIENTMANUFACTURESCHEMATICSYNCHRONIZEDUI_H
#define SWG_CLIENT_GAME_MANUFACTURE_CLIENTMANUFACTURESCHEMATICSYNCHRONIZEDUI_H

#include "ClientObject.h"            // ClientSynchronizedUi, ClientObject
#include "CraftingData.h"
#include "NetworkIdArchive.h"
#include "StringIdArchive.h"
#include "AutoDeltaByteStream.h"
#include "AutoDeltaVariableCallback.h"
#include "AutoDeltaVector.h"

#include <cstdint>
#include <string>
#include <vector>

class ManufactureSchematicObject;

class ClientManufactureSchematicSynchronizedUi : public ClientSynchronizedUi
{
public:
    struct Messages
    {
        struct Ready;
        struct Ingredients;
        struct Customization;
    };

    // The element types of the two nested vectors.  They are classes of their own (not plain std::vector) so that the Archive::put / Archive::get found by
    // argument dependent lookup are the original's element forms: u32 element count followed by the elements (count, then one
    // 8 byte NetworkId each; the vector<int> instantiation likewise 4 byte ints).
    struct NetworkIdList : public std::vector<NetworkId>
    {
        friend void put(Archive::ByteStream &target, const NetworkIdList &source)
        {
            Archive::put(target, static_cast<uint32_t>(source.size()));
            for (size_t i = 0; i < source.size(); ++i)
                Archive::put(target, source[i]);
        }
        friend void get(Archive::ReadIterator &source, NetworkIdList &target)
        {
            uint32_t count = 0;
            Archive::get(source, count);
            if (static_cast<uint64_t>(count) * 8 > source.getSize())
                throw Archive::ReadException("Archive::get(NetworkIdList) - count exceeds stream");
            target.clear();
            target.reserve(count);
            for (uint32_t i = 0; i < count; ++i)
            {
                NetworkId id;
                Archive::get(source, id);
                target.push_back(id);
            }
        }
    };

    struct IntList : public std::vector<int>
    {
        friend void put(Archive::ByteStream &target, const IntList &source)
        {
            Archive::put(target, static_cast<uint32_t>(source.size()));
            for (size_t i = 0; i < source.size(); ++i)
                Archive::put(target, source[i]);
        }
        friend void get(Archive::ReadIterator &source, IntList &target)
        {
            uint32_t count = 0;
            Archive::get(source, count);
            if (static_cast<uint64_t>(count) * 4 > source.getSize())
                throw Archive::ReadException("Archive::get(IntList) - count exceeds stream");
            target.clear();
            target.reserve(count);
            for (uint32_t i = 0; i < count; ++i)
            {
                int value = 0;
                Archive::get(source, value);
                target.push_back(value);
            }
        }
    };

    explicit ClientManufactureSchematicSynchronizedUi(ManufactureSchematicObject &owner);
    virtual ~ClientManufactureSchematicSynchronizedUi();

    ClientObject *getOwner() { return m_owner; }                                             // +4
    const ClientObject *getOwner() const { return m_owner; }

    int getIngredientCount() const;
    bool getIngredient(int index, Crafting::IngredientSlot &data) const;
    bool getIngredient(const StringId &name, Crafting::IngredientSlot &data) const;

    float getExperimentMod() const { return m_experimentMod.get(); }                         // +0x3e4

    int getExperimentAttribCount() const;                                                    // inlined in the original (the size of +0x1c8)
    bool getExperimentAttribData(int index, StringId &name, float &minValue, float &maxValue, float &resourceMaxValue, float &currentValue) const;

    const std::vector<std::string> &getAppearances() const { return m_appearance.get(); }   // +0x3f8

    int getCustomizationCount() const;
    bool getCustomizationInfo(int n, std::string &name, int &minIndex, int &currentIndex, int &maxIndex) const;
    bool setCustomizationInfo(int n, int value);
    int findCustomizationByName(const std::string &name) const;

    // test access to the package (tests unpack baselines / deltas through ClientSynchronizedUi::applyBaselines / applyDeltas and inspect
    // the registration order)
    Archive::AutoDeltaByteStream &getUiPackageForTesting() { return m_uiPackage; }
    const Archive::AutoDeltaByteStream &getUiPackageForTesting() const { return m_uiPackage; }
    bool isReadyForTesting() const { return m_ready.get(); }

private:
    ClientManufactureSchematicSynchronizedUi(const ClientManufactureSchematicSynchronizedUi &);
    ClientManufactureSchematicSynchronizedUi &operator=(const ClientManufactureSchematicSynchronizedUi &);

    struct Callbacks
    {
        // the owner's onReady
        struct Ready
        {
            void modified(ClientManufactureSchematicSynchronizedUi &target, const bool &old, const bool &value, bool isLocal) const;
        };
        // the owner's onIngredientsChanged
        struct Ingredients
        {
            void modified(ClientManufactureSchematicSynchronizedUi &target, const uint8_t &old, const uint8_t &value, bool isLocal) const;
        };
        // the owner's onCustomizationChanged
        struct Customization
        {
            void modified(ClientManufactureSchematicSynchronizedUi &target, const uint8_t &old, const uint8_t &value, bool isLocal) const;
        };
    };

    typedef std::vector<int> IntVector;

    void addToUiPackage(Archive::AutoDeltaVariableBase &source) { m_uiPackage.addVariable(source); }

    ClientObject *m_owner;                         // +4
    Archive::AutoDeltaByteStream m_uiPackage;      // +8 (declared first: the variables register themselves with it and are destroyed before it)

    // parallel arrays of the ingredient slots
    Archive::AutoDeltaVector<StringId> m_slotName;                                            // +0x028
    Archive::AutoDeltaVector<int> m_slotType;                                                 // +0x060   Crafting::IngredientType
    Archive::AutoDeltaVector<NetworkIdList, ClientManufactureSchematicSynchronizedUi> m_slotIngredient;   // +0x098
    Archive::AutoDeltaVector<IntList> m_slotIngredientCount;                                  // +0x0d0
    Archive::AutoDeltaVector<float> m_slotComplexity;                                         // +0x108
    Archive::AutoDeltaVector<int> m_slotDraftOption;                                          // +0x140
    Archive::AutoDeltaVector<int> m_slotDraftIndex;                                           // +0x178
    Archive::AutoDeltaVariableCallback<uint8_t, Callbacks::Ingredients, ClientManufactureSchematicSynchronizedUi> m_slotIngredientsChanged;   // +0x1b0

    // parallel arrays of the experimentation attributes
    Archive::AutoDeltaVector<StringId> m_attributeName;                                       // +0x1c8
    Archive::AutoDeltaVector<float> m_attributeValue;                                         // +0x200
    Archive::AutoDeltaVector<float> m_minAttribute;                                           // +0x238
    Archive::AutoDeltaVector<float> m_maxAttribute;                                           // +0x270
    Archive::AutoDeltaVector<float> m_resourceMaxAttribute;                                   // +0x2a8

    // parallel arrays of the customization variables
    Archive::AutoDeltaVector<std::string> m_customName;                                       // +0x2e0
    Archive::AutoDeltaVector<int> m_customIndex;                                              // +0x318
    Archive::AutoDeltaVector<int> m_customMinIndex;                                           // +0x350
    Archive::AutoDeltaVector<int> m_customMaxIndex;                                           // +0x388
    Archive::AutoDeltaVariableCallback<uint8_t, Callbacks::Customization, ClientManufactureSchematicSynchronizedUi> m_customChanged;   // +0x3c0

    Archive::AutoDeltaVariable<float> m_experimentMod;                                        // +0x3d8
    Archive::AutoDeltaVector<std::string> m_appearance;                                       // +0x3ec
    Archive::AutoDeltaVariableCallback<bool, Callbacks::Ready, ClientManufactureSchematicSynchronizedUi> m_ready;   // +0x424
};

#endif
