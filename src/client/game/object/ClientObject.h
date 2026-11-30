// ClientObject.h -- the client side game object: the base of tangible, static, intangible, creature ... objects.  Adds the six AutoDelta packages
// (baselines / deltas from the server), the shared variables (complexity, name string id, object name, volume), the client only bookkeeping
// (transfer in progress, container change, localized name) and the hooks into the containers to Object.
//
#ifndef SWG_CLIENT_GAME_OBJECT_CLIENTOBJECT_H
#define SWG_CLIENT_GAME_OBJECT_CLIENTOBJECT_H

// the Archive::put / get overloads must be visible before AutoDeltaByteStream.h is parsed (the templates bind them with a using-declaration)
#include "Archive.h"
#include "ClientValueArchive.h"
#include "Unicode.h"

#include "AutoDeltaByteStream.h"
#include "AutoDeltaVariableCallback.h"
#include "Object.h"
#include "StringId.h"
#include "Transceiver.h"
#include "Unicode.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class ArrangementDescriptor;
class ClientDataFile;
class ClientSynchronizedUi;
class CreatureObject;
class ObjectNotification;
class SharedObjectTemplate;
class ShipObject;
class StaticObject;
class TangibleObject;
class TerrainLayerBase;

// A synchronized ui package holder (the UI half of the object, e.g. a crafting station): +8 is its AutoDeltaByteStream.
//   applyBaselines: package->unpack(source) (stream vtable +0xc), then virtual slot 1 (+4); applyDeltas: package->unpackDeltas
//   (+0x18); clearDeltas: package->clearDeltas (+0x1c).
class ClientSynchronizedUi
{
public:
    virtual ~ClientSynchronizedUi() {}   // the base body the derived UIs' destructors end with; it destroys the AutoDeltaByteStream, which the derived UIs own here
    virtual void endBaselines() {}                                  // slot 1
    void applyBaselines(Archive::ReadIterator &source);
    void applyDeltas(Archive::ReadIterator &source);
protected:
    explicit ClientSynchronizedUi(Archive::AutoDeltaByteStream *package) : m_package(package) {}
private:
    ClientSynchronizedUi(const ClientSynchronizedUi &);
    ClientSynchronizedUi &operator=(const ClientSynchronizedUi &);
    Archive::AutoDeltaByteStream *m_package;
};

class ClientObject : public Object
{
public:
    // The package ids of BaselinesMessage / DeltasMessage (switch on the byte at message + 0x54)
    enum PackageId
    {
        PI_clientServer = 1,
        PI_shared = 3,
        PI_clientServerNp = 4,
        PI_sharedNp = 6,
        PI_ui = 7,
        PI_firstParentClientServer = 8,
        PI_firstParentClientServerNp = 9
    };

    struct Messages
    {
        typedef std::pair<ClientObject *, ClientObject *> ContainerMsg;
        struct AddedToContainer;
        struct RemovedFromContainer;
        struct ComplexityChange;
        struct BankBalance;
        struct CashBalance;
        struct NameChanged
        {
            typedef ClientObject Payload;
        };
    };

    // install / remove
    static void install(bool viewer);
    static bool isViewer();
    static ClientObject *findClientObjectByUniqueId(uint32_t id);
    static const NetworkId getNextFakeNetworkId();
    static bool isFakeNetworkId(const NetworkId &id);

public:
    explicit ClientObject(const SharedObjectTemplate *newTemplate);                  // with the default ClientWorld tangible notification
    ClientObject(const SharedObjectTemplate *newTemplate, const ObjectNotification *notification);
    virtual ~ClientObject();

    virtual ClientObject *asClientObject();
    virtual const ClientObject *asClientObject() const;
    virtual CreatureObject *asCreatureObject();
    virtual const CreatureObject *asCreatureObject() const;
    virtual StaticObject *asStaticObject();
    virtual const StaticObject *asStaticObject() const;
    virtual TangibleObject *asTangibleObject();
    virtual const TangibleObject *asTangibleObject() const;
    virtual ShipObject *asShipObject();
    virtual const ShipObject *asShipObject() const;

    virtual float alter(float time);
    virtual void containedByModified(const NetworkId &oldValue, const NetworkId &newValue, bool local);
    virtual void arrangementModified(int oldValue, int newValue, bool local);
    virtual void setParentCell(CellProperty *cellProperty);
    virtual bool isInitialized() const;
    virtual void endBaselines();
    virtual void createDefaultController();
    virtual bool isTargettable() const;
    virtual int getVolume() const;
    virtual void addedToContainer(ClientObject &containedObject, int arrangement);
    virtual void removedFromContainer(ClientObject &containedObject);
    virtual ClientSynchronizedUi *createSynchronizedUi();
    virtual void filterLocalizedName(Unicode::String &localizedName) const;

    // ---- baselines / deltas.  `source` is the package payload of the message (the bytes after the u32 length, i.e. starting with the u16 operand count).
    void applyBaselines(uint8_t packageId, const Archive::ByteStream &package);
    void applyDeltas(uint8_t packageId, const Archive::ByteStream &package);
    // the same with the read iterator of the message (build it from the message): the caller can see how much of the package was read
    void applyBaselines(uint8_t packageId, Archive::ReadIterator &source);
    void applyDeltas(uint8_t packageId, Archive::ReadIterator &source);
    // the AutoDelta package of a package id (1, 3, 4, 6, 8, 9), NULL for other ids (test / diagnostics support)
    const Archive::AutoDeltaByteStream *getPackage(uint8_t packageId) const;
    void beginBaselines();
    bool isSettingBaselines() const;
    void updateContainment(const NetworkId &containerId, int slotArrangement);

    // ---- names / description
    bool isLocalizedNameDirtyForTesting() const { return m_localizedNameDirty; }   // test access to +0x184
    const Unicode::String &getLocalizedName() const;                                 // updates the dirty cache
    const Unicode::String getLocalizedFirstName() const;
    const Unicode::String &getObjectName() const;
    const StringId &getObjectNameStringId() const;
    const StringId &getDescriptionStringId() const;
    bool getLocalizedDescription(Unicode::String &out) const;
    void setObjectName(const Unicode::String &newName);
    void setObjectNameStringId(const StringId &id);
    const char *getTemplateName() const;
    unsigned long getAuthServerProcessId() const { return m_authServerProcessId.get(); }

    // ---- containment
    ClientObject *getContainedBy() const;
    void setVolumeClientSideOnly(int newVolume);
    void setTransferInProgress(bool transferInProgress);
    bool getTransferInProgress() const { return m_transferInProgress; }

    // ---- misc state
    float getComplexity() const;
    void setComplexity(float complexity);
    void setClientCached();
    bool isClientCached() const;
    int getBankBalance() const { return m_bankBalance.get(); }
    int getCashBalance() const { return m_cashBalance.get(); }
    uint32_t getUniqueId() const { return m_uniqueId; }
    const ArrangementDescriptor *getArrangementDescriptor() const { return m_arrangementDescriptor; }

    const ClientSynchronizedUi *getClientSynchronizedUi() const { return m_synchronizedUi; }
    ClientSynchronizedUi *getClientSynchronizedUi() { return m_synchronizedUi; }

    int getGameObjectType() const;
    bool isGameObjectTypeOf(int type) const;

    void addAuxilliaryObject(Object *object);
    Object *getAuxilliaryObject(int index);
    const Object *getAuxilliaryObject(int index) const;

    const ClientDataFile *getClientData() const;

    // LayerProperty (terrain modification layer; property id 0x78e8a2d2)
    TerrainLayerBase *getLayer() const;                                              // the layer of the object's LayerProperty, NULL without one
    // the object's LayerProperty gets the layer (the previous one is deleted); an object that had none gets the property AND the
    // ClientObjectTerrainModificationNotification, which keeps the terrain under the object in step with its position and heading
    void setLayer(TerrainLayerBase *layer);

    // addFlyText: UNIMPLEMENTED (needs the fly text appearance + CuiTextManager).

protected:
    // the variable registration helpers: addVariable on one of the six packages
    void addClientServerVariable(Archive::AutoDeltaVariableBase &source);
    void addClientServerVariable_np(Archive::AutoDeltaVariableBase &source);
    void addFirstParentClientServerVariable(Archive::AutoDeltaVariableBase &source);
    void addFirstParentClientServerVariable_np(Archive::AutoDeltaVariableBase &source);
    void addSharedVariable(Archive::AutoDeltaVariableBase &source);
    void addSharedVariable_np(Archive::AutoDeltaVariableBase &source);

    void setSynchronizedUi(ClientSynchronizedUi *sync);
    void setLocalizedNameDirty();
    void updateLocalizedName() const;

private:
    ClientObject(const ClientObject &);
    ClientObject &operator=(const ClientObject &);

    void construct(const SharedObjectTemplate *newTemplate, const ObjectNotification *notification);   // after the member initialisers
    void setBeginBaselines(bool beginBaselines);
    void handleContainerChange();
    void depersistContainedBy(const NetworkId &oldParent, const NetworkId &newParent, bool local);
    void handleContainerChangeWithWorld();

    // AutoDeltaVariable callbacks (name / string id / complexity / cash / bank)
    struct Callbacks
    {
        struct NameChange
        {
            void modified(ClientObject &target, const Unicode::String &oldValue, const Unicode::String &value, bool isLocal) const;
        };
        struct StringIdChange
        {
            void modified(ClientObject &target, const StringId &oldValue, const StringId &value, bool isLocal) const;
        };
        struct ComplexityChange
        {
            void modified(ClientObject &target, const float &oldValue, const float &value, bool isLocal) const;
        };
        struct BankBalance
        {
            void modified(ClientObject &target, const int &oldValue, const int &value, bool isLocal) const;
        };
        struct CashBalance
        {
            void modified(ClientObject &target, const int &oldValue, const int &value, bool isLocal) const;
        };
    };
    friend struct Callbacks::NameChange;
    friend struct Callbacks::StringIdChange;

    struct ContainedByChange   // 0x18 bytes, constructor
    {
        ContainedByChange(const NetworkId &o, const NetworkId &n, bool l) : m_oldParent(o), m_newParent(n), m_isLocal(l) {}
        NetworkId m_oldParent;   // +0
        NetworkId m_newParent;   // +8
        bool m_isLocal;          // +0x10
    };
    struct ArrangementChange   // 0xc bytes, constructor
    {
        ArrangementChange(int o, int n, bool l) : m_oldArrangement(o), m_newArrangement(n), m_isLocal(l) {}
        int m_oldArrangement;    // +0
        int m_newArrangement;    // +4
        bool m_isLocal;          // +8
    };

protected:
    const ArrangementDescriptor *m_arrangementDescriptor;                 // +0xa0
    Archive::AutoDeltaByteStream m_authoritativeClientServerPackage;       // +0xa4
    Archive::AutoDeltaByteStream m_authoritativeClientServerPackage_np;    // +0xc4
    Archive::AutoDeltaByteStream m_firstParentAuthClientServerPackage;     // +0xe4
    Archive::AutoDeltaByteStream m_firstParentAuthClientServerPackage_np;  // +0x104
    Archive::AutoDeltaByteStream m_sharedPackage;                          // +0x124
    Archive::AutoDeltaByteStream m_sharedPackage_np;                       // +0x144
    ClientSynchronizedUi *m_synchronizedUi;                                // +0x164
    bool m_transferInProgress;                                             // +0x168
    mutable bool m_localizedNameDirty;                                     // +0x184

private:
    ContainedByChange *m_containedByChange;                                // +0x16c
    ArrangementChange *m_arrangementChange;                                // +0x170
    bool m_beginBaselines;                                                 // +0x174
    bool m_initialized;                                                    // +0x175
    mutable Unicode::String m_localizedName;                               // +0x178

    Archive::AutoDeltaVariable<int> m_volume;                              // +0x188
    Archive::AutoDeltaVariableCallback<Unicode::String, Callbacks::NameChange, ClientObject> m_objectName;   // +0x19c
    Archive::AutoDeltaVariableCallback<StringId, Callbacks::StringIdChange, ClientObject> m_nameStringId;    // +0x1c8
    Archive::AutoDeltaVariableCallback<float, Callbacks::ComplexityChange, ClientObject> m_complexity;       // +0x214
    Archive::AutoDeltaVariable<unsigned long> m_authServerProcessId;       // +0x230
    Archive::AutoDeltaVariableCallback<int, Callbacks::CashBalance, ClientObject> m_cashBalance;             // +0x244
    Archive::AutoDeltaVariableCallback<int, Callbacks::BankBalance, ClientObject> m_bankBalance;             // +0x260
    bool m_clientCached;                                                   // +0x27c
    uint32_t m_uniqueId;                                                   // +0x280
    std::vector<Object *> *m_auxilliaryObjectVector;                       // +0x284
};

#endif
