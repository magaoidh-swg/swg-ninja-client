// see ReplayConnection.h
#include "ReplayConnection.h"

#include "ClientLoginMessages.h"
#include "GameMessages.h"
#include "UdpManager.h"

#include <cstring>
#include <fstream>

namespace
{
    struct Collector : public UdpConnectionHandler
    {
        std::vector<std::vector<uint8_t> > msgs;
        void OnRoutePacket(UdpConnection *, const uint8_t *data, int len) override { msgs.emplace_back(data, data + len); }
    };

    template <typename T> bool rd(std::ifstream &f, T &v) { return static_cast<bool>(f.read(reinterpret_cast<char *>(&v), sizeof(T))); }
}

ReplayConnection::ReplayConnection() : m_position(0), m_clientMessages(0) {}

bool ReplayConnection::open(const std::string &path, std::string *error)
{
    m_messages.clear();
    m_position = 0;
    m_clientMessages = 0;
    m_start = StartScene();
    std::ifstream f(path.c_str(), std::ios::binary);
    char magic[8];
    if (!f || !f.read(magic, 8) || std::memcmp(magic, "SWGCAP01", 8) != 0)
    {
        if (error) *error = "'" + path + "' is not a capture extract (SWGCAP01)";
        return false;
    }
    uint32_t sessions = 0;
    rd(f, sessions);
    const uint32_t startSceneType = GameNetworkMessage::calculateType("CmdStartScene");
    for (uint32_t s = 0; s < sessions; ++s)
    {
        uint32_t seed, maxRaw, n;
        uint8_t crcBytes, m0, m1;
        if (!rd(f, seed) || !rd(f, crcBytes) || !rd(f, m0) || !rd(f, m1) || !rd(f, maxRaw) || !rd(f, n))
        {
            if (error) *error = "truncated capture extract";
            return false;
        }
        UdpManagerParams p;
        p.sendDisabled = true;
        p.bindLoopbackOnly = true;
        p.keepAliveDelay = 0;
        p.noDataTimeout = 0;
        p.clockSyncDelay = 0;
        UdpManager mgr(p);
        UdpConnectionConfig cfg;
        cfg.encryptCode = seed;
        cfg.crcBytes = crcBytes;
        cfg.encryptMethod[0] = static_cast<EncryptMethod>(m0);
        cfg.encryptMethod[1] = static_cast<EncryptMethod>(m1);
        cfg.maxRawPacketSize = static_cast<int>(maxRaw);
        UdpConnection *rx[2] = { mgr.EstablishConnection("127.0.0.1", 9), mgr.EstablishConnection("127.0.0.1", 9) };
        Collector col[2];
        for (int d = 0; d < 2; ++d)
        {
            rx[d]->SetHandler(&col[d]);
            rx[d]->ForceConnected(cfg);
        }
        std::vector<uint8_t> buf;
        for (uint32_t i = 0; i < n; ++i)
        {
            uint8_t dir;
            uint32_t len;
            if (!rd(f, dir) || !rd(f, len))
            {
                if (error) *error = "truncated capture extract";
                return false;
            }
            buf.resize(len);
            if (len && !f.read(reinterpret_cast<char *>(buf.data()), len))
            {
                if (error) *error = "truncated capture extract";
                return false;
            }
            if (len >= 2 && buf[0] == 0 && (buf[1] == cUdpPacketConnect || buf[1] == cUdpPacketConfirm))
                continue;
            rx[dir == 1 ? 0 : 1]->ProcessRawPacket(buf.data(), static_cast<int>(len));
        }
        for (size_t m = 0; m < col[0].msgs.size(); ++m)
        {
            uint16_t count;
            uint32_t type;
            if (GameNetworkMessage::peekHeader(col[0].msgs[m].data(), col[0].msgs[m].size(), count, type) && type == startSceneType)
            {
                // the connection server session: keep its server -> client stream
                m_messages.swap(col[0].msgs);
                m_clientMessages = col[1].msgs.size();
                try
                {
                    Archive::ReadIterator it(m_messages[m].data(), m_messages[m].size());
                    const CmdStartScene scene(it);
                    m_start.valid = true;
                    m_start.disableWorldSnapshot = scene.getDisableWorldSnapshot();
                    m_start.objectId = scene.getObjectId();
                    m_start.sceneName = scene.getSceneName();
                    m_start.templateName = scene.getTemplateName();
                    m_start.x = scene.getStartPosition().x;
                    m_start.y = scene.getStartPosition().y;
                    m_start.z = scene.getStartPosition().z;
                    m_start.timeSeconds = scene.getTimeSeconds();
                    m_start.messageIndex = m;
                }
                catch (const Archive::ReadException &)
                {
                    if (error) *error = "CmdStartScene does not parse";
                    return false;
                }
                return true;
            }
        }
    }
    if (error) *error = "the capture has no connection server session (no CmdStartScene)";
    return false;
}

bool ReplayConnection::next(const uint8_t *&data, size_t &size)
{
    if (m_position >= m_messages.size())
        return false;
    data = m_messages[m_position].data();
    size = m_messages[m_position].size();
    ++m_position;
    return true;
}
