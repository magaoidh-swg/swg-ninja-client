// PlayerMessageBindings.h -- binds the receivers of the server messages PlayerCreatureController::handleMessage dispatches
// (PlayerMessageExternals) to the reconstructed managers: the conversation, mission, trade, radial menu, crafting, chat, social and quest journal managers
// and the PlayerCreatureController::Messages::BiographyRetrieved receivers.  Hooks whose receiver is not implemented stay on their default (UNIMPLEMENTED log naming
// the owning package): combat spam, the survey / harvester, matchmaking, starting location and image designer receivers, the space cases.
#ifndef SWG_APPLICATION_PLAYERMESSAGEBINDINGS_H
#define SWG_APPLICATION_PLAYERMESSAGEBINDINGS_H

namespace PlayerMessageBindings
{
    void install();
}

#endif
