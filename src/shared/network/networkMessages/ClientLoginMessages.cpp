// ClientLoginMessages.cpp -- see ClientLoginMessages.h.
#include "ClientLoginMessages.h"

void put(Archive::ByteStream &target, const LoginEnumCluster_ClusterData &d)
{
    Archive::put(target, d.clusterId);
    Archive::put(target, d.clusterName);
    Archive::put(target, d.timeZone);
}
void get(Archive::ReadIterator &source, LoginEnumCluster_ClusterData &d)
{
    Archive::get(source, d.clusterId);
    Archive::get(source, d.clusterName);
    Archive::get(source, d.timeZone);
}

void put(Archive::ByteStream &target, const LoginClusterStatus_ClusterData &d)
{
    Archive::put(target, d.clusterId);
    Archive::put(target, d.connectionServerAddress);
    Archive::put(target, d.connectionServerPort);
    Archive::put(target, d.connectionServerPingPort);
    Archive::put(target, d.populationOnline);
    Archive::put(target, d.populationOnlineStatus);
    Archive::put(target, d.maxCharactersPerAccount);
    Archive::put(target, d.timeZone);
    Archive::put(target, d.status);
    Archive::put(target, d.dontRecommend);
}
void get(Archive::ReadIterator &source, LoginClusterStatus_ClusterData &d)
{
    Archive::get(source, d.clusterId);
    Archive::get(source, d.connectionServerAddress);
    Archive::get(source, d.connectionServerPort);
    Archive::get(source, d.connectionServerPingPort);
    Archive::get(source, d.populationOnline);
    Archive::get(source, d.populationOnlineStatus);
    Archive::get(source, d.maxCharactersPerAccount);
    Archive::get(source, d.timeZone);
    Archive::get(source, d.status);
    Archive::get(source, d.dontRecommend);
}

void put(Archive::ByteStream &target, const EnumerateCharacterId_Chardata &d)
{
    Archive::put(target, d.name);
    Archive::put(target, d.objectTemplateId);
    Archive::put(target, d.networkId);
    Archive::put(target, d.clusterId);
    Archive::put(target, d.characterType);
}
void get(Archive::ReadIterator &source, EnumerateCharacterId_Chardata &d)
{
    Archive::get(source, d.name);
    Archive::get(source, d.objectTemplateId);
    Archive::get(source, d.networkId);
    Archive::get(source, d.clusterId);
    Archive::get(source, d.characterType);
}

void put(Archive::ByteStream &target, const NetworkVector &v)
{
    Archive::put(target, v.x);
    Archive::put(target, v.y);
    Archive::put(target, v.z);
}
void get(Archive::ReadIterator &source, NetworkVector &v)
{
    Archive::get(source, v.x);
    Archive::get(source, v.y);
    Archive::get(source, v.z);
}

// ---- LoginEnumCluster ---------------------------------------------------------------------------------------------
LoginEnumCluster::LoginEnumCluster(const std::vector<ClusterData> &data, int32_t maxCharactersPerAccount)
    : GameNetworkMessage("LoginEnumCluster"), m_data(data), m_maxCharactersPerAccount(maxCharactersPerAccount)
{
    init();
}
LoginEnumCluster::LoginEnumCluster(Archive::ReadIterator &source) : GameNetworkMessage("LoginEnumCluster")
{
    init();
    unpack(source);
}
void LoginEnumCluster::init()
{
    addVariable(m_data);
    addVariable(m_maxCharactersPerAccount);
}

// ---- LoginClusterStatus -------------------------------------------------------------------------------------------
LoginClusterStatus::LoginClusterStatus(const std::vector<ClusterData> &data) : GameNetworkMessage("LoginClusterStatus"), m_data(data)
{
    init();
}
LoginClusterStatus::LoginClusterStatus(Archive::ReadIterator &source) : GameNetworkMessage("LoginClusterStatus")
{
    init();
    unpack(source);
}
void LoginClusterStatus::init() { addVariable(m_data); }

// ---- EnumerateCharacterId -----------------------------------------------------------------------------------------
EnumerateCharacterId::EnumerateCharacterId(const std::vector<Chardata> &data) : GameNetworkMessage("EnumerateCharacterId"), m_data(data)
{
    init();
}
EnumerateCharacterId::EnumerateCharacterId(Archive::ReadIterator &source) : GameNetworkMessage("EnumerateCharacterId")
{
    init();
    unpack(source);
}
void EnumerateCharacterId::init() { addVariable(m_data); }

// ---- ClientPermissionsMessage -------------------------------------------------------------------------------------
ClientPermissionsMessage::ClientPermissionsMessage(bool canLogin, bool canCreateRegularCharacter, bool canCreateJediCharacter)
    : GameNetworkMessage("ClientPermissionsMessage"),
      m_canLogin(canLogin),
      m_canCreateRegularCharacter(canCreateRegularCharacter),
      m_canCreateJediCharacter(canCreateJediCharacter)
{
    init();
}
ClientPermissionsMessage::ClientPermissionsMessage(Archive::ReadIterator &source) : GameNetworkMessage("ClientPermissionsMessage")
{
    init();
    unpack(source);
}
void ClientPermissionsMessage::init()
{
    addVariable(m_canLogin);
    addVariable(m_canCreateRegularCharacter);
    addVariable(m_canCreateJediCharacter);
}

// ---- CmdStartScene ------------------------------------------------------------------------------------------------
CmdStartScene::CmdStartScene(bool disableWorldSnapshot, int64_t objectId, const std::string &sceneName,
                             const NetworkVector &startPosition, const std::string &templateName, int64_t timeSeconds)
    : GameNetworkMessage("CmdStartScene"),
      m_disableWorldSnapshot(disableWorldSnapshot),
      m_objectId(objectId),
      m_sceneName(sceneName),
      m_startPosition(startPosition),
      m_templateName(templateName),
      m_timeSeconds(timeSeconds)
{
    init();
}
CmdStartScene::CmdStartScene(Archive::ReadIterator &source) : GameNetworkMessage("CmdStartScene")
{
    init();
    unpack(source);
}
void CmdStartScene::init()
{
    addVariable(m_disableWorldSnapshot);
    addVariable(m_objectId);
    addVariable(m_sceneName);
    addVariable(m_startPosition);
    addVariable(m_templateName);
    addVariable(m_timeSeconds);
}
