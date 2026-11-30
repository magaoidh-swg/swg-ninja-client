// CustomerServiceManager.h -- the client side of the in-game customer service (trouble tickets): connecting the player to the customer service server, the
// ticket / comment / category lists the server sent, the requests to create, comment on and cancel tickets, and the system texts of the server answers.
//
//
// requestAppendTicketComment only checks that the ticket list is not empty; requestTicketCategoriesResponse takes the categories as they are (the response message's list is parsed by the message class).
//
// CustomerServiceCategory belongs to sharedNetworkMessages (default constructor, constructor, destructor; its archive routines
// are the message package's); its 0x20 byte layout is declared here because the manager reads and builds it: +0x00 name, +0x0C id,
// +0x10 sub category vector, +0x1C isBugType, +0x1D isServiceType.
//
// Seams (the Host): ConfigFile::getKeyInt, Game::getPlayer / getClientPlayer / the single player flag, GameNetwork::send
// ClientCommandQueue::enqueueCommand, UIManager::GetLocaleString, CuiStringVariablesManager::process, the chat output
// CuiPersistentMessageManager::sendMessage and the object data that getPlayerInformation reads.
#ifndef SWG_CLIENT_GAME_COMMUNITY_CUSTOMERSERVICEMANAGER_H
#define SWG_CLIENT_GAME_COMMUNITY_CUSTOMERSERVICEMANAGER_H

#include "CommerceTypes.h"
#include "CuiStringVariablesData.h"
#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"

#include <cstdint>
#include <string>
#include <vector>

class GameNetworkMessage;
class GetTicketsResponseMessage;

class CustomerServiceCategory
{
public:
    CustomerServiceCategory() : m_categoryName(), m_categoryId(0), m_subCategories(), m_isBugType(false), m_isServiceType(false) {}
    CustomerServiceCategory(const Unicode::String &categoryName, uint32_t categoryId, bool isBugType, bool isServiceType)
        : m_categoryName(categoryName), m_categoryId(categoryId), m_subCategories(), m_isBugType(isBugType), m_isServiceType(isServiceType)
    {
    }

    const Unicode::String &getCategoryName() const { return m_categoryName; }
    uint32_t getCategoryId() const { return m_categoryId; }
    const std::vector<CustomerServiceCategory> &getSubCategories() const { return m_subCategories; }

    Unicode::String m_categoryName;
    uint32_t m_categoryId;
    std::vector<CustomerServiceCategory> m_subCategories;
    bool m_isBugType;
    bool m_isServiceType;
};

class CustomerServiceManager
{
public:
    typedef std::vector<CustomerServiceCategory> TicketCategoryList;
    typedef std::vector<NetCsTicket> TicketList;
    typedef std::vector<NetCsComment> TicketCommentsList;

    struct Messages
    {
        struct RequestTicketsResponse { typedef bool Response; };
        struct RequestTicketCommentsResponse { typedef bool Response; };
        struct RequestTicketCategoriesResponse { typedef bool Response; };
    };

    // The object data CustomerServiceManager::getPlayerInformation reads from the client player
    struct PlayerInformation
    {
        PlayerInformation();

        bool present;                     // Game::getClientPlayer() != 0
        float worldPosition[3];           // Object::getTransform_o2w.getPosition_p
        float worldFrameK[3];             // .getLocalFrameK_p
        bool inCell;                      // Object::getParentCell is not null and not CellProperty::getWorldCellProperty
        float cellPosition[3];            // the object's parent-space transform (Object +0x50)
        float cellFrameK[3];
        bool hasCellName;                 // CellProperty +0x38 (char *) != null; otherwise the text "Unknown" is used
        std::string cellName;
        bool hasCellObject;               // CellProperty::getAppearanceObject != null
        NetworkId cellObjectId;
        bool hasPortalOwner;              // CellProperty +0x20 (PortalProperty) != null
        bool hasOwnerTemplateName;        // Object::getObjectTemplateName != null
        std::string ownerTemplateName;
        NetworkId ownerId;
        bool hasTerrain;                  // TerrainObject::getConstInstance != null
        std::string terrainAppearanceName;
        std::string clusterName;          // GameNetwork::getCentralServerName
        Unicode::String localizedName;    // ClientObject::getLocalizedName
        int species;                      // SharedCreatureObjectTemplate::getSpecies
        int gender;                       // getGender: 0 male, 1 female, 2 other
        Unicode::String speciesName;      // Species::getLocalizedName
        std::string gameVersion;          // ApplicationVersion::getInternalVersion
        Unicode::String dateTime;         // CuiUtils::FormatDate(GetSystemSeconds)
    };

    class Host
    {
    public:
        virtual ~Host() {}
        virtual int getConfigKeyInt(const char *section, const char *key, int defaultValue) = 0;   // ConfigFile::getKeyInt
        virtual bool hasPlayer() = 0;                                                             // Game::getPlayer != 0
        virtual bool getSinglePlayer() = 0;                                                       // Game::getSinglePlayer
        virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) = 0;   // GameNetwork::send
        virtual void enqueueCommand(uint32_t commandHash, const NetworkId &target, const Unicode::String &params) = 0;   // ClientCommandQueue::enqueueCommand
        virtual std::string getLocaleString() = 0;                                                // UIManager::gUIManager().GetLocaleString()
        virtual Unicode::String process(const StringId &stringId, const CuiStringVariablesData &variables) = 0;   // CuiStringVariablesManager::process
        virtual void sendPrelocalizedChat(const Unicode::String &text) = 0;                       // the chat output
        // CuiPersistentMessageManager::sendMessage
        virtual void sendPersistentMessage(const std::string &recipient, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &oob) = 0;
        virtual bool getClientPlayerName(Unicode::String &name) = 0;                              // Game::getClientPlayer + getLocalizedName
        virtual bool getPlayerInformation(PlayerInformation &information) = 0;                    // false when there is no client player
    };

    static void setHost(Host *host);
    static Host *getHost();

    static void install();
    static void remove();
    static bool isInstalled();
    static void alter(float deltaTime);
    static int getMaximumNumberOfCustomerServiceTicketsAllowed();

    static void requestConnection();
    static void requestConnectionResponse(bool connected);
    static void requestNewTicketActivityResponseMessage(bool newActivity, int ticketCount);
    static void requestTicketsResponse(bool success, const GetTicketsResponseMessage &response);
    static void requestTicketCategoriesResponse(const TicketCategoryList &ticketCategoryList);
    static void ticketChangeResponseMessage(unsigned int ticketId);
    static void requestTicketCreation(const std::string &playerName, unsigned int category, unsigned int subCategory, const Unicode::String &details,
                                      const Unicode::String &harassingPlayerName);
    static void requestTicketCreationResponse(bool success, unsigned int ticketId);
    static void requestTicketComments(unsigned int ticketId);
    static void requestTicketCommentsResponse(bool success, const TicketCommentsList &comments);
    static void requestTicketCancellation(unsigned int ticketId, bool emitTransceiver = true);
    static void requestTicketCancellationResponse(bool success, unsigned int ticketId);
    static void requestAppendTicketComment(unsigned int ticketId, const std::string &playerName, const Unicode::String &comment);
    static void requestAppendTicketCommentResponse(bool success, unsigned int ticketId);

    static const TicketCategoryList &getServiceCategoryList();
    static const TicketCategoryList &getBugCategoryList();
    static const TicketList &getTicketList();
    static const TicketCommentsList &getTicketCommentsList();
    static bool getCategoryText(int categoryId, Unicode::String &categoryString);
    static bool getSubCategoryText(int categoryId, int subCategoryId, Unicode::String &subCategoryString);
    static bool isConnected();
    static void gameStart();
    static std::string getPlayerInformation();
    static void cancelTickets();

    // test support
    static const TicketCategoryList &getTicketCategoryListForTest();
    static float getConnectionRequestTimerForTest();
    static void resetForTest();

private:
    CustomerServiceManager();
};

#endif
