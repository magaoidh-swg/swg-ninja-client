// ClientLoginMessages.h -- server->client messages of the login server / connection server phase before the world
// loads, plus the small client->server helpers observed in the same phase (lag probes).
//
#ifndef SWG_NETWORKMESSAGES_CLIENTLOGINMESSAGES_H
#define SWG_NETWORKMESSAGES_CLIENTLOGINMESSAGES_H

#include "GameNetworkMessage.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// ---- element types (put/get found by ADL) ------------------------------------------------------------------------
struct LoginEnumCluster_ClusterData
{
    uint32_t clusterId = 0;
    std::string clusterName;
    int32_t timeZone = 0;
};
void put(Archive::ByteStream &target, const LoginEnumCluster_ClusterData &d);
void get(Archive::ReadIterator &source, LoginEnumCluster_ClusterData &d);

struct LoginClusterStatus_ClusterData
{
    enum Status { S_down, S_loading, S_up, S_locked, S_restricted, S_full };
    uint32_t clusterId = 0;
    std::string connectionServerAddress;
    uint16_t connectionServerPort = 0;
    uint16_t connectionServerPingPort = 0;
    int32_t populationOnline = 0;
    int32_t populationOnlineStatus = 0;
    int32_t maxCharactersPerAccount = 0;
    int32_t timeZone = 0;
    int32_t status = 0;
    bool dontRecommend = false;
};
void put(Archive::ByteStream &target, const LoginClusterStatus_ClusterData &d);
void get(Archive::ReadIterator &source, LoginClusterStatus_ClusterData &d);

struct EnumerateCharacterId_Chardata
{
    std::u16string name;
    uint32_t objectTemplateId = 0;
    int64_t networkId = 0;
    uint32_t clusterId = 0;
    int32_t characterType = 0; // capture: 1 = regular character
};
void put(Archive::ByteStream &target, const EnumerateCharacterId_Chardata &d);
void get(Archive::ReadIterator &source, EnumerateCharacterId_Chardata &d);

struct NetworkVector
{
    float x = 0, y = 0, z = 0;
};
void put(Archive::ByteStream &target, const NetworkVector &v);
void get(Archive::ReadIterator &source, NetworkVector &v);

// ---- login server -> client ---------------------------------------------------------------------------------------
class LoginEnumCluster : public GameNetworkMessage
{
public:
    typedef LoginEnumCluster_ClusterData ClusterData;
    LoginEnumCluster(const std::vector<ClusterData> &data, int32_t maxCharactersPerAccount);
    explicit LoginEnumCluster(Archive::ReadIterator &source);
    const std::vector<ClusterData> &getData() const { return m_data.get(); }
    int32_t getMaxCharactersPerAccount() const { return m_maxCharactersPerAccount.get(); }

private:
    void init();
    Archive::AutoArray<ClusterData> m_data;
    Archive::AutoVariable<int32_t> m_maxCharactersPerAccount;
};

class LoginClusterStatus : public GameNetworkMessage
{
public:
    typedef LoginClusterStatus_ClusterData ClusterData;
    explicit LoginClusterStatus(const std::vector<ClusterData> &data);
    explicit LoginClusterStatus(Archive::ReadIterator &source);
    const std::vector<ClusterData> &getData() const { return m_data.get(); }

private:
    void init();
    Archive::AutoArray<ClusterData> m_data;
};

class EnumerateCharacterId : public GameNetworkMessage
{
public:
    typedef EnumerateCharacterId_Chardata Chardata;
    explicit EnumerateCharacterId(const std::vector<Chardata> &data);
    explicit EnumerateCharacterId(Archive::ReadIterator &source);
    const std::vector<Chardata> &getData() const { return m_data.get(); }

private:
    void init();
    Archive::AutoArray<Chardata> m_data;
};

// ---- connection server -> client ----------------------------------------------------------------------------------
class ClientPermissionsMessage : public GameNetworkMessage
{
public:
    ClientPermissionsMessage(bool canLogin, bool canCreateRegularCharacter, bool canCreateJediCharacter);
    explicit ClientPermissionsMessage(Archive::ReadIterator &source);
    bool getCanLogin() const { return m_canLogin.get(); }
    bool getCanCreateRegularCharacter() const { return m_canCreateRegularCharacter.get(); }
    bool getCanCreateJediCharacter() const { return m_canCreateJediCharacter.get(); }

private:
    void init();
    Archive::AutoVariable<bool> m_canLogin;
    Archive::AutoVariable<bool> m_canCreateRegularCharacter;
    Archive::AutoVariable<bool> m_canCreateJediCharacter;
};

class CmdStartScene : public GameNetworkMessage
{
public:
    CmdStartScene(bool disableWorldSnapshot, int64_t objectId, const std::string &sceneName,
                  const NetworkVector &startPosition, const std::string &templateName, int64_t timeSeconds);
    explicit CmdStartScene(Archive::ReadIterator &source);
    bool getDisableWorldSnapshot() const { return m_disableWorldSnapshot.get(); }
    int64_t getObjectId() const { return m_objectId.get(); }
    const std::string &getSceneName() const { return m_sceneName.get(); }
    const NetworkVector &getStartPosition() const { return m_startPosition.get(); }
    const std::string &getTemplateName() const { return m_templateName.get(); }
    int64_t getTimeSeconds() const { return m_timeSeconds.get(); }

private:
    void init();
    Archive::AutoVariable<bool> m_disableWorldSnapshot;
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoVariable<std::string> m_sceneName;
    Archive::AutoVariable<NetworkVector> m_startPosition;
    Archive::AutoVariable<std::string> m_templateName;
    Archive::AutoVariable<int64_t> m_timeSeconds;
};

// One-value messages (GenericValueTypeMessage<T> in the original): type, then the value.
template <typename T>
class GenericValueTypeMessage : public GameNetworkMessage
{
public:
    GenericValueTypeMessage(const char *name, const T &value) : GameNetworkMessage(name), m_value(value) { addVariable(m_value); }
    GenericValueTypeMessage(const char *name, Archive::ReadIterator &source) : GameNetworkMessage(name)
    {
        addVariable(m_value);
        unpack(source);
    }
    const T &getValue() const { return m_value.get(); }

private:
    Archive::AutoVariable<T> m_value;
};

// Named one-value messages seen in this phase (names are the exe's message strings).
class ParametersMessage : public GenericValueTypeMessage<int32_t> // weatherUpdateInterval
{
public:
    explicit ParametersMessage(int32_t weatherUpdateInterval) : GenericValueTypeMessage<int32_t>("ParametersMessage", weatherUpdateInterval) {}
    explicit ParametersMessage(Archive::ReadIterator &s) : GenericValueTypeMessage<int32_t>("ParametersMessage", s) {}
};
class ServerTimeMessage : public GenericValueTypeMessage<int64_t> // galactic time
{
public:
    explicit ServerTimeMessage(int64_t time) : GenericValueTypeMessage<int64_t>("ServerTimeMessage", time) {}
    explicit ServerTimeMessage(Archive::ReadIterator &s) : GenericValueTypeMessage<int64_t>("ServerTimeMessage", s) {}
};
// Other single-value messages are used as GenericValueTypeMessage<T>(name, value):
//   "ChatServerStatus" (bool), "ClientInactivityMessage" (bool), "ConnectPlayerMessage" (u32 stationId),
//   "ConnectPlayerResponseMessage" (i32 result), "LagReport" (std::pair<int32_t,int32_t> = connectionServerLag, gameServerLag).
// Empty messages: GameNetworkMessage("LagRequest"), ("ConnectionServerLagResponse"), ("GameServerLagResponse").

#endif
