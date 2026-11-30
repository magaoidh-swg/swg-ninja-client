// ExamineMessages.cpp -- see ExamineMessages.h.
#include "ExamineMessages.h"

void ExamineMessages::emitDraftSchematicInfoChanged(const DraftSchematicInfo &info)
{
    static DraftSchematicInfoChangedTransceiver s_transceiver;
    s_transceiver.emitMessage(info);
}

void ExamineMessages::emitBiographyRetrieved(const NetworkId &id, const PlayerObject *player)
{
    static BiographyRetrievedTransceiver s_transceiver;
    const BiographyRetrieved::Payload payload(id, player);
    s_transceiver.emitMessage(payload);
}
