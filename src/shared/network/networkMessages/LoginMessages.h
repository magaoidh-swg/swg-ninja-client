// LoginMessages.h -- the first messages of the login / connection-server handshake.
//
#ifndef SWG_NETWORKMESSAGES_LOGINMESSAGES_H
#define SWG_NETWORKMESSAGES_LOGINMESSAGES_H

#include "GameNetworkMessage.h"

#include <cstdint>
#include <string>

// The network version string of the 2005 client (global, literal).
extern const char *const kNetworkVersionId; // "20050408-18:00"

class LoginClientId : public GameNetworkMessage
{
public:
    LoginClientId(const std::string &id, const std::string &key, const std::string &version);
    explicit LoginClientId(Archive::ReadIterator &source);
    const std::string &getId() const { return m_id.get(); }
    const std::string &getKey() const { return m_key.get(); }
    const std::string &getVersion() const { return m_version.get(); }

private:
    void init();
    Archive::AutoVariable<std::string> m_id;
    Archive::AutoVariable<std::string> m_key;
    Archive::AutoVariable<std::string> m_version;
};

class LoginClientToken : public GameNetworkMessage
{
public:
    LoginClientToken(const Archive::ByteStream &token, uint32_t stationId, const std::string &username);
    explicit LoginClientToken(Archive::ReadIterator &source);
    const Archive::ByteStream &getToken() const { return m_token.get(); }
    uint32_t getStationId() const { return m_stationId.get(); }
    const std::string &getUsername() const { return m_username.get(); }

private:
    void init();
    Archive::AutoVariable<Archive::ByteStream> m_token;
    Archive::AutoVariable<uint32_t> m_stationId;
    Archive::AutoVariable<std::string> m_username;
};

class ClientIdMsg : public GameNetworkMessage
{
public:
    ClientIdMsg(uint32_t gameBitsToClear, const Archive::ByteStream &token, const std::string &version);
    explicit ClientIdMsg(Archive::ReadIterator &source);
    uint32_t getGameBitsToClear() const { return m_gameBitsToClear.get(); }
    const Archive::ByteStream &getToken() const { return m_token.get(); }
    const std::string &getVersion() const { return m_version.get(); }

private:
    void init();
    Archive::AutoVariable<uint32_t> m_gameBitsToClear;
    Archive::AutoVariable<Archive::ByteStream> m_token;
    Archive::AutoVariable<std::string> m_version;
};

class SelectCharacter : public GameNetworkMessage
{
public:
    explicit SelectCharacter(int64_t networkId);
    explicit SelectCharacter(Archive::ReadIterator &source);
    int64_t getId() const { return m_id.get(); }

private:
    Archive::AutoVariable<int64_t> m_id;
};

class ErrorMessage : public GameNetworkMessage
{
public:
    ErrorMessage(const std::string &errorName, const std::string &description, bool fatal);
    explicit ErrorMessage(Archive::ReadIterator &source);
    const std::string &getErrorName() const { return m_errorName.get(); }
    const std::string &getDescription() const { return m_description.get(); }
    bool getFatal() const { return m_fatal.get(); }

private:
    void init();
    Archive::AutoVariable<std::string> m_errorName;
    Archive::AutoVariable<std::string> m_description;
    Archive::AutoVariable<bool> m_fatal;
};

class CmdSceneReady : public GameNetworkMessage
{
public:
    CmdSceneReady() : GameNetworkMessage("CmdSceneReady") {}
    explicit CmdSceneReady(Archive::ReadIterator &source) : GameNetworkMessage("CmdSceneReady") { unpack(source); }
};

#endif
