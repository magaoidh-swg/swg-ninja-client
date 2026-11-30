// CuiLoginManager.h -- the client's view of the login server's answers: the cluster list and its status, the account's avatar list, the permissions of the
// chosen cluster, the ping bookkeeping of the cluster list and the connection to a cluster's connection server.  The login / cluster / avatar selection
// screens read their tables from here.
//
// Globals (all private to the original translation unit): cluster map (std::map<cluster id, ClusterInfo>, node 0x58 bytes: key +0x10, ClusterInfo +0x14)
// ping address map (std::map<NetworkAddress, cluster id>), avatar map (std::map<AvatarInfo, creature>, node 0x48 bytes), avatar count
// the Listener, the ping socket, installed, canCreateRegular, canCreateJedi, ping interval (the
// [ClientUserInterface] connectionServerPingPeriodMs), last ping, connected cluster id, previous cluster id, ping buffer.
//
// Every message the manager sends is a process-wide MessageDispatch::Transceiver<bool, Messages::X> (AvatarListChanged, ClusterStatusChanged
// ClusterListChanged.. ClusterConnection), as in the original.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CUILOGINMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CUILOGINMANAGER_H

#include "NetworkId.h"
#include "Receiver.h"
#include "Unicode.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

class ClientPermissionsMessage;
class EnumerateCharacterId;
class LoginClusterStatus;
class LoginEnumCluster;

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// The ping bookkeeping of one cluster (0x14 bytes: window +0 / history map +4 / average +8 / success ratio +0xc / dirty +0x10 / enabled +0x11).
// Every ping sends a 4 byte token (the low 32 bits of the millisecond clock); the response echoes it.  The window holds the last `window` pings.
class CuiLoginManagerPingTracker
{
public:
    explicit CuiLoginManagerPingTracker(int window);
    int getWindow() const { return m_window; }
    uint32_t startPing(int64_t nowMs);                              // drops the oldest entry when the window is full, records `now`, returns it
    // the response for the ping started at `sentTime`; Warning "Got a stale ping (%d) response" for an unknown token, "Time fold!" when `now` is
    // before it
    void recordResponse(uint32_t sentTime, int64_t nowMs);
    void recompute();                                               // the average accumulates onto the previous one, as in the original
    uint32_t getAverageMs();
    float getSuccessRatio();
    // ratio * (2000 - min(average, 2000)) * 0.0005, in [0, 1]
    float getScore();
    void setEnabled(bool b) { m_enabled = b; }
    bool isEnabled() const { return m_enabled; }
    bool isDirty() const { return m_dirty; }
    size_t getSampleCount() const { return m_history.size(); }

private:
    int m_window;                                                   // +0
    std::map<uint32_t, uint32_t> m_history;                         // +4: sent time -> response time (0 = none yet)
    uint32_t m_average;                                             // +8
    float m_ratio;                                                  // +0xc
    bool m_dirty;                                                   // +0x10
    bool m_enabled;                                                 // +0x11
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// CuiLoginManager::ClusterInfo (0x44 bytes)
class CuiLoginManagerClusterInfo
{
public:
    CuiLoginManagerClusterInfo();
    CuiLoginManagerClusterInfo(uint32_t id, const std::string &name);
    CuiLoginManagerClusterInfo(const CuiLoginManagerClusterInfo &rhs);  // deep copy of the ping tracker
    CuiLoginManagerClusterInfo &operator=(const CuiLoginManagerClusterInfo &rhs);

    void setAddress(const std::string &address);                    // drops the cached connection address
    void setPort(unsigned short p);
    void setPingPort(unsigned short p);
    unsigned short getPort() const { return port; }
    unsigned short getPingPort() const { return pingPort; }
    // the (address, port) pairs of the connection and ping servers (the original creates the resolved NetworkAddress lazily)
    std::pair<std::string, unsigned short> getConnectionAddress() const { return std::make_pair(address, port); }
    std::pair<std::string, unsigned short> getPingAddress() const { return std::make_pair(address, pingPort); }

    uint32_t id;                    // +0
    std::string name;               // +4
    bool online;                    // +0x10  status != down
    bool loading;                   // +0x11  status == loading
    bool locked;                    // +0x12  status == locked
    bool dontRecommend;             // +0x13
    uint32_t populationOnline;      // +0x14
    int32_t populationOnlineStatus; // +0x18
    int32_t unknown1c;              // 0x1c  (always set to 0)
    int32_t avatarCount;            // 0x20  the account's avatars on this cluster (increment, decrements)
    int32_t timeZone;               // +0x24  (the status message's timeZone)
    std::string address;            // +0x28
    unsigned short port;            // +0x34
    unsigned short pingPort;        // +0x36
    CuiLoginManagerPingTracker ping;   // +0x38
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// CuiLoginManagerAvatarInfo (0x30 bytes)
class CuiLoginManagerAvatarInfo
{
public:
    CuiLoginManagerAvatarInfo() : clusterId(0) {}
    CuiLoginManagerAvatarInfo(uint32_t cluster, const NetworkId &id) : networkId(id), clusterId(cluster) {}

    // ordered by cluster id (unsigned), then by network id (signed 64 bit)
    bool operator<(const CuiLoginManagerAvatarInfo &rhs) const;
    // empty name / template / planet, network id NetworkId::cms_invalid, cluster id 0
    void clear();

    Unicode::String name;           // +0
    std::string templateName;       // +0xc  the client (shared_) template of the avatar's object
    NetworkId networkId;            // +0x18
    uint32_t clusterId;             // +0x20
    std::string planet;             // +0x24 the planet the avatar was last on ("" = unknown)
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------
namespace CuiLoginManager
{
    typedef CuiLoginManagerClusterInfo ClusterInfo;
    typedef CuiLoginManagerAvatarInfo AvatarInfo;

    struct Messages
    {
        struct ClusterListChanged {};      // "Transceiver<bool, ClusterListChanged>"
        struct ClusterStatusChanged {};
        struct AvatarListChanged {};
        struct ClusterConnection {};       // bool: the connection server allows the login
    };

    // the Listener is connected to GameNetwork's LoginEnumCluster / LoginClusterStatus / EnumerateCharacterId / ClientPermissionsMessage
    // ConnectionServerConnectionClosed messages; its receiveMessage parses the payload ByteStream of a MessageDispatch::Message<Archive::ByteStream>
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener();
        virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    };

    void install();
    void remove();
    bool isInstalled();
    Listener *getListener();

    // ---- the four handlers of the Listener (the parsed message) ------------------------------------------------------------------------------------------
    void receiveClusterList(const LoginEnumCluster &message);       // ClusterListChanged
    void receiveClusterStatus(const LoginClusterStatus &message);   // ClusterStatusChanged
    void receiveAvatarList(const EnumerateCharacterId &message);    // AvatarListChanged
    void receiveClientPermissions(const ClientPermissionsMessage &message);   // ClusterConnection(canLogin)

    // ---- lookups --------------------------------------------------------------------------------------------------------------------------------------------
    ClusterInfo *findClusterInfo(uint32_t clusterId);
    uint32_t findClusterIdByName(const std::string &name);          // case-insensitive; 0 = none
    AvatarInfo *findAvatarInfo(uint32_t clusterId, const Unicode::String &name);   // case-insensitive name
    std::string getClientTemplateName(uint32_t serverTemplateCrc);  // "a/b/c.iff" -> "a/b/shared_c.iff" through the crc string table

    // ---- avatars --------------------------------------------------------------------------------------------------------------------------------------------
    // registers a newly created avatar on the connected cluster (the creature's name / template are passed in)
    void addAvatar(const Unicode::String &name, const std::string &templateName, const NetworkId &id);
    void removeAvatar(const AvatarInfo &avatar);
    // the preview creature of an avatar (created and cached on first use); null for an unknown avatar (Warning "Request for invalid avatar id %s")
    void *getCreature(uint32_t clusterId, const NetworkId &id);
    // builds the preview CreatureObject of an avatar: the client template is created, the name set, the detail levels preloaded, then the cached avatar file
    // (CuiCachedAvatarManager::load) is applied or, without one, the species' default loadout is equipped and the result saved.  `planetOut` receives the cached planet.
    // Null (with the Warning of the original) when the template cannot be created or is not a creature.
    void *createCreature(const AvatarInfo &avatar, std::string &planetOut);
    void destroyCreatures();
    void createSimulatedClusters();                                 // single player: 15 made-up clusters

    // ---- copies for the screens -----------------------------------------------------------------------------------------------------------------------
    void getClusters(std::vector<ClusterInfo> &out);
    void getAvatars(std::vector<AvatarInfo> &out);                  // ordered by cluster id, network id
    int getAvatarCount();
    int getClusterCount();
    bool canCreateCharacter();
    bool canCreateRegularCharacter();                               // permission, or single player
    bool canCreateJediCharacter();

    // ---- the connection ---------------------------------------------------------------------------------------------------------------------------------
    void connectToCluster(const ClusterInfo &cluster);
    void disconnectFromCluster();
    uint32_t getConnectedClusterId();
    const std::string &getConnectedClusterName();
    uint32_t getPreviousClusterId();
    std::string getSessionId();                                     // "" = none; [Station] sessionId
    void onConnectionServerConnectionChanged(bool connected);       // MyCallback: forgets the connected cluster when the connection is gone

    // ---- pings ----------------------------------------------------------------------------------------------------------------------------------------------
    void update();                                                  // reads the ping responses, sends new pings every connectionServerPingPeriodMs
    void sendPings();
    void sendPing(ClusterInfo &cluster);
    void setPingEnabled(bool enabled);                              // all clusters; disablePings is setPingEnabled(false)
    void setPingEnabled(uint32_t clusterId, bool enabled);
    void disablePings();
}

#endif
