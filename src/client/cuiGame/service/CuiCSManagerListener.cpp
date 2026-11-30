// CuiCSManagerListener.cpp -- see CuiCSManagerListener.h.
#include "CuiCSManagerListener.h"

#include "CuiStringIdsCustomerService.h"
#include "CustomerServiceCategoryArchive.h"
#include "CustomerServiceMessages.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "Message.h"
#include "Receiver.h"
#include "Transceiver.h"

#include <cstdio>

namespace
{
    typedef CuiCSManagerListener::Messages Msgs;

    namespace Transceivers
    {
        MessageDispatch::Transceiver<const Msgs::ConnectPlayerResponse::Response &, Msgs::ConnectPlayerResponse> connectPlayerResponse;
        MessageDispatch::Transceiver<const Msgs::DisconnectPlayerResponse::Response &, Msgs::DisconnectPlayerResponse> disconnectPlayerResponse;         // never emitted
        MessageDispatch::Transceiver<const Msgs::CreateTicketResponse::Response &, Msgs::CreateTicketResponse> createTicketResponse;
        MessageDispatch::Transceiver<const Msgs::RequestCategoriesResponse::Response &, Msgs::RequestCategoriesResponse> requestCategoriesResponse;
        MessageDispatch::Transceiver<const Msgs::SearchKnowledgeBaseResponse::Response &, Msgs::SearchKnowledgeBaseResponse> searchKnowledgeBaseResponse;
        MessageDispatch::Transceiver<const Msgs::GetArticleResponse::Response &, Msgs::GetArticleResponse> getArticleResponse;
    }

    // CSAssist::CSAssistGameAPIResult (the values the listener tests)
    enum CSAssistGameAPIResult
    {
        CSASSIST_RESULT_SUCCESS = 0,
        CSASSIST_RESULT_NOCREATE_TICKET = 6,
        CSASSIST_RESULT_ALREADY_REGISTERED = 16
    };

    namespace MessageNames
    {
        const char *const AppendCommentResponseMessage = "AppendCommentResponseMessage";
        const char *const CancelTicketResponseMessage = "CancelTicketResponseMessage";
        const char *const ConnectPlayerResponseMessage = "ConnectPlayerResponseMessage";
        const char *const CreateTicketResponseMessage = "CreateTicketResponseMessage";
        const char *const GetCommentsResponseMessage = "GetCommentsResponseMessage";
        const char *const GetTicketsResponseMessage = "GetTicketsResponseMessage";
        const char *const RequestCategoriesResponseMessage = "RequestCategoriesResponseMessage";
        const char *const SearchKnowledgeBaseResponseMessage = "SearchKnowledgeBaseResponseMessage";
        const char *const GetArticleResponseMessage = "GetArticleResponseMessage";
        const char *const NewTicketActivityResponseMessage = "NewTicketActivityResponseMessage";
    }

    void reportDropped(const char *name)
    {
        std::fprintf(stderr, "CuiCSManagerListener: %s could not be read; dropped\n", name);
    }

    // the Listener (RTTI CSManagerListener::Listener, vtable; receiveMessage)
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver()
        {
            // the order
            connectToMessage(MessageNames::AppendCommentResponseMessage);
            connectToMessage(MessageNames::CancelTicketResponseMessage);
            connectToMessage(MessageNames::ConnectPlayerResponseMessage);
            connectToMessage(MessageNames::CreateTicketResponseMessage);
            connectToMessage(MessageNames::GetCommentsResponseMessage);
            connectToMessage(MessageNames::GetTicketsResponseMessage);
            connectToMessage(MessageNames::RequestCategoriesResponseMessage);
            connectToMessage(MessageNames::SearchKnowledgeBaseResponseMessage);
            connectToMessage(MessageNames::GetArticleResponseMessage);
            connectToMessage(MessageNames::NewTicketActivityResponseMessage);
        }
        virtual ~Listener() {}

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
            if (!envelope)
                return;
            Archive::ReadIterator ri = envelope->getReadIterator();

            try
            {
                if (message.isType(MessageNames::ConnectPlayerResponseMessage))
                {
                    const ConnectPlayerResponseMessage msg(ri);
                    const bool response = (msg.getValue() == CSASSIST_RESULT_SUCCESS) || (msg.getValue() == CSASSIST_RESULT_ALREADY_REGISTERED);

                    Transceivers::connectPlayerResponse.emitMessage(response);
                    CustomerServiceManager::requestConnectionResponse(response);
                }
                else if (message.isType(MessageNames::RequestCategoriesResponseMessage))
                {
                    const RequestCategoriesResponseMessage msg(ri);
                    std::vector<CustomerServiceCategory> categories;
                    if (!CustomerServiceCategoryArchive::decodeList(msg.getCategories().bytes, categories))
                    {
                        reportDropped(MessageNames::RequestCategoriesResponseMessage);
                        return;
                    }

                    Transceivers::requestCategoriesResponse.emitMessage(categories);
                    CustomerServiceManager::requestTicketCategoriesResponse(categories);
                }
                else if (message.isType(MessageNames::CreateTicketResponseMessage))
                {
                    const CreateTicketResponseMessage msg(ri);

                    const bool success = (msg.getResult() == CSASSIST_RESULT_SUCCESS);
                    const unsigned int ticketId = msg.getTicketId();

                    if ((msg.getResult() == CSASSIST_RESULT_NOCREATE_TICKET) && (ticketId == 0))
                    {
                        // Ticket creation failed because the ticket limit has been reached
                        CustomerServiceManager::Host *const host = CustomerServiceManager::getHost();
                        if (host)
                            host->sendPrelocalizedChat(CuiStringIdsCustomerService::ticket_create_failed_ticket_limit_reached().localize());
                    }
                    else
                    {
                        Transceivers::createTicketResponse.emitMessage(std::make_pair(success, ticketId));
                        CustomerServiceManager::requestTicketCreationResponse(success, ticketId);
                    }
                }
                else if (message.isType(MessageNames::AppendCommentResponseMessage))
                {
                    const AppendCommentResponseMessage msg(ri);
                    CustomerServiceManager::requestAppendTicketCommentResponse(msg.getResult() == CSASSIST_RESULT_SUCCESS, msg.getTicketId());
                }
                else if (message.isType(MessageNames::CancelTicketResponseMessage))
                {
                    const CancelTicketResponseMessage msg(ri);
                    CustomerServiceManager::requestTicketCancellationResponse(msg.getResult() == CSASSIST_RESULT_SUCCESS, msg.getTicketId());
                }
                else if (message.isType(MessageNames::GetTicketsResponseMessage))
                {
                    const GetTicketsResponseMessage msg(ri);
                    CustomerServiceManager::requestTicketsResponse(msg.getResult() == CSASSIST_RESULT_SUCCESS, msg);
                }
                else if (message.isType(MessageNames::GetCommentsResponseMessage))
                {
                    const GetCommentsResponseMessage msg(ri);
                    CustomerServiceManager::requestTicketCommentsResponse(msg.getResult() == CSASSIST_RESULT_SUCCESS, msg.getComments());
                }
                else if (message.isType(MessageNames::SearchKnowledgeBaseResponseMessage))
                {
                    const SearchKnowledgeBaseResponseMessage msg(ri);
                    Transceivers::searchKnowledgeBaseResponse.emitMessage(std::make_pair(msg.getResult() == CSASSIST_RESULT_SUCCESS, msg.getSearchResults()));
                }
                else if (message.isType(MessageNames::GetArticleResponseMessage))
                {
                    const GetArticleResponseMessage msg(ri);
                    Transceivers::getArticleResponse.emitMessage(std::make_pair(msg.getResult() == CSASSIST_RESULT_SUCCESS, Unicode::String(msg.getArticle())));
                }
                else if (message.isType(MessageNames::NewTicketActivityResponseMessage))
                {
                    const NewTicketActivityResponseMessage msg(ri);
                    CustomerServiceManager::requestNewTicketActivityResponseMessage(msg.getOk(), static_cast<int>(msg.getCount()));
                }
            }
            catch (const Archive::ReadException &)
            {
                reportDropped("a customer service message");
            }
        }
    };

    Listener *s_listener = nullptr;
}

void CuiCSManagerListener::install() { s_listener = new Listener; }

void CuiCSManagerListener::remove()
{
    delete s_listener;
    s_listener = nullptr;
}

bool CuiCSManagerListener::isInstalled() { return s_listener != nullptr; }
MessageDispatch::Receiver *CuiCSManagerListener::getReceiver() { return s_listener; }
