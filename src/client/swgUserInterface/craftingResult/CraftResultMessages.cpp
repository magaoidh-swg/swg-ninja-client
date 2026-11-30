// CraftResultMessages.cpp -- see CraftResultMessages.h.
#include "CraftResultMessages.h"

void CraftMessages::emitCustomize(int stage)
{
    static CustomizeTransceiver s_transceiver;
    s_transceiver.emitMessage(stage);
}

void CraftMessages::emitExperiment(int result)
{
    static ExperimentTransceiver s_transceiver;
    s_transceiver.emitMessage(result);
}

void CraftMessages::emitSessionEnded(bool normalExit)
{
    static SessionEndedTransceiver s_transceiver;
    s_transceiver.emitMessage(normalExit);
}

void CraftMessages::emitComplete(bool wasPrototype)
{
    static CompleteTransceiver s_transceiver;
    s_transceiver.emitMessage(wasPrototype);
}
