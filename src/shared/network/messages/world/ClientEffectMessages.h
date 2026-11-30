// ClientEffectMessages.h -- client path / AI debug / unstick / transform-debug / newbie tutorial / client effect and event messages
// Wire layout and member-offset conventions as in ShipMessages.h.
//
//   CreateClientPathMessage  AutoArray<Vector> (+0x38)
//   DestroyClientPathMessage  no members
//   NewbieTutorialRequest  std::string request
//   RequestWatchObjectPath  name "RequestWatchObjectPath::MESSAGE_TYPE"  NetworkId (+0x38),
//                            NetworkId (+0x48), bool (+0x58)
//   RequestWatchPathMap  name "RequestWatchPathMap::MESSAGE_TYPE"  NetworkId, bool
//   RequestUnstick  name "RequestUnstick::MESSAGE_TYPE"  NetworkId
//   AINodeInfo  name "AINodeInfo::MESSAGE_TYPE"  int32 (+0x38), 3 x float (+0x40/+0x48/+0x50),
//                            int32 (+0x58), AutoArray<uint32> (+0x60), AutoArray<uint32> (+0x70), int32 (+0x80), int32 (+0x88)
//   AIPathInfo  name "AIPathInfo::MESSAGE_TYPE"  NetworkId (+0x38), AutoArray<{u32,u8}> (+0x48)
//   DebugTransformMessage  Transform (+0x38), NetworkId (+0x70)
//   PlayClientEffectObjectMessage  std::string, std::string, NetworkId
//   PlayClientEffectObjectTransformMessage  std::string, Transform (+0x48), NetworkId (+0x80)
//   PlayClientEffectLocMessage  std::string, std::string, float x3 (+0x58/+0x60/+0x68), NetworkId (+0x70),
//                            float (+0x80; the handler adds it to the terrain height)
//   PlayClientEventObjectMessage  std::string, std::string, NetworkId
//   PlayClientEventObjectTransformMessage  std::string, Transform, NetworkId
//   PlayClientEventLocMessage  std::string x3 (+0x38/+0x48/+0x58), float x3 (+0x68/+0x70/+0x78),
//                            NetworkId (+0x80), float (+0x90)
// The AI debug messages have no consumer in the client (their unpack constructors have no callers), so their members are named
// by position.
#ifndef SWG_NETWORKMESSAGES_WORLD_CLIENTEFFECTMESSAGES_H
#define SWG_NETWORKMESSAGES_WORLD_CLIENTEFFECTMESSAGES_H

#include "ShipMessages.h"

#include <vector>

class CreateClientPathMessage : public GameNetworkMessage
{
public:
    explicit CreateClientPathMessage(const std::vector<NetworkVector> &pointList) : GameNetworkMessage("CreateClientPathMessage"), m_pointList(pointList) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(CreateClientPathMessage, "CreateClientPathMessage")
    const std::vector<NetworkVector> &getPointList() const { return m_pointList.get(); }

private:
    void init() { addVariable(m_pointList); }
    Archive::AutoArray<NetworkVector> m_pointList;
};

class DestroyClientPathMessage : public GameNetworkMessage
{
public:
    DestroyClientPathMessage() : GameNetworkMessage("DestroyClientPathMessage") {}
    // The iterator constructor is a second default constructor in the original: it never calls AutoByteStream::unpack, so the stream is left untouched.
    explicit DestroyClientPathMessage(Archive::ReadIterator &) : GameNetworkMessage("DestroyClientPathMessage") {}
};

class NewbieTutorialRequest : public GameNetworkMessage
{
public:
    explicit NewbieTutorialRequest(const std::string &request) : GameNetworkMessage("NewbieTutorialRequest"), m_request(request) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(NewbieTutorialRequest, "NewbieTutorialRequest")
    const std::string &getRequest() const { return m_request.get(); }

private:
    void init() { addVariable(m_request); }
    Archive::AutoVariable<std::string> m_request;
};

class RequestWatchObjectPath : public GameNetworkMessage
{
public:
    RequestWatchObjectPath(int64_t objectId, int64_t targetId, bool watch)
        : GameNetworkMessage("RequestWatchObjectPath::MESSAGE_TYPE"), m_objectId(objectId), m_targetId(targetId), m_watch(watch) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(RequestWatchObjectPath, "RequestWatchObjectPath::MESSAGE_TYPE")
    int64_t getObjectId() const { return m_objectId.get(); }
    int64_t getTargetId() const { return m_targetId.get(); }
    bool getWatch() const { return m_watch.get(); }

private:
    void init()
    {
        addVariable(m_objectId);
        addVariable(m_targetId);
        addVariable(m_watch);
    }
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoVariable<int64_t> m_targetId;
    Archive::AutoVariable<bool> m_watch;
};

class RequestWatchPathMap : public GameNetworkMessage
{
public:
    RequestWatchPathMap(int64_t objectId, bool watch) : GameNetworkMessage("RequestWatchPathMap::MESSAGE_TYPE"), m_objectId(objectId), m_watch(watch) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(RequestWatchPathMap, "RequestWatchPathMap::MESSAGE_TYPE")
    int64_t getObjectId() const { return m_objectId.get(); }
    bool getWatch() const { return m_watch.get(); }

private:
    void init()
    {
        addVariable(m_objectId);
        addVariable(m_watch);
    }
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoVariable<bool> m_watch;
};

class RequestUnstick : public GameNetworkMessage
{
public:
    explicit RequestUnstick(int64_t objectId) : GameNetworkMessage("RequestUnstick::MESSAGE_TYPE"), m_objectId(objectId) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(RequestUnstick, "RequestUnstick::MESSAGE_TYPE")
    int64_t getObjectId() const { return m_objectId.get(); }

private:
    void init() { addVariable(m_objectId); }
    Archive::AutoVariable<int64_t> m_objectId;
};

// AINodeInfo has only the default constructor in the exe (members are filled by setters that are not part of the client), so this
// class offers the same: default construction or unpack.
class AINodeInfo : public GameNetworkMessage
{
public:
    AINodeInfo() : GameNetworkMessage("AINodeInfo::MESSAGE_TYPE") { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(AINodeInfo, "AINodeInfo::MESSAGE_TYPE")
    Archive::AutoVariable<int32_t> m_int0;
    Archive::AutoVariable<float> m_float0, m_float1, m_float2;
    Archive::AutoVariable<int32_t> m_int1;
    Archive::AutoArray<uint32_t> m_array0, m_array1;
    Archive::AutoVariable<int32_t> m_int2, m_int3;

private:
    void init()
    {
        addVariable(m_int0);
        addVariable(m_float0);
        addVariable(m_float1);
        addVariable(m_float2);
        addVariable(m_int1);
        addVariable(m_array0);
        addVariable(m_array1);
        addVariable(m_int2);
        addVariable(m_int3);
    }
};

class AIPathInfo : public GameNetworkMessage
{
public:
    AIPathInfo() : GameNetworkMessage("AIPathInfo::MESSAGE_TYPE") { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(AIPathInfo, "AIPathInfo::MESSAGE_TYPE")
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoArray<AIPathNode> m_nodes;

private:
    void init()
    {
        addVariable(m_objectId);
        addVariable(m_nodes);
    }
};

class DebugTransformMessage : public GameNetworkMessage
{
public:
    DebugTransformMessage(const Transform &transform, int64_t objectId) : GameNetworkMessage("DebugTransformMessage"), m_transform(WireTransform(transform)), m_objectId(objectId) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(DebugTransformMessage, "DebugTransformMessage")
    const Transform &getTransform() const { return m_transform.get().transform; }
    int64_t getObjectId() const { return m_objectId.get(); }

private:
    void init()
    {
        addVariable(m_transform);
        addVariable(m_objectId);
    }
    Archive::AutoVariable<WireTransform> m_transform;
    Archive::AutoVariable<int64_t> m_objectId;
};

// ---- client effect / event messages --------------------------------------------------------------------------------------------
class PlayClientEffectObjectMessage : public GameNetworkMessage
{
public:
    PlayClientEffectObjectMessage(int64_t objectId, const std::string &file, const std::string &aux)
        : GameNetworkMessage("PlayClientEffectObjectMessage"), m_file(file), m_aux(aux), m_objectId(objectId) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(PlayClientEffectObjectMessage, "PlayClientEffectObjectMessage")
    const std::string &getFile() const { return m_file.get(); }        // +0x3C; the handler fetches the effect template by it
    const std::string &getAux() const { return m_aux.get(); }          // +0x4C; the hardpoint argument
    int64_t getObjectId() const { return m_objectId.get(); }

private:
    void init()
    {
        addVariable(m_file);
        addVariable(m_aux);
        addVariable(m_objectId);
    }
    Archive::AutoVariable<std::string> m_file;
    Archive::AutoVariable<std::string> m_aux;
    Archive::AutoVariable<int64_t> m_objectId;
};

class PlayClientEffectObjectTransformMessage : public GameNetworkMessage
{
public:
    PlayClientEffectObjectTransformMessage(int64_t objectId, const std::string &file, const Transform &transform)
        : GameNetworkMessage("PlayClientEffectObjectTransformMessage"), m_file(file), m_transform(WireTransform(transform)), m_objectId(objectId) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(PlayClientEffectObjectTransformMessage, "PlayClientEffectObjectTransformMessage")
    const std::string &getFile() const { return m_file.get(); }
    const Transform &getTransform() const { return m_transform.get().transform; }
    int64_t getObjectId() const { return m_objectId.get(); }

private:
    void init()
    {
        addVariable(m_file);
        addVariable(m_transform);
        addVariable(m_objectId);
    }
    Archive::AutoVariable<std::string> m_file;
    Archive::AutoVariable<WireTransform> m_transform;
    Archive::AutoVariable<int64_t> m_objectId;
};

class PlayClientEffectLocMessage : public GameNetworkMessage
{
public:
    PlayClientEffectLocMessage(const std::string &file, const std::string &planetName, const NetworkVector &location, int64_t cell, float terrainDelta)
        : GameNetworkMessage("PlayClientEffectLocMessage"), m_file(file), m_planetName(planetName), m_x(location.x), m_y(location.y), m_z(location.z),
          m_cell(cell), m_terrainDelta(terrainDelta) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(PlayClientEffectLocMessage, "PlayClientEffectLocMessage")
    const std::string &getFile() const { return m_file.get(); }
    const std::string &getPlanetName() const { return m_planetName.get(); }
    NetworkVector getLocation() const
    {
        NetworkVector v;
        v.x = m_x.get();
        v.y = m_y.get();
        v.z = m_z.get();
        return v;
    }
    int64_t getCell() const { return m_cell.get(); }
    float getTerrainDelta() const { return m_terrainDelta.get(); }

private:
    void init()
    {
        addVariable(m_file);
        addVariable(m_planetName);
        addVariable(m_x);
        addVariable(m_y);
        addVariable(m_z);
        addVariable(m_cell);
        addVariable(m_terrainDelta);
    }
    Archive::AutoVariable<std::string> m_file;
    Archive::AutoVariable<std::string> m_planetName;
    Archive::AutoVariable<float> m_x, m_y, m_z;
    Archive::AutoVariable<int64_t> m_cell;
    Archive::AutoVariable<float> m_terrainDelta;
};

class PlayClientEventObjectMessage : public GameNetworkMessage
{
public:
    PlayClientEventObjectMessage(int64_t objectId, const std::string &file, const std::string &aux)
        : GameNetworkMessage("PlayClientEventObjectMessage"), m_file(file), m_aux(aux), m_objectId(objectId) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(PlayClientEventObjectMessage, "PlayClientEventObjectMessage")
    const std::string &getFile() const { return m_file.get(); }
    const std::string &getAux() const { return m_aux.get(); }
    int64_t getObjectId() const { return m_objectId.get(); }

private:
    void init()
    {
        addVariable(m_file);
        addVariable(m_aux);
        addVariable(m_objectId);
    }
    Archive::AutoVariable<std::string> m_file;
    Archive::AutoVariable<std::string> m_aux;
    Archive::AutoVariable<int64_t> m_objectId;
};

class PlayClientEventObjectTransformMessage : public GameNetworkMessage
{
public:
    PlayClientEventObjectTransformMessage(int64_t objectId, const std::string &file, const Transform &transform)
        : GameNetworkMessage("PlayClientEventObjectTransformMessage"), m_file(file), m_transform(WireTransform(transform)), m_objectId(objectId) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(PlayClientEventObjectTransformMessage, "PlayClientEventObjectTransformMessage")
    const std::string &getFile() const { return m_file.get(); }
    const Transform &getTransform() const { return m_transform.get().transform; }
    int64_t getObjectId() const { return m_objectId.get(); }

private:
    void init()
    {
        addVariable(m_file);
        addVariable(m_transform);
        addVariable(m_objectId);
    }
    Archive::AutoVariable<std::string> m_file;
    Archive::AutoVariable<WireTransform> m_transform;
    Archive::AutoVariable<int64_t> m_objectId;
};

class PlayClientEventLocMessage : public GameNetworkMessage
{
public:
    PlayClientEventLocMessage(const std::string &file, const std::string &aux, const std::string &planetName, const NetworkVector &location, int64_t cell, float terrainDelta)
        : GameNetworkMessage("PlayClientEventLocMessage"), m_file(file), m_aux(aux), m_planetName(planetName), m_x(location.x), m_y(location.y), m_z(location.z),
          m_cell(cell), m_terrainDelta(terrainDelta) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(PlayClientEventLocMessage, "PlayClientEventLocMessage")
    const std::string &getFile() const { return m_file.get(); }
    const std::string &getAux() const { return m_aux.get(); }
    const std::string &getPlanetName() const { return m_planetName.get(); }
    NetworkVector getLocation() const
    {
        NetworkVector v;
        v.x = m_x.get();
        v.y = m_y.get();
        v.z = m_z.get();
        return v;
    }
    int64_t getCell() const { return m_cell.get(); }
    float getTerrainDelta() const { return m_terrainDelta.get(); }

private:
    void init()
    {
        addVariable(m_file);
        addVariable(m_aux);
        addVariable(m_planetName);
        addVariable(m_x);
        addVariable(m_y);
        addVariable(m_z);
        addVariable(m_cell);
        addVariable(m_terrainDelta);
    }
    Archive::AutoVariable<std::string> m_file, m_aux, m_planetName;
    Archive::AutoVariable<float> m_x, m_y, m_z;
    Archive::AutoVariable<int64_t> m_cell;
    Archive::AutoVariable<float> m_terrainDelta;
};

#endif
