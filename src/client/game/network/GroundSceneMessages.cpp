// GroundSceneMessages.cpp -- see GroundSceneMessages.h.
#include "GroundSceneMessages.h"

#include "ClientController.h"
#include "ClientLoginMessages.h"
#include "ClientObject.h"
#include "Fatal.h"
#include "LoginMessages.h"
#include "MessageQueueDataTransform.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "Transform.h"
#include "Vector.h"

#include <cstring>

namespace
{
    uint32_t floatBits(float value)
    {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        return bits;
    }

    // UpdateTransformMessage::getTransform / UpdateTransformWithParentMessage::getTransform: identity, the position (the message's quantized
    // units), yaw_l(direction / 16), reorthonormalize
    Transform messageTransform(float x, float y, float z, int8_t direction)
    {
        Transform transform;
        transform.setPosition_p(Vector(x, y, z));
        transform.yaw_l(static_cast<float>(static_cast<int>(direction)) * 0.0625f);
        transform.reorthonormalize();
        return transform;
    }

    // GroundScene::receiveMessage (UpdateTransformMessage, controller message 0x71) and .. (UpdateTransformWithParentMessage
    // 0xf1): the object's controller takes the transform.  A ClientController whose owner is still setting its baselines handles it at
    // once (flags 0x14); otherwise it is queued with the controller (flags 0x14).  The speed byte goes as a float.
    template <typename Data>
    void deliverTransform(int64_t objectId, int message, const Data &data)
    {
        Object *const object = NetworkIdManager::getObjectById(NetworkId(objectId));
        if (!object)
            return;
        Controller *const controller = object->getController();
        if (!controller)
            return;
        ClientController *const clientController = dynamic_cast<ClientController *>(controller);
        if (clientController && clientController->isOwnerSettingBaselines())
            clientController->handleMessage(message, 0.0f, &data, 0x14);
        else
            controller->appendMessage(message, 0.0f, new Data(data), 0x14);
    }
}

const char *postureName(uint8_t posture)
{
    static const char *names[] = {"upright", "crouched", "prone", "sneaking", "blocking", "climbing", "flying", "lying down",
                                  "sitting", "skill animating", "driving vehicle", "riding creature", "knocked down",
                                  "incapacitated", "dead"};
    return posture < sizeof(names) / sizeof(names[0]) ? names[posture] : "?";
}

GroundSceneMessages::GroundSceneMessages() { registerAll(); }

template <typename Msg>
void GroundSceneMessages::reg(const char *name, void (GroundSceneMessages::*fn)(const Msg &))
{
    Entry e;
    e.name = name;
    e.handler = [this, fn](Archive::ReadIterator &it) {
        Msg m(it); // may throw ReadException
        (this->*fn)(m);
        return Result::Handled;
    };
    m_handlers[GameNetworkMessage::calculateType(name)] = std::move(e);
}

template <typename Msg>
void GroundSceneMessages::regNoop(const char *name)
{
    Entry e;
    e.name = name;
    e.noop = true;
    e.handler = [](Archive::ReadIterator &it) {
        Msg m(it);
        return Result::Handled;
    };
    m_handlers[GameNetworkMessage::calculateType(name)] = std::move(e);
}

namespace
{
    std::vector<std::pair<std::string, GroundSceneMessages::ExternalHandler>> &externalHandlers()
    {
        static std::vector<std::pair<std::string, GroundSceneMessages::ExternalHandler>> s_handlers;
        return s_handlers;
    }
}

void GroundSceneMessages::addExternalHandler(const char *name, const ExternalHandler &handler) { externalHandlers().emplace_back(name, handler); }
void GroundSceneMessages::clearExternalHandlers() { externalHandlers().clear(); }

void GroundSceneMessages::registerAll()
{
    reg<SceneCreateObjectByCrc>("SceneCreateObjectByCrc", &GroundSceneMessages::onCreateByCrc);
    reg<SceneCreateObjectByName>("SceneCreateObjectByName", &GroundSceneMessages::onCreateByName);
    reg<SceneEndBaselines>("SceneEndBaselines", &GroundSceneMessages::onEndBaselines);
    reg<SceneDestroyObject>("SceneDestroyObject", &GroundSceneMessages::onDestroy);
    reg<BaselinesMessage>("BaselinesMessage", &GroundSceneMessages::onBaselines);
    reg<DeltasMessage>("DeltasMessage", &GroundSceneMessages::onDeltas);
    reg<UpdateContainmentMessage>("UpdateContainmentMessage", &GroundSceneMessages::onContainment);
    reg<UpdateTransformMessage>("UpdateTransformMessage", &GroundSceneMessages::onTransform);
    reg<UpdateTransformWithParentMessage>("UpdateTransformWithParentMessage", &GroundSceneMessages::onTransformWithParent);
    reg<UpdatePvpStatusMessage>("UpdatePvpStatusMessage", &GroundSceneMessages::onPvp);
    reg<UpdateCellPermissionMessage>("UpdateCellPermissionMessage", &GroundSceneMessages::onCellPermission);
    reg<AttributeListMessage>("AttributeListMessage", &GroundSceneMessages::onAttributes);
    reg<ObjControllerMessage>("ObjControllerMessage", &GroundSceneMessages::onController);
    reg<CmdStartScene>("CmdStartScene", &GroundSceneMessages::onStartScene);
    reg<ChatSystemMessage>("ChatSystemMessage", &GroundSceneMessages::onChatSystem);

    // parsed and counted (leftover-checked), no object state
    regNoop<ChatPersistentMessageToClient>("ChatPersistentMessageToClient");
    regNoop<ChatOnCreateRoom>("ChatOnCreateRoom");
    regNoop<ChatOnEnteredRoom>("ChatOnEnteredRoom");
    regNoop<ChatOnDestroyRoom>("ChatOnDestroyRoom");
    regNoop<ChatOnLeaveRoom>("ChatOnLeaveRoom");
    regNoop<ChatRoomList>("ChatRoomList");
    regNoop<ChatQueryRoomResults>("ChatQueryRoomResults");
    regNoop<ChatServerStatus>("ChatServerStatus");
    regNoop<ChatOnGetFriendsList>("ChatOnGetFriendsList");
    regNoop<ChatOnGetIgnoreList>("ChatOnGetIgnoreList");
    regNoop<ChatOnSendInstantMessage>("ChatOnSendInstantMessage");
    regNoop<ChatInstantMessageToClient>("ChatInstantMessageToClient");
    regNoop<ChatRoomMessage>("ChatRoomMessage");
    regNoop<ServerWeatherMessage>("ServerWeatherMessage");
    regNoop<ServerTimeMessage>("ServerTimeMessage");
    regNoop<ParametersMessage>("ParametersMessage");
    regNoop<ConnectPlayerResponseMessage>("ConnectPlayerResponseMessage");
    regNoop<RequestCategoriesResponseMessage>("RequestCategoriesResponseMessage");
    regNoop<NewTicketActivityResponseMessage>("NewTicketActivityResponseMessage");
    regNoop<CommoditiesItemTypeListResponse>("CommoditiesItemTypeListResponse");
    regNoop<FactionResponseMessage>("FactionResponseMessage");
    regNoop<PlayerMoneyResponse>("PlayerMoneyResponse");
    regNoop<GuildResponseMessage>("GuildResponseMessage");
    regNoop<CharacterSheetResponseMessage>("CharacterSheetResponseMessage");
    regNoop<BadgesResponseMessage>("BadgesResponseMessage");
    regNoop<ClientPermissionsMessage>("ClientPermissionsMessage");
    // empty messages
    for (const char *n : {"CmdSceneReady", "ConnectionServerLagResponse", "GameServerLagResponse"})
    {
        Entry e;
        e.name = n;
        e.handler = [](Archive::ReadIterator &it) {
            GameNetworkMessage m("Empty");
            m.unpack(it);
            return Result::Handled;
        };
        m_handlers[GameNetworkMessage::calculateType(n)] = std::move(e);
    }
    // the receivers of other libraries (addExternalHandler); a type the store decodes itself keeps its own handler, a type it only parses (regNoop, e.g. the
    // chat room messages CuiChatRoomBindings::registerNetworkHandlers routes to CuiChatRoomManager) goes to the external receiver
    for (const auto &external : externalHandlers())
    {
        const uint32_t type = GameNetworkMessage::calculateType(external.first.c_str());
        const auto existing = m_handlers.find(type);
        if (existing != m_handlers.end() && !existing->second.noop)
            continue;
        Entry e;
        e.name = external.first;
        const ExternalHandler handler = external.second;
        e.handler = [handler](Archive::ReadIterator &it) {
            handler(it);
            return Result::Handled;
        };
        m_handlers[type] = std::move(e);
    }
}

std::vector<std::string> GroundSceneMessages::handledNames() const
{
    std::set<std::string> names;
    for (const auto &entry : m_handlers)
        names.insert(entry.second.name);
    return std::vector<std::string>(names.begin(), names.end());
}

std::vector<std::string> GroundSceneMessages::parseOnlyNames() const
{
    std::set<std::string> names;
    for (const auto &entry : m_handlers)
        if (entry.second.noop)
            names.insert(entry.second.name);
    return std::vector<std::string>(names.begin(), names.end());
}

GroundSceneMessages::Result GroundSceneMessages::handleMessage(const uint8_t *data, size_t size)
{
    uint16_t count = 0;
    uint32_t type = 0;
    if (!GameNetworkMessage::peekHeader(data, size, count, type))
        return Result::Malformed;
    auto it = m_handlers.find(type);
    if (it == m_handlers.end())
    {
        ++m_unimplemented[type];
        return Result::Unimplemented;
    }
    WorldMessageStats &messageStats = m_stats[it->second.name];
    m_currentStats = &messageStats;
    Archive::ReadIterator ri(data, size);
    try
    {
        it->second.handler(ri);
    }
    catch (const Archive::ReadException &e)
    {
        ++messageStats.parseErrors;
        problem(it->second.name + " (" + std::to_string(size) + " bytes): " + e.what());
        m_currentStats = nullptr;
        return Result::ParseError;
    }
    ++messageStats.handled;
    if (ri.getSize())
    {
        ++messageStats.leftoverMessages;
        messageStats.leftoverBytes += ri.getSize();
    }
    m_currentStats = nullptr;
    return Result::Handled;
}

const WorldObjectRecord *GroundSceneMessages::find(int64_t id) const
{
    auto it = m_objects.find(id);
    return it == m_objects.end() ? nullptr : &it->second;
}

WorldObjectRecord &GroundSceneMessages::touch(int64_t id)
{
    WorldObjectRecord &o = m_objects[id];
    o.id = id;
    return o;
}

void GroundSceneMessages::noteLocalMovement(const NetTransform &transform, uint32_t counter)
{
    auto it = m_objects.find(m_playerId);
    if (it == m_objects.end())
        return;
    it->second.transform = transform;
    it->second.transformFromQuantized = false;
    it->second.transformSequence = static_cast<int32_t>(counter);
}

// ---- scene ----------------------------------------------------------------------------------------------------------------
void GroundSceneMessages::onCreateByCrc(const SceneCreateObjectByCrc &m)
{
    WorldObjectRecord &o = touch(m.getObjectId());
    o.created = true;
    o.templateCrc = m.getTemplateCrc();
    o.transform = m.getTransform();
    ++m_created;
    if (GroundSceneExternals::hooks().isRealWorldAvailable())
    {
        const char *const templateName = GroundSceneExternals::hooks().lookUpTemplateName(m.getTemplateCrc());
        if (!templateName)
        {
            ++m_templateNotFound;
            Warning("SceneCreateObjectByCrc crc %08x was not found in object template list", m.getTemplateCrc());
        }
        else
        {
            o.templateName = templateName;
            createRealObject(o, templateName, m.getTransform(), m.getHyperspace());
        }
    }
    if (onObjectCreated)
        onObjectCreated(o);
}

void GroundSceneMessages::onCreateByName(const SceneCreateObjectByName &m)
{
    WorldObjectRecord &o = touch(m.getObjectId());
    o.created = true;
    o.templateName = m.getTemplateName();
    o.transform = m.getTransform();
    ++m_created;
    if (GroundSceneExternals::hooks().isRealWorldAvailable())
        createRealObject(o, m.getTemplateName().c_str(), m.getTransform(), m.getHyperspace());
    if (onObjectCreated)
        onObjectCreated(o);
}

void GroundSceneMessages::onEndBaselines(const SceneEndBaselines &m)
{
    auto it = m_objects.find(m.getObjectId());
    if (it == m_objects.end() || !it->second.created)
    {
        ++m_endBaselinesNoObject;
        return;
    }
    it->second.baselinesComplete = true;
    ++m_endBaselines;
    if (it->second.object)
        if (ClientObject *const clientObject = it->second.object->asClientObject())
            handleEndBaselines(*clientObject);
    if (onBaselinesComplete)
        onBaselinesComplete(it->second);
}

void GroundSceneMessages::onDestroy(const SceneDestroyObject &m)
{
    if (m_objects.count(m.getObjectId()))
        destroyRealObject(m.getObjectId(), m.getHyperspace());
    if (m_objects.erase(m.getObjectId()))
        ++m_destroyed;
}

void GroundSceneMessages::onBaselines(const BaselinesMessage &m)
{
    auto it = m_objects.find(m.getObjectId());
    if (it == m_objects.end() || !it->second.created)
    {
        ++m_baselinesNoObject;
        if (it == m_objects.end())
            return;
    }
    WorldObjectRecord &o = it->second;
    auto parsed = std::make_shared<ParsedBaseline>();
    const Archive::ByteStream &p = m.getPayload();
    parseBaselinePackage(m.getTypeTag(), m.getPackageId(), p.getBuffer(), p.getSize(), *parsed);
    if (!parsed->known)
    {
        ++m_stats["BaselinesMessage"].unimplementedPackages;
    }
    else if (!parsed->ok || parsed->leftover)
    {
        // a recognised package that does not parse exactly counts against BaselinesMessage
        WorldMessageStats &messageStats = m_stats["BaselinesMessage"];
        if (!parsed->ok)
        {
            ++messageStats.parseErrors;
            problem("Baselines " + ObjectTag::toString(parsed->tag) + "#" + std::to_string(parsed->package) + " (" + std::to_string(p.getSize()) + " bytes): " + parsed->error);
        }
        if (parsed->leftover)
        {
            ++messageStats.leftoverMessages;
            messageStats.leftoverBytes += parsed->leftover;
        }
    }
    if (!o.tag)
        o.tag = m.getTypeTag();
    o.baselines[m.getPackageId()] = parsed;
    ++o.baselinePackages;
    applyBaseline(o, m);
    if (o.object)
        if (ClientObject *const clientObject = o.object->asClientObject())
        {
            try
            {
                Archive::ReadIterator payload(p);
                clientObject->applyBaselines(m.getPackageId(), payload);
            }
            catch (const Archive::ReadException &e)
            {
                ++m_stats["BaselinesMessage"].parseErrors;
                problem("real object baselines " + ObjectTag::toString(m.getTypeTag()) + "#" + std::to_string(m.getPackageId()) + ": " + e.what());
            }
        }
}

void GroundSceneMessages::applyBaseline(WorldObjectRecord &o, const BaselinesMessage &m)
{
    const ParsedBaseline &parsedBaseline = *o.baselines[m.getPackageId()];
    if (!parsedBaseline.ok)
        return;
    if (const Creature3 *c = std::get_if<Creature3>(&parsedBaseline.data))
    {
        o.posture = c->posture;
        o.name = c->tangible.customName;
    }
    else if (const TangibleShared3 *t = std::get_if<TangibleShared3>(&parsedBaseline.data))
        o.name = t->customName;
    else if (const Player3 *p = std::get_if<Player3>(&parsedBaseline.data))
        o.name = p->intangible.customName;
}

void GroundSceneMessages::onDeltas(const DeltasMessage &m)
{
    auto it = m_objects.find(m.getObjectId());
    const Archive::ByteStream &p = m.getPayload();
    ParsedDeltas parsedDeltas;
    parseDeltaPackage(m.getTypeTag(), m.getPackageId(), p.getBuffer(), p.getSize(), parsedDeltas);
    WorldMessageStats &messageStats = m_stats["DeltasMessage"];
    if (!parsedDeltas.known)
        ++messageStats.unimplementedPackages;
    else
    {
        if (!parsedDeltas.ok)
        {
            ++messageStats.parseErrors;
            problem("Deltas " + ObjectTag::toString(parsedDeltas.tag) + "#" + std::to_string(parsedDeltas.package) + " (" + std::to_string(p.getSize()) + " bytes): " + parsedDeltas.error);
        }
        if (parsedDeltas.leftover)
        {
            ++messageStats.leftoverMessages;
            messageStats.leftoverBytes += parsedDeltas.leftover;
        }
    }
    if (it == m_objects.end())
        return;
    WorldObjectRecord &o = it->second;
    ++o.deltasApplied;
    if (o.object)
        if (ClientObject *const clientObject = o.object->asClientObject())
        {
            try
            {
                Archive::ReadIterator payload(p);
                clientObject->applyDeltas(m.getPackageId(), payload);
                clientObject->scheduleForAlter();
            }
            catch (const Archive::ReadException &e)
            {
                ++messageStats.parseErrors;
                problem("real object deltas " + ObjectTag::toString(m.getTypeTag()) + "#" + std::to_string(m.getPackageId()) + ": " + e.what());
            }
        }
    if (!parsedDeltas.ok)
        return;
    auto baselineIt = o.baselines.find(m.getPackageId());
    for (const DeltaField &f : parsedDeltas.fields)
    {
        ++m_deltaOperands[ObjectTag::toString(parsedDeltas.tag) + "#" + std::to_string(parsedDeltas.package) + ":" + std::to_string(f.index)];
        // posture lives in CREO3 operand 11
        if (m.getTypeTag() == ObjectTag::CREO && m.getPackageId() == 3 && f.index == 11)
        {
            o.posture = static_cast<uint8_t>(f.u);
            if (baselineIt != o.baselines.end())
                if (Creature3 *c = std::get_if<Creature3>(&baselineIt->second->data))
                    c->posture = o.posture;
        }
        else if (m.getTypeTag() == ObjectTag::CREO && m.getPackageId() == 6 && f.index == 2 && baselineIt != o.baselines.end())
        {
            if (Creature6 *c = std::get_if<Creature6>(&baselineIt->second->data))
                c->level = static_cast<uint16_t>(f.u);
        }
        else if (m.getTypeTag() == ObjectTag::CREO && m.getPackageId() == 6 && (f.index == 13 || f.index == 14) && baselineIt != o.baselines.end())
        {
            // HAM / maxHAM: apply "change element" (cmd 2) updates -- the only kind the server sends in the capture
            if (Creature6 *c = std::get_if<Creature6>(&baselineIt->second->data))
            {
                std::vector<int32_t> &v = f.index == 13 ? c->ham : c->maxHam;
                Archive::ReadIterator r(f.raw.data(), f.raw.size());
                for (uint32_t i = 0; i < f.listUpdates; ++i)
                {
                    uint8_t cmd = 0;
                    Archive::get(r, cmd);
                    if (cmd == 2 || cmd == 1)
                    {
                        uint16_t idx = 0;
                        int32_t val = 0;
                        Archive::get(r, idx);
                        Archive::get(r, val);
                        if (idx < v.size())
                            v[idx] = val;
                        else if (idx == v.size())
                            v.push_back(val);
                    }
                    else
                        break; // other commands: not applied (stop reading, list may be partially applied)
                }
            }
        }
    }
}

// ---- transforms / containment ---------------------------------------------------------------------------------------------
void GroundSceneMessages::onContainment(const UpdateContainmentMessage &m)
{
    auto it = m_objects.find(m.getObjectId());
    if (it == m_objects.end())
        return;
    it->second.parentId = m.getContainerId();
    it->second.containmentSlot = m.getSlot();
    if (it->second.object)
        updateRealContainment(m.getObjectId(), m.getContainerId(), m.getSlot());
}

void GroundSceneMessages::onTransform(const UpdateTransformMessage &m)
{
    // the original hands the transform to the object's controller: creatures and other players follow these updates, not only the DataTransform
    // controller messages
    deliverTransform(m.getObjectId(), 0x71, MessageQueueDataTransform(static_cast<uint32_t>(m.getSequence()),
                                                                      messageTransform(m.getPositionX(), m.getPositionY(), m.getPositionZ(), m.getDirection()),
                                                                      floatBits(static_cast<float>(static_cast<int>(m.getSpeed())))));
    auto it = m_objects.find(m.getObjectId());
    if (it == m_objects.end())
    {
        ++m_transformsNoObject;
        return;
    }
    WorldObjectRecord &o = it->second;
    o.transform.position.x = m.getPositionX();
    o.transform.position.y = m.getPositionY();
    o.transform.position.z = m.getPositionZ();
    o.transformFromQuantized = true;
    o.direction = m.getDirection();
    o.speed = m.getSpeed();
    o.transformSequence = m.getSequence();
    o.parentId = 0; // UpdateTransform places the object in the world
}

void GroundSceneMessages::onTransformWithParent(const UpdateTransformWithParentMessage &m)
{
    deliverTransform(m.getObjectId(), 0xf1, MessageQueueDataTransformWithParent(static_cast<uint32_t>(m.getSequence()), NetworkId(m.getCellId()),
                                                                                messageTransform(m.getPositionX(), m.getPositionY(), m.getPositionZ(), m.getDirection()),
                                                                                floatBits(static_cast<float>(static_cast<int>(m.getSpeed())))));
    auto it = m_objects.find(m.getObjectId());
    if (it == m_objects.end())
    {
        ++m_transformsNoObject;
        return;
    }
    WorldObjectRecord &o = it->second;
    o.transform.position.x = m.getPositionX();
    o.transform.position.y = m.getPositionY();
    o.transform.position.z = m.getPositionZ();
    o.transformFromQuantized = true;
    o.direction = m.getDirection();
    o.speed = m.getSpeed();
    o.transformSequence = m.getSequence();
    o.parentId = m.getCellId();
}

void GroundSceneMessages::onPvp(const UpdatePvpStatusMessage &m)
{
    auto it = m_objects.find(m.getObjectId());
    if (it == m_objects.end())
        return;
    it->second.pvpFlags = m.getFlags();
    it->second.pvpFactionCrc = m.getFactionCrc();
}

void GroundSceneMessages::onCellPermission(const UpdateCellPermissionMessage &m)
{
    auto it = m_objects.find(m.getCellId());
    if (it != m_objects.end())
        it->second.allowedInCell = m.getAllowed();
    // the cell object of the id (NetworkIdManager::getObjectById, dynamic_cast to CellObject) stores the permission (CellObject::setAccessAllowed)
    if (Object *const cell = NetworkIdManager::getObjectById(NetworkId(m.getCellId())))
        GroundSceneExternals::hooks().cellSetAccessAllowed(*cell, m.getAllowed());
}

void GroundSceneMessages::onAttributes(const AttributeListMessage &m)
{
    auto it = m_objects.find(m.getObjectId());
    if (it != m_objects.end())
        it->second.attributes = m.getAttributes();
    GroundSceneExternals::hooks().attributeListReceived(m);                // ObjectAttributeManager's Listener
}

void GroundSceneMessages::onStartScene(const CmdStartScene &m)
{
    m_haveScene = true;
    m_playerId = m.getObjectId();
    m_sceneName = m.getSceneName();
    m_startPosition = m.getStartPosition();
}

void GroundSceneMessages::onChatSystem(const ChatSystemMessage &m)
{
    if (onChatSystemMessage)
        onChatSystemMessage(m);
}

// ---- object controller -------------------------------------------------------------------------------------------------------
void GroundSceneMessages::onController(const ObjControllerMessage &m)
{
    const int32_t id = m.getMessageId();
    ++m_controllerCounts[id];
    const ControllerMessageData *d = m.getData();
    if (!d || !d->isKnown())
    {
        ++m_unknownControllers[id];
        return;
    }
    auto it = m_objects.find(m.getActorId());
    if (const PostureData *p = dynamic_cast<const PostureData *>(d))
    {
        if (it != m_objects.end())
            it->second.posture = p->posture;
    }
    else if (const DataTransformData *t = dynamic_cast<const DataTransformData *>(d))
    {
        if (it != m_objects.end())
        {
            it->second.transform = t->transform;
            it->second.transformFromQuantized = false;
            it->second.transformSequence = static_cast<int32_t>(t->counter);
            it->second.parentId = 0;
        }
    }
    else if (const DataTransformWithParentData *t2 = dynamic_cast<const DataTransformWithParentData *>(d))
    {
        if (it != m_objects.end())
        {
            it->second.transform = t2->transform;
            it->second.transformFromQuantized = false;
            it->second.transformSequence = static_cast<int32_t>(t2->counter);
            it->second.parentId = t2->cellId;
        }
    }
    else if (const SpatialChatData *c = dynamic_cast<const SpatialChatData *>(d))
    {
        if (onSpatialChat)
            onSpatialChat(*c, m.getActorId());
    }
}
