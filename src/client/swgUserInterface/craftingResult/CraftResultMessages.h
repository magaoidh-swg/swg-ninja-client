// CraftResultMessages.h (named apart from ../crafting/CraftMessages.h so the two headers never shadow each other on a shared include path) -- the CuiCraftManager message types the second half of a crafting session listens to.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_CRAFTRESULTMESSAGES_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_CRAFTRESULTMESSAGES_H

#include "Transceiver.h"

// CuiCraftManager::Messages::SessionEnded is one message type in the original: the same emission reaches the draft / assembly windows (../crafting) and the windows of this
// library.  Its tag (CraftMessages::SessionEnded) and SessionEndedTransceiver are therefore defined once, by the header of the draft / assembly windows (header only, no link dependency).
#include "../crafting/CraftMessages.h"

namespace CraftMessages
{
    // CuiCraftManager::Messages::Customize (the session moved to the customization stage); the tags are the CuiCraftManager::Messages types
    typedef CuiCraftManager::Messages::Customize Customize;
    typedef MessageDispatch::Transceiver<const int &, Customize> CustomizeTransceiver;
    void emitCustomize(int stage);

    // CuiCraftManager::Messages::Experiment (an experimentation round was answered)
    typedef CuiCraftManager::Messages::Experiment Experiment;
    typedef MessageDispatch::Transceiver<const int &, Experiment> ExperimentTransceiver;
    void emitExperiment(int result);

    // CuiCraftManager::Messages::SessionEnded (the session is over; the payload is the normal-exit flag): tag and transceiver type from ../crafting/CraftMessages.h
    void emitSessionEnded(bool normalExit);

    // CuiCraftManager::Messages::Complete (the item was created; the payload says whether it was a prototype)
    typedef CuiCraftManager::Messages::Complete Complete;
    typedef MessageDispatch::Transceiver<const bool &, Complete> CompleteTransceiver;
    void emitComplete(bool wasPrototype);
}

#endif
