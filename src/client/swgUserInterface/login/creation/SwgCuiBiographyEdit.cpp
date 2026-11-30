// SwgCuiBiographyEdit.cpp -- see SwgCuiBiographyEdit.h.
#include "SwgCuiBiographyEdit.h"

#include "Crc.h"
#include "CuiManager.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCreationUtil.h"
#include "SwgCuiLoginUtil.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"

namespace
{
    SwgCuiCreationHost::Services &host() { return SwgCuiCreationHost::services(); }

    const char *const kRequestBiography = "requestBiography";
    const char *const kSetBiographyAdmin = "setBiographyAdmin";

    bool adminEnabled()
    {
        return host().isAdminEnabled && host().isAdminEnabled();
    }

    // the cached network id's object -> its creature -> the creature's PlayerObject (null when the id is not in range)
    void *playerObject(int64_t networkId)
    {
        return host().findPlayerObject ? host().findPlayerObject(networkId) : nullptr;
    }
}

SwgCuiBiographyEdit::SwgCuiBiographyEdit(UIPage &page)
: CuiMediator("SwgCuiBiographyEdit", page),
  UIEventCallback(),
  m_player(0),
  m_biographyText(nullptr),
  m_characterName(nullptr),
  m_pageStatus(nullptr),
  m_saveButton(nullptr),
  m_cancelButton(nullptr),
  m_editColor(),
  m_status(BES_none),
  m_timeout(5.0f),                                                          // 0x40a00000
  m_elapsed(0.0f),
  m_callback(new MessageDispatch::Callback)
{
    getCodeDataObject(TUIText, m_biographyText, "textBiography", false);
    getCodeDataObject(TUIText, m_characterName, "textCharacterName", false);
    getCodeDataObject(TUIText, m_pageStatus, "textStatus", false);
    m_editColor = m_biographyText->GetColor();
    getCodeDataObject(TUIButton, m_saveButton, "buttonSave", false);
    getCodeDataObject(TUIButton, m_cancelButton, "buttonCancel", false);

    SwgCuiCreationUtil::clearText(*m_characterName);
    m_characterName->SetPreLocalized(true);
    SwgCuiCreationUtil::clearText(*m_biographyText);
    m_biographyText->SetPreLocalized(true);
    SwgCuiCreationUtil::clearText(*m_pageStatus);
    m_pageStatus->SetPreLocalized(true);

    setState(MS_closeable);                                                 // states |= 4
    setState(MS_closeDeactivates);                                          // states |= 0x4000
    removeState(MS_iconifiable);                                            // states &= ~1

    registerMediatorObject(*m_saveButton, true);
    registerMediatorObject(*m_cancelButton, true);

    m_callback->connect(*this, &SwgCuiBiographyEdit::onBiographyRetrieved, static_cast<Messages::BiographyRetrieved *>(nullptr));
}

SwgCuiBiographyEdit::~SwgCuiBiographyEdit()
{
    m_callback->disconnect(*this, &SwgCuiBiographyEdit::onBiographyRetrieved, static_cast<Messages::BiographyRetrieved *>(nullptr));
    m_biographyText = nullptr;
    m_characterName = nullptr;
    m_pageStatus = nullptr;
    m_saveButton = nullptr;
}

void SwgCuiBiographyEdit::emitBiographyRetrieved(int64_t ownerId, const void *player)
{
    typedef MessageDispatch::Transceiver<const Messages::BiographyRetrieved::Payload &, Messages::BiographyRetrieved> BiographyRetrievedTransceiver;
    static BiographyRetrievedTransceiver *const s_transceiver = new BiographyRetrievedTransceiver;
    s_transceiver->emitMessage(Messages::BiographyRetrieved::Payload(ownerId, player));
}

void SwgCuiBiographyEdit::performActivate()
{
    if (adminEnabled())
    {
        CuiManager::requestPointer(true);
        setIsUpdating(true);
        m_status = BES_waiting;
    }
}

void SwgCuiBiographyEdit::performDeactivate()
{
    if (adminEnabled())
    {
        setIsUpdating(false);
        CuiManager::requestPointer(false);
        m_status = BES_none;
    }
}

void SwgCuiBiographyEdit::onBiographyRetrieved(const std::pair<int64_t, const void *> &msg)
{
    if (!adminEnabled() || m_status != BES_waiting)
        return;
    m_status = BES_failed;
    SwgCuiCreationUtil::clearText(*m_biographyText);
    const void *const player = msg.second;
    if (msg.first != 0 && player && host().playerHaveBiography && host().playerHaveBiography(player))
    {
        if (playerObject(m_player) == player)
        {
            m_status = BES_success;
            m_biographyText->SetLocalText(SwgCuiLoginUtil::toUIString(host().playerGetBiography ? host().playerGetBiography(player) : Unicode::String()));
        }
    }
}

void SwgCuiBiographyEdit::OnButtonPressed(UIWidget *context)
{
    if (!adminEnabled())
        return;
    if (context == m_saveButton)
    {
        if (m_status != BES_success)
            return;
        void *const player = playerObject(m_player);
        if (!player)
            return;
        const Unicode::String text = SwgCuiLoginUtil::toUnicodeString(m_biographyText->GetLocalText());
        const Unicode::String current = host().playerGetBiography ? host().playerGetBiography(player) : Unicode::String();
        if (text == current)
            return;
        void *const creature = host().getPlayerCreature ? host().getPlayerCreature(player) : nullptr;
        if (!creature)
            return;
        m_status = BES_none;
        m_elapsed = 0.0f;
        if (host().playerSetHaveBiography)
            host().playerSetHaveBiography(player, false);
        if (host().enqueueCommandTarget)
            host().enqueueCommandTarget(Crc::normalizeAndCalculate(kSetBiographyAdmin), host().getCreatureNetworkId ? host().getCreatureNetworkId(creature) : 0, text);
        else
            SwgCuiCreationHost::unimplemented("SwgCuiBiographyEdit::OnButtonPressed: ClientCommandQueue::enqueueCommand (SwgCuiCreationHost::Services::enqueueCommandTarget)");
        closeThroughWorkspace();
    }
    else if (context == m_cancelButton)
        closeThroughWorkspace();
}

void SwgCuiBiographyEdit::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (!adminEnabled())
        return;

    // the target is in range while its id is set and the object is still there
    const bool isInRange = m_player != 0 && host().isNetworkIdValid && host().isNetworkIdValid(m_player);
    const bool isEditable = isInRange && m_status == BES_success;
    m_biographyText->SetEditable(isEditable);
    m_biographyText->SetColor(isEditable ? m_editColor : UIColor::black, false);

    if (m_status == BES_waiting)
    {
        m_biographyText->SetLocalText(SwgCuiLoginUtil::narrowToUI("Fetching biography..."));
        m_elapsed += deltaTimeSecs;                                         // Timer::updateNoReset
        if (m_timeout <= m_elapsed)
            m_status = BES_timedout;
    }

    if (!isInRange)
    {
        m_pageStatus->SetLocalText(SwgCuiLoginUtil::narrowToUI("Target out of range."));
        return;
    }
    const char *statusText = "Undefined";
    switch (m_status)
    {
        case BES_none: statusText = "None"; break;
        case BES_failed: statusText = "Failed!"; break;
        case BES_waiting: statusText = "Waiting..."; break;
        case BES_timedout: statusText = "Timed Out?"; break;
        case BES_success: statusText = "Success!"; break;
    }
    m_pageStatus->SetLocalText(SwgCuiLoginUtil::narrowToUI(statusText));
}

bool SwgCuiBiographyEdit::requestBiography(int64_t playerId)
{
    m_status = BES_failed;
    m_player = playerId;
    m_elapsed = 0.0f;
    void *const player = playerObject(playerId);
    if (!player)
        return false;
    void *const creature = host().getPlayerCreature ? host().getPlayerCreature(player) : nullptr;
    if (!creature)
        return false;
    m_characterName->SetLocalText(SwgCuiLoginUtil::toUIString(host().getCreatureLocalizedName ? host().getCreatureLocalizedName(creature) : Unicode::String()));
    if (host().playerSetHaveBiography)
        host().playerSetHaveBiography(player, false);
    if (host().enqueueCommandTarget)
        host().enqueueCommandTarget(Crc::normalizeAndCalculate(kRequestBiography), host().getCreatureNetworkId ? host().getCreatureNetworkId(creature) : 0, Unicode::String());
    else
        SwgCuiCreationHost::unimplemented("SwgCuiBiographyEdit::requestBiography: ClientCommandQueue::enqueueCommand (SwgCuiCreationHost::Services::enqueueCommandTarget)");
    m_status = BES_waiting;
    return true;
}
