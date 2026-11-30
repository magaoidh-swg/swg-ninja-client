// CuiSelfTestServer.h -- TEST-ONLY login server and connection server on 127.0.0.1 for `SwgClient_r --cui --cui-selftest-server` (no real server, no real account).
// It speaks the real protocol through the SOE UdpLibrary server role and the reconstructed messages: LoginClientId -> LoginClientToken, LoginEnumCluster,
// LoginClusterStatus, EnumerateCharacterId; ClientIdMsg -> ClientPermissionsMessage; SelectCharacter -> recorded (nothing follows: the run ends at the character selection).
// The user name and the password the self test types are the dummy values below; the server only records whether they arrived unchanged (never the text).
#ifndef SWG_SWGCLIENT_CUISELFTESTSERVER_H
#define SWG_SWGCLIENT_CUISELFTESTSERVER_H

#include <cstdint>
#include <memory>

class CuiSelfTestServer
{
public:
    static const char *const kUserName;          // typed by the self test
    static const char *const kPassword;          // dummy, typed by the self test
    static const int64_t kAvatarNetworkId;       // the one character of the account

    CuiSelfTestServer();
    ~CuiSelfTestServer();
    bool isValid() const;
    unsigned short loginPort() const;
    unsigned short connectionServerPort() const;
    void update();                               // pumps both sockets

    bool loginIdArrived() const;                 // LoginClientId received
    bool loginIdMatched() const;                 // ... with the dummy user name and password and the network version of the client
    bool clientIdArrived() const;                // ClientIdMsg received on the connection server with the token the login server issued
    bool selectCharacterArrived() const;
    int64_t selectedNetworkId() const;
    int deletesArrived() const;                  // DeleteCharacterMessage received (never sent by the script)

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

#endif
