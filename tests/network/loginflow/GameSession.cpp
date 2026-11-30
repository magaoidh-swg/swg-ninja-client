// GameSession.cpp -- see GameSession.h.
#include "GameSession.h"

#include "UdpMisc.h"

#include <sstream>

GameSession::GameSession(const LoginFlowConfig &config, UdpManager &manager) : m_flow(config, manager)
{
    m_flow.onGameMessage = [this](const uint8_t *data, size_t size) {
        ++m_gameMessages;
        m_world.handleMessage(data, size);
    };
}

void GameSession::update()
{
    m_flow.update();
    if (autoSceneReady && m_flow.state() == LoginFlow::SceneStarted)
        m_flow.sceneLoaded();
}

bool GameSession::sendDataTransform(const NetTransform &transform, float speed, bool important)
{
    if (!inWorld() || !m_world.playerId())
        return false;
    // value = a millisecond-resolution counter (capture: +1172 between two sends 1.08 s apart)
    const uint32_t stamp = static_cast<uint32_t>(UdpMisc::Clock());
    auto msg = makeDataTransformMessage(m_world.playerId(), stamp, ++m_transformCounter, transform, speed, important ? 0x23 : 0x21);
    const bool sent = m_flow.sendGame(*msg, important);
    if (sent)
        m_world.noteLocalMovement(transform, m_transformCounter);
    return sent;
}

bool GameSession::sendSpatialChat(const std::u16string &text)
{
    if (!inWorld() || !m_world.playerId())
        return false;
    // the original always sends actionCount 0 in CommandQueueEnqueue (all 16 captured commands)
    auto msg = makeSpatialChatMessage(m_world.playerId(), 0, text);
    return m_flow.sendGame(*msg, true);
}

bool GameSession::sendObjectMenuRequest(int64_t target)
{
    if (!inWorld() || !m_world.playerId())
        return false;
    RadialMenuEntry use;
    use.id = 1;
    use.parent = 0;
    use.radialType = 7; // ITEM_USE (capture: the original requests the default entry)
    use.flags = 1;
    auto msg = makeObjectMenuRequestMessage(m_world.playerId(), target, {use}, 1);
    return m_flow.sendGame(*msg, true);
}

bool GameSession::sendObjectMenuSelect(int64_t target, uint8_t selection)
{
    if (!inWorld())
        return false;
    ObjectMenuSelectMessage msg(target, selection);
    return m_flow.sendGame(msg, true);
}

bool GameSession::sendClientInactivity(bool inactive)
{
    if (!inWorld())
        return false;
    GenericValueTypeMessage<bool> msg("ClientInactivityMessage", inactive);
    return m_flow.sendGame(msg, true);
}

std::string GameSession::summary() const
{
    std::ostringstream o;
    const GroundSceneMessages &w = m_world;
    std::map<std::string, int> byTag;
    for (const auto &kv : w.objects())
        ++byTag[kv.second.tag ? ObjectTag::toString(kv.second.tag) : std::string("none")];
    o << "game messages " << m_gameMessages << ", objects " << w.objectCount() << " (created " << w.createdCount() << ", destroyed "
      << w.destroyedCount() << ", baselines complete " << w.endBaselinesCount() << ")";
    for (const auto &kv : byTag)
        o << ", " << kv.first << " " << kv.second;
    uint64_t parseErrors = 0, leftover = 0;
    for (const auto &kv : w.stats())
    {
        parseErrors += kv.second.parseErrors;
        leftover += kv.second.leftoverBytes;
    }
    o << "; parse errors " << parseErrors << ", leftover bytes " << leftover << ", unimplemented message types " << w.unimplementedTypes().size();
    if (w.player())
        o << "; player object present (posture " << postureName(w.player()->posture) << ")";
    else
        o << "; player object NOT present";
    return o.str();
}
