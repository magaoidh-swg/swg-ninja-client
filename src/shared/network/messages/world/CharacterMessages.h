// CharacterMessages.h -- login-phase character creation / deletion / random name messages.
// Wire layout and offset conventions as in ShipMessages.h.
//
//   ClientCreateCharacter
//                            std::string appearanceData (+0x38), Unicode name (+0x48), std::string raceTemplate (+0x58), std::string startingLocation (+0x68),
//                            std::string hairTemplate (+0x78), std::string hairData (+0x88), std::string profession (+0x98), bool jedi (+0xA8; Core3: "unknown
//                            byte"), float height (+0xB0), Unicode biography (+0xB8), bool useNewbieTutorial (+0xC8)
//   ClientCreateCharacterSuccess  NetworkId characterId
//   ClientCreateCharacterFailed  Unicode name (+0x38), StringId errorMessage (+0x48)
//   ClientRandomNameRequest  std::string raceTemplate
//   ClientRandomNameResponse  std::string raceTemplate, Unicode name, StringId approval
//   RefreshCharacterList  no members
//   DeleteCharacterMessage  uint32 clusterId (+0x38), NetworkId characterId (+0x40)
//   DeleteCharacterReplyMessage  int32 resultCode (+0x38)
#ifndef SWG_NETWORKMESSAGES_WORLD_CHARACTERMESSAGES_H
#define SWG_NETWORKMESSAGES_WORLD_CHARACTERMESSAGES_H

#include "ShipMessages.h"

class ClientCreateCharacter : public GameNetworkMessage
{
public:
    ClientCreateCharacter(const std::string &appearanceData, const std::u16string &name, const std::string &raceTemplate, const std::string &startingLocation,
                          const std::string &hairTemplate, const std::string &hairData, const std::string &profession, bool jedi, float height,
                          const std::u16string &biography, bool useNewbieTutorial)
        : GameNetworkMessage("ClientCreateCharacter"), m_appearanceData(appearanceData), m_name(name), m_raceTemplate(raceTemplate),
          m_startingLocation(startingLocation), m_hairTemplate(hairTemplate), m_hairData(hairData), m_profession(profession), m_jedi(jedi), m_height(height),
          m_biography(biography), m_useNewbieTutorial(useNewbieTutorial)
    {
        init();
    }
    SWG_WORLDMSG_UNPACK_CTOR(ClientCreateCharacter, "ClientCreateCharacter")
    const std::string &getAppearanceData() const { return m_appearanceData.get(); }
    const std::u16string &getCharacterName() const { return m_name.get(); }
    const std::string &getRaceTemplate() const { return m_raceTemplate.get(); }
    const std::string &getStartingLocation() const { return m_startingLocation.get(); }
    const std::string &getHairTemplate() const { return m_hairTemplate.get(); }
    const std::string &getHairData() const { return m_hairData.get(); }
    const std::string &getProfession() const { return m_profession.get(); }
    bool getJedi() const { return m_jedi.get(); }
    float getHeight() const { return m_height.get(); }
    const std::u16string &getBiography() const { return m_biography.get(); }
    bool getUseNewbieTutorial() const { return m_useNewbieTutorial.get(); }

private:
    void init()
    {
        addVariable(m_appearanceData);
        addVariable(m_name);
        addVariable(m_raceTemplate);
        addVariable(m_startingLocation);
        addVariable(m_hairTemplate);
        addVariable(m_hairData);
        addVariable(m_profession);
        addVariable(m_jedi);
        addVariable(m_height);
        addVariable(m_biography);
        addVariable(m_useNewbieTutorial);
    }
    Archive::AutoVariable<std::string> m_appearanceData;
    Archive::AutoVariable<std::u16string> m_name;
    Archive::AutoVariable<std::string> m_raceTemplate, m_startingLocation, m_hairTemplate, m_hairData, m_profession;
    Archive::AutoVariable<bool> m_jedi;
    Archive::AutoVariable<float> m_height;
    Archive::AutoVariable<std::u16string> m_biography;
    Archive::AutoVariable<bool> m_useNewbieTutorial;
};

class ClientCreateCharacterSuccess : public GameNetworkMessage
{
public:
    explicit ClientCreateCharacterSuccess(int64_t characterId) : GameNetworkMessage("ClientCreateCharacterSuccess"), m_characterId(characterId) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(ClientCreateCharacterSuccess, "ClientCreateCharacterSuccess")
    int64_t getCharacterId() const { return m_characterId.get(); }

private:
    void init() { addVariable(m_characterId); }
    Archive::AutoVariable<int64_t> m_characterId;
};

class ClientCreateCharacterFailed : public GameNetworkMessage
{
public:
    ClientCreateCharacterFailed(const std::u16string &name, const StringIdWire &errorMessage)
        : GameNetworkMessage("ClientCreateCharacterFailed"), m_name(name), m_errorMessage(errorMessage) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(ClientCreateCharacterFailed, "ClientCreateCharacterFailed")
    const std::u16string &getName() const { return m_name.get(); }
    const StringIdWire &getErrorMessage() const { return m_errorMessage.get(); }

private:
    void init()
    {
        addVariable(m_name);
        addVariable(m_errorMessage);
    }
    Archive::AutoVariable<std::u16string> m_name;
    Archive::AutoVariable<StringIdWire> m_errorMessage;
};

class ClientRandomNameRequest : public GameNetworkMessage
{
public:
    explicit ClientRandomNameRequest(const std::string &raceTemplate) : GameNetworkMessage("ClientRandomNameRequest"), m_raceTemplate(raceTemplate) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(ClientRandomNameRequest, "ClientRandomNameRequest")
    const std::string &getRaceTemplate() const { return m_raceTemplate.get(); }

private:
    void init() { addVariable(m_raceTemplate); }
    Archive::AutoVariable<std::string> m_raceTemplate;
};

class ClientRandomNameResponse : public GameNetworkMessage
{
public:
    ClientRandomNameResponse(const std::string &raceTemplate, const std::u16string &name, const StringIdWire &approval)
        : GameNetworkMessage("ClientRandomNameResponse"), m_raceTemplate(raceTemplate), m_name(name), m_approval(approval) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(ClientRandomNameResponse, "ClientRandomNameResponse")
    const std::string &getRaceTemplate() const { return m_raceTemplate.get(); }
    const std::u16string &getName() const { return m_name.get(); }
    const StringIdWire &getApproval() const { return m_approval.get(); }

private:
    void init()
    {
        addVariable(m_raceTemplate);
        addVariable(m_name);
        addVariable(m_approval);
    }
    Archive::AutoVariable<std::string> m_raceTemplate;
    Archive::AutoVariable<std::u16string> m_name;
    Archive::AutoVariable<StringIdWire> m_approval;
};

class RefreshCharacterList : public GameNetworkMessage
{
public:
    RefreshCharacterList() : GameNetworkMessage("RefreshCharacterList") {}
    // never calls AutoByteStream::unpack (no members): the stream is left untouched
    explicit RefreshCharacterList(Archive::ReadIterator &) : GameNetworkMessage("RefreshCharacterList") {}
};

class DeleteCharacterMessage : public GameNetworkMessage
{
public:
    DeleteCharacterMessage(uint32_t clusterId, int64_t characterId) : GameNetworkMessage("DeleteCharacterMessage"), m_clusterId(clusterId), m_characterId(characterId) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(DeleteCharacterMessage, "DeleteCharacterMessage")
    uint32_t getClusterId() const { return m_clusterId.get(); }
    int64_t getCharacterId() const { return m_characterId.get(); }

private:
    void init()
    {
        addVariable(m_clusterId);
        addVariable(m_characterId);
    }
    Archive::AutoVariable<uint32_t> m_clusterId;
    Archive::AutoVariable<int64_t> m_characterId;
};

class DeleteCharacterReplyMessage : public GameNetworkMessage
{
public:
    explicit DeleteCharacterReplyMessage(int32_t resultCode) : GameNetworkMessage("DeleteCharacterReplyMessage"), m_resultCode(resultCode) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(DeleteCharacterReplyMessage, "DeleteCharacterReplyMessage")
    int32_t getResultCode() const { return m_resultCode.get(); }

private:
    void init() { addVariable(m_resultCode); }
    Archive::AutoVariable<int32_t> m_resultCode;
};

#endif
