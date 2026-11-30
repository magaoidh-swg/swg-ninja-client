// CustomerServiceManager.cpp -- see CustomerServiceManager.h for the statics of the original and the Host seams.
#include "CustomerServiceManager.h"

#include "CuiStringIdsCustomerService.h"
#include "CustomerServiceMessages.h"
#include "ExitChain.h"
#include "FileName.h"
#include "Crc.h"
#include "GameMessages.h"
#include "InstallTimer.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <utility>

namespace
{
    typedef CustomerServiceManager CSM;

    CSM::Host *s_host = nullptr;

    CSM::Host &host()
    {
        if (!s_host)
        {
            std::fputs("CustomerServiceManager: no Host installed (CustomerServiceManager::setHost)\n", stderr);
            std::abort();
        }
        return *s_host;
    }

    namespace Transceivers
    {
        MessageDispatch::Transceiver<const CSM::Messages::RequestTicketsResponse::Response &, CSM::Messages::RequestTicketsResponse> requestTicketsResponse;
        MessageDispatch::Transceiver<const CSM::Messages::RequestTicketCommentsResponse::Response &, CSM::Messages::RequestTicketCommentsResponse> requestTicketCommentsResponse;
        MessageDispatch::Transceiver<const CSM::Messages::RequestTicketCategoriesResponse::Response &, CSM::Messages::RequestTicketCategoriesResponse> requestTicketCategoriesResponse;
    }

    // the file statics of the original
    bool s_installed = false;
    bool s_customerServiceConnected = false;
    float s_connectionRequestTimer = 0.0f;
    const float s_connectionRequestTimeoutTime = 10.0f * 60.0f;   // 600.0f
    int s_maximumNumberOfCustomerServiceTicketsAllowed = 1;
    CSM::TicketCategoryList s_ticketCategoryList;
    CSM::TicketCategoryList s_serviceCategoryList;
    CSM::TicketCategoryList s_bugCategoryList;
    CSM::TicketList s_ticketList;
    CSM::TicketCommentsList s_ticketCommentsList;

    const bool s_true = true;

    void emitTicketsResponse() { Transceivers::requestTicketsResponse.emitMessage(s_true); }

    void enqueueCommandByName(const char *name, const Unicode::String &params)
    {
        host().enqueueCommand(Crc::normalizeAndCalculate(name), NetworkId::cms_invalid, params);
    }

    void sendGetTicketsMessage()
    {
        if (host().hasPlayer())
            host().sendNetworkMessage(GetTicketsMessage(0, 1000), true);
    }

    void sendRequestCategoriesMessage()
    {
        if (host().hasPlayer())
            host().sendNetworkMessage(RequestCategoriesMessage(host().getLocaleString()), true);
    }

    void sendNewTicketActivityMessage()
    {
        if (host().hasPlayer())
            host().sendNetworkMessage(NewTicketActivityMessage(0), true);
    }

    // the categories of the requested type(s), sorted by name, each with its (sorted) sub categories of the type
    CSM::TicketCategoryList buildTicketCategoryList(bool isBugType, bool isServiceType)
    {
        typedef std::map<Unicode::String, CustomerServiceCategory> SortedSubCategory;
        typedef std::map<Unicode::String, std::pair<CustomerServiceCategory, SortedSubCategory> > SortedCategory;

        SortedCategory sortedCategory;
        SortedSubCategory sortedSubCategory;

        for (CSM::TicketCategoryList::const_iterator it = s_ticketCategoryList.begin(); it != s_ticketCategoryList.end(); ++it)
        {
            const CustomerServiceCategory &category = *it;

            if (!category.m_subCategories.empty())
            {
                CustomerServiceCategory newCategory(category.m_categoryName, category.m_categoryId, isBugType, isServiceType);

                // See which of the sub categories are of the wanted type(s)
                sortedSubCategory.clear();
                for (CSM::TicketCategoryList::const_iterator sub = category.m_subCategories.begin(); sub != category.m_subCategories.end(); ++sub)
                {
                    CustomerServiceCategory newSubCategory(sub->m_categoryName, sub->m_categoryId, false, false);

                    if (isServiceType && sub->m_isServiceType)
                    {
                        newSubCategory.m_isServiceType = true;
                        sortedSubCategory.insert(std::make_pair(newSubCategory.m_categoryName, newSubCategory));
                    }

                    if (isBugType && sub->m_isBugType)
                    {
                        newSubCategory.m_isBugType = true;
                        sortedSubCategory.insert(std::make_pair(newSubCategory.m_categoryName, newSubCategory));
                    }
                }

                if (!sortedSubCategory.empty())
                    sortedCategory.insert(std::make_pair(newCategory.m_categoryName, std::make_pair(newCategory, sortedSubCategory)));
            }
        }

        // Put the sorted categories back into a vector
        CSM::TicketCategoryList result;
        for (SortedCategory::const_iterator it = sortedCategory.begin(); it != sortedCategory.end(); ++it)
        {
            CustomerServiceCategory customerServiceCategory;
            customerServiceCategory = it->second.first;
            customerServiceCategory.m_subCategories.clear();

            for (SortedSubCategory::const_iterator sub = it->second.second.begin(); sub != it->second.second.end(); ++sub)
                customerServiceCategory.m_subCategories.push_back(sub->second);

            result.push_back(customerServiceCategory);
        }
        return result;
    }

    // `__ftol(fpatan(x, z) / PI * 180)`: the heading in degrees of a frame K vector.  The x87 sequence is executed as it is (fpatan is not
    // affected by the precision control; the divide and the multiply are rounded to the control word's precision, like the original).
    int headingDegrees(float x, float z)
    {
        const float pi = 3.1415927f;
        const float oneEighty = 180.0f;
#if defined(_M_IX86) && defined(_MSC_VER)
        unsigned short controlWord = 0;
        unsigned short truncateWord = 0;
        __int64 truncated = 0;
        __asm {
            fld dword ptr [x]
            fld dword ptr [z]
            fpatan
            fdiv dword ptr [pi]
            fmul dword ptr [oneEighty]
            fnstcw word ptr [controlWord]
            mov ax, word ptr [controlWord]
            or ax, 0x0C00
            mov word ptr [truncateWord], ax
            fldcw word ptr [truncateWord]
            fistp qword ptr [truncated]
            fldcw word ptr [controlWord]
        }
        return static_cast<int>(static_cast<unsigned int>(static_cast<unsigned __int64>(truncated) & 0xffffffffu));
#else
        const double v = std::atan2(static_cast<double>(x), static_cast<double>(z)) / pi * oneEighty;
        return static_cast<int>(v);
#endif
    }

    // _snprintf(buffer, 0x200, ...) + buffer[0x1FF] = 0, appended to the result
    void appendFormatted(std::string &result, const char *format, ...)
    {
        char buf[512];
        va_list args;
        va_start(args, format);
        std::vsnprintf(buf, sizeof(buf), format, args);
        va_end(args);
        buf[sizeof(buf) - 1] = '\0';
        result += buf;
    }
}

void CustomerServiceManager::setHost(Host *h) { s_host = h; }
CustomerServiceManager::Host *CustomerServiceManager::getHost() { return s_host; }

CustomerServiceManager::PlayerInformation::PlayerInformation()
    : present(false), inCell(false), hasCellName(false), hasCellObject(false), hasPortalOwner(false), hasOwnerTemplateName(false), hasTerrain(false), species(0), gender(0)
{
    for (int i = 0; i < 3; ++i)
        worldPosition[i] = worldFrameK[i] = cellPosition[i] = cellFrameK[i] = 0.0f;
}

void CustomerServiceManager::install()
{
    InstallTimer const installTimer("CustomerServiceManager::install");

    s_installed = true;
    s_maximumNumberOfCustomerServiceTicketsAllowed = host().getConfigKeyInt("ClientGame", "maximumNumberOfCustomerServiceTicketsAllowed", 1);
    ExitChain::add(&CustomerServiceManager::remove, "CustomerServiceManager::remove", 0, false);
}

void CustomerServiceManager::remove()
{
    s_ticketCategoryList.clear();
    s_serviceCategoryList.clear();
    s_bugCategoryList.clear();
    s_installed = false;
}

bool CustomerServiceManager::isInstalled() { return s_installed; }

void CustomerServiceManager::alter(float deltaTime)
{
    // We must connect each player to the customer service server when they log in to make sure they do not have any tickets that have been responded to by a CSR
    if (host().hasPlayer())
    {
        s_connectionRequestTimer = s_connectionRequestTimer - deltaTime;

        if (!host().getSinglePlayer() && !s_customerServiceConnected && s_connectionRequestTimer < 0.0f)
            requestConnection();
    }
}

int CustomerServiceManager::getMaximumNumberOfCustomerServiceTicketsAllowed() { return s_maximumNumberOfCustomerServiceTicketsAllowed; }

void CustomerServiceManager::requestConnection()
{
    if (host().hasPlayer() && !s_customerServiceConnected && s_connectionRequestTimer < 0.0f)
    {
        host().sendNetworkMessage(ConnectPlayerMessage(0), true);
        s_connectionRequestTimer = s_connectionRequestTimeoutTime;
    }
}

void CustomerServiceManager::requestConnectionResponse(bool connected)
{
    if (connected)
    {
        // Only request the categories when there are none
        if (s_ticketCategoryList.empty())
            sendRequestCategoriesMessage();

        if (!s_customerServiceConnected)
            sendNewTicketActivityMessage();

        s_customerServiceConnected = true;
    }
}

void CustomerServiceManager::requestNewTicketActivityResponseMessage(bool, int ticketCount)
{
    if (ticketCount != 0)
        sendGetTicketsMessage();   // we have some tickets, make sure we get them
}

void CustomerServiceManager::requestTicketsResponse(bool success, const GetTicketsResponseMessage &response)
{
    if (success)
    {
        s_ticketList = response.getTickets();

        emitTicketsResponse();

        Unicode::String playerName;
        if (host().getClientPlayerName(playerName))
        {
            Unicode::String body;
            int unreadTicketCount = 0;

            // See if any tickets are unread
            for (TicketList::const_iterator it = s_ticketList.begin(); it != s_ticketList.end(); ++it)
            {
                if (!it->read)
                {
                    ++unreadTicketCount;
                    CuiStringVariablesData data;
                    data.digit_i = static_cast<int>(it->ticketId);
                    data.targetName = Unicode::narrowToWide(it->characterName);
                    const Unicode::String unreadTicketString(host().process(CuiStringIdsCustomerService::ticket_email_message(), data));

                    body += unreadTicketString;
                    body += Unicode::narrowToWide("\n");
                }
            }

            if (unreadTicketCount > 0)
            {
                // Just get the first name
                std::string recipient;
                const Unicode::String::size_type spacePos = playerName.find(static_cast<Unicode::unicode_char_t>(' '), 0);
                if (spacePos != Unicode::String::npos)
                    recipient = Unicode::wideToNarrow(playerName.substr(0, spacePos));
                else
                    recipient = Unicode::wideToNarrow(playerName);

                const Unicode::String subject(CuiStringIdsCustomerService::ticket_email_subject().localize());
                host().sendPersistentMessage(recipient, subject, body, Unicode::String());
            }
        }
    }
}

void CustomerServiceManager::requestTicketCategoriesResponse(const TicketCategoryList &ticketCategoryList)
{
    s_ticketCategoryList = ticketCategoryList;

    // Build the service category list, then the bug category list
    s_serviceCategoryList = buildTicketCategoryList(false, true);
    s_bugCategoryList = buildTicketCategoryList(true, false);

    Transceivers::requestTicketCategoriesResponse.emitMessage(s_true);
}

void CustomerServiceManager::ticketChangeResponseMessage(unsigned int ticketId)
{
    char buf[256];
    std::snprintf(buf, 0x100, "Customer service ticket %i has been modified.", static_cast<int>(ticketId));
    buf[255] = '\0';
    host().sendPrelocalizedChat(Unicode::narrowToWide(std::string(buf)));
}

void CustomerServiceManager::requestTicketCreation(const std::string &playerName, unsigned int category, unsigned int subCategory, const Unicode::String &details,
                                                   const Unicode::String &harassingPlayerName)
{
    if (host().hasPlayer())
    {
        const std::string language(host().getLocaleString());
        host().sendNetworkMessage(CreateTicketMessage(playerName, category, subCategory, details,
                                                      Unicode::narrowToWide(getPlayerInformation()),
                                                      harassingPlayerName, language, false),
                                  true);

        // Create a normal report (sent to the log server) if this is a harassment ticket
        if (!harassingPlayerName.empty())
            enqueueCommandByName("report", harassingPlayerName);
    }
}

void CustomerServiceManager::requestTicketCreationResponse(bool success, unsigned int ticketId)
{
    if (success)
    {
        sendGetTicketsMessage();

        CuiStringVariablesData data;
        data.digit_i = static_cast<int>(ticketId);
        host().sendPrelocalizedChat(host().process(CuiStringIdsCustomerService::create_ticket_success(), data));
    }
    else
    {
        host().sendPrelocalizedChat(CuiStringIdsCustomerService::create_ticket_failure().localize());
    }
}

void CustomerServiceManager::requestTicketComments(unsigned int ticketId)
{
    if (host().hasPlayer())
    {
        host().sendNetworkMessage(GetCommentsMessage(ticketId), true);

        // Remove the unread status of the ticket
        for (TicketList::iterator it = s_ticketList.begin(); it != s_ticketList.end(); ++it)
        {
            if (it->ticketId == ticketId)
            {
                it->read = 1;

                // Send a new list of tickets with the new unread status
                emitTicketsResponse();
                break;
            }
        }
    }
}

void CustomerServiceManager::requestTicketCommentsResponse(bool success, const TicketCommentsList &comments)
{
    if (success)
    {
        s_ticketCommentsList = comments;
        Transceivers::requestTicketCommentsResponse.emitMessage(s_true);
    }
}

void CustomerServiceManager::requestTicketCancellation(unsigned int ticketId, bool emitTransceiver)
{
    if (host().hasPlayer())
    {
        host().sendNetworkMessage(CancelTicketMessage(ticketId, std::u16string()), true);

        bool found = false;
        for (TicketList::iterator it = s_ticketList.begin(); it != s_ticketList.end(); ++it)
        {
            if (it->ticketId == ticketId)
            {
                found = true;
                s_ticketList.erase(it);   // delete the ticket from the list
                break;
            }
        }

        // If the ticket was found, update any UIs that the ticket was removed
        if (emitTransceiver && found)
            emitTicketsResponse();
    }
}

void CustomerServiceManager::requestTicketCancellationResponse(bool success, unsigned int ticketId)
{
    CuiStringVariablesData data;
    data.digit_i = static_cast<int>(ticketId);

    if (success)
    {
        host().sendPrelocalizedChat(host().process(CuiStringIdsCustomerService::cancel_ticket_success(), data));
    }
    else
    {
        host().sendPrelocalizedChat(host().process(CuiStringIdsCustomerService::cancel_ticket_failure(), data));

        // Get a fresh list of tickets, since the ticket was removed from the list before
        sendGetTicketsMessage();
    }
}

void CustomerServiceManager::requestAppendTicketComment(unsigned int ticketId, const std::string &playerName, const Unicode::String &comment)
{
    if (!s_ticketList.empty() && host().hasPlayer())
        host().sendNetworkMessage(AppendCommentMessage(ticketId, playerName, comment), true);
}

void CustomerServiceManager::requestAppendTicketCommentResponse(bool success, unsigned int ticketId)
{
    CuiStringVariablesData data;
    data.digit_i = static_cast<int>(ticketId);

    Unicode::String addCommentResponse;
    if (success)
    {
        addCommentResponse = host().process(CuiStringIdsCustomerService::comment_add_success(), data);

        // Request the new comment for this ticket
        requestTicketComments(ticketId);
    }
    else
    {
        addCommentResponse = host().process(CuiStringIdsCustomerService::comment_add_fail(), data);
    }

    host().sendPrelocalizedChat(addCommentResponse);
}

const CustomerServiceManager::TicketCategoryList &CustomerServiceManager::getServiceCategoryList() { return s_serviceCategoryList; }

const CustomerServiceManager::TicketCategoryList &CustomerServiceManager::getBugCategoryList() { return s_bugCategoryList; }

const CustomerServiceManager::TicketList &CustomerServiceManager::getTicketList() { return s_ticketList; }

const CustomerServiceManager::TicketCommentsList &CustomerServiceManager::getTicketCommentsList() { return s_ticketCommentsList; }

bool CustomerServiceManager::getCategoryText(int categoryId, Unicode::String &categoryString)
{
    for (TicketCategoryList::const_iterator it = s_ticketCategoryList.begin(); it != s_ticketCategoryList.end(); ++it)
    {
        if (static_cast<int>(it->m_categoryId) == categoryId)
        {
            categoryString = it->m_categoryName;
            return true;
        }
    }
    return false;
}

bool CustomerServiceManager::getSubCategoryText(int categoryId, int subCategoryId, Unicode::String &subCategoryString)
{
    bool result = false;

    for (TicketCategoryList::const_iterator it = s_ticketCategoryList.begin(); it != s_ticketCategoryList.end(); ++it)
    {
        if (static_cast<int>(it->m_categoryId) == categoryId)
        {
            for (TicketCategoryList::const_iterator sub = it->m_subCategories.begin(); sub != it->m_subCategories.end(); ++sub)
            {
                if (static_cast<int>(sub->m_categoryId) == subCategoryId)
                {
                    result = true;
                    subCategoryString = sub->m_categoryName;
                    break;
                }
            }
        }
    }
    return result;
}

bool CustomerServiceManager::isConnected() { return s_customerServiceConnected; }

void CustomerServiceManager::gameStart()
{
    s_customerServiceConnected = false;
    s_connectionRequestTimer = 0.0f;
}

std::string CustomerServiceManager::getPlayerInformation()
{
    std::string result;

    PlayerInformation info;
    if (host().getPlayerInformation(info) && info.present)
    {
        // the world position of the player
        const int worldHeading = headingDegrees(info.worldFrameK[0], info.worldFrameK[2]);
        appendFormatted(result, "World Location: (%6.2f, %6.2f, %6.2f) Heading: %3i\n", static_cast<double>(info.worldPosition[0]),
                        static_cast<double>(info.worldPosition[1]), static_cast<double>(info.worldPosition[2]), worldHeading);

        // the cell / building position and information, if any
        if (info.inCell)
        {
            const int cellHeading = headingDegrees(info.cellFrameK[0], info.cellFrameK[2]);

            appendFormatted(result, "Cell Name: %s\n", info.hasCellName ? info.cellName.c_str() : "Unknown");

            if (info.hasCellObject)
            {
                appendFormatted(result, "Cell NetworkId: %s\n", info.cellObjectId.getValueString().c_str());

                if (info.hasPortalOwner)
                {
                    if (info.hasOwnerTemplateName)
                        appendFormatted(result, "Cell's Owner Template Name: %s\n", info.ownerTemplateName.c_str());

                    appendFormatted(result, "Cell's Owner NetworkId: %s\n", info.ownerId.getValueString().c_str());
                }
            }

            appendFormatted(result, "Position in cell: %6.2f %6.2f %6.2f %3i\n", static_cast<double>(info.cellPosition[0]), static_cast<double>(info.cellPosition[1]),
                            static_cast<double>(info.cellPosition[2]), cellHeading);
        }

        // the planet
        if (info.hasTerrain)
        {
            FileName f(FileName::P_terrain, info.terrainAppearanceName.c_str());
            f.stripPathAndExt();
            appendFormatted(result, "Planet: %s\n", static_cast<const char *>(f));
        }

        appendFormatted(result, "Cluster: %s\n", info.clusterName.c_str());

        // the character name / species / gender
        const std::string playerName(Unicode::wideToNarrow(info.localizedName));
        const std::string speciesString(Unicode::wideToNarrow(info.speciesName));
        const char *genderString;
        switch (info.gender)
        {
        case 0: genderString = "Male"; break;
        case 1: genderString = "Female"; break;
        case 2: genderString = "Other"; break;
        default: genderString = "Unknown gender"; break;
        }
        appendFormatted(result, "Character: %s (%s %s)\n", playerName.c_str(), speciesString.c_str(), genderString);

        appendFormatted(result, "Game Version: %s\n", info.gameVersion.c_str());
        appendFormatted(result, "Date/Time: %s", Unicode::wideToNarrow(info.dateTime).c_str());   // the last line has no newline
    }

    return result;
}

void CustomerServiceManager::cancelTickets()
{
    // Get the list of tickets to cancel
    std::vector<unsigned int> cancelTicketList;
    for (TicketList::const_iterator it = s_ticketList.begin(); it != s_ticketList.end(); ++it)
        cancelTicketList.push_back(it->ticketId);

    // Cancel all the tickets
    for (std::vector<unsigned int>::const_iterator it = cancelTicketList.begin(); it != cancelTicketList.end(); ++it)
        requestTicketCancellation(*it, false);

    emitTicketsResponse();
}

const CustomerServiceManager::TicketCategoryList &CustomerServiceManager::getTicketCategoryListForTest() { return s_ticketCategoryList; }
float CustomerServiceManager::getConnectionRequestTimerForTest() { return s_connectionRequestTimer; }

void CustomerServiceManager::resetForTest()
{
    s_installed = false;
    s_customerServiceConnected = false;
    s_connectionRequestTimer = 0.0f;
    s_maximumNumberOfCustomerServiceTicketsAllowed = 1;
    s_ticketCategoryList.clear();
    s_serviceCategoryList.clear();
    s_bugCategoryList.clear();
    s_ticketList.clear();
    s_ticketCommentsList.clear();
}
