// CraftSessionBindings.h -- the server side of a crafting session bound to CuiCraftManager and the crafting pages.
//
#ifndef SWG_CLIENT_CUIGAME_HOSTS_CRAFTSESSIONBINDINGS_H
#define SWG_CLIENT_CUIGAME_HOSTS_CRAFTSESSIONBINDINGS_H

#include "CuiCraftMessages.h"
#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"

namespace CraftSessionBindings
{
    // idempotent: chains a handler for the six controller messages in front of CreatureBuildingExternals::clientControllerMessage and connects the two forwarders
    void install();
    void remove();
    bool isInstalled();

    // the wire payload -> in-memory message conversions (test support: the payload of every message the server sends)
    CraftDraftSchematicsMessage convert(const DraftSchematicsData &wire);
    CraftDraftSlotsMessage convert(const DraftSlotsData &wire);
    CraftGenericIntResponse convert(const GenericIntResponseData &wire);

    // the dispatcher itself (what the chained hook does for the ids above); false for any other id or a payload of another class
    bool handleControllerMessage(int message, const MessageQueue::Data *data);
}

#endif
