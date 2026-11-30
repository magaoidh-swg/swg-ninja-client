// ControllerWireBridge.h -- turns the controller messages the client controllers hand to ClientController::sendControllerMessage (the arguments of the
// ObjControllerMessage constructor: network id, message id, value, flags, payload) into the ObjControllerMessage wire message of the network library
// and binds that to the game connection.
//
#ifndef SWG_CLIENT_GAME_PLAYER_CONTROLLERWIREBRIDGE_H
#define SWG_CLIENT_GAME_PLAYER_CONTROLLERWIREBRIDGE_H

#include "NetworkController.h"
#include "ObjControllerMessages.h"

#include <memory>

namespace ControllerWireBridge
{
    // Higher-level libraries can supply encoders for their concrete
    // MessageQueue::Data types without making the player library depend on UI.
    typedef std::shared_ptr<ControllerMessageData> (*PayloadEncoder)(const ControllerSendRequest &request);
    PayloadEncoder setAdditionalPayloadEncoder(PayloadEncoder encoder);
    PayloadEncoder getAdditionalPayloadEncoder();

    // NULL when the message id / payload is not one the client sends (the request is then not representable)
    std::unique_ptr<ObjControllerMessage> build(const ControllerSendRequest &request);

    // The sink receives every message already built; `reliable` is bit 2 of the flags
    typedef void (*Sink)(const ObjControllerMessage &message, bool reliable);
    // CreatureBuildingExternals::hooks.sendControllerMessage := build + sink (GameNetwork::send).  A NULL sink removes the binding.
    void install(Sink sink);
    // messages that could not be built since install (diagnostics)
    int getDroppedCount();

    // the other direction.  GameNetwork::receiveObjControllerMessage hands the payload of a received ObjControllerMessage to the object's
    // controller as a MessageQueue::Data (NetworkController::appendMessage); this builds it for the payloads this build has a queue class for (the
    // inverse of build(): DataTransform 0x71, DataTransformWithParent 0xf1, CommandQueueEnqueue 0x116, CommandQueueRemove 0x117, TeleportAck 0x13f, TargetUpdate
    // 0x126) plus Posture 0x131 -> MessageQueueDataPosture and Animation 0xf2 -> MessageQueueDataAnimation; every other payload this build can unpack
    // becomes a MessageQueueWirePayload (ControllerWirePayload.h).  The result belongs to the caller (the controller).  NULL when the message has no payload, or
    // when the payload is not one the build can unpack (UnknownControllerData: counted by getUnmappedPayloadCount and logged as UNIMPLEMENTED).
    MessageQueue::Data *makeQueueData(const ObjControllerMessage &message);
    int getUnmappedPayloadCount();
}

#endif
