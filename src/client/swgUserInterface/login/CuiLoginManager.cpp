// CuiLoginManager.cpp -- see CuiLoginManager.h.
#include "CuiLoginManager.h"

#include "ByteStream.h"
#include "ClientLoginMessages.h"
#include "CuiCachedAvatarManager.h"
#include "Fatal.h"
#include "Message.h"
#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>
#include <memory>

namespace
{
    typedef CuiLoginManagerClusterInfo ClusterInfo;
    typedef CuiLoginManagerAvatarInfo AvatarInfo;
    typedef std::map<uint32_t, ClusterInfo> ClusterMap;
    typedef std::map<std::pair<std::string, unsigned short>, uint32_t> PingMap;   // ping server address -> cluster id
    typedef std::map<AvatarInfo, void *> AvatarMap;                           // avatar -> preview creature

    ClusterMap s_clusters;
    PingMap s_pingAddresses;
    AvatarMap s_avatars;
    std::unique_ptr<CuiLoginManager::Listener> s_listener;
    bool s_installed = false;
    bool s_canCreateRegular = false;
    bool s_canCreateJedi = false;
    uint32_t s_connectedClusterId = 0;
    uint32_t s_previousClusterId = 0;
    uint32_t s_pingIntervalMs = 1000;
    uint32_t s_lastPingMs = 0;
    std::string s_noClusterName;                                              // the empty name returns

    SwgCuiLoginHost::Services &host() { return SwgCuiLoginHost::services(); }

    uint32_t nowMs()
    {
        return host().getTimeMs ? static_cast<uint32_t>(host().getTimeMs()) : 0u;
    }

    bool singlePlayer() { return host().getSinglePlayer && host().getSinglePlayer(); }

    unsigned char lowerAscii(unsigned c)                                      // towlower in the C locale
    {
        return static_cast<unsigned char>((c >= 'A' && c <= 'Z') ? c + 32 : c);
    }

    char lowerNarrow(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }

    // the process-wide transceivers the original emits through
    template <typename Id> void emit(bool value)
    {
        MessageDispatch::Transceiver<bool, Id> transceiver;
        transceiver.emitMessage(value);
    }

    void clearPingAddresses() { s_pingAddresses.clear(); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ping tracker
CuiLoginManagerPingTracker::CuiLoginManagerPingTracker(int window)
: m_window(window), m_average(0), m_ratio(0.0f), m_dirty(false), m_enabled(true)
{
}

uint32_t CuiLoginManagerPingTracker::startPing(int64_t nowMs)
{
    if (m_window == 0)                                                       // a zero window records nothing: token 0, the history stays clean
        return 0;
    if (static_cast<int>(m_history.size()) == m_window)                     // the window is full: the oldest entry goes
        m_history.erase(m_history.begin());
    const uint32_t now = static_cast<uint32_t>(nowMs);
    m_history[now] = 0;
    m_dirty = true;
    return now;
}

void CuiLoginManagerPingTracker::recordResponse(uint32_t sentTime, int64_t nowMs)
{
    std::map<uint32_t, uint32_t>::iterator it = m_history.find(sentTime);
    if (it == m_history.end())
    {
        Warning("Got a stale ping (%d) response", static_cast<int>(sentTime));
        return;
    }
    const uint32_t now = static_cast<uint32_t>(nowMs);
    if (now < sentTime)
    {
        Warning("Time fold!");
        return;
    }
    it->second = now;
    m_dirty = true;
}

void CuiLoginManagerPingTracker::recompute()
{
    uint32_t responded = 0;
    bool lastHasResponse = false;
    for (std::map<uint32_t, uint32_t>::const_iterator it = m_history.begin(); it != m_history.end(); ++it)
    {
        lastHasResponse = it->second != 0;
        if (lastHasResponse)
        {
            ++responded;
            m_average += it->second - it->first;                           // accumulates onto the previous average
        }
    }
    if (responded != 0)
        m_average /= responded;
    else
        m_average = 0;
    const int size = static_cast<int>(m_history.size());
    if (size != 0)
    {
        if (!lastHasResponse)
            ++responded;                                                  // the newest ping may still be on its way: it does not count as lost
        m_dirty = false;
        m_ratio = static_cast<float>(static_cast<int>(responded * 1000) / size) * 0.001f;
        return;
    }
    m_ratio = 0.0f;
    m_dirty = false;
}

uint32_t CuiLoginManagerPingTracker::getAverageMs()
{
    if (m_dirty)
        recompute();
    return m_average;
}

float CuiLoginManagerPingTracker::getSuccessRatio()
{
    if (m_dirty)
        recompute();
    return m_ratio;
}

float CuiLoginManagerPingTracker::getScore()
{
    if (m_dirty)
        recompute();
    const uint32_t average = m_average;
    if (m_dirty)
        recompute();
    uint32_t clamped = 2000;
    if (average < 2000)
        clamped = average;
    // The retail client runs the x87 unit at 24 bit precision (control word 0x27f, see AudioMath.h), so fld/fimul/fmul with the float constant
    // (0.0005f) round to a float after every step: ratio * (float)(2000 - clamped) * 0.0005f
    float score = m_ratio * static_cast<float>(static_cast<int>(2000 - clamped));
    score = score * 0.0005f;
    return score;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// cluster info
CuiLoginManagerClusterInfo::CuiLoginManagerClusterInfo()
: id(0), online(false), loading(false), locked(false), dontRecommend(false), populationOnline(0), populationOnlineStatus(0), unknown1c(0), avatarCount(0),
  timeZone(0), port(0), pingPort(0), ping(SwgCuiLoginConfig::get().connectionServerPingWindow)
{
}

CuiLoginManagerClusterInfo::CuiLoginManagerClusterInfo(uint32_t clusterId, const std::string &clusterName)
: id(clusterId), name(clusterName), online(false), loading(false), locked(false), dontRecommend(false), populationOnline(0), populationOnlineStatus(0), unknown1c(0),
  avatarCount(0), timeZone(0), port(0), pingPort(0), ping(SwgCuiLoginConfig::get().connectionServerPingWindow)
{
}

CuiLoginManagerClusterInfo::CuiLoginManagerClusterInfo(const CuiLoginManagerClusterInfo &rhs) = default;     // the ping tracker is copied by value

CuiLoginManagerClusterInfo &CuiLoginManagerClusterInfo::operator=(const CuiLoginManagerClusterInfo &rhs)
{
    if (this != &rhs)
    {
        id = rhs.id;
        name = rhs.name;
        setAddress(rhs.address);
        setPort(rhs.port);
        setPingPort(rhs.pingPort);
        online = rhs.online;
        loading = rhs.loading;
        locked = rhs.locked;
        dontRecommend = rhs.dontRecommend;
        populationOnline = rhs.populationOnline;
        populationOnlineStatus = rhs.populationOnlineStatus;
        unknown1c = rhs.unknown1c;
        avatarCount = rhs.avatarCount;
        timeZone = rhs.timeZone;
        ping = rhs.ping;
    }
    return *this;
}

void CuiLoginManagerClusterInfo::setAddress(const std::string &a) { address = a; }
void CuiLoginManagerClusterInfo::setPort(unsigned short p) { port = p; }
void CuiLoginManagerClusterInfo::setPingPort(unsigned short p) { pingPort = p; }

bool CuiLoginManagerAvatarInfo::operator<(const CuiLoginManagerAvatarInfo &rhs) const
{
    if (clusterId < rhs.clusterId)
        return true;
    if (clusterId == rhs.clusterId)
    {
        if (networkId.getValue() < rhs.networkId.getValue())
            return true;
    }
    return false;
}

void CuiLoginManagerAvatarInfo::clear()
{
    name.clear();
    templateName.clear();
    networkId = NetworkId();
    clusterId = 0;
    planet.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the Listener
CuiLoginManager::Listener::Listener() : MessageDispatch::Receiver() {}

void CuiLoginManager::Listener::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
    const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
    const unsigned long type = message.getType();
    if (type == MessageDispatch::MessageBase::makeMessageTypeFromString("LoginEnumCluster"))
    {
        if (!payload)
            return;
        Archive::ReadIterator ri = payload->getValue().begin();
        const LoginEnumCluster m(ri);
        receiveClusterList(m);
    }
    else if (type == MessageDispatch::MessageBase::makeMessageTypeFromString("LoginClusterStatus"))
    {
        if (!payload)
            return;
        Archive::ReadIterator ri = payload->getValue().begin();
        const LoginClusterStatus m(ri);
        receiveClusterStatus(m);
    }
    else if (type == MessageDispatch::MessageBase::makeMessageTypeFromString("EnumerateCharacterId"))
    {
        if (!payload)
            return;
        Archive::ReadIterator ri = payload->getValue().begin();
        const EnumerateCharacterId m(ri);
        receiveAvatarList(m);
    }
    else if (type == MessageDispatch::MessageBase::makeMessageTypeFromString("ClientPermissionsMessage"))
    {
        if (!payload)
            return;
        Archive::ReadIterator ri = payload->getValue().begin();
        const ClientPermissionsMessage m(ri);
        receiveClientPermissions(m);
    }
    // "ConnectionServerConnectionClosed" is connected too but ignored by the listener (the MyCallback reacts to the transceiver instead)
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiLoginManager::install()
{
    s_listener.reset(new Listener());
    s_listener->connectToMessage("LoginEnumCluster");
    s_listener->connectToMessage("LoginClusterStatus");
    s_listener->connectToMessage("EnumerateCharacterId");
    s_listener->connectToMessage("ClientPermissionsMessage");
    s_listener->connectToMessage("ConnectionServerConnectionClosed");
    // the UDP ping socket is created and bound by the host (pingSocket* hooks)
    s_connectedClusterId = 0;
    s_installed = true;
    s_pingIntervalMs = static_cast<uint32_t>(SwgCuiLoginConfig::get().connectionServerPingPeriodMs);
    // the MyCallback (OwnedTransceiver<bool, GameNetwork::Messages::ConnectionServerConnectionChanged>) is connected by the application, which
    // calls onConnectionServerConnectionChanged()
}

void CuiLoginManager::remove()
{
    s_listener.reset();
    clearPingAddresses();
    s_clusters.clear();
    destroyCreatures();
    s_avatars.clear();
    s_installed = false;
}

bool CuiLoginManager::isInstalled()
{
    return s_installed;
}

CuiLoginManager::Listener *CuiLoginManager::getListener()
{
    return s_listener.get();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiLoginManager::receiveClusterList(const LoginEnumCluster &message)
{
    if (!s_clusters.empty())
    {
        s_clusters.clear();
        clearPingAddresses();
    }
    const std::vector<LoginEnumCluster::ClusterData> &data = message.getData();
    for (size_t i = 0; i < data.size(); ++i)
    {
        const ClusterInfo info(data[i].clusterId, data[i].clusterName);
        ClusterMap::iterator it = s_clusters.find(data[i].clusterId);
        if (it == s_clusters.end())
            it = s_clusters.insert(std::make_pair(data[i].clusterId, ClusterInfo())).first;   // a default pair (id 0) is inserted, then assigned below
        it->second = info;
    }
    emit<Messages::ClusterListChanged>(true);
}

void CuiLoginManager::receiveClusterStatus(const LoginClusterStatus &message)
{
    const std::vector<LoginClusterStatus::ClusterData> &data = message.getData();
    if (data.empty())
        return;
    for (ClusterMap::iterator it = s_clusters.begin(); it != s_clusters.end(); ++it)
        it->second.online = false;                                             // node +0x24
    clearPingAddresses();
    for (size_t i = 0; i < data.size(); ++i)
    {
        const LoginClusterStatus::ClusterData &d = data[i];
        if (d.status == 0)
            continue;
        ClusterMap::iterator it = s_clusters.find(d.clusterId);
        if (it == s_clusters.end())
        {
            Warning("Received cluster status for unknown cluster %d, [%s:%d]", static_cast<int>(d.clusterId), d.connectionServerAddress.c_str(),
                    static_cast<int>(d.connectionServerPort));
            continue;
        }
        ClusterInfo &c = it->second;
        c.online = d.status != 0;
        c.loading = d.status == 1;
        c.locked = d.status == 3;
        c.dontRecommend = d.dontRecommend;
        c.setAddress(d.connectionServerAddress);
        c.setPort(d.connectionServerPort);
        c.setPingPort(d.connectionServerPingPort);
        c.populationOnline = static_cast<uint32_t>(d.populationOnline);
        c.populationOnlineStatus = d.populationOnlineStatus;
        c.unknown1c = 0;
        c.timeZone = d.timeZone;
        // the ping address (address, pingPort) -> cluster id
        s_pingAddresses[c.getPingAddress()] = d.clusterId;
    }
    // clusters the message does not mention are cleared
    for (ClusterMap::iterator it = s_clusters.begin(); it != s_clusters.end(); ++it)
    {
        bool mentioned = false;
        for (size_t i = 0; i < data.size(); ++i)
            if (data[i].clusterId == it->first)
            {
                mentioned = true;
                break;
            }
        if (mentioned)
            continue;
        ClusterInfo &c = it->second;
        c.online = false;
        c.loading = false;
        c.locked = false;
        c.dontRecommend = false;
        c.setAddress(std::string());
        c.setPort(0);
        c.setPingPort(0);
        c.populationOnline = 0;
        c.populationOnlineStatus = 0;
    }
    emit<Messages::ClusterStatusChanged>(true);
}

void CuiLoginManager::receiveAvatarList(const EnumerateCharacterId &message)
{
    destroyCreatures();
    s_avatars.clear();
    const std::vector<EnumerateCharacterId::Chardata> &data = message.getData();
    for (size_t i = 0; i < data.size(); ++i)
    {
        const EnumerateCharacterId::Chardata &d = data[i];
        AvatarInfo avatar(d.clusterId, NetworkId(d.networkId));
        avatar.name.assign(d.name.begin(), d.name.end());
        avatar.templateName = getClientTemplateName(d.objectTemplateId);
        ClusterInfo *const cluster = findClusterInfo(d.clusterId);
        if (!cluster)
        {
            Warning("CuiLoginManager Unable to load cluster info for cluster %d, requested by avatar [%s], %s", static_cast<int>(d.clusterId),
                    Unicode::wideToNarrow(avatar.name).c_str(), avatar.networkId.getValueString().c_str());
        }
        else
        {
            avatar.planet = CuiCachedAvatarManager::getCachedPlanet(avatar.networkId, host().getLoginUserName ? host().getLoginUserName() : std::string(), cluster->name);
            ++cluster->avatarCount;
        }
        s_avatars[avatar] = nullptr;
        CuiCachedAvatarManager::setCharacter(avatar.clusterId, avatar.networkId, avatar.name, avatar.planet);
    }
    emit<Messages::AvatarListChanged>(true);
}

void CuiLoginManager::receiveClientPermissions(const ClientPermissionsMessage &message)
{
    s_canCreateRegular = message.getCanCreateRegularCharacter();
    s_canCreateJedi = message.getCanCreateJediCharacter();
    const bool canLogin = message.getCanLogin();
    emit<Messages::ClusterConnection>(canLogin);
    if (!canLogin)
        s_connectedClusterId = 0;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiLoginManager::ClusterInfo *CuiLoginManager::findClusterInfo(uint32_t clusterId)
{
    ClusterMap::iterator it = s_clusters.find(clusterId);
    return it == s_clusters.end() ? nullptr : &it->second;
}

uint32_t CuiLoginManager::findClusterIdByName(const std::string &name)
{
    if (name.empty())
        return 0;
    for (ClusterMap::const_iterator it = s_clusters.begin(); it != s_clusters.end(); ++it)
    {
        const std::string &n = it->second.name;
        if (n.size() == name.size())
        {
            bool same = true;
            for (size_t i = 0; i < n.size(); ++i)
                if (lowerNarrow(n[i]) != lowerNarrow(name[i]))
                {
                    same = false;
                    break;
                }
            if (same)
                return it->second.id;
        }
    }
    return 0;
}

CuiLoginManager::AvatarInfo *CuiLoginManager::findAvatarInfo(uint32_t clusterId, const Unicode::String &name)
{
    for (AvatarMap::iterator it = s_avatars.begin(); it != s_avatars.end(); ++it)
    {
        const AvatarInfo &a = it->first;
        if (a.clusterId != clusterId)
            continue;
        const size_t length = a.name.size();
        if (length == 0 || length != name.size())
            continue;
        bool same = true;
        for (size_t i = 0; i < length; ++i)
            if (lowerAscii(a.name[i]) != lowerAscii(name[i]))
            {
                same = false;
                break;
            }
        if (same)
            return const_cast<AvatarInfo *>(&a);
    }
    return nullptr;
}

std::string CuiLoginManager::getClientTemplateName(uint32_t serverTemplateCrc)
{
    std::string name = host().lookUpObjectTemplateName ? host().lookUpObjectTemplateName(serverTemplateCrc) : std::string();
    if (!host().lookUpObjectTemplateName)
        SwgCuiLoginHost::reportUnimplemented("CuiLoginManager: ObjectTemplateList::lookUp(crc) (hook not installed)");
    // everything up to and including the last '/' stays, "shared_" goes in front of the file name
    const size_t slash = name.find_last_of('/');
    if (name.empty() || slash == std::string::npos)
    {
        Warning("bad template name");
        return std::string();
    }
    return name.substr(0, slash + 1) + "shared_" + name.substr(slash + 1);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiLoginManager::addAvatar(const Unicode::String &name, const std::string &templateName, const NetworkId &id)
{
    AvatarInfo avatar(s_connectedClusterId, id);
    avatar.name = name;
    avatar.templateName = templateName;
    AvatarMap::iterator it = s_avatars.find(avatar);
    if (it == s_avatars.end())
        it = s_avatars.insert(std::make_pair(avatar, static_cast<void *>(nullptr))).first;
    it->second = nullptr;
    emit<Messages::AvatarListChanged>(true);
    if (ClusterInfo *const cluster = findClusterInfo(avatar.clusterId))
        ++cluster->avatarCount;
    CuiCachedAvatarManager::setCharacter(avatar.clusterId, avatar.networkId, avatar.name, std::string());
}

void CuiLoginManager::removeAvatar(const AvatarInfo &avatar)
{
    CuiCachedAvatarManager::removeCharacter(avatar.networkId, avatar.clusterId);
    AvatarMap::iterator it = s_avatars.find(avatar);
    if (it == s_avatars.end())
        return;
    if (ClusterInfo *const cluster = findClusterInfo(avatar.clusterId))
        --cluster->avatarCount;
    if (it->second)
    {
        if (host().destroyAvatarCreature)
            host().destroyAvatarCreature(it->second);
        else
            SwgCuiLoginHost::reportUnimplemented("CuiLoginManager: destroy a preview creature");
    }
    s_avatars.erase(it);
    emit<Messages::AvatarListChanged>(true);
}

void *CuiLoginManager::getCreature(uint32_t clusterId, const NetworkId &id)
{
    AvatarMap::iterator it = s_avatars.find(AvatarInfo(clusterId, id));
    if (it == s_avatars.end())
    {
        Warning("Request for invalid avatar id %s", id.getValueString().c_str());
        return nullptr;
    }
    if (!it->second)
    {
        // the planet of the cached file is stored into the avatar's planet field (node +0x34)
        std::string planet;
        it->second = createCreature(it->first, planet);
        const_cast<AvatarInfo &>(it->first).planet = planet;
    }
    return it->second;
}

void *CuiLoginManager::createCreature(const AvatarInfo &avatar, std::string &planetOut)
{
    if (!host().createObject)
    {
        SwgCuiLoginHost::reportUnimplemented("CuiLoginManager::createCreature (SwgCuiLoginHost::createObject hook not installed)");
        return nullptr;
    }
    void *const object = host().createObject(avatar.templateName);
    if (!object)
    {
        Warning("Unable to create desired creature template: %s", avatar.templateName.c_str());
        return nullptr;
    }
    void *const creature = host().asCreatureObject ? host().asCreatureObject(object) : nullptr;
    if (!creature)
    {
        Warning("Specified template is not a creature: %s", avatar.templateName.c_str());
        if (host().destroyObject)
            host().destroyObject(object);
        return nullptr;
    }
    if (host().createDefaultController)
        host().createDefaultController(creature);                                            // vtable +0x80
    if (host().endBaselines)
        host().endBaselines(object);                                                         // vtable +0x7c
    if (host().setCreatureName)
        host().setCreatureName(creature, avatar.name);
    if (host().preloadDetailLevels)
        host().preloadDetailLevels(creature);
    ClusterInfo *const cluster = findClusterInfo(avatar.clusterId);
    if (!cluster)
    {
        Warning("Attempt to create avatar with no valid cluster %d", static_cast<int>(avatar.clusterId));
        return creature;
    }
    const std::string account = host().getLoginUserName ? host().getLoginUserName() : std::string();
    if (!CuiCachedAvatarManager::load(creature, planetOut, avatar.networkId, account, cluster->name))
    {
        if (host().setupLoadout)
            host().setupLoadout(creature);
        else
            SwgCuiLoginHost::reportUnimplemented("CuiCharacterLoadoutManager::setupLoadout (hook not installed)");
        CuiCachedAvatarManager::save(creature, std::string(), avatar.networkId, account, cluster->name);   // saved with an empty planet
    }
    return creature;
}

void CuiLoginManager::destroyCreatures()
{
    for (AvatarMap::iterator it = s_avatars.begin(); it != s_avatars.end(); ++it)
    {
        if (it->second)
        {
            if (host().destroyAvatarCreature)
                host().destroyAvatarCreature(it->second);
            else
                SwgCuiLoginHost::reportUnimplemented("CuiLoginManager: destroy a preview creature");
        }
        it->second = nullptr;
    }
}

void CuiLoginManager::createSimulatedClusters()
{
    if (!singlePlayer() || !s_clusters.empty())
        return;
    const std::function<int()> random = host().random;
    int a = 0;                                                                  // 0, 3, 6 ... < 45
    for (uint32_t i = 0; a < 0x2d; ++i, a += 3)
    {
        ClusterInfo c;
        c.id = i;
        char text[128];
        std::snprintf(text, sizeof(text), "simulated %d", static_cast<int>(i));
        c.name = text;
        c.online = (static_cast<int>(i) % 3) != 0;
        c.loading = c.online && (i & 1u) != 0;
        c.locked = false;
        if (c.online && !c.loading)
        {
            const int r = random ? random() : 0;
            c.locked = (r % 3) != 0;
        }
        c.dontRecommend = false;
        if (c.online)
        {
            const int r = random ? random() : 0;
            c.dontRecommend = (r % 2) == 0;
        }
        const int r1 = random ? random() : 0;
        const int population = r1 % 0xf97 + 10;
        c.populationOnline = static_cast<uint32_t>(population);
        const int r2 = random ? random() : 0;
        c.populationOnlineStatus = r2 % (population + 1) + population;
        c.unknown1c = 0;
        c.avatarCount = 0;
        const int r3 = random ? random() : 0;
        c.setPort(static_cast<unsigned short>(r3 % 0xbf69 + 1000));
        std::snprintf(text, sizeof(text), "%d.%d.%d.%d", static_cast<int>(i), static_cast<int>(i * 2), a, static_cast<int>(i));
        c.setAddress(text);
        c.setPingPort(static_cast<unsigned short>(c.getPort() + static_cast<unsigned short>(i * 3)));
        s_clusters[i] = c;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiLoginManager::getClusters(std::vector<ClusterInfo> &out)
{
    for (ClusterMap::const_iterator it = s_clusters.begin(); it != s_clusters.end(); ++it)
        out.push_back(it->second);
}

void CuiLoginManager::getAvatars(std::vector<AvatarInfo> &out)
{
    for (AvatarMap::const_iterator it = s_avatars.begin(); it != s_avatars.end(); ++it)
        out.push_back(it->first);
}

int CuiLoginManager::getAvatarCount()
{
    return static_cast<int>(s_avatars.size());
}

int CuiLoginManager::getClusterCount()
{
    return static_cast<int>(s_clusters.size());
}

bool CuiLoginManager::canCreateCharacter()
{
    return canCreateRegularCharacter() || s_canCreateJedi;
}

bool CuiLoginManager::canCreateRegularCharacter()
{
    return s_canCreateRegular || singlePlayer();
}

bool CuiLoginManager::canCreateJediCharacter()
{
    return s_canCreateJedi;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiLoginManager::connectToCluster(const ClusterInfo &cluster)
{
    if (host().connectToConnectionServer)
        host().connectToConnectionServer(cluster.address, cluster.port, cluster.name);
    else
        SwgCuiLoginHost::reportUnimplemented("GameNetwork::connectConnectionServer (hook not installed)");
    s_connectedClusterId = cluster.id;
    s_previousClusterId = cluster.id;
}

void CuiLoginManager::disconnectFromCluster()
{
    if (host().disconnectConnectionServer)
        host().disconnectConnectionServer();
    else
        SwgCuiLoginHost::reportUnimplemented("GameNetwork::disconnectConnectionServer (hook not installed)");
    s_connectedClusterId = 0;
}

uint32_t CuiLoginManager::getConnectedClusterId()
{
    return s_connectedClusterId;
}

const std::string &CuiLoginManager::getConnectedClusterName()
{
    if (s_connectedClusterId != 0)
        if (const ClusterInfo *const c = findClusterInfo(s_connectedClusterId))
            return c->name;
    return s_noClusterName;
}

uint32_t CuiLoginManager::getPreviousClusterId()
{
    return s_previousClusterId;
}

std::string CuiLoginManager::getSessionId()
{
    return SwgCuiLoginConfig::get().sessionId;
}

void CuiLoginManager::onConnectionServerConnectionChanged(bool)              // if (!GameNetwork::isConnectedToConnectionServer) connected = 0
{
    const bool connected = host().isConnectedToConnectionServer ? host().isConnectedToConnectionServer() : false;
    if (!connected)
        s_connectedClusterId = 0;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiLoginManager::sendPing(ClusterInfo &cluster)
{
    if (!cluster.ping.isEnabled())
        return;
    const uint32_t token = cluster.ping.startPing(static_cast<int64_t>(nowMs()));
    if (host().pingSocketSend)
        host().pingSocketSend(cluster.address, cluster.pingPort, &token, 4);
    else
        SwgCuiLoginHost::reportUnimplemented("CuiLoginManager: the ping socket (hook not installed)");
}

void CuiLoginManager::sendPings()
{
    for (ClusterMap::iterator it = s_clusters.begin(); it != s_clusters.end(); ++it)
        if (it->second.online && it->second.pingPort != 0)
            sendPing(it->second);
}

void CuiLoginManager::update()
{
    if (host().pingSocketCanRead && host().pingSocketReceive)
    {
        while (host().pingSocketCanRead())
        {
            std::string fromHost;
            unsigned short fromPort = 0;
            uint32_t token = 0;
            const int received = host().pingSocketReceive(fromHost, fromPort, &token, 4);
            if (received < 1)
            {
                if (received == -1)
                {
                    // ICMP port unreachable from a ping server: the cluster is marked down
                    PingMap::const_iterator it = s_pingAddresses.find(std::make_pair(fromHost, fromPort));
                    if (it != s_pingAddresses.end())
                        if (ClusterInfo *const c = findClusterInfo(it->second))
                            if (c->online)
                                c->online = false;
                }
            }
            else
            {
                if (received != 4)
                    Warning("Received broken ping response of size [%d] from [%s:%d].", received, fromHost.c_str(), static_cast<int>(fromPort));
                PingMap::const_iterator it = s_pingAddresses.find(std::make_pair(fromHost, fromPort));
                if (it != s_pingAddresses.end())
                    if (ClusterInfo *const c = findClusterInfo(it->second))
                    {
                        c->online = true;
                        c->ping.recordResponse(token, static_cast<int64_t>(nowMs()));
                    }
            }
        }
    }
    const uint32_t now = nowMs();
    if (s_pingIntervalMs + s_lastPingMs < now)
    {
        sendPings();
        s_lastPingMs = now;
    }
}

void CuiLoginManager::setPingEnabled(bool enabled)
{
    for (ClusterMap::iterator it = s_clusters.begin(); it != s_clusters.end(); ++it)
        it->second.ping.setEnabled(enabled);
}

void CuiLoginManager::setPingEnabled(uint32_t clusterId, bool enabled)
{
    if (ClusterInfo *const c = findClusterInfo(clusterId))
        c->ping.setEnabled(enabled);
}

void CuiLoginManager::disablePings()
{
    setPingEnabled(false);
}
