// SwgCuiDatapadMessages.h -- the PlayerObject / ClientWaypointObject message tags the screens of this library listen to, and the entry points that emit them.
//
// The original declares these as nested types of PlayerObject (PlayerObject::Messages::WaypointsChanged, ActiveQuestsChanged, CompletedQuestsChanged, QuestsChanged: the
// variable callbacks installed for the local player) and of ClientWaypointObject (ClientWaypointObject::Messages::ActivatedChanged).  The reconstructed PlayerObject /
// ClientWaypointObject have no change callbacks yet ("UNIMPLEMENTED: the change callbacks of the variables"), so the tags live here; the screens connect to them exactly as
// they connect to the original tags, and whatever observes the change (the PlayerObject glue of the executable, a test) calls the matching emit function.  The payloads are
// the ones of the Transceiver RTTI names in the image: `const PlayerObject &` and `const ClientWaypointObject &`.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATAPADMESSAGES_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATAPADMESSAGES_H

class ClientWaypointObject;
class PlayerObject;

namespace SwgCuiDatapadMessages
{
    struct WaypointsChanged {};         // PlayerObject::Messages::WaypointsChanged
    struct ActiveQuestsChanged {};      // PlayerObject::Messages::ActiveQuestsChanged
    struct CompletedQuestsChanged {};   // PlayerObject::Messages::CompletedQuestsChanged
    struct QuestsChanged {};            // PlayerObject::Messages::QuestsChanged
    struct ActivatedChanged {};         // ClientWaypointObject::Messages::ActivatedChanged
    struct ColorChanged {};             // ClientWaypointObject::Messages::ColorChanged (OwnedTransceiver)
    struct LocationChanged {};          // ClientWaypointObject::Messages::LocationChanged (OwnedTransceiver)

    void emitWaypointsChanged(const PlayerObject &player);
    void emitActiveQuestsChanged(const PlayerObject &player);
    void emitCompletedQuestsChanged(const PlayerObject &player);
    void emitQuestsChanged(const PlayerObject &player);
    void emitActivatedChanged(const ClientWaypointObject &waypoint);
    void emitColorChanged(const ClientWaypointObject &waypoint);
    void emitLocationChanged(const ClientWaypointObject &waypoint);
}

#endif
