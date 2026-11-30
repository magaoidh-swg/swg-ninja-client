// FlowProbe.h -- TEST-ONLY: the travel, dance and social flows on the production client.
//
// WorldReplay's scene change probe (SWG_TEST_SCENE_CHANGE, WorldReplay.cpp) builds the scene of a planet change and routes the captured object stream of the new planet through the
// production GameMessageRouter.  When the probe passed, this function runs in that scene and sends the messages of three flows the way the Core3 server writes them (the encoders are
// ObjectControllerMessage.h) through MessageDispatch, the path GameNetwork's own messages take, and reads what the client did with them:
//   travel     the HUD window manager opens "WS_TicketPurchase" on EnterTicketPurchaseModeMessage, the window asks the server for every planet's travel points and fills its planet
//              map from the answer; "Purchase" locks the button for two seconds
//   dance      a CreatureObjectDeltaMessage6 (performance type) reaches the player's CreatureObject through the router's object store and starts / stops the performance
//   social     an Emote (controller message 0x12E) addressed to the player makes CuiSocialsManager print the social: the text is emitted and appears in the chat window's tabs
// Every line of the result starts with PASS or FAIL.
#ifndef SWG_SWGCLIENT_FLOWPROBE_H
#define SWG_SWGCLIENT_FLOWPROBE_H

#include <string>
#include <vector>

class GroundScene;

namespace FlowProbe
{
    // false when any check failed; `lines` is appended
    bool run(GroundScene &scene, std::vector<std::string> &lines);
}

#endif
