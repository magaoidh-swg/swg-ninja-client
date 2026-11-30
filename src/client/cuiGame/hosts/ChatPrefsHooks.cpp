// ChatPrefsHooks.cpp -- the production bindings of the chat log, the chat window's command line, the preference callbacks of the tangible objects and
// the HUD's reply / inspection routes.  Everything in here forwards to a real function; nothing answers on its own.
//
//   ChatLogManager::Host (ChatLogManager.h)      Game::getPlayerPath, ConfigClientGame::getEnableChatLogging ([ClientGame] enableChatLogging, default false),
//                                                CuiUtils::GetSystemSeconds / FormatDate, TextIterator::getPrintableText, StringId::localize,
//                                                CuiStringVariablesManager::process (the size text is the target name, +0x20 of the data record), ClientTextManager::colorText
//                                                (type 0xb = system message), CuiChatRoomManager::sendPrelocalizedChat (the chat system host's printToChat)
//   CuiChatParserStrategy::Host                  three callouts: CuiSocialsParser::preparseEmoticons, CuiChatRoomManager::parse (non zero = handled),
//                                                CuiChatRoomManager::sendPrelocalizedChat for the result line of onCommand
//   SwgCuiChatWindowMediator::Hooks::createSocialsParser   the CuiSocialsParser constructor
//   TangibleObject (ClientObjectExternals)       the CuiPreferences interesting appearance flag; the receiver at TangibleObject +0x288 (performCallback) is attached to and
//                                                detached from CuiPreferences::getShowInterestingAppearanceCallback (singleton);
//                                                CuiObjectTextManager::getCurrentObjectHeadPoint_o for the disk placement of TangibleObject::alter
//   SwgCuiToolbarHost::Services::getReplyChatText   the startChatReply branch: "/tell <last sender> "
//   SwgCuiToolbarHost::Services::showInspectTarget  ClientSecureTradeManager::getRequestInitiator -> CachedNetworkId::getObject -> ClientObject cast ->
//                                                the "requested_prose" system message, the sibling of CuiSecureTradeManager::initiateTrade
#include "ScreenHostsInternal.h"

#include "CachedNetworkId.h"
#include "Callback.h"
#include "ChatLogManager.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientSecureTradeManager.h"
#include "ClientTextManager.h"
#include "ConfigFile.h"
#include "CuiChatParserStrategy.h"
#include "CuiChatRoomManager.h"
#include "CuiChatSystemHost.h"
#include "CuiInstantMessageManager.h"
#include "CuiObjectTextManager.h"
#include "CuiPreferences.h"
#include "CuiSocialsParser.h"
#include "CuiStringIdsTrade.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "CuiUtils.h"
#include "Game.h"
#include "GameMessageTypes.h"
#include "GameNetwork.h"
#include "SwgCuiChatWindowMediator.h"
#include "SwgCuiToolbarHost.h"
#include "TangibleObject.h"
#include "TextIterator.h"
#include "UnicodeUtils.h"

#include <map>

namespace
{
    bool s_installed = false;

    // ---- ChatLogManager ------------------------------------------------------------------------------------------------------------------------------
    class ProductionChatLogHost : public ChatLogManager::Host
    {
    public:
        bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id) override
        {
            return Game::getPlayerPath(loginId, clusterName, playerName, id);
        }
        bool isChatLoggingConfigured() override                                                                 // getKeyBool("ClientGame", "enableChatLogging", false)
        {
            const ConfigFile *const config = ScreenHostsInternal::getConfig();
            return config && config->getKeyBool("ClientGame", "enableChatLogging", 0, false);
        }
        uint32_t getSystemSeconds() override { return static_cast<uint32_t>(CuiUtils::GetSystemSeconds()); }
        Unicode::String formatDate(uint32_t seconds) override
        {
            Unicode::String date;
            CuiUtils::FormatDate(date, static_cast<time_t>(seconds));
            return date;
        }
        Unicode::String getPrintableText(const Unicode::String &text) override { return TextIterator(text).getPrintableText(); }
        Unicode::String localize(const StringId &id) override { return id.localize(); }
        Unicode::String processTargetName(const StringId &id, const Unicode::String &targetName) override       // the data record's +0x20
        {
            CuiStringVariablesData data;
            data.targetName = targetName;
            Unicode::String result;
            CuiStringVariablesManager::process(id, data, result);
            return result;
        }
        Unicode::String colorSystemMessage(const Unicode::String &text) override
        {
            return ClientTextManager::colorText(text, ClientTextManager::TT_systemMessage);
        }
        void sendPrelocalizedChat(const Unicode::String &text) override { CuiChatSystemHost::get().printToChat(text); }
    };
    ProductionChatLogHost s_chatLogHost;

    // ---- the receivers of the tangible objects --------------------------------------------------------------------------------------------------------
    // TangibleObject's secondary base at +0x288: performCallback refreshes the interesting object disk
    class TangibleReceiver : public CallbackReceiver
    {
    public:
        explicit TangibleReceiver(TangibleObject &object) : m_object(object) {}
        virtual ~TangibleReceiver() {}
        virtual void performCallback() { m_object.performCallback(); }

    private:
        TangibleObject &m_object;
    };
    std::map<const Object *, TangibleReceiver *> s_receivers;

    bool callbackManagerIsInstalled() { return CuiPreferences::isInstalled(); }

    void callbackManagerRemove(Object &owner);

    // attaches the object's receiver to the CuiPreferences callback
    void callbackManagerAdd(Object &owner)
    {
        ClientObject *const clientObject = owner.asClientObject();
        TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : nullptr;
        if (!tangible)
            return;
        // TangibleObject's own flag (+0x3b1) keeps a live object from attaching twice, so an entry under this address is a stale one: an object whose destructor skipped
        // the detach because the preferences were removed (tests first) and whose address is now reused.  Drop it, then attach the new receiver.
        if (s_receivers.find(&owner) != s_receivers.end())
            callbackManagerRemove(owner);
        if (!CuiPreferences::isInstalled())
        {
            ClientObjectExternals::unimplemented("TangibleObject callbacks: CuiPreferences is not installed, the receiver of the interesting object appearance flag is not attached");
            return;
        }
        TangibleReceiver *const receiver = new TangibleReceiver(*tangible);
        s_receivers[&owner] = receiver;
        CuiPreferences::getShowInterestingAppearanceCallback().attachReceiver(*receiver);
    }

    void callbackManagerRemove(Object &owner)
    {
        const std::map<const Object *, TangibleReceiver *>::iterator it = s_receivers.find(&owner);
        if (it == s_receivers.end())
            return;
        TangibleReceiver *const receiver = it->second;
        s_receivers.erase(it);
        if (CuiPreferences::isInstalled())
            CuiPreferences::getShowInterestingAppearanceCallback().detachReceiver(*receiver);
        delete receiver;
    }

    // for the TangibleObject::alter tail (the interesting object disk above the head point)
    bool currentObjectHeadPoint(const Object &object, Vector &headPoint_o)
    {
        headPoint_o = CuiObjectTextManager::getCurrentObjectHeadPoint_o(&object);
        return true;
    }

    void releaseReceivers()
    {
        while (!s_receivers.empty())
            callbackManagerRemove(*const_cast<Object *>(s_receivers.begin()->first));
    }

    // what the install replaced
    bool (*s_oldShowInteresting)() = nullptr;
    bool (*s_oldCallbackInstalled)() = nullptr;
    void (*s_oldCallbackAdd)(Object &) = nullptr;
    void (*s_oldCallbackRemove)(Object &) = nullptr;
    bool (*s_oldHeadPoint)(const Object &, Vector &) = nullptr;
    CuiChatParserStrategy::Host s_oldStrategyHost;
    std::function<CommandParser *()> s_oldSocialsParser;
    std::function<bool(Unicode::String &)> s_oldReplyText;
    std::function<void()> s_oldInspect;

    void showInspectTarget()
    {
        ClientObject *const object = dynamic_cast<ClientObject *>(ClientSecureTradeManager::getRequestInitiator().getObject());
        if (object)
            ScreenHostsInternal::showTradeRequested(*object);
    }
}

void ScreenHostsInternal::showTradeRequested(ClientObject &object)
{
    Unicode::String text;
    CuiStringVariablesManager::process(CuiStringIdsTrade::requested_prose(), object.getLocalizedName(), Unicode::String(), Unicode::String(), text);
    CuiSystemMessageManager::sendFakeSystemMessage(text, false);
}

// the startChatReply branch
Unicode::String ScreenHostsInternal::buildReplyChatText(const ChatAvatarId &last, const std::string &clusterName)
{
    const Unicode::String slashTell = Unicode::narrowToWide("/") + CuiInstantMessageManager::ms_cmdTell;
    const Unicode::String space = Unicode::narrowToWide(" ");
    if (last.name.empty())
        return slashTell + space + space;                                                                       // "/tell " + " "

    // the cluster test (byte equality of the two strings): another cluster's sender is addressed with the full name "<game>.<cluster>.<name>", else the name
    const bool sameCluster = clusterName == last.galaxy;
    const std::string name = sameCluster ? last.name : last.game + "." + last.galaxy + "." + last.name;
    return slashTell + space + Unicode::narrowToWide(name) + space;
}

void ScreenHostsInternal::installChatLogHost()
{
    if (!ChatLogManager::hasHost())
        ChatLogManager::setHost(&s_chatLogHost);
}

// the client game setup calls ChatLogManager::install (enables the log when [ClientGame] enableChatLogging says so, ExitChain "ChatLogManager::remove")
void ScreenHostsInternal::installChatLogManager()
{
    installChatLogHost();
    if (!ChatLogManager::isInstalled())
        ChatLogManager::install();
}

void ScreenHostsInternal::installChatPrefsHooks()
{
    if (s_installed)
        return;
    s_installed = true;

    installChatLogHost();

    // the chat window's command line strategy
    CuiChatParserStrategy::Host &strategy = CuiChatParserStrategy::host();
    s_oldStrategyHost = strategy;
    if (!strategy.trySocial)
        strategy.trySocial = [](const Unicode::String &line, Unicode::String &result) { return CuiSocialsParser::preparseEmoticons(line, result); };
    if (!strategy.sendToChatRoom)
        strategy.sendToChatRoom = [](const Unicode::String &line, Unicode::String &result) { return CuiChatRoomManager::parse(line, result, false) != 0; };
    if (!strategy.sendPrelocalizedChat)
        strategy.sendPrelocalizedChat = [](const Unicode::String &text) { CuiChatSystemHost::get().printToChat(text); };
    SwgCuiChatWindowMediator::Hooks &chat = SwgCuiChatWindowMediator::hooks();
    s_oldSocialsParser = chat.createSocialsParser;
    if (!chat.createSocialsParser)
        chat.createSocialsParser = []() -> CommandParser * { return new CuiSocialsParser; };

    // the preference callbacks of the tangible objects
    ClientObjectExternals::Hooks &co = ClientObjectExternals::hooks();
    s_oldShowInteresting = co.showInterestingAppearance;
    s_oldCallbackInstalled = co.callbackManagerIsInstalled;
    s_oldCallbackAdd = co.callbackManagerAdd;
    s_oldCallbackRemove = co.callbackManagerRemove;
    co.showInterestingAppearance = &CuiPreferences::getShowInterestingAppearance;
    co.callbackManagerIsInstalled = &callbackManagerIsInstalled;
    co.callbackManagerAdd = &callbackManagerAdd;
    co.callbackManagerRemove = &callbackManagerRemove;
    s_oldHeadPoint = co.getCurrentObjectHeadPoint_o;
    co.getCurrentObjectHeadPoint_o = &currentObjectHeadPoint;

    // the HUD routes
    SwgCuiToolbarHost::Services &toolbar = SwgCuiToolbarHost::services();
    s_oldReplyText = toolbar.getReplyChatText;
    s_oldInspect = toolbar.showInspectTarget;
    if (!toolbar.getReplyChatText)
        toolbar.getReplyChatText = [](Unicode::String &text) {
            const ChatAvatarId &last = CuiInstantMessageManager::getLastChatId();
            const std::string cluster = GameNetwork::isInstalled() ? GameNetwork::getCentralServerName() : std::string();
            text = buildReplyChatText(last, cluster);
            return !last.name.empty();                                                                                      // the name is empty
        };
    if (!toolbar.showInspectTarget)
        toolbar.showInspectTarget = &showInspectTarget;
}

void ScreenHostsInternal::removeChatPrefsHooks()
{
    if (!s_installed)
        return;
    s_installed = false;

    SwgCuiToolbarHost::Services &toolbar = SwgCuiToolbarHost::services();
    toolbar.getReplyChatText = s_oldReplyText;
    toolbar.showInspectTarget = s_oldInspect;

    releaseReceivers();
    ClientObjectExternals::Hooks &co = ClientObjectExternals::hooks();
    co.showInterestingAppearance = s_oldShowInteresting;
    co.callbackManagerIsInstalled = s_oldCallbackInstalled;
    co.callbackManagerAdd = s_oldCallbackAdd;
    co.callbackManagerRemove = s_oldCallbackRemove;
    co.getCurrentObjectHeadPoint_o = s_oldHeadPoint;

    SwgCuiChatWindowMediator::hooks().createSocialsParser = s_oldSocialsParser;
    CuiChatParserStrategy::host() = s_oldStrategyHost;
    // the ChatLogManager host stays: the manager's exit chain entry (flush of the cached lines) needs it after the screens are gone
}

bool ScreenHostsInternal::isChatPrefsHooksInstalled() { return s_installed; }

size_t ScreenHostsInternal::getTangibleReceiverCount() { return s_receivers.size(); }
