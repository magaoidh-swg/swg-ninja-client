// CuiCSManagerListener.h -- the receiver of the customer service messages: the answers of the customer service server (connect, categories, tickets, comments, new ticket
// activity, knowledge base search and articles) go to CustomerServiceManager and, for the ones the help screens wait for, out through MessageDispatch transceivers.
//
//
// build; a message whose body cannot be parsed would have thrown out of the original receiver -- here the message is dropped (a line on stderr).
#ifndef SWG_CLIENT_CUIGAME_SERVICE_CUICSMANAGERLISTENER_H
#define SWG_CLIENT_CUIGAME_SERVICE_CUICSMANAGERLISTENER_H

#include "CommerceTypes.h"
#include "CustomerServiceManager.h"
#include "Unicode.h"

#include <utility>
#include <vector>

namespace MessageDispatch { class Receiver; }

class CuiCSManagerListener
{
public:
    struct Messages
    {
        struct ConnectPlayerResponse { typedef bool Response; };
        struct DisconnectPlayerResponse { typedef bool Response; };
        struct CreateTicketResponse { typedef std::pair<bool, unsigned int> Response; };
        struct RequestCategoriesResponse { typedef std::vector<CustomerServiceCategory> Response; };
        struct SearchKnowledgeBaseResponse { typedef std::pair<bool, std::vector<NetCsSearchResult> > Response; };
        struct GetArticleResponse { typedef std::pair<bool, Unicode::String> Response; };
    };

    static void install();
    static void remove();

    // test support
    static bool isInstalled();
    static MessageDispatch::Receiver *getReceiver();        // the Listener
};

#endif
