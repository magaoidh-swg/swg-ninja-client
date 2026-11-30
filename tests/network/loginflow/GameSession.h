// GameSession.h -- the in-world continuation of LoginFlow: after CmdStartScene it sends CmdSceneReady (when the caller says the
// scene is loaded, or automatically when `autoSceneReady` is set -- there is no renderer yet) and routes every following server
// message into a GroundSceneMessages (object store + dispatcher). Also the send side of the first in-world messages: movement
// (ObjControllerMessage DataTransform, unreliable), spatial chat, radial menu request/select, as the original client sends them.
//
// Behaviour sources: C = network traffic of the original client, B = the original program:
//   - The server starts streaming objects (SceneCreateObjectByCrc + BaselinesMessage* + SceneEndBaselines) right after CmdStartScene
//     (37 objects in the first second; 1285 objects over the 28 s before the client's CmdSceneReady). The ORIGINAL client sends its
//     one CmdSceneReady 29.1 s after CmdStartScene (client-side scene/terrain load); the server answers with its own CmdSceneReady
//     0.01 s later and then the UI-request replies follow (chat room list, friends list, ...)                         C
//   - after CmdSceneReady the original also sends ConnectPlayerMessage, ChatRequestRoomList, ChatCreateRoom x n,
//     RequestCategoriesMessage, NewTicketActivityMessage, ChatQueryRoom, CommoditiesItemTypeListRequest,
//     NewbieTutorialResponse("clientReady") ... -- UI-driven requests that this class does NOT send (the world test stays quiet)  C
//   - ClientInactivityMessage: one byte, sent by the original after ~5 s of idleness is detected                          C
//   - clock sync (00 07) is handled by UdpConnection; LagRequest/LagReport by LoginFlow                                    C B
#ifndef SWG_CLIENT_GAME_NETWORK_GAMESESSION_H
#define SWG_CLIENT_GAME_NETWORK_GAMESESSION_H

#include "GroundSceneMessages.h"
#include "LoginFlow.h"

#include <string>

class GameSession
{
public:
    // `manager` must outlive the session (declare it first in the owner), as for LoginFlow.
    GameSession(const LoginFlowConfig &config, UdpManager &manager);

    LoginFlow &flow() { return m_flow; }
    GroundSceneMessages &world() { return m_world; }
    const GroundSceneMessages &world() const { return m_world; }

    bool autoSceneReady = true;  // send CmdSceneReady as soon as CmdStartScene arrived (no rendering to wait for)

    bool start() { return m_flow.start(); }
    void update();               // flow.update() + auto CmdSceneReady
    void shutdown() { m_flow.shutdown(); }
    bool inWorld() const { return m_flow.state() >= LoginFlow::SceneReadySent && m_flow.state() < LoginFlow::Disconnected; }

    // ---- sends (return false when the session is not in the world) ----
    bool send(const GameNetworkMessage &message, bool reliable = true) { return m_flow.sendGame(message, reliable); }
    // ObjControllerMessage 0x71, counter++. important = flags 0x23 sent reliably (movement start/stop in the capture), else 0x21 unreliable.
    bool sendDataTransform(const NetTransform &transform, float speed, bool important = false);
    bool sendSpatialChat(const std::u16string &text);                   // reliable CommandQueueEnqueue "spatialchatinternal"
    bool sendObjectMenuRequest(int64_t target);                         // 0x146 with the default "use" entry request
    bool sendObjectMenuSelect(int64_t target, uint8_t selection);
    bool sendClientInactivity(bool inactive);

    // Sanitized one-paragraph summary (counts only: no names, ids or positions of other players).
    std::string summary() const;

private:
    LoginFlow m_flow;
    GroundSceneMessages m_world;
    uint32_t m_transformCounter = 0;
    uint64_t m_gameMessages = 0;
};

#endif
