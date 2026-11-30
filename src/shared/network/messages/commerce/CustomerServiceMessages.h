// CustomerServiceMessages.h -- customer-service (ticket / comment / knowledge base) messages.
//
#ifndef SWG_NETWORK_MESSAGES_COMMERCE_CUSTOMERSERVICEMESSAGES_H
#define SWG_NETWORK_MESSAGES_COMMERCE_CUSTOMERSERVICEMESSAGES_H

#include "CommerceTypes.h"

// (i32 result, u32 ticketId) responses
#define SWG_COMMERCEMSG_RESULT_TICKET(Class)                                                                           \
    class Class : public GameNetworkMessage                                                                            \
    {                                                                                                                  \
    public:                                                                                                            \
        Class(int32_t result, uint32_t ticketId) : GameNetworkMessage(#Class), m_result(result), m_ticketId(ticketId) \
        {                                                                                                              \
            init();                                                                                                    \
        }                                                                                                              \
        SWG_COMMERCEMSG_UNPACK_CTOR(Class, #Class)                                                                     \
        int32_t getResult() const { return m_result.get(); }                                                           \
        uint32_t getTicketId() const { return m_ticketId.get(); }                                                      \
                                                                                                                       \
    private:                                                                                                           \
        void init() { addVariable(m_result); addVariable(m_ticketId); }                                                \
        Archive::AutoVariable<int32_t> m_result;                                                                       \
        Archive::AutoVariable<uint32_t> m_ticketId;                                                                    \
    };

class GetTicketsMessage : public GameNetworkMessage
{
public:
    GetTicketsMessage(uint32_t start, uint32_t count) : GameNetworkMessage("GetTicketsMessage"), m_start(start), m_count(count), m_stationId(0) { init(); }
    SWG_COMMERCEMSG_UNPACK_CTOR(GetTicketsMessage, "GetTicketsMessage")
    uint32_t getStart() const { return m_start.get(); }
    uint32_t getCount() const { return m_count.get(); }
    uint32_t getStationId() const { return m_stationId.get(); }

private:
    void init()
    {
        addVariable(m_start);
        addVariable(m_count);
        addVariable(m_stationId);
    }
    Archive::AutoVariable<uint32_t> m_start, m_count, m_stationId;
};

class CreateTicketMessage : public GameNetworkMessage
{
public:
    CreateTicketMessage(const std::string &characterName, uint32_t category, uint32_t subCategory, const std::u16string &details,
                        const std::u16string &hiddenDetails, const std::u16string &harassingPlayerName, const std::string &language,
                        bool isBug = false)
        : GameNetworkMessage("CreateTicketMessage"), m_characterName(characterName), m_category(category), m_subCategory(subCategory),
          m_details(details), m_hiddenDetails(hiddenDetails), m_harassingPlayerName(harassingPlayerName), m_language(language),
          m_stationId(0), m_isBug(isBug)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(CreateTicketMessage, "CreateTicketMessage")
    const std::string &getCharacterName() const { return m_characterName.get(); }
    uint32_t getCategory() const { return m_category.get(); }
    uint32_t getSubCategory() const { return m_subCategory.get(); }
    const std::u16string &getDetails() const { return m_details.get(); }
    const std::u16string &getHiddenDetails() const { return m_hiddenDetails.get(); }
    const std::u16string &getHarassingPlayerName() const { return m_harassingPlayerName.get(); }
    const std::string &getLanguage() const { return m_language.get(); }
    uint32_t getStationId() const { return m_stationId.get(); }
    bool isBug() const { return m_isBug.get(); }

private:
    void init()
    {
        addVariable(m_characterName);
        addVariable(m_category);
        addVariable(m_subCategory);
        addVariable(m_details);
        addVariable(m_hiddenDetails);
        addVariable(m_harassingPlayerName);
        addVariable(m_language);
        addVariable(m_stationId);
        addVariable(m_isBug);
    }
    Archive::AutoVariable<std::string> m_characterName;
    Archive::AutoVariable<uint32_t> m_category, m_subCategory;
    Archive::AutoVariable<std::u16string> m_details, m_hiddenDetails, m_harassingPlayerName;
    Archive::AutoVariable<std::string> m_language;
    Archive::AutoVariable<uint32_t> m_stationId;
    Archive::AutoVariable<bool> m_isBug;
};

class GetCommentsMessage : public GameNetworkMessage
{
public:
    explicit GetCommentsMessage(uint32_t ticketId) : GameNetworkMessage("GetCommentsMessage"), m_ticketId(ticketId) { init(); }
    SWG_COMMERCEMSG_UNPACK_CTOR(GetCommentsMessage, "GetCommentsMessage")
    uint32_t getTicketId() const { return m_ticketId.get(); }

private:
    void init() { addVariable(m_ticketId); }
    Archive::AutoVariable<uint32_t> m_ticketId;
};

class CancelTicketMessage : public GameNetworkMessage
{
public:
    CancelTicketMessage(uint32_t ticketId, const std::u16string &comment)
        : GameNetworkMessage("CancelTicketMessage"), m_ticketId(ticketId), m_comment(comment), m_stationId(0)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(CancelTicketMessage, "CancelTicketMessage")
    uint32_t getTicketId() const { return m_ticketId.get(); }
    const std::u16string &getComment() const { return m_comment.get(); }
    uint32_t getStationId() const { return m_stationId.get(); }

private:
    void init()
    {
        addVariable(m_ticketId);
        addVariable(m_comment);
        addVariable(m_stationId);
    }
    Archive::AutoVariable<uint32_t> m_ticketId;
    Archive::AutoVariable<std::u16string> m_comment;
    Archive::AutoVariable<uint32_t> m_stationId;
};

class AppendCommentMessage : public GameNetworkMessage
{
public:
    AppendCommentMessage(uint32_t ticketId, const std::string &characterName, const std::u16string &comment)
        : GameNetworkMessage("AppendCommentMessage"), m_ticketId(ticketId), m_characterName(characterName), m_comment(comment), m_stationId(0)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(AppendCommentMessage, "AppendCommentMessage")
    uint32_t getTicketId() const { return m_ticketId.get(); }
    const std::string &getCharacterName() const { return m_characterName.get(); }
    const std::u16string &getComment() const { return m_comment.get(); }
    uint32_t getStationId() const { return m_stationId.get(); }

private:
    void init()
    {
        addVariable(m_ticketId);
        addVariable(m_characterName);
        addVariable(m_comment);
        addVariable(m_stationId);
    }
    Archive::AutoVariable<uint32_t> m_ticketId;
    Archive::AutoVariable<std::string> m_characterName;
    Archive::AutoVariable<std::u16string> m_comment;
    Archive::AutoVariable<uint32_t> m_stationId;
};

SWG_COMMERCEMSG_RESULT_TICKET(CreateTicketResponseMessage)
SWG_COMMERCEMSG_RESULT_TICKET(CancelTicketResponseMessage)
SWG_COMMERCEMSG_RESULT_TICKET(AppendCommentResponseMessage)

class GetTicketsResponseMessage : public GameNetworkMessage
{
public:
    GetTicketsResponseMessage(int32_t result, uint32_t totalTickets, const std::vector<NetCsTicket> &tickets)
        : GameNetworkMessage("GetTicketsResponseMessage"), m_result(result), m_totalNumTickets(totalTickets), m_tickets(tickets)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(GetTicketsResponseMessage, "GetTicketsResponseMessage")
    int32_t getResult() const { return m_result.get(); }
    uint32_t getTotalNumTickets() const { return m_totalNumTickets.get(); }
    const std::vector<NetCsTicket> &getTickets() const { return m_tickets.get(); }

private:
    void init()
    {
        addVariable(m_result);
        addVariable(m_totalNumTickets);
        addVariable(m_tickets);
    }
    Archive::AutoVariable<int32_t> m_result;
    Archive::AutoVariable<uint32_t> m_totalNumTickets;
    Archive::AutoArray<NetCsTicket> m_tickets;
};

class GetCommentsResponseMessage : public GameNetworkMessage
{
public:
    GetCommentsResponseMessage(int32_t result, const std::vector<NetCsComment> &comments)
        : GameNetworkMessage("GetCommentsResponseMessage"), m_result(result), m_comments(comments)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(GetCommentsResponseMessage, "GetCommentsResponseMessage")
    int32_t getResult() const { return m_result.get(); }
    const std::vector<NetCsComment> &getComments() const { return m_comments.get(); }

private:
    void init()
    {
        addVariable(m_result);
        addVariable(m_comments);
    }
    Archive::AutoVariable<int32_t> m_result;
    Archive::AutoArray<NetCsComment> m_comments;
};

class GetArticleResponseMessage : public GameNetworkMessage
{
public:
    GetArticleResponseMessage(int32_t result, const std::u16string &article)
        : GameNetworkMessage("GetArticleResponseMessage"), m_result(result), m_article(article)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(GetArticleResponseMessage, "GetArticleResponseMessage")
    int32_t getResult() const { return m_result.get(); }
    const std::u16string &getArticle() const { return m_article.get(); }

private:
    void init()
    {
        addVariable(m_result);
        addVariable(m_article);
    }
    Archive::AutoVariable<int32_t> m_result;
    Archive::AutoVariable<std::u16string> m_article;
};

class SearchKnowledgeBaseResponseMessage : public GameNetworkMessage
{
public:
    SearchKnowledgeBaseResponseMessage(int32_t result, const std::vector<NetCsSearchResult> &searchResults)
        : GameNetworkMessage("SearchKnowledgeBaseResponseMessage"), m_result(result), m_searchResults(searchResults)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(SearchKnowledgeBaseResponseMessage, "SearchKnowledgeBaseResponseMessage")
    int32_t getResult() const { return m_result.get(); }
    const std::vector<NetCsSearchResult> &getSearchResults() const { return m_searchResults.get(); }

private:
    void init()
    {
        addVariable(m_result);
        addVariable(m_searchResults);
    }
    Archive::AutoVariable<int32_t> m_result;
    Archive::AutoArray<NetCsSearchResult> m_searchResults;
};

#endif
