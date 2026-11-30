// CuiSelfTestServer.cpp -- see CuiSelfTestServer.h.
#include "CuiSelfTestServer.h"

#include "ClientLoginMessages.h"
#include "Crc.h"
#include "GameNetworkConnection.h"
#include "LoginMessages.h"
#include "UdpManager.h"

#include <memory>
#include <string>
#include <vector>

const char *const CuiSelfTestServer::kUserName = "cuitest";
const char *const CuiSelfTestServer::kPassword = "pw123";
const int64_t CuiSelfTestServer::kAvatarNetworkId = 1001;

struct CuiSelfTestServer::Impl
{
    UdpManagerParams loginParams;
    UdpManagerParams connectionParams;
    std::unique_ptr<UdpManager> login;
    std::unique_ptr<UdpManager> connection;
    std::vector<std::unique_ptr<GameNetworkConnection> > sessions;
    Archive::ByteStream token;
    bool loginIdArrived = false;
    bool loginIdMatched = false;
    bool clientIdArrived = false;
    bool selectCharacterArrived = false;
    int64_t selectedNetworkId = 0;
    int deletes = 0;

    static UdpManagerParams serverParams()
    {
        UdpManagerParams p;
        p.allowIncomingConnections = true;
        p.bindLoopbackOnly = true;
        p.maxConnections = 4;
        p.crcBytes = 2;
        p.encryptMethod[0] = cEncryptMethodUserSupplied;
        p.encryptMethod[1] = cEncryptMethodXor;
        return p;
    }

    void acceptLogin(UdpConnection *loginSession)
    {
        std::unique_ptr<GameNetworkConnection> session(new GameNetworkConnection(loginSession));
        GameNetworkConnection *const raw = session.get();
        raw->dispatcher().registerHandler("LoginClientId", [this, raw](Archive::ReadIterator &it) {
            const LoginClientId id(it);
            loginIdArrived = true;
            loginIdMatched = id.getId() == kUserName && id.getKey() == kPassword && id.getVersion() == kNetworkVersionId;
            const uint8_t bytes[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
            token.clear();
            token.put(bytes, sizeof(bytes));
            raw->send(LoginClientToken(token, 4242, kUserName), true);
            std::vector<LoginEnumCluster::ClusterData> clusters(1);
            clusters[0].clusterId = 1;
            clusters[0].clusterName = "SelfTest";
            clusters[0].timeZone = 0;
            raw->send(LoginEnumCluster(clusters, 2), true);
            std::vector<LoginClusterStatus::ClusterData> status(1);
            status[0].clusterId = 1;
            status[0].connectionServerAddress = "127.0.0.1";
            status[0].connectionServerPort = this->connection ? this->connection->GetLocalPort() : 0;
            status[0].connectionServerPingPort = 0;
            status[0].populationOnline = 1;
            status[0].maxCharactersPerAccount = 2;
            status[0].status = LoginClusterStatus_ClusterData::S_up;
            raw->send(LoginClusterStatus(status), true);
            std::vector<EnumerateCharacterId::Chardata> characters(1);
            characters[0].name = u"Self Test";
            characters[0].objectTemplateId = Crc::normalizeAndCalculate("object/creature/player/human_male.iff");   // the preview creature is built from it (shared_human_male.iff)
            characters[0].networkId = kAvatarNetworkId;
            characters[0].clusterId = 1;
            characters[0].characterType = 1;
            raw->send(EnumerateCharacterId(characters), true);
        });
        raw->dispatcher().registerHandler("DeleteCharacterMessage", [this](Archive::ReadIterator &) { ++deletes; });
        sessions.push_back(std::move(session));
    }

    void acceptConnectionServer(UdpConnection *connectionSession)
    {
        std::unique_ptr<GameNetworkConnection> session(new GameNetworkConnection(connectionSession));
        GameNetworkConnection *const raw = session.get();
        raw->dispatcher().registerHandler("ClientIdMsg", [this, raw](Archive::ReadIterator &it) {
            const ClientIdMsg id(it);
            clientIdArrived = id.getToken().data() == token.data();
            raw->send(ClientPermissionsMessage(true, true, false), true);
        });
        raw->dispatcher().registerHandler("SelectCharacter", [this](Archive::ReadIterator &it) {
            const SelectCharacter select(it);
            selectCharacterArrived = true;
            selectedNetworkId = select.getId();
        });
        sessions.push_back(std::move(session));
    }
};

CuiSelfTestServer::CuiSelfTestServer() : m_impl(new Impl)
{
    m_impl->login.reset(new UdpManager(Impl::serverParams()));
    m_impl->connection.reset(new UdpManager(Impl::serverParams()));
    m_impl->login->onConnectRequest = [this](UdpConnection *c) { m_impl->acceptLogin(c); };
    m_impl->connection->onConnectRequest = [this](UdpConnection *c) { m_impl->acceptConnectionServer(c); };
}

CuiSelfTestServer::~CuiSelfTestServer()
{
    m_impl->sessions.clear();
}

bool CuiSelfTestServer::isValid() const
{
    return m_impl->login->IsValid() && m_impl->connection->IsValid();
}

unsigned short CuiSelfTestServer::loginPort() const { return m_impl->login->GetLocalPort(); }
unsigned short CuiSelfTestServer::connectionServerPort() const { return m_impl->connection->GetLocalPort(); }

void CuiSelfTestServer::update()
{
    m_impl->login->GiveTime();
    m_impl->connection->GiveTime();
}

bool CuiSelfTestServer::loginIdArrived() const { return m_impl->loginIdArrived; }
bool CuiSelfTestServer::loginIdMatched() const { return m_impl->loginIdMatched; }
bool CuiSelfTestServer::clientIdArrived() const { return m_impl->clientIdArrived; }
bool CuiSelfTestServer::selectCharacterArrived() const { return m_impl->selectCharacterArrived; }
int64_t CuiSelfTestServer::selectedNetworkId() const { return m_impl->selectedNetworkId; }
int CuiSelfTestServer::deletesArrived() const { return m_impl->deletes; }
