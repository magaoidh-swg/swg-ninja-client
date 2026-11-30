// SwgCuiContainerProviderTrade.h -- the provider of the objects one side of the secure trade window offers (the player's own items or the partner's), fed by
// ClientSecureTradeManager.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUICONTAINERPROVIDERTRADE_H
#define SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUICONTAINERPROVIDERTRADE_H

#include "ClientSecureTradeManager.h"
#include "SwgCuiContainerProvider.h"
#include "Transceiver.h"

#include <set>

class SwgCuiContainerProviderTrade : public SwgCuiContainerProvider
{
public:
    SwgCuiContainerProviderTrade();
    virtual ~SwgCuiContainerProviderTrade();

    virtual void getObjectVector(ObjectWatcherVector &objects);
    virtual void setObjectSorting(const IntVector &sortedIndices);
    virtual bool handleDragOver(const CuiDragInfo &cdinfo, bool &ok);
    virtual bool handleDrop(const CuiDragInfo &cdinfo);
    virtual bool handleDragStart(const CuiDragInfo &cdinfo);

    // the trade manager's AddItem / RemoveItem messages (payload.first: the item is the player's own)
    void onAddItem(const ClientSecureTradeManager::Messages::AddItem::Payload &payload);
    void onRemoveItem(const ClientSecureTradeManager::Messages::RemoveItem::Payload &payload);

    void setIsSelf(bool self) { m_isSelf = self; }
    bool isSelf() const { return m_isSelf; }

private:
    typedef std::set<const ClientObject *> ObjectSet;

    bool populateFromTrade(const ObjectSet &currentObjSet, ObjectSet &actualObjSet);
    void updateObjectVector();

    ObjectWatcherVector *m_objects;                       // +0xC
    MessageDispatch::Callback *m_callback;                // +0x10
    bool m_isSelf;                                        // +0x14
};

#endif
