// CuiResourceManager.cpp -- see CuiResourceManager.h.
#include "CuiResourceManager.h"

#include "ClientCommandQueue.h"
#include "ClientInstallationSynchronizedUi.h"
#include "ClientObject.h"
#include "CuiMessageBox.h"
#include "Fatal.h"
#include "Game.h"
#include "InstallationObject.h"
#include "Receiver.h"
#include "ResourceTypeManager.h"
#include "SwgCuiResourceHost.h"
#include "SwgCuiResourceStringIds.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <vector>

namespace
{
    CachedNetworkId s_harvesterId;
    uint8_t s_requestEmptyHopperSequence = 0;
    CuiMessageBox *s_requestEmptyHopperBox = nullptr;             // the waiting box
    CuiMessageBox *s_confirmDumpHopperBox = nullptr;              // the confirmation box
    NetworkId s_dumpResource;
    int s_dumpAmount = 0;
    bool s_installed = false;

    typedef MessageDispatch::Transceiver<const int &, CuiResourceManager::Messages::PoolsChanged> PoolsChangedTransceiver;
    typedef MessageDispatch::Transceiver<const bool &, CuiResourceManager::Messages::EmptyCompleted> EmptyCompletedTransceiver;

    // the Listener of the original: the message box pointers it clears when a box closes and the sequence counters it advances when
    // a request is cancelled
    class Listener : public MessageDispatch::Receiver
    {
    public:
        struct BoxPtr
        {
            CuiMessageBox **box;
            uint8_t *sequence;
        };

        Listener()
        {
            BoxPtr waiting = { &s_requestEmptyHopperBox, &s_requestEmptyHopperSequence };
            BoxPtr confirm = { &s_confirmDumpHopperBox, nullptr };
            m_boxPtrs.push_back(waiting);
            m_boxPtrs.push_back(confirm);
        }

        // the loop at the head: close the box (when there is one) and advance the sequence counter of the request
        void cancelRequest(CuiMessageBox *&box)
        {
            for (std::vector<BoxPtr>::iterator it = m_boxPtrs.begin(); it != m_boxPtrs.end(); ++it)
            {
                if (it->box == &box)
                {
                    if (box)
                        box->closeMessageBox();
                    if (it->sequence)
                        ++*it->sequence;
                }
            }
        }

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            const CuiMessageBox::BoxMessage *const boxMessage = dynamic_cast<const CuiMessageBox::BoxMessage *>(&message);
            if (!boxMessage)
                return;

            if (message.isType(CuiMessageBox::Messages::COMPLETED))
            {
                const CuiMessageBox::CompletedMessage *const completed = dynamic_cast<const CuiMessageBox::CompletedMessage *>(&message);
                if (!completed)
                    return;
                if (completed->getButtonType() == CuiMessageBox::GBT_Ok)
                {
                    if (boxMessage->getMessageBox() == s_confirmDumpHopperBox)
                        CuiResourceManager::emptyHopper(s_dumpResource, s_dumpAmount, true, true);
                }
                else if (completed->getButtonType() == CuiMessageBox::GBT_Cancel)
                {
                    for (std::vector<BoxPtr>::iterator it = m_boxPtrs.begin(); it != m_boxPtrs.end(); ++it)
                    {
                        if (*it->box == boxMessage->getMessageBox() && it->sequence)
                            ++*it->sequence;
                    }
                }
            }
            else if (message.isType(CuiMessageBox::Messages::CLOSED))
            {
                for (std::vector<BoxPtr>::iterator it = m_boxPtrs.begin(); it != m_boxPtrs.end(); ++it)
                {
                    if (*it->box == boxMessage->getMessageBox())
                        *it->box = nullptr;
                }
            }
        }

    private:
        std::vector<BoxPtr> m_boxPtrs;
    };

    Listener *s_listener = nullptr;

    void emitPoolsChanged()
    {
        static PoolsChangedTransceiver s_transceiver;
        s_transceiver.emitMessage(0);
    }

    void emitEmptyCompleted(bool value)
    {
        static EmptyCompletedTransceiver s_transceiver;
        s_transceiver.emitMessage(value);
    }
}

CuiResourceManager::ResourceInfoMap CuiResourceManager::ms_infoMap;

// the original also creates the callback object that listens to the harvester resource data of the player controller; its handler is receiveResourcePoolData
void CuiResourceManager::install()
{
    s_listener = new Listener;
    s_installed = true;
}

void CuiResourceManager::remove()
{
    delete s_listener;
    s_listener = nullptr;
    s_installed = false;
}

bool CuiResourceManager::isInstalled() { return s_installed; }

const CachedNetworkId &CuiResourceManager::getHarvesterId()
{
    return s_harvesterId;
}

ClientObject *CuiResourceManager::getHarvester()
{
    return static_cast<ClientObject *>(s_harvesterId.getObject());
}

InstallationObject *CuiResourceManager::getHarvesterInstallation()
{
    return dynamic_cast<InstallationObject *>(s_harvesterId.getObject());
}

CuiResourceManager::Synchronized *CuiResourceManager::getSynchronized()
{
    ClientObject *const harvester = getHarvester();
    if (!harvester)
        return nullptr;
    return dynamic_cast<Synchronized *>(harvester->getClientSynchronizedUi());      // dynamic_cast RTTI
}

void CuiResourceManager::setHarvester(ClientObject *object)
{
    if (!object)
        s_harvesterId = NetworkId::cms_invalid;
    else
        s_harvesterId = *object;
    ms_infoMap.clear();                                           // the tree erase when the size is not 0
}

void CuiResourceManager::setHarvester(const NetworkId &id)
{
    const CachedNetworkId cached(id);
    setHarvester(static_cast<ClientObject *>(cached.getObject()));
}

void CuiResourceManager::startListening()
{
    Object *const player = Game::getPlayer();
    InstallationObject *const harvester = getHarvesterInstallation();
    if (harvester && player)
        harvester->listenToHarvester(*player, true);
}

void CuiResourceManager::stopListening()
{
    Object *const player = Game::getPlayer();
    InstallationObject *const harvester = getHarvesterInstallation();
    if (harvester && player)
        harvester->listenToHarvester(*player, false);
}

void CuiResourceManager::requestResourceData()
{
    Object *const player = Game::getPlayer();
    InstallationObject *const harvester = getHarvesterInstallation();
    if (harvester && player)
        harvester->getHarvesterResourceData(*player);
}

void CuiResourceManager::emptyHopper(const NetworkId &resourceTypeId, int amount, bool discard, bool confirmed)
{
    if (!confirmed)
    {
        if (discard)
        {
            s_dumpResource = resourceTypeId;
            s_dumpAmount = amount;
            if (s_listener)
                s_listener->cancelRequest(s_confirmDumpHopperBox);
            s_confirmDumpHopperBox = CuiMessageBox::createOkCancelBox(SwgCuiResourceStringIds::res_confirm_dump_hopper().localize(), nullptr, true);
            if (s_confirmDumpHopperBox && s_listener)
                s_confirmDumpHopperBox->connectToMessages(*s_listener);
        }
        else
            emptyHopper(resourceTypeId, amount, false, true);
        return;
    }

    Object *const player = Game::getPlayer();                     // Game::getClientPlayer
    if (!player || !SwgCuiResourceHost::get().playerHasController(*player))
        return;                                                   // no player or no controller (+0x2c): nothing is sent, no box (the tests)

    if (s_listener)
        s_listener->cancelRequest(s_requestEmptyHopperBox);
    SwgCuiResourceHost::get().sendEmptyHopper(player->getNetworkId(), s_harvesterId.getNetworkId(), resourceTypeId, amount, discard, s_requestEmptyHopperSequence);
    s_requestEmptyHopperBox = CuiMessageBox::createWaitingBox(SwgCuiResourceStringIds::res_wait_empty_hopper().localize(), nullptr, false);             // NOT modal
    if (s_requestEmptyHopperBox && s_listener)
        s_requestEmptyHopperBox->connectToMessages(*s_listener);
    emitEmptyCompleted(true);
}

void CuiResourceManager::dumpAll()
{
    ClientCommandQueue::enqueueCommand(std::string("harvesterDiscardHopper"), s_harvesterId.getNetworkId(), Unicode::String());
}

const CuiResourceManager::ResourceInfo *CuiResourceManager::findResourceInfo(const NetworkId &resourceId)
{
    const ResourceInfoMap::const_iterator it = ms_infoMap.find(resourceId);
    if (it == ms_infoMap.end())
        return nullptr;
    return &it->second;
}

// the handler of the MessageQueueHarvesterResourceData transceiver; the element stride of the original data vector is 0x28
void CuiResourceManager::receiveResourcePoolData(const HarvesterResourceDataData &data)
{
    if (NetworkId(static_cast<NetworkId::NetworkIdType>(data.harvester)) != s_harvesterId.getNetworkId())
        return;

    ms_infoMap.clear();

    for (std::vector<HarvesterResourceDataData::Resource>::const_iterator it = data.resources.begin(); it != data.resources.end(); ++it)
    {
        const NetworkId id(static_cast<NetworkId::NetworkIdType>(it->resourceId));
        const Unicode::String name = Unicode::narrowToWide(it->name);
        ms_infoMap.insert(std::make_pair(id, ResourceInfo(name, it->flag)));
        ResourceTypeManager::setTypeInfo(id, name, it->resourceClass);
    }

    emitPoolsChanged();
}

void CuiResourceManager::receiveGenericResponse(const GenericResponseData &response)
{
    if (response.request != 0xed)                                 // CM_clientResourceHarvesterEmptyHopper
        return;

    if (s_requestEmptyHopperSequence != response.sequence)
    {
        Warning("discarding stale empty hopper resp");            // the literal of the original ends here
        return;
    }

    if (s_listener)
        s_listener->cancelRequest(s_requestEmptyHopperBox);
    if (response.success == 0)
        CuiMessageBox::createInfoBox(SwgCuiResourceStringIds::res_err_empty_hopper().localize(), nullptr, true);
    emitEmptyCompleted(response.success != 0);
}

uint8_t CuiResourceManager::getEmptyHopperSequence() { return s_requestEmptyHopperSequence; }
bool CuiResourceManager::hasWaitingBox() { return s_requestEmptyHopperBox != nullptr; }
bool CuiResourceManager::hasConfirmBox() { return s_confirmDumpHopperBox != nullptr; }

void CuiResourceManager::resetForTests()
{
    s_requestEmptyHopperBox = nullptr;
    s_confirmDumpHopperBox = nullptr;
    s_requestEmptyHopperSequence = 0;
    s_dumpResource = NetworkId::cms_invalid;
    s_dumpAmount = 0;
    s_harvesterId = NetworkId::cms_invalid;
    ms_infoMap.clear();
}
