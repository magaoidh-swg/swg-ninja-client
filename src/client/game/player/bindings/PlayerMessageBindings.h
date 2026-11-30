// PlayerMessageBindings.h -- binds the receivers of the server messages PlayerCreatureController::handleMessage dispatches
// (PlayerMessageExternals) to the reconstructed managers: the conversation, mission, trade, radial menu, crafting, chat, social and quest journal managers
// and the PlayerCreatureController::Messages::BiographyRetrieved receivers, plus the combat spam, survey / harvester, starting location and image designer
// receivers.  Not bound here (the default logs UNIMPLEMENTED naming the owner): characterMatchRetrieved, spaceMessage (the space installers bind it) and
// uiPlayEffect (GroundHudBindings binds it).
#ifndef SWG_APPLICATION_PLAYERMESSAGEBINDINGS_H
#define SWG_APPLICATION_PLAYERMESSAGEBINDINGS_H

namespace PlayerMessageBindings
{
    void install();
}

#endif
