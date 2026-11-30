// ExamineMessages.h -- the message types the examine screens listen to that no other package declares yet.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_EXAMINEMESSAGES_H
#define SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_EXAMINEMESSAGES_H

#include "NetworkId.h"
#include "Transceiver.h"

#include <utility>

class DraftSchematicInfo;
class PlayerObject;

namespace ExamineMessages
{
    // DraftSchematicInfo::Messages::Changed
    struct DraftSchematicInfoChanged
    {
        typedef DraftSchematicInfo Payload;
    };
    typedef MessageDispatch::Transceiver<const DraftSchematicInfo &, DraftSchematicInfoChanged> DraftSchematicInfoChangedTransceiver;
    void emitDraftSchematicInfoChanged(const DraftSchematicInfo &info);

    // PlayerCreatureController::Messages::BiographyRetrieved
    struct BiographyRetrieved
    {
        typedef std::pair<NetworkId, const PlayerObject *const> Payload;
    };
    typedef MessageDispatch::Transceiver<const BiographyRetrieved::Payload &, BiographyRetrieved> BiographyRetrievedTransceiver;
    void emitBiographyRetrieved(const NetworkId &id, const PlayerObject *player);
}

#endif
