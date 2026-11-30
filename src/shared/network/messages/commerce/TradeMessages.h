// TradeMessages.h -- secure trade messages (sharedNetworkMessages) and VerifyPlayerNameMessage.
//
#ifndef SWG_NETWORK_MESSAGES_COMMERCE_TRADEMESSAGES_H
#define SWG_NETWORK_MESSAGES_COMMERCE_TRADEMESSAGES_H

#include "CommerceTypes.h"

// message with a single NetworkId member
#define SWG_COMMERCEMSG_ONE_ID(Class, Getter)                                                            \
    class Class : public GameNetworkMessage                                                              \
    {                                                                                                    \
    public:                                                                                              \
        explicit Class(int64_t id) : GameNetworkMessage(#Class), m_id(id) { init(); }                    \
        SWG_COMMERCEMSG_UNPACK_CTOR(Class, #Class)                                                       \
        int64_t Getter() const { return m_id.get(); }                                                    \
                                                                                                         \
    private:                                                                                             \
        void init() { addVariable(m_id); }                                                               \
        Archive::AutoVariable<int64_t> m_id;                                                             \
    };

// message without members
#define SWG_COMMERCEMSG_EMPTY(Class)                                                                     \
    class Class : public GameNetworkMessage                                                              \
    {                                                                                                    \
    public:                                                                                              \
        Class() : GameNetworkMessage(#Class) {}                                                          \
        explicit Class(Archive::ReadIterator &source) : GameNetworkMessage(#Class) { unpack(source); }   \
    };

SWG_COMMERCEMSG_ONE_ID(BeginTradeMessage, getPlayerId)
SWG_COMMERCEMSG_ONE_ID(AddItemMessage, getNetworkId)
SWG_COMMERCEMSG_ONE_ID(AddItemFailedMessage, getNetworkId)
SWG_COMMERCEMSG_ONE_ID(RemoveItemMessage, getNetworkId)

SWG_COMMERCEMSG_EMPTY(AbortTradeMessage)
SWG_COMMERCEMSG_EMPTY(TradeCompleteMessage)
SWG_COMMERCEMSG_EMPTY(AcceptTransactionMessage)
SWG_COMMERCEMSG_EMPTY(UnAcceptTransactionMessage)
SWG_COMMERCEMSG_EMPTY(VerifyTradeMessage)
SWG_COMMERCEMSG_EMPTY(DenyTradeMessage)
SWG_COMMERCEMSG_EMPTY(BeginVerificationMessage)

class GiveMoneyMessage : public GameNetworkMessage
{
public:
    explicit GiveMoneyMessage(int32_t amount) : GameNetworkMessage("GiveMoneyMessage"), m_amount(amount) { init(); }
    SWG_COMMERCEMSG_UNPACK_CTOR(GiveMoneyMessage, "GiveMoneyMessage")
    int32_t getAmount() const { return m_amount.get(); }

private:
    void init() { addVariable(m_amount); }
    Archive::AutoVariable<int32_t> m_amount;
};

class VerifyPlayerNameMessage : public GameNetworkMessage
{
public:
    VerifyPlayerNameMessage(const std::u16string &characterName, int64_t sourceNetworkId)
        : GameNetworkMessage("VerifyPlayerNameMessage"), m_playerName(characterName), m_sourceNetworkId(sourceNetworkId)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(VerifyPlayerNameMessage, "VerifyPlayerNameMessage")
    const std::u16string &getPlayerName() const { return m_playerName.get(); }
    int64_t getSourceNetworkId() const { return m_sourceNetworkId.get(); }

private:
    void init()
    {
        addVariable(m_playerName);
        addVariable(m_sourceNetworkId);
    }
    Archive::AutoVariable<std::u16string> m_playerName;
    Archive::AutoVariable<int64_t> m_sourceNetworkId;
};

#endif
