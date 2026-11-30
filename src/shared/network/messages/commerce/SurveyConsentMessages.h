// SurveyConsentMessages.h -- sharedGame survey / consent / permission-list messages and
// ConsentResponseMessage (sharedNetworkMessages).
//
#ifndef SWG_NETWORK_MESSAGES_COMMERCE_SURVEYCONSENTMESSAGES_H
#define SWG_NETWORK_MESSAGES_COMMERCE_SURVEYCONSENTMESSAGES_H

#include "CommerceTypes.h"

class SurveyMessage : public GameNetworkMessage
{
public:
    explicit SurveyMessage(const std::vector<NetSurveyDataItem> &data) : GameNetworkMessage("SurveyMessage"), m_data(data) { init(); }
    SWG_COMMERCEMSG_UNPACK_CTOR(SurveyMessage, "SurveyMessage")
    const std::vector<NetSurveyDataItem> &getData() const { return m_data.get(); }

private:
    void init() { addVariable(m_data); }
    Archive::AutoArray<NetSurveyDataItem> m_data;
};

class ResourceListForSurveyMessage : public GameNetworkMessage
{
public:
    ResourceListForSurveyMessage(const std::vector<NetResourceListDataItem> &data, const std::string &type, int64_t surveyToolId)
        : GameNetworkMessage("ResourceListForSurveyMessage"), m_data(data), m_surveyType(type), m_surveyToolId(surveyToolId)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(ResourceListForSurveyMessage, "ResourceListForSurveyMessage")
    const std::vector<NetResourceListDataItem> &getData() const { return m_data.get(); }
    const std::string &getType() const { return m_surveyType.get(); }
    int64_t getSurveyToolId() const { return m_surveyToolId.get(); }

private:
    void init()
    {
        addVariable(m_data);
        addVariable(m_surveyType);
        addVariable(m_surveyToolId);
    }
    Archive::AutoArray<NetResourceListDataItem> m_data;
    Archive::AutoVariable<std::string> m_surveyType;
    Archive::AutoVariable<int64_t> m_surveyToolId;
};

class ConsentRequestMessage : public GameNetworkMessage
{
public:
    ConsentRequestMessage(const NetProsePackage &question, int32_t id) : GameNetworkMessage("ConsentRequestMessage"), m_question(question), m_id(id) { init(); }
    SWG_COMMERCEMSG_UNPACK_CTOR(ConsentRequestMessage, "ConsentRequestMessage")
    const NetProsePackage &getQuestion() const { return m_question.get(); }
    int32_t getId() const { return m_id.get(); }

private:
    void init()
    {
        addVariable(m_question);
        addVariable(m_id);
    }
    Archive::AutoVariable<NetProsePackage> m_question;
    Archive::AutoVariable<int32_t> m_id;
};

class PermissionListCreateMessage : public GameNetworkMessage
{
public:
    PermissionListCreateMessage(const std::vector<std::u16string> &currentMembers, const std::vector<std::u16string> &nearbyPeople,
                                const std::u16string &listName)
        : GameNetworkMessage("PermissionListCreateMessage"), m_currentMembers(currentMembers), m_nearbyPeople(nearbyPeople), m_listName(listName)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(PermissionListCreateMessage, "PermissionListCreateMessage")
    const std::vector<std::u16string> &getCurrentMembers() const { return m_currentMembers.get(); }
    const std::vector<std::u16string> &getNearbyPeople() const { return m_nearbyPeople.get(); }
    const std::u16string &getListName() const { return m_listName.get(); }

private:
    void init()
    {
        addVariable(m_currentMembers);
        addVariable(m_nearbyPeople);
        addVariable(m_listName);
    }
    Archive::AutoArray<std::u16string> m_currentMembers, m_nearbyPeople;
    Archive::AutoVariable<std::u16string> m_listName;
};

class ConsentResponseMessage : public GameNetworkMessage
{
public:
    ConsentResponseMessage(int64_t networkId, int32_t id, bool response)
        : GameNetworkMessage("ConsentResponseMessage"), m_networkId(networkId), m_id(id), m_response(response)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(ConsentResponseMessage, "ConsentResponseMessage")
    int64_t getNetworkId() const { return m_networkId.get(); }
    int32_t getId() const { return m_id.get(); }
    bool getResponse() const { return m_response.get(); }

private:
    void init()
    {
        addVariable(m_networkId);
        addVariable(m_id);
        addVariable(m_response);
    }
    Archive::AutoVariable<int64_t> m_networkId;
    Archive::AutoVariable<int32_t> m_id;
    Archive::AutoVariable<bool> m_response;
};

#endif
