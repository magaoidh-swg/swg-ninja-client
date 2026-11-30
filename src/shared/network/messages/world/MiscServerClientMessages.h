// MiscServerClientMessages.h -- a block of small server<->client messages.
// Wire layout and member-offset conventions as in ShipMessages.h.
//
//   ClientMfdStatusUpdateMessage  std::string sceneName (+0x38), NetworkId sourceId (+0x48),
//                            Vector worldCoordinates (+0x58)
//   RequestGalaxyLoopTimes  no members
//   GalaxyLoopTimesResponse  constructor (lastFrame, currentFrame); wire: uint32 currentFrameMilliseconds (+0x38),
//                            uint32 lastFrameMilliseconds (+0x40) -- the constructor stores its 2nd argument first
//   PlanetTravelPointListRequest  NetworkId networkId (+0x38), std::string planetName (+0x48)
//                            The original object also has an AutoVariable<int32> at +0x58, set from the constructor's 3rd argument (0 after unpack),
//                            that is never passed to addVariable, so it is not on the wire; the class has no accessor for it. It is omitted here.
//   PlanetTravelPointListResponse  std::string planetName (+0x38), AutoArray<std::string> names (+0x48),
//                            AutoArray<Vector> points (+0x58), AutoArray<int32> costs (+0x68), AutoArray<bool> interplanetary (+0x78). Same non-wire
//                            AutoVariable<int32> (+0x90) from the constructor's 6th argument (0 after unpack; the only value-constructor caller
//                            builds a local test response; no accessor); omitted here.
//   StatMigrationTargetsMessage  10 x int32: nine attribute targets (+0x38..+0x78) and pointsLeft
//                            (+0x80); the constructor reads nine ints from its vector argument
//   NewbieTutorialEnableHudElement  std::string name, bool enable, float blinkTime
//   EditStatsMessage  NetworkId target
//   EditAppearanceMessage  NetworkId target
//   CloseHolocronMessage  no members
//   OpenHolocronToPageMessage  std::string page
//   EnterTicketPurchaseModeMessage  std::string planetName, std::string travelPointName (no instantTravel flag)
//   EnterStructurePlacementModeMessage  NetworkId deedNetworkId, std::string structureSharedObjectTemplateName
//   ResourceHarvesterActivatePageMessage  name "ResourceHarvesterActivatePageMessage::MESSAGE_TYPE"
//                            NetworkId harvesterId
//   ConGenericMessage  std::string message, uint32 id
//   ExecuteConsoleCommand  std::string command
//   GetArticleMessage  std::string, std::string (articleId, language)
//   SearchKnowledgeBaseMessage  Unicode::String searchText, std::string language
//   LogMessage  value constructor and copy constructor (a fresh GameNetworkMessage("LogMessage") plus the five values; called by the
//                            log queue's construct helper);
//                            uint64 timestamp (+0x38), std::string procId, std::string channel, std::string text,
//                            Unicode::String unicodeAttach
#ifndef SWG_NETWORKMESSAGES_WORLD_MISCSERVERCLIENTMESSAGES_H
#define SWG_NETWORKMESSAGES_WORLD_MISCSERVERCLIENTMESSAGES_H

#include "ShipMessages.h"

#include <vector>

class ClientMfdStatusUpdateMessage : public GameNetworkMessage
{
public:
    ClientMfdStatusUpdateMessage(const std::string &sceneName, int64_t sourceId, const NetworkVector &worldCoordinates)
        : GameNetworkMessage("ClientMfdStatusUpdateMessage"), m_sceneName(sceneName), m_sourceId(sourceId), m_worldCoordinates(worldCoordinates) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(ClientMfdStatusUpdateMessage, "ClientMfdStatusUpdateMessage")
    const std::string &getSceneName() const { return m_sceneName.get(); }
    int64_t getSourceId() const { return m_sourceId.get(); }
    const NetworkVector &getWorldCoordinates() const { return m_worldCoordinates.get(); }

private:
    void init()
    {
        addVariable(m_sceneName);
        addVariable(m_sourceId);
        addVariable(m_worldCoordinates);
    }
    Archive::AutoVariable<std::string> m_sceneName;
    Archive::AutoVariable<int64_t> m_sourceId;
    Archive::AutoVariable<NetworkVector> m_worldCoordinates;
};

class RequestGalaxyLoopTimes : public GameNetworkMessage
{
public:
    RequestGalaxyLoopTimes() : GameNetworkMessage("RequestGalaxyLoopTimes") {}
    explicit RequestGalaxyLoopTimes(Archive::ReadIterator &source) : GameNetworkMessage("RequestGalaxyLoopTimes") { unpack(source); }
};

class GalaxyLoopTimesResponse : public GameNetworkMessage
{
public:
    GalaxyLoopTimesResponse(uint32_t lastFrameMilliseconds, uint32_t currentFrameMilliseconds)
        : GameNetworkMessage("GalaxyLoopTimesResponse"), m_current(currentFrameMilliseconds), m_last(lastFrameMilliseconds) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(GalaxyLoopTimesResponse, "GalaxyLoopTimesResponse")
    uint32_t getLastFrameMilliseconds() const { return m_last.get(); }
    uint32_t getCurrentFrameMilliseconds() const { return m_current.get(); }

private:
    void init()
    {
        addVariable(m_current);
        addVariable(m_last);
    }
    Archive::AutoVariable<uint32_t> m_current;
    Archive::AutoVariable<uint32_t> m_last;
};

class PlanetTravelPointListRequest : public GameNetworkMessage
{
public:
    PlanetTravelPointListRequest(int64_t networkId, const std::string &planetName)
        : GameNetworkMessage("PlanetTravelPointListRequest"), m_networkId(networkId), m_planetName(planetName) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(PlanetTravelPointListRequest, "PlanetTravelPointListRequest")
    int64_t getNetworkId() const { return m_networkId.get(); }
    const std::string &getPlanetName() const { return m_planetName.get(); }

private:
    void init()
    {
        addVariable(m_networkId);
        addVariable(m_planetName);
    }
    Archive::AutoVariable<int64_t> m_networkId;
    Archive::AutoVariable<std::string> m_planetName;
};

class PlanetTravelPointListResponse : public GameNetworkMessage
{
public:
    PlanetTravelPointListResponse(const std::string &planetName, const std::vector<std::string> &names, const std::vector<NetworkVector> &points,
                                  const std::vector<int32_t> &costs, const std::vector<bool> &interplanetary)
        : GameNetworkMessage("PlanetTravelPointListResponse"), m_planetName(planetName), m_names(names), m_points(points), m_costs(costs)
    {
        std::vector<BoolByte> flags;
        for (size_t i = 0; i < interplanetary.size(); ++i)
        {
            BoolByte b;
            b.v = interplanetary[i] ? 1 : 0;
            flags.push_back(b);
        }
        m_interplanetary.set(flags);
        init();
    }
    SWG_WORLDMSG_UNPACK_CTOR(PlanetTravelPointListResponse, "PlanetTravelPointListResponse")
    const std::string &getPlanetName() const { return m_planetName.get(); }
    const std::vector<std::string> &getTravelPointNameList() const { return m_names.get(); }
    const std::vector<NetworkVector> &getTravelPointPointList() const { return m_points.get(); }
    const std::vector<int32_t> &getTravelPointCostList() const { return m_costs.get(); }
    std::vector<bool> getTravelPointInterplanetaryList() const
    {
        std::vector<bool> r;
        const std::vector<BoolByte> &v = m_interplanetary.get();
        for (size_t i = 0; i < v.size(); ++i)
            r.push_back(v[i].v != 0);
        return r;
    }

private:
    void init()
    {
        addVariable(m_planetName);
        addVariable(m_names);
        addVariable(m_points);
        addVariable(m_costs);
        addVariable(m_interplanetary);
    }
    Archive::AutoVariable<std::string> m_planetName;
    Archive::AutoArray<std::string> m_names;
    Archive::AutoArray<NetworkVector> m_points;
    Archive::AutoArray<int32_t> m_costs;
    Archive::AutoArray<BoolByte> m_interplanetary;
};

class StatMigrationTargetsMessage : public GameNetworkMessage
{
public:
    static const int kTargetCount = 9;
    // reads nine ints from the vector (fewer is undefined behaviour in the original; missing entries are zero here)
    StatMigrationTargetsMessage(const std::vector<int32_t> &targets, int32_t pointsLeft) : GameNetworkMessage("StatMigrationTargetsMessage"), m_pointsLeft(pointsLeft)
    {
        for (int i = 0; i < kTargetCount; ++i)
            m_targets[i].set(i < static_cast<int>(targets.size()) ? targets[static_cast<size_t>(i)] : 0);
        init();
    }
    SWG_WORLDMSG_UNPACK_CTOR(StatMigrationTargetsMessage, "StatMigrationTargetsMessage")
    int32_t getTarget(int index) const { return m_targets[index].get(); }
    // the nine targets in member order as a new vector (pointsLeft is not included)
    std::vector<int32_t> getTargets() const
    {
        std::vector<int32_t> r;
        for (int i = 0; i < kTargetCount; ++i)
            r.push_back(m_targets[i].get());
        return r;
    }
    int32_t getPointsLeft() const { return m_pointsLeft.get(); }

private:
    void init()
    {
        for (int i = 0; i < kTargetCount; ++i)
            addVariable(m_targets[i]);
        addVariable(m_pointsLeft);
    }
    Archive::AutoVariable<int32_t> m_targets[kTargetCount];
    Archive::AutoVariable<int32_t> m_pointsLeft;
};

class NewbieTutorialEnableHudElement : public GameNetworkMessage
{
public:
    NewbieTutorialEnableHudElement(const std::string &name, bool enable, float blinkTime)
        : GameNetworkMessage("NewbieTutorialEnableHudElement"), m_name(name), m_enable(enable), m_blinkTime(blinkTime) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(NewbieTutorialEnableHudElement, "NewbieTutorialEnableHudElement")
    const std::string &getName() const { return m_name.get(); }
    bool getEnable() const { return m_enable.get(); }
    float getBlinkTime() const { return m_blinkTime.get(); }

private:
    void init()
    {
        addVariable(m_name);
        addVariable(m_enable);
        addVariable(m_blinkTime);
    }
    Archive::AutoVariable<std::string> m_name;
    Archive::AutoVariable<bool> m_enable;
    Archive::AutoVariable<float> m_blinkTime;
};

class EditStatsMessage : public GameNetworkMessage
{
public:
    explicit EditStatsMessage(int64_t target) : GameNetworkMessage("EditStatsMessage"), m_target(target) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(EditStatsMessage, "EditStatsMessage")
    int64_t getTarget() const { return m_target.get(); }

private:
    void init() { addVariable(m_target); }
    Archive::AutoVariable<int64_t> m_target;
};

class EditAppearanceMessage : public GameNetworkMessage
{
public:
    explicit EditAppearanceMessage(int64_t target) : GameNetworkMessage("EditAppearanceMessage"), m_target(target) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(EditAppearanceMessage, "EditAppearanceMessage")
    int64_t getTarget() const { return m_target.get(); }

private:
    void init() { addVariable(m_target); }
    Archive::AutoVariable<int64_t> m_target;
};

class CloseHolocronMessage : public GameNetworkMessage
{
public:
    CloseHolocronMessage() : GameNetworkMessage("CloseHolocronMessage") {}
    explicit CloseHolocronMessage(Archive::ReadIterator &source) : GameNetworkMessage("CloseHolocronMessage") { unpack(source); }
};

class OpenHolocronToPageMessage : public GameNetworkMessage
{
public:
    explicit OpenHolocronToPageMessage(const std::string &page) : GameNetworkMessage("OpenHolocronToPageMessage"), m_page(page) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(OpenHolocronToPageMessage, "OpenHolocronToPageMessage")
    const std::string &getPage() const { return m_page.get(); }

private:
    void init() { addVariable(m_page); }
    Archive::AutoVariable<std::string> m_page;
};

class EnterTicketPurchaseModeMessage : public GameNetworkMessage
{
public:
    EnterTicketPurchaseModeMessage(const std::string &planetName, const std::string &travelPointName)
        : GameNetworkMessage("EnterTicketPurchaseModeMessage"), m_planetName(planetName), m_travelPointName(travelPointName) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(EnterTicketPurchaseModeMessage, "EnterTicketPurchaseModeMessage")
    const std::string &getPlanetName() const { return m_planetName.get(); }
    const std::string &getTravelPointName() const { return m_travelPointName.get(); }

private:
    void init()
    {
        addVariable(m_planetName);
        addVariable(m_travelPointName);
    }
    Archive::AutoVariable<std::string> m_planetName;
    Archive::AutoVariable<std::string> m_travelPointName;
};

class EnterStructurePlacementModeMessage : public GameNetworkMessage
{
public:
    EnterStructurePlacementModeMessage(int64_t deedNetworkId, const std::string &structureSharedObjectTemplateName)
        : GameNetworkMessage("EnterStructurePlacementModeMessage"), m_deedNetworkId(deedNetworkId), m_templateName(structureSharedObjectTemplateName) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(EnterStructurePlacementModeMessage, "EnterStructurePlacementModeMessage")
    int64_t getDeedNetworkId() const { return m_deedNetworkId.get(); }
    const std::string &getStructureSharedObjectTemplateName() const { return m_templateName.get(); }

private:
    void init()
    {
        addVariable(m_deedNetworkId);
        addVariable(m_templateName);
    }
    Archive::AutoVariable<int64_t> m_deedNetworkId;
    Archive::AutoVariable<std::string> m_templateName;
};

class ResourceHarvesterActivatePageMessage : public GameNetworkMessage
{
public:
    explicit ResourceHarvesterActivatePageMessage(int64_t harvesterId)
        : GameNetworkMessage("ResourceHarvesterActivatePageMessage::MESSAGE_TYPE"), m_harvesterId(harvesterId) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(ResourceHarvesterActivatePageMessage, "ResourceHarvesterActivatePageMessage::MESSAGE_TYPE")
    int64_t getHarvesterId() const { return m_harvesterId.get(); }

private:
    void init() { addVariable(m_harvesterId); }
    Archive::AutoVariable<int64_t> m_harvesterId;
};

class ConGenericMessage : public GameNetworkMessage
{
public:
    ConGenericMessage(const std::string &message, uint32_t id) : GameNetworkMessage("ConGenericMessage"), m_message(message), m_id(id) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(ConGenericMessage, "ConGenericMessage")
    const std::string &getMessage() const { return m_message.get(); }
    uint32_t getId() const { return m_id.get(); }

private:
    void init()
    {
        addVariable(m_message);
        addVariable(m_id);
    }
    Archive::AutoVariable<std::string> m_message;
    Archive::AutoVariable<uint32_t> m_id;
};

class ExecuteConsoleCommand : public GameNetworkMessage
{
public:
    explicit ExecuteConsoleCommand(const std::string &command) : GameNetworkMessage("ExecuteConsoleCommand"), m_command(command) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(ExecuteConsoleCommand, "ExecuteConsoleCommand")
    const std::string &getCommand() const { return m_command.get(); }

private:
    void init() { addVariable(m_command); }
    Archive::AutoVariable<std::string> m_command;
};

class GetArticleMessage : public GameNetworkMessage
{
public:
    GetArticleMessage(const std::string &articleId, const std::string &language)
        : GameNetworkMessage("GetArticleMessage"), m_articleId(articleId), m_language(language) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(GetArticleMessage, "GetArticleMessage")
    const std::string &getArticleId() const { return m_articleId.get(); }
    const std::string &getLanguage() const { return m_language.get(); }

private:
    void init()
    {
        addVariable(m_articleId);
        addVariable(m_language);
    }
    Archive::AutoVariable<std::string> m_articleId;
    Archive::AutoVariable<std::string> m_language;
};

class SearchKnowledgeBaseMessage : public GameNetworkMessage
{
public:
    SearchKnowledgeBaseMessage(const std::u16string &searchText, const std::string &language)
        : GameNetworkMessage("SearchKnowledgeBaseMessage"), m_searchText(searchText), m_language(language) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(SearchKnowledgeBaseMessage, "SearchKnowledgeBaseMessage")
    const std::u16string &getSearchText() const { return m_searchText.get(); }
    const std::string &getLanguage() const { return m_language.get(); }

private:
    void init()
    {
        addVariable(m_searchText);
        addVariable(m_language);
    }
    Archive::AutoVariable<std::u16string> m_searchText;
    Archive::AutoVariable<std::string> m_language;
};

class LogMessage : public GameNetworkMessage
{
public:
    LogMessage(uint64_t timestamp, const std::string &procId, const std::string &channel, const std::string &text, const std::u16string &unicodeAttach)
        : GameNetworkMessage("LogMessage"), m_timestamp(timestamp), m_procId(procId), m_channel(channel), m_text(text), m_unicodeAttach(unicodeAttach) { init(); }
    // a new message named "LogMessage" (not a copy of the source's stream state) holding copies of the five values
    LogMessage(const LogMessage &other)
        : GameNetworkMessage("LogMessage"), m_timestamp(other.m_timestamp.get()), m_procId(other.m_procId.get()), m_channel(other.m_channel.get()),
          m_text(other.m_text.get()), m_unicodeAttach(other.m_unicodeAttach.get())
    {
        init();
    }
    LogMessage &operator=(const LogMessage &) = delete; // the exe has no LogMessage assignment
    SWG_WORLDMSG_UNPACK_CTOR(LogMessage, "LogMessage")
    uint64_t getTimestamp() const { return m_timestamp.get(); }
    const std::string &getProcId() const { return m_procId.get(); }
    const std::string &getChannel() const { return m_channel.get(); }
    const std::string &getText() const { return m_text.get(); }
    const std::u16string &getUnicodeAttach() const { return m_unicodeAttach.get(); }

private:
    void init()
    {
        addVariable(m_timestamp);
        addVariable(m_procId);
        addVariable(m_channel);
        addVariable(m_text);
        addVariable(m_unicodeAttach);
    }
    Archive::AutoVariable<uint64_t> m_timestamp;
    Archive::AutoVariable<std::string> m_procId;
    Archive::AutoVariable<std::string> m_channel;
    Archive::AutoVariable<std::string> m_text;
    Archive::AutoVariable<std::u16string> m_unicodeAttach;
};

// two more messages GroundScene::receiveMessage reads
//   ClientOpenContainerMessage vtable unpack dtor (the receiver builds one on the stack)
//                            NetworkId containerId (+0x38, accessor), std::string slotName (+0x48, accessor)  V
//   PlayMusicMessage  vtable unpack dtor  std::string fileName (+0x38), NetworkId sourceId (+0x48), int32 (+0x58; 0 = music track, else
//                            sound track: the receiver branch), bool (+0x60, never read by the receiver)  V
class ClientOpenContainerMessage : public GameNetworkMessage
{
public:
    ClientOpenContainerMessage(int64_t containerId, const std::string &slotName) : GameNetworkMessage("ClientOpenContainerMessage"), m_containerId(containerId), m_slotName(slotName) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(ClientOpenContainerMessage, "ClientOpenContainerMessage")
    int64_t getContainerId() const { return m_containerId.get(); }
    const std::string &getSlotName() const { return m_slotName.get(); } // returns a copy in the exe

private:
    void init()
    {
        addVariable(m_containerId);
        addVariable(m_slotName);
    }
    Archive::AutoVariable<int64_t> m_containerId;
    Archive::AutoVariable<std::string> m_slotName;
};

class PlayMusicMessage : public GameNetworkMessage
{
public:
    PlayMusicMessage(const std::string &fileName, int64_t sourceId, int32_t soundId, bool loop)
        : GameNetworkMessage("PlayMusicMessage"), m_fileName(fileName), m_sourceId(sourceId), m_soundId(soundId), m_loop(loop) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(PlayMusicMessage, "PlayMusicMessage")
    const std::string &getFileName() const { return m_fileName.get(); }
    int64_t getSourceId() const { return m_sourceId.get(); }
    int32_t getSoundId() const { return m_soundId.get(); }
    bool getLoop() const { return m_loop.get(); }

private:
    void init()
    {
        addVariable(m_fileName);
        addVariable(m_sourceId);
        addVariable(m_soundId);
        addVariable(m_loop);
    }
    Archive::AutoVariable<std::string> m_fileName;
    Archive::AutoVariable<int64_t> m_sourceId;
    Archive::AutoVariable<int32_t> m_soundId;
    Archive::AutoVariable<bool> m_loop;
};

#endif
