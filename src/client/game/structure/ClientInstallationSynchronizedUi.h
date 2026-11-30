// ClientInstallationSynchronizedUi.h -- the UI package (package id 7) of an installation / harvester: selected resource pool, the resource pools and types
// the harvester can mine, the extraction rate, the hopper contents and the condition.  The harvester UI page listens to the messages it emits.
//
// Original layout (sizeof 0x254; ClientSynchronizedUi base 0x28 = vptr, +4 owner, +8 embedded AutoDeltaByteStream):
//   +0x028 AutoDeltaVariableCallback<uint8,  ResourcePoolsModified> m_resourcePoolsModified
//   +0x040 AutoDeltaVector<NetworkId,    ClientInstallationSynchronizedUi> m_resourcePools      (onInsert, onErase)
//   +0x078 AutoDeltaVector<NetworkId,    ...>                              m_resourceTypesId    (onInsert, onErase)
//   +0x0b0 AutoDeltaVector<std::string,  ...>                              m_resourceTypesName  (onInsert, onErase)
//   +0x0e8 AutoDeltaVector<std::string,  ...>                              m_resourceTypesParent (onInsert, onErase)
//   +0x120 AutoDeltaVariableCallback<NetworkId, ResourcePool>   m_resourcePoolId
//   +0x148 AutoDeltaVariableCallback<uint8, Active>             m_active
//   +0x160 AutoDeltaVariableCallback<float, ExtractionRate>     m_extractionRateInstalled
//   +0x17c AutoDeltaVariableCallback<int,   ExtractionRateMax>  m_extractionRateMax
//   +0x198 AutoDeltaVariableCallback<float, Hopper>             m_hopperContentsCur
//   +0x1b4 AutoDeltaVariableCallback<int,   HopperMax>          m_hopperContentsMax
//   +0x1d0 AutoDeltaVariableCallback<uint8, Hopper>             m_hopperContentsModified
//   +0x1e8 AutoDeltaVector<std::pair<NetworkId,float>>          m_hopperContents (16 byte elements, no callbacks)
//   +0x220 AutoDeltaVariableCallback<float, ExtractionRate>     m_extractionRateCur
//   +0x23c AutoDeltaVariableCallback<int8,  Condition>          m_condition
// Package order (the constructor calls AutoDeltaByteStream::addVariable on +0x28,+0x40,+0x78,+0xb0,+0xe8,+0x120,+0x148,+0x17c,+0x220,+0x160,
// +0x198,+0x1b4,+0x1d0,+0x1e8,+0x23c): resourcePoolsModified, resourcePools, resourceTypesId, resourceTypesName, resourceTypesParent, resourcePoolId,
// active, extractionRateMax, extractionRateCur, extractionRateInstalled, hopperContentsCur, hopperContentsMax, hopperContentsModified, hopperContents,
// condition.  The constructor then points every callback variable at the object (setSourceObject) and installs the eight insert / erase hooks
// (setOnInsert / setOnErase).
//
// Differences from the original layout (documented, not asserted): the ClientSynchronizedUi base of src/client/game/object keeps a
// pointer to the package instead of embedding it and has no owner pointer, so this class holds the AutoDeltaByteStream (private base UiPackageHolder) and
// the owner itself.
//
// Callbacks (the DefaultCallback<Message, T>::modified instantiations ResourcePool, Active, Hopper, HopperMax,
// ExtractionRate, ExtractionRateMax, ResourcePoolsModified, Condition): when the owner is set, emitMessage of the
// matching static MessageDispatch::Transceiver<const ClientInstallationSynchronizedUi &, Message> (inlined emitMessage; Active additionally tests
// old != new, which the AutoDeltaVariableCallback already guarantees).  onBaselinesRecieved emits InstallationSynchronizedUiReady unconditionally.
#ifndef SWG_CLIENT_GAME_STRUCTURE_CLIENTINSTALLATIONSYNCHRONIZEDUI_H
#define SWG_CLIENT_GAME_STRUCTURE_CLIENTINSTALLATIONSYNCHRONIZEDUI_H

// the Archive::put / get overloads must be visible before AutoDeltaByteStream.h is parsed
#include "Archive.h"
#include "ClientValueArchive.h"

#include "AutoDeltaByteStream.h"
#include "AutoDeltaVariableCallback.h"
#include "AutoDeltaVector.h"
#include "ClientObject.h"
#include "NetworkId.h"
#include "Transceiver.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// the holder is a separate base so that the AutoDeltaByteStream exists before the ClientSynchronizedUi base stores its address
struct ClientInstallationUiPackageHolder
{
    Archive::AutoDeltaByteStream m_uiPackage;
};

class ClientInstallationSynchronizedUi : private ClientInstallationUiPackageHolder, public ClientSynchronizedUi
{
public:
    struct Messages
    {
        struct ExtractionRate;
        struct ExtractionRateMax;
        struct ResourcePool;
        struct ResourcePoolsModified;
        struct Active;
        struct Hopper;
        struct HopperMax;
        struct Condition;
        struct InstallationSynchronizedUiReady;
    };

    typedef std::vector<NetworkId> ResourcePoolVector;
    typedef std::vector<NetworkId> ResourceTypeIdVector;
    typedef std::vector<std::string> ResourceTypeNameVector;
    typedef std::vector<std::string> ResourceTypeParentVector;
    typedef std::pair<NetworkId, float> HopperContentElement;
    typedef std::vector<HopperContentElement> HopperContentsVector;

    explicit ClientInstallationSynchronizedUi(ClientObject &owner);
    virtual ~ClientInstallationSynchronizedUi();

    const ClientObject *getOwner() const { return m_owner; }
    ClientObject *getOwner() { return m_owner; }

    const ResourcePoolVector &getResourcePools() const { return m_resourcePools.get(); }
    const ResourceTypeIdVector &getResourceTypesId() const { return m_resourceTypesId.get(); }
    const ResourceTypeNameVector &getResourceTypesName() const { return m_resourceTypesName.get(); }
    const ResourceTypeParentVector &getResourceTypesParent() const { return m_resourceTypesParent.get(); }

    const NetworkId &getSelectedResourcePool() const { return m_resourcePoolId.get(); }
    bool getActive() const { return m_active.get() != 0; }
    float getExtractionRateInstalled() const { return m_extractionRateInstalled.get(); }
    float getExtractionRateCur() const { return m_extractionRateCur.get(); }
    int getExtractionRateMax() const { return m_extractionRateMax.get(); }
    float getHopperContentsCur() const { return m_hopperContentsCur.get(); }
    int getHopperContentsMax() const { return m_hopperContentsMax.get(); }
    const HopperContentsVector &getHopperContentsVector() const { return m_hopperContents.get(); }
    int8_t getCondition() const { return m_condition.get(); }

    bool hasResourcePool(const NetworkId &id) const;    // std::find over the pool vector, unrolled by 4
    bool hasHopperContent(const NetworkId &id) const;

    // the package interface of ClientObject::applyBaselines / applyDeltas for package id 7 goes through ClientSynchronizedUi::applyBaselines / applyDeltas

    // vtable slot 1: InstallationSynchronizedUiReady
    virtual void endBaselines();

    // exposes the package for the tests (the original keeps it inside the base class)
    Archive::AutoDeltaByteStream &getUiPackage() { return m_uiPackage; }

    // Report::printf of the five insert / erase hooks is only active while this flag (s_profileNetworkTraffic) is set.
    static void setProfileNetworkTraffic(bool enabled);
    static bool getProfileNetworkTraffic();

private:
    ClientInstallationSynchronizedUi(const ClientInstallationSynchronizedUi &);
    ClientInstallationSynchronizedUi &operator=(const ClientInstallationSynchronizedUi &);

    void onPoolsInserted(const unsigned int, const NetworkId &);
    void onTypeIdsInserted(const unsigned int, const NetworkId &);
    void onNameInserted(const unsigned int, const std::string &);
    void onParentInserted(const unsigned int, const std::string &);
    void onPoolsDeleted(const unsigned int, const NetworkId &);
    void onTypeIdsDeleted(const unsigned int, const NetworkId &);
    void onNameDeleted(const unsigned int, const std::string &);
    void onParentDeleted(const unsigned int, const std::string &);

    static void emitMessage(int kind, const ClientInstallationSynchronizedUi &source);

    // the message kinds of emitMessage
    enum MessageKind
    {
        MK_ExtractionRate,
        MK_ExtractionRateMax,
        MK_Active,
        MK_ResourcePool,
        MK_ResourcePoolsModified,
        MK_Hopper,
        MK_HopperMax,
        MK_Condition,
        MK_InstallationSynchronizedUiReady
    };

    struct Callbacks
    {
        template <int Kind, typename U>
        struct DefaultCallback
        {
            void modified(ClientInstallationSynchronizedUi &target, const U &oldValue, const U &value, bool) const
            {
                if (target.getOwner() && (Kind != MK_Active || oldValue != value))   // additionally compares old and new
                    emitMessage(Kind, target);
            }
        };

        typedef DefaultCallback<MK_ResourcePool, NetworkId> ResourcePool;
        typedef DefaultCallback<MK_ResourcePoolsModified, uint8_t> ResourcePoolsModified;
        typedef DefaultCallback<MK_Active, uint8_t> Active;
        typedef DefaultCallback<MK_Hopper, float> Hopper;
        typedef DefaultCallback<MK_Hopper, uint8_t> HopperModified;                      // second instantiation, same body
        typedef DefaultCallback<MK_HopperMax, int> HopperMax;
        typedef DefaultCallback<MK_ExtractionRate, float> ExtractionRate;
        typedef DefaultCallback<MK_ExtractionRateMax, int> ExtractionRateMax;
        typedef DefaultCallback<MK_Condition, int8_t> Condition;
    };

    typedef Archive::AutoDeltaVector<NetworkId, ClientInstallationSynchronizedUi> AutoResourcePoolVector;
    typedef Archive::AutoDeltaVector<NetworkId, ClientInstallationSynchronizedUi> AutoResourceTypeIdVector;
    typedef Archive::AutoDeltaVector<std::string, ClientInstallationSynchronizedUi> AutoResourceTypeNameVector;
    typedef Archive::AutoDeltaVector<std::string, ClientInstallationSynchronizedUi> AutoResourceTypeParentVector;

    ClientObject *m_owner;
    Archive::AutoDeltaVariableCallback<uint8_t, Callbacks::ResourcePoolsModified, ClientInstallationSynchronizedUi> m_resourcePoolsModified;   // +0x28
    AutoResourcePoolVector m_resourcePools;                                                                                                  // +0x40
    AutoResourceTypeIdVector m_resourceTypesId;                                                                                              // +0x78
    AutoResourceTypeNameVector m_resourceTypesName;                                                                                          // +0xb0
    AutoResourceTypeParentVector m_resourceTypesParent;                                                                                      // +0xe8
    Archive::AutoDeltaVariableCallback<NetworkId, Callbacks::ResourcePool, ClientInstallationSynchronizedUi> m_resourcePoolId;               // +0x120
    Archive::AutoDeltaVariableCallback<uint8_t, Callbacks::Active, ClientInstallationSynchronizedUi> m_active;                               // +0x148
    Archive::AutoDeltaVariableCallback<float, Callbacks::ExtractionRate, ClientInstallationSynchronizedUi> m_extractionRateInstalled;        // +0x160
    Archive::AutoDeltaVariableCallback<int, Callbacks::ExtractionRateMax, ClientInstallationSynchronizedUi> m_extractionRateMax;             // +0x17c
    Archive::AutoDeltaVariableCallback<float, Callbacks::Hopper, ClientInstallationSynchronizedUi> m_hopperContentsCur;                      // +0x198
    Archive::AutoDeltaVariableCallback<int, Callbacks::HopperMax, ClientInstallationSynchronizedUi> m_hopperContentsMax;                     // +0x1b4
    Archive::AutoDeltaVariableCallback<uint8_t, Callbacks::HopperModified, ClientInstallationSynchronizedUi> m_hopperContentsModified;       // +0x1d0
    Archive::AutoDeltaVector<HopperContentElement> m_hopperContents;                                                                         // +0x1e8
    Archive::AutoDeltaVariableCallback<float, Callbacks::ExtractionRate, ClientInstallationSynchronizedUi> m_extractionRateCur;              // +0x220
    Archive::AutoDeltaVariableCallback<int8_t, Callbacks::Condition, ClientInstallationSynchronizedUi> m_condition;                          // +0x23c
};

#endif
