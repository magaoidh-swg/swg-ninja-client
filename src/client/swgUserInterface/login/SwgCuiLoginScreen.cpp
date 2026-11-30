// SwgCuiLoginScreen.cpp -- see SwgCuiLoginScreen.h.
#include "SwgCuiLoginScreen.h"

#include "CuiLoginManager.h"
#include "CuiManager.h"
#include "Message.h"
#include "Random.h"
#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UITextbox.h"

#include <algorithm>

namespace
{
    SwgCuiLoginHost::Services &host() { return SwgCuiLoginHost::services(); }

    int randomValue()                                              // Random::random
    {
        if (host().random)
            return host().random();
        return Random::isInstalled() ? Random::random() : 0;
    }

    void wipe(std::string &s)
    {
        std::fill(s.begin(), s.end(), '\0');
        s.clear();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiLoginScreen::SwgCuiLoginScreen(UIPage &page)
: CuiMediator("SwgCuiLoginScreen", page),
  UIEventCallback(),
  m_receiver(*this, &SwgCuiLoginScreen::receiveMessage),
  m_cancelButton(nullptr),
  m_finishButton(nullptr),
  m_localButton(nullptr),
  m_usernameTextbox(nullptr),
  m_passwordTextbox(nullptr),
  m_connectBox(nullptr),
  m_autoLoginTried(false),
  m_callback(new MessageDispatch::Callback),
  m_avatarListChanged(false),
  m_pageSession(nullptr),
  m_pageNormal(nullptr),
  m_connecting(false)
{
    getCodeDataObject(TUIButton, m_localButton, "LocalButton", false);
    getCodeDataObject(TUIButton, m_finishButton, "FinishButton", false);
    getCodeDataObject(TUIButton, m_cancelButton, "CancelButton", false);
    getCodeDataObject(TUITextbox, m_usernameTextbox, "UsernameTextbox", false);
    getCodeDataObject(TUITextbox, m_passwordTextbox, "PasswordTextbox", false);
    getCodeDataObject(TUIPage, m_pageSession, "pageSession", false);
    getCodeDataObject(TUIPage, m_pageNormal, "pageNormal", false);

    // with a launcher session id the password box carries it and the user name box stays empty; otherwise the configured login id fills the user name box
    const std::string sessionId = CuiLoginManager::getSessionId();
    if (sessionId.empty())
    {
        m_passwordTextbox->SetLocalText(UIString());
        m_usernameTextbox->SetLocalText(SwgCuiLoginUtil::narrowToUI(SwgCuiLoginConfig::get().loginClientId));
    }
    else
    {
        m_usernameTextbox->SetLocalText(UIString());
        m_passwordTextbox->SetLocalText(SwgCuiLoginUtil::narrowToUI(sessionId));
    }
    registerMediatorObject(getPage(), true);
    registerMediatorObject(*m_localButton, true);
    registerMediatorObject(*m_finishButton, true);
    registerMediatorObject(*m_cancelButton, true);
}

SwgCuiLoginScreen::~SwgCuiLoginScreen()
{
    if (m_callback)
        m_callback.reset();
    m_cancelButton = nullptr;
    m_finishButton = nullptr;
    m_localButton = nullptr;
    m_usernameTextbox = nullptr;
    m_passwordTextbox = nullptr;
    m_pageSession = nullptr;
    m_pageNormal = nullptr;
    m_receiver.disconnectAll();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiLoginScreen::performActivate()
{
    SwgCuiLoginHost::setJediOnlyCharacterCreation(false);
    if (host().disconnectLoginServer)
        host().disconnectLoginServer();
    else
        SwgCuiLoginHost::reportUnimplemented("GameNetwork::disconnectLoginServer (hook not installed)");
    m_connecting = false;
    m_callback->connect(*this, &SwgCuiLoginScreen::onAvatarListChanged, static_cast<CuiLoginManager::Messages::AvatarListChanged *>(nullptr));
    m_avatarListChanged = false;
    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);
    m_localButton->SetVisible(false);
    m_receiver.connectToMessage("LoginConnectionOpened");
    m_receiver.connectToMessage("LoginConnectionClosed");
    m_usernameTextbox->SetSelected(true);
    m_usernameTextbox->SetFocus();

    const bool hasSession = !CuiLoginManager::getSessionId().empty();
    m_pageNormal->SetVisible(!hasSession);
    m_pageSession->SetVisible(hasSession);
    // the auto login: the first activation with autoConnectToLoginServer set, or any activation with a launcher session id
    if ((!m_autoLoginTried && SwgCuiLoginConfig::get().autoConnectToLoginServer) || hasSession)
    {
        m_autoLoginTried = true;
        ok();
    }
    if (host().getGameMode && host().getGameMode() == 1)
        m_cancelButton->SetEnabled(false);
    setIsUpdating(true);
    SwgCuiLoginHost::signalTransitionReady("LoginScreen");
}

void SwgCuiLoginScreen::performDeactivate()
{
    setIsUpdating(false);
    if (m_connectBox)
        SwgCuiLoginHost::killBox(m_connectBox);
    m_callback->disconnect(*this, &SwgCuiLoginScreen::onAvatarListChanged, static_cast<CuiLoginManager::Messages::AvatarListChanged *>(nullptr));
    m_receiver.disconnectAll();
    m_avatarListChanged = false;
}

void SwgCuiLoginScreen::onAvatarListChanged(bool)
{
    if (m_connecting)
        m_avatarListChanged = true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiLoginScreen::OnButtonPressed(UIWidget *context)
{
    m_pageSession->SetVisible(false);
    if (context == m_localButton)
    {
        if (host().setSinglePlayer)
            host().setSinglePlayer(true);
        else
            SwgCuiLoginHost::reportUnimplemented("Game single player flag (hook not installed)");
        SwgCuiLoginHost::startTransition("LoginScreen", "SceneSelection");
        return;
    }
    if (context == m_finishButton)
    {
        ok();
        return;
    }
    if (context == m_cancelButton)
    {
        deactivate();
        CuiManager::terminateIoWin();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiLoginScreen::ok()
{
    UIString username;
    UIString password;
    m_usernameTextbox->GetLocalText(username);
    m_passwordTextbox->GetLocalText(password);
    const bool hasSession = !CuiLoginManager::getSessionId().empty();

    if (username.empty() && !hasSession)
    {
        SwgCuiLoginHost::createInfoBox(SwgCuiLoginUtil::uiText("server_err_no_username"));
        return;
    }

    m_connectBox = SwgCuiLoginHost::createCancelBox(SwgCuiLoginUtil::uiText("server_connecting_login"));
    SwgCuiLoginHost::setBoxButtonsEnabled(m_connectBox, true);
    SwgCuiLoginHost::connectBoxMessages(m_connectBox, m_receiver);

    {
        std::string narrowUser = SwgCuiLoginUtil::uiToNarrow(username);
        std::string narrowPassword = SwgCuiLoginUtil::uiToNarrow(password);
        if (host().setLoginUserName)
            host().setLoginUserName(narrowUser);
        else
            SwgCuiLoginHost::reportUnimplemented("GameNetwork::setUserName (hook not installed)");
        if (host().setLoginPassword)
            host().setLoginPassword(narrowPassword);
        else
            SwgCuiLoginHost::reportUnimplemented("GameNetwork::setPassword (hook not installed)");
        wipe(narrowUser);
        wipe(narrowPassword);
    }
    std::fill(password.begin(), password.end(), UIChar(0));
    password.clear();

    // the server list of the config ([ClientGame] loginServerAddress<i> / loginServerPort<i>): one is picked at random
    SwgCuiLoginConfig &config = SwgCuiLoginConfig::get();
    std::string address;
    unsigned short port = 0;
    if (config.loginServers.empty())
    {
        address = config.loginServerAddress;
        port = config.loginServerPort;
    }
    else
    {
        const int index = randomValue() % static_cast<int>(config.loginServers.size());
        address = config.loginServers[static_cast<size_t>(index)].first;
        port = config.loginServers[static_cast<size_t>(index)].second;
        config.loginServerAddress = address;
        config.loginServerPort = port;
    }
    if (host().connectToLoginServer)
        host().connectToLoginServer(address, port);
    else
        SwgCuiLoginHost::reportUnimplemented("GameNetwork::connectLoginServer (hook not installed)");
    m_pageSession->SetVisible(false);
    m_connecting = true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiLoginScreen::receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message)
{
    const unsigned long type = message.getType();
    if (type == MessageDispatch::MessageBase::makeMessageTypeFromString("LoginConnectionOpened"))
    {
        if (m_connecting && m_connectBox)
        {
            SwgCuiLoginHost::setBoxText(m_connectBox, SwgCuiLoginUtil::uiText("server_login_cxn_opened"));
            m_receiver.connectToEmitter(source, "LoginClientToken");
        }
        return;
    }
    if (type == MessageDispatch::MessageBase::makeMessageTypeFromString("LoginConnectionClosed"))
    {
        if (m_connecting)
        {
            if (!m_pageNormal->IsVisible())
            {
                // session login: the box goes away and the page comes back
                if (m_connectBox)
                    SwgCuiLoginHost::killBox(m_connectBox);
                m_pageSession->SetVisible(true);
            }
            else if (m_connectBox)
            {
                SwgCuiLoginHost::setBoxText(m_connectBox, SwgCuiLoginUtil::uiText("server_login_cxn_failed"));
                SwgCuiLoginHost::setBoxButtonsEnabled(m_connectBox, false);
                m_connecting = false;
                return;
            }
            m_connecting = false;
        }
        return;
    }
    if (type == MessageDispatch::MessageBase::makeMessageTypeFromString("LoginClientToken"))
        return;

    // a CuiMessageBox message
    if (!host().boxOfMessage || !host().boxMessageKind)
    {
        SwgCuiLoginHost::reportUnimplemented("CuiMessageBox BoxMessage identification (hooks not installed)");
        return;
    }
    const SwgCuiLoginHost::BoxMessageKind kind = host().boxMessageKind(message);
    if (kind == SwgCuiLoginHost::BMK_notABoxMessage)
        return;
    if (host().boxOfMessage(message) != m_connectBox)
        return;
    if (kind == SwgCuiLoginHost::BMK_closed)
    {
        if (message.isType("CuiMessageBox::Messages::cLOSED"))
            m_connectBox = nullptr;
    }
    else if (m_connecting)
        m_connecting = false;
    if (!m_pageNormal->IsVisible())
        m_pageSession->SetVisible(true);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiLoginScreen::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (m_avatarListChanged)
    {
        m_avatarListChanged = false;
        if (host().setSinglePlayer)
            host().setSinglePlayer(false);
        SwgCuiLoginHost::startTransition("LoginScreen", "AvatarSelection");
    }
}
