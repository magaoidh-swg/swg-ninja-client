// SwgCuiDatapadMessages.cpp -- see SwgCuiDatapadMessages.h.
#include "SwgCuiDatapadMessages.h"

#include "Transceiver.h"

namespace
{
    // the process wide transceivers (static objects of the original)
    template <class T> T &once() { static T *const t = new T; return *t; }

    typedef MessageDispatch::Transceiver<const PlayerObject &, SwgCuiDatapadMessages::WaypointsChanged> WaypointsChangedTransceiver;
    typedef MessageDispatch::Transceiver<const PlayerObject &, SwgCuiDatapadMessages::ActiveQuestsChanged> ActiveQuestsChangedTransceiver;
    typedef MessageDispatch::Transceiver<const PlayerObject &, SwgCuiDatapadMessages::CompletedQuestsChanged> CompletedQuestsChangedTransceiver;
    typedef MessageDispatch::Transceiver<const PlayerObject &, SwgCuiDatapadMessages::QuestsChanged> QuestsChangedTransceiver;
    typedef MessageDispatch::Transceiver<const ClientWaypointObject &, SwgCuiDatapadMessages::ActivatedChanged> ActivatedChangedTransceiver;
    typedef MessageDispatch::Transceiver<const ClientWaypointObject &, SwgCuiDatapadMessages::ColorChanged> ColorChangedTransceiver;
    typedef MessageDispatch::Transceiver<const ClientWaypointObject &, SwgCuiDatapadMessages::LocationChanged> LocationChangedTransceiver;
}

void SwgCuiDatapadMessages::emitWaypointsChanged(const PlayerObject &player) { once<WaypointsChangedTransceiver>().emitMessage(player); }
void SwgCuiDatapadMessages::emitActiveQuestsChanged(const PlayerObject &player) { once<ActiveQuestsChangedTransceiver>().emitMessage(player); }
void SwgCuiDatapadMessages::emitCompletedQuestsChanged(const PlayerObject &player) { once<CompletedQuestsChangedTransceiver>().emitMessage(player); }
void SwgCuiDatapadMessages::emitQuestsChanged(const PlayerObject &player) { once<QuestsChangedTransceiver>().emitMessage(player); }
void SwgCuiDatapadMessages::emitActivatedChanged(const ClientWaypointObject &waypoint) { once<ActivatedChangedTransceiver>().emitMessage(waypoint); }
void SwgCuiDatapadMessages::emitColorChanged(const ClientWaypointObject &waypoint) { once<ColorChangedTransceiver>().emitMessage(waypoint); }
void SwgCuiDatapadMessages::emitLocationChanged(const ClientWaypointObject &waypoint) { once<LocationChangedTransceiver>().emitMessage(waypoint); }
