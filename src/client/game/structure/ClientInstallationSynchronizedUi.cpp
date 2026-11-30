// ClientInstallationSynchronizedUi.cpp -- see ClientInstallationSynchronizedUi.h.
#include "ClientInstallationSynchronizedUi.h"

#include "Fatal.h"

#include <algorithm>

namespace
{
    // s_profileNetworkTraffic: the Report::printf of the eight insert / erase hooks
    bool s_profileNetworkTraffic = false;

    template <class M>
    MessageDispatch::Transceiver<const ClientInstallationSynchronizedUi &, M> &transceiver()
    {
        // the statics of the original are namespace-scope objects; a function-local pointer keeps the
        // lifetime independent of the static destruction order
        static MessageDispatch::Transceiver<const ClientInstallationSynchronizedUi &, M> *const t =
            new MessageDispatch::Transceiver<const ClientInstallationSynchronizedUi &, M>;
        return *t;
    }
}

ClientInstallationSynchronizedUi::ClientInstallationSynchronizedUi(ClientObject &owner)
    : ClientInstallationUiPackageHolder(),
      ClientSynchronizedUi(&m_uiPackage),                // owner, embedded AutoDeltaByteStream
      m_owner(&owner),
      m_resourcePoolsModified(0),
      m_resourcePools(),
      m_resourceTypesId(),
      m_resourceTypesName(),
      m_resourceTypesParent(),
      m_resourcePoolId(NetworkId::cms_invalid),
      m_active(0),
      m_extractionRateInstalled(0.0f),
      m_extractionRateMax(0),
      m_hopperContentsCur(0.0f),
      m_hopperContentsMax(0),
      m_hopperContentsModified(0),
      m_hopperContents(),
      m_extractionRateCur(0.0f),
      m_condition(0)
{
    // x15 (ClientSynchronizedUi::addToUiPackage): the order is the wire order of the package
    m_uiPackage.addVariable(m_resourcePoolsModified);
    m_uiPackage.addVariable(m_resourcePools);
    m_uiPackage.addVariable(m_resourceTypesId);
    m_uiPackage.addVariable(m_resourceTypesName);
    m_uiPackage.addVariable(m_resourceTypesParent);
    m_uiPackage.addVariable(m_resourcePoolId);
    m_uiPackage.addVariable(m_active);
    m_uiPackage.addVariable(m_extractionRateMax);
    m_uiPackage.addVariable(m_extractionRateCur);
    m_uiPackage.addVariable(m_extractionRateInstalled);
    m_uiPackage.addVariable(m_hopperContentsCur);
    m_uiPackage.addVariable(m_hopperContentsMax);
    m_uiPackage.addVariable(m_hopperContentsModified);
    m_uiPackage.addVariable(m_hopperContents);
    m_uiPackage.addVariable(m_condition);

    // the nine callback variables learn their source object (stores of `this` at +0x3c, +0x144, +0x15c, +0x194, +0x238, +0x178, +0x1b0, +0x1cc, +0x1e4)
    m_resourcePoolsModified.setSourceObject(this);
    m_resourcePoolId.setSourceObject(this);
    m_active.setSourceObject(this);
    m_extractionRateMax.setSourceObject(this);
    m_extractionRateCur.setSourceObject(this);
    m_extractionRateInstalled.setSourceObject(this);
    m_hopperContentsCur.setSourceObject(this);
    m_hopperContentsMax.setSourceObject(this);
    m_hopperContentsModified.setSourceObject(this);

    // setOnInsert / setOnErase (the 8 byte {owner, member function} pairs at +0x70, +0xa8, +0xe0, +0x118 and the erase pairs)
    m_resourcePools.setOnInsert(this, &ClientInstallationSynchronizedUi::onPoolsInserted);
    m_resourceTypesId.setOnInsert(this, &ClientInstallationSynchronizedUi::onTypeIdsInserted);
    m_resourceTypesName.setOnInsert(this, &ClientInstallationSynchronizedUi::onNameInserted);
    m_resourceTypesParent.setOnInsert(this, &ClientInstallationSynchronizedUi::onParentInserted);

    m_resourcePools.setOnErase(this, &ClientInstallationSynchronizedUi::onPoolsDeleted);
    m_resourceTypesId.setOnErase(this, &ClientInstallationSynchronizedUi::onTypeIdsDeleted);
    m_resourceTypesName.setOnErase(this, &ClientInstallationSynchronizedUi::onNameDeleted);
    m_resourceTypesParent.setOnErase(this, &ClientInstallationSynchronizedUi::onParentDeleted);
}

ClientInstallationSynchronizedUi::~ClientInstallationSynchronizedUi() {}

void ClientInstallationSynchronizedUi::setProfileNetworkTraffic(bool enabled) { s_profileNetworkTraffic = enabled; }
bool ClientInstallationSynchronizedUi::getProfileNetworkTraffic() { return s_profileNetworkTraffic; }

// the inlined Transceiver::emitMessage of the eight Callbacks::*::modified bodies and of onBaselinesRecieved
void ClientInstallationSynchronizedUi::emitMessage(int kind, const ClientInstallationSynchronizedUi &source)
{
    switch (kind)
    {
    case MK_ExtractionRate: transceiver<Messages::ExtractionRate>().emitMessage(source); break;
    case MK_ExtractionRateMax: transceiver<Messages::ExtractionRateMax>().emitMessage(source); break;
    case MK_Active: transceiver<Messages::Active>().emitMessage(source); break;
    case MK_ResourcePool: transceiver<Messages::ResourcePool>().emitMessage(source); break;
    case MK_ResourcePoolsModified: transceiver<Messages::ResourcePoolsModified>().emitMessage(source); break;
    case MK_Hopper: transceiver<Messages::Hopper>().emitMessage(source); break;
    case MK_HopperMax: transceiver<Messages::HopperMax>().emitMessage(source); break;
    case MK_Condition: transceiver<Messages::Condition>().emitMessage(source); break;
    case MK_InstallationSynchronizedUiReady: transceiver<Messages::InstallationSynchronizedUiReady>().emitMessage(source); break;
    default: break;
    }
}

void ClientInstallationSynchronizedUi::endBaselines()
{
    emitMessage(MK_InstallationSynchronizedUiReady, *this);
}

// std::find (the unrolled 4 at a time search) over the pool vector
bool ClientInstallationSynchronizedUi::hasResourcePool(const NetworkId &id) const
{
    const ResourcePoolVector &pools = m_resourcePools.get();
    return std::find(pools.begin(), pools.end(), id) != pools.end();
}

// the first member of each 16 byte element is compared
bool ClientInstallationSynchronizedUi::hasHopperContent(const NetworkId &id) const
{
    const HopperContentsVector &contents = m_hopperContents.get();
    for (HopperContentsVector::const_iterator it = contents.begin(); it != contents.end(); ++it)
    {
        if (it->first == id)
            return true;
    }
    return false;
}

// Report::setFlags(2); Report::printf("Inserted the %dth pool %s\n" ...)
void ClientInstallationSynchronizedUi::onPoolsInserted(const unsigned int c, const NetworkId &nid)
{
    if (s_profileNetworkTraffic)
        FoundationDebug::reportf(FoundationDebug::RF_log, "Inserted the %dth pool %s\n", c, nid.getValueString().c_str());
}

void ClientInstallationSynchronizedUi::onTypeIdsInserted(const unsigned int c, const NetworkId &nid)
{
    if (s_profileNetworkTraffic)
        FoundationDebug::reportf(FoundationDebug::RF_log, "Inserted the %dth typeid %s\n", c, nid.getValueString().c_str());
}

void ClientInstallationSynchronizedUi::onNameInserted(const unsigned int c, const std::string &s)
{
    if (s_profileNetworkTraffic)
        FoundationDebug::reportf(FoundationDebug::RF_log, "Inserted the %dth name %s\n", c, s.c_str());
}

void ClientInstallationSynchronizedUi::onParentInserted(const unsigned int c, const std::string &s)
{
    if (s_profileNetworkTraffic)
        FoundationDebug::reportf(FoundationDebug::RF_log, "Inserted the %dth parent %s\n", c, s.c_str());
}

void ClientInstallationSynchronizedUi::onPoolsDeleted(const unsigned int c, const NetworkId &nid)
{
    if (s_profileNetworkTraffic)
        FoundationDebug::reportf(FoundationDebug::RF_log, "Deleted the %dth pool %s\n", c, nid.getValueString().c_str());
}

void ClientInstallationSynchronizedUi::onTypeIdsDeleted(const unsigned int c, const NetworkId &nid)
{
    if (s_profileNetworkTraffic)
        FoundationDebug::reportf(FoundationDebug::RF_log, "Deleted the %dth typeid %s\n", c, nid.getValueString().c_str());
}

void ClientInstallationSynchronizedUi::onNameDeleted(const unsigned int c, const std::string &s)
{
    if (s_profileNetworkTraffic)
        FoundationDebug::reportf(FoundationDebug::RF_log, "Deleted the %dth name %s\n", c, s.c_str());
}

void ClientInstallationSynchronizedUi::onParentDeleted(const unsigned int c, const std::string &s)
{
    if (s_profileNetworkTraffic)
        FoundationDebug::reportf(FoundationDebug::RF_log, "Deleted the %dth parent %s\n", c, s.c_str());
}
