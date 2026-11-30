// LoginMessages.cpp -- see LoginMessages.h.
#include "LoginMessages.h"

const char *const kNetworkVersionId = "20050408-18:00";

LoginClientId::LoginClientId(const std::string &id, const std::string &key, const std::string &version)
    : GameNetworkMessage("LoginClientId"), m_id(id), m_key(key), m_version(version)
{
    init();
}

LoginClientId::LoginClientId(Archive::ReadIterator &source) : GameNetworkMessage("LoginClientId")
{
    init();
    unpack(source);
}

void LoginClientId::init()
{
    addVariable(m_id);
    addVariable(m_key);
    addVariable(m_version);
}

LoginClientToken::LoginClientToken(const Archive::ByteStream &token, uint32_t stationId, const std::string &username)
    : GameNetworkMessage("LoginClientToken"), m_token(token), m_stationId(stationId), m_username(username)
{
    init();
}

LoginClientToken::LoginClientToken(Archive::ReadIterator &source) : GameNetworkMessage("LoginClientToken")
{
    init();
    unpack(source);
}

void LoginClientToken::init()
{
    addVariable(m_token);
    addVariable(m_stationId);
    addVariable(m_username);
}

ClientIdMsg::ClientIdMsg(uint32_t gameBitsToClear, const Archive::ByteStream &token, const std::string &version)
    : GameNetworkMessage("ClientIdMsg"), m_gameBitsToClear(gameBitsToClear), m_token(token), m_version(version)
{
    init();
}

ClientIdMsg::ClientIdMsg(Archive::ReadIterator &source) : GameNetworkMessage("ClientIdMsg")
{
    init();
    unpack(source);
}

void ClientIdMsg::init()
{
    addVariable(m_gameBitsToClear);
    addVariable(m_token);
    addVariable(m_version);
}

SelectCharacter::SelectCharacter(int64_t networkId) : GameNetworkMessage("SelectCharacter"), m_id(networkId)
{
    addVariable(m_id);
}

SelectCharacter::SelectCharacter(Archive::ReadIterator &source) : GameNetworkMessage("SelectCharacter")
{
    addVariable(m_id);
    unpack(source);
}

ErrorMessage::ErrorMessage(const std::string &errorName, const std::string &description, bool fatal)
    : GameNetworkMessage("ErrorMessage"), m_errorName(errorName), m_description(description), m_fatal(fatal)
{
    init();
}

ErrorMessage::ErrorMessage(Archive::ReadIterator &source) : GameNetworkMessage("ErrorMessage")
{
    init();
    unpack(source);
}

void ErrorMessage::init()
{
    addVariable(m_errorName);
    addVariable(m_description);
    addVariable(m_fatal);
}
