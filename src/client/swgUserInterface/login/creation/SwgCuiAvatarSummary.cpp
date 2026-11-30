// SwgCuiAvatarSummary.cpp -- see SwgCuiAvatarSummary.h.
#include "SwgCuiAvatarSummary.h"

#include "CuiLoginManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "Fatal.h"
#include "SwgCuiAvatarCreationHelper.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCreationUtil.h"
#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

#include <algorithm>

namespace
{
    SwgCuiCreationHost::Services &host() { return SwgCuiCreationHost::services(); }

    const char *const kSharedTemplatePrefix = "object/creature/player/shared_";
    const char *const kSharedTemplateSuffix = ".iff";
    const char *const kOneNameTemplatesProperty = "OneNameTemplates";
    const Unicode::unicode_char_t kWhitespace[] = { ' ', '\n', '\r', '\t', 0 };      // L" \n\r\t"

    void activateAvatarSelection()
    {
        if (host().activateMediator)
            host().activateMediator("AvatarSelection");
        else
            CuiMediatorFactory::activate("AvatarSelection", nullptr, true);
    }

    Unicode::String trimmed(const UIString &s)                                       // getTrim(text, L" \n\r\t")
    {
        return Unicode::getTrim(SwgCuiLoginUtil::toUnicodeString(s), kWhitespace);
    }
}

int SwgCuiAvatarSummary::cutString(const Unicode::String &str, Unicode::String &one, Unicode::String &two)
{
    size_t endpos = 0;
    if (!Unicode::getFirstToken(str, 0, endpos, one, kWhitespace))
        return 0;
    if (endpos != Unicode::String::npos && Unicode::getFirstToken(str, endpos + 1, endpos, two, kWhitespace))
        return 2;
    return 1;
}

SwgCuiAvatarSummary::SwgCuiAvatarSummary(UIPage &page)
: CuiMediator("SwgCuiAvatarSummary", page),
  UIEventCallback(),
  m_buttonBack(nullptr),
  m_buttonNext(nullptr),
  m_buttonRandomName(nullptr),
  m_textboxName(nullptr),
  m_textboxSurname(nullptr),
  m_textBio(nullptr),
  m_viewer(nullptr),
  m_attributes(nullptr),
  m_skills(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_pendingCreationFinished(false),
  m_nameModified(false),
  m_oneNameTemplates(),
  m_aborted(false),
  m_tabs(nullptr),
  m_checkNewbieTutorial(nullptr)
{
    // the template names that only have one name (wookiees): the CodeData property "OneNameTemplates" is a list of the player template names without prefix / suffix
    const UIBaseObject *const codeData = getCodeData();
    if (codeData)
    {
        std::string s;
        if (codeData->GetPropertyNarrow(UILowerString(kOneNameTemplatesProperty), s))
        {
            size_t endpos = 0;
            std::string token;
            while (Unicode::getFirstToken(s, endpos, endpos, token, " \n\r\t"))
            {
                m_oneNameTemplates.push_back(std::string(kSharedTemplatePrefix) + token + kSharedTemplateSuffix);
                if (endpos == std::string::npos)
                    break;
                ++endpos;
            }
        }
    }
    std::sort(m_oneNameTemplates.begin(), m_oneNameTemplates.end());

    getCodeDataObject(TUIButton, m_buttonBack, "buttonBack", false);
    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);
    getCodeDataObject(TUIButton, m_buttonRandomName, "buttonRandomName", false);
    getCodeDataObject(TUITextbox, m_textboxName, "textboxName", false);
    getCodeDataObject(TUITextbox, m_textboxSurname, "textboxSurname", false);
    getCodeDataObject(TUIText, m_textBio, "textBio", false);
    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);
    getCodeDataObject(TUICheckbox, m_checkNewbieTutorial, "checkNewbieTutorial", false);
    getCodeDataObject(TUIWidget, m_viewer, "viewer", false);
    m_viewer->SetLocalTooltip(SwgCuiLoginUtil::uiTextUI("tooltip_viewer_3d_controls"));

    UIPage *attributesPage = nullptr;
    getCodeDataObject(TUIPage, attributesPage, "pageattributes", false);
    UIPage *skillsPage = nullptr;
    getCodeDataObject(TUIPage, skillsPage, "pageskills", false);
    if (host().creatureWidgetCreate)
    {
        m_attributes = host().creatureWidgetCreate(attributesPage, false);                      // fetch
        if (m_attributes && host().creatureAttributesSetFlag)
            host().creatureAttributesSetFlag(m_attributes, false);
        m_skills = host().creatureWidgetCreate(skillsPage, true);                               // fetch
    }
    else
        SwgCuiCreationHost::unimplemented("SwgCuiAvatarSummary: CuiCreatureAttributes / CuiCreatureSkillsList (SwgCuiCreationHost::Services::creatureWidgetCreate)");

    registerMediatorObject(*m_checkNewbieTutorial, false);
    registerMediatorObject(*m_buttonBack, true);
    registerMediatorObject(*m_buttonNext, true);
    registerMediatorObject(*m_buttonRandomName, true);
    registerMediatorObject(*m_textboxName, true);
    registerMediatorObject(*m_textboxSurname, true);

    m_tabs->SetActiveTab(-1);
    m_tabs->SetActiveTab(0);
}

SwgCuiAvatarSummary::~SwgCuiAvatarSummary()
{
    m_buttonBack = nullptr;
    m_buttonNext = nullptr;
    m_buttonRandomName = nullptr;
    m_textboxName = nullptr;
    m_textboxSurname = nullptr;
    m_textBio = nullptr;
    m_viewer = nullptr;
    if (m_attributes && host().creatureWidgetRelease)
        host().creatureWidgetRelease(m_attributes);
    m_attributes = nullptr;
    if (m_skills && host().creatureWidgetRelease)
        host().creatureWidgetRelease(m_skills);
    m_skills = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarSummary::performActivate()
{
    m_aborted = false;
    m_pendingCreationFinished = false;
    m_nameModified = false;

    m_textBio->SetLocalText(SwgCuiLoginUtil::toUIString(SwgCuiAvatarCreationHelper::getBiography()));
    m_checkNewbieTutorial->SetChecked(host().getUseNewbieTutorial ? host().getUseNewbieTutorial() : false, true);

    if (m_attributes && host().creatureWidgetActivate)
        host().creatureWidgetActivate(m_attributes);
    if (m_skills && host().creatureWidgetActivate)
        host().creatureWidgetActivate(m_skills);
    // activation forces the pages visible, revert that
    if (m_attributes && host().creatureWidgetSetPageVisible)
        host().creatureWidgetSetPageVisible(m_attributes, false);
    if (m_skills && host().creatureWidgetSetPageVisible)
        host().creatureWidgetSetPageVisible(m_skills, false);
    // refresh the active tab
    const long activeTab = m_tabs->GetActiveTab();
    m_tabs->SetActiveTab(-1);
    m_tabs->SetActiveTab(activeTab);

    void *const player = SwgCuiAvatarCreationHelper::getCreature();
    if (player)
    {
        if (host().creatureWidgetUpdate)
        {
            if (m_attributes)
                host().creatureWidgetUpdate(m_attributes, player);
            if (m_skills)
                host().creatureWidgetUpdate(m_skills, player);
        }
        SwgCuiCreationUtil::viewerAddObject(m_viewer, player);
        if (host().resetRotateTranslate)
            host().resetRotateTranslate(player);

        if (SwgCuiLoginHost::services().getSinglePlayer && SwgCuiLoginHost::services().getSinglePlayer())
        {
            const std::string playerName = host().getPlayerName ? host().getPlayerName() : std::string();
            if (host().setObjectName)
                host().setObjectName(player, Unicode::narrowToWide(playerName));
        }
        else if (host().setObjectName)
            host().setObjectName(player, SwgCuiAvatarCreationHelper::getRandomName());      // the default name

        const std::string templateName = SwgCuiCreationUtil::objectTemplateName(player);
        m_textboxSurname->SetVisible(!std::binary_search(m_oneNameTemplates.begin(), m_oneNameTemplates.end(), templateName));

        Unicode::String name;
        Unicode::String surname;
        cutString(SwgCuiCreationUtil::objectName(player), name, surname);
        m_textboxName->SetLocalText(SwgCuiLoginUtil::toUIString(name));
        m_textboxSurname->SetLocalText(SwgCuiLoginUtil::toUIString(surname));
    }

    SwgCuiCreationUtil::viewerSetPaused(m_viewer, false);
    SwgCuiCreationUtil::viewerRefreshZoom(m_viewer);

    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);
    m_textboxName->SetFocus();

    m_callback->connect(*this, &SwgCuiAvatarSummary::onCreationAborted, static_cast<SwgCuiAvatarCreationHelper::Messages::Aborted *>(nullptr));
    m_callback->connect(*this, &SwgCuiAvatarSummary::onCreationFinished, static_cast<SwgCuiAvatarCreationHelper::Messages::CreationFinished *>(nullptr));
    m_callback->connect(*this, &SwgCuiAvatarSummary::onRandomNameChanged, static_cast<SwgCuiAvatarCreationHelper::Messages::RandomNameChanged *>(nullptr));

    setIsUpdating(true);
    SwgCuiLoginHost::signalTransitionReady("AvatarSummary");
    m_checkNewbieTutorial->SetVisible(true);
}

void SwgCuiAvatarSummary::performDeactivate()
{
    setIsUpdating(false);
    m_callback->disconnect(*this, &SwgCuiAvatarSummary::onCreationAborted, static_cast<SwgCuiAvatarCreationHelper::Messages::Aborted *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAvatarSummary::onCreationFinished, static_cast<SwgCuiAvatarCreationHelper::Messages::CreationFinished *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAvatarSummary::onRandomNameChanged, static_cast<SwgCuiAvatarCreationHelper::Messages::RandomNameChanged *>(nullptr));
    if (m_attributes && host().creatureWidgetDeactivate)
        host().creatureWidgetDeactivate(m_attributes);
    if (m_skills && host().creatureWidgetDeactivate)
        host().creatureWidgetDeactivate(m_skills);
    SwgCuiCreationUtil::viewerClearObjects(m_viewer);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarSummary::OnButtonPressed(UIWidget *context)
{
    void *const player = SwgCuiAvatarCreationHelper::getCreature();
    const bool warnBadName = (context == m_buttonNext);
    if (player)
    {
        Unicode::String name = trimmed(m_textboxName->GetLocalText());
        if (!name.empty())
        {
            const size_t spacePos = name.find(static_cast<Unicode::unicode_char_t>(' '));
            if (spacePos != Unicode::String::npos)
            {
                if (warnBadName)
                {
                    CuiMessageBox::createInfoBox(SwgCuiLoginUtil::uiTextUI("avatar_err_name_space"));
                    return;
                }
                name = name.substr(0, spacePos);
            }
        }
        Unicode::String surname = trimmed(m_textboxSurname->GetLocalText());
        if (!surname.empty())
        {
            const size_t spacePos = surname.find(static_cast<Unicode::unicode_char_t>(' '));
            if (spacePos != Unicode::String::npos)
            {
                if (warnBadName)
                {
                    CuiMessageBox::createInfoBox(SwgCuiLoginUtil::uiTextUI("avatar_err_surname_space"));
                    return;
                }
                surname = surname.substr(0, spacePos);
            }
            name.push_back(static_cast<Unicode::unicode_char_t>(' '));
            name += surname;
        }
        if (host().setObjectName)
            host().setObjectName(player, name);
        SwgCuiAvatarCreationHelper::setBiography(SwgCuiLoginUtil::toUnicodeString(m_textBio->GetLocalText()));
        if (host().setUseNewbieTutorial)
            host().setUseNewbieTutorial(m_checkNewbieTutorial->IsChecked());
    }

    if (context == m_buttonBack)
        SwgCuiLoginHost::startTransition("AvatarSummary", "AvatarSetupProf");
    else if (context == m_buttonNext)
    {
        if (SwgCuiAvatarCreationHelper::finishCreation(false))
            deactivate();
    }
    else if (context == m_buttonRandomName)
    {
        m_nameModified = false;
        SwgCuiAvatarCreationHelper::requestRandomName(true);
    }
}

void SwgCuiAvatarSummary::onCreationAborted(bool)
{
    m_aborted = true;
    if (m_pendingCreationFinished)
        Warning("Got abort message in the same frame as pending creation finished message .");
    m_pendingCreationFinished = false;
}

void SwgCuiAvatarSummary::onCreationFinished(bool b)
{
    if (!b)
        return;
    if (m_aborted)
    {
        Warning("Got creation finished message in the same frame as user abort message.");
        return;
    }
    m_pendingCreationFinished = true;
}

void SwgCuiAvatarSummary::onRandomNameChanged(const Unicode::String &name)
{
    if (m_nameModified)
        return;
    void *const player = SwgCuiAvatarCreationHelper::getCreature();
    if (player && host().setObjectName)
        host().setObjectName(player, name);
    Unicode::String firstName;
    Unicode::String surname;
    cutString(name, firstName, surname);
    m_textboxName->SetLocalText(SwgCuiLoginUtil::toUIString(firstName));
    m_textboxSurname->SetLocalText(SwgCuiLoginUtil::toUIString(surname));
}

void SwgCuiAvatarSummary::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (m_aborted)
    {
        if (SwgCuiLoginHost::services().setCharacterSelectedFlag)
            SwgCuiLoginHost::services().setCharacterSelectedFlag(false);            // GameNetwork::setAcceptSceneCommand
        if (SwgCuiLoginHost::services().disconnectConnectionServer)
            SwgCuiLoginHost::services().disconnectConnectionServer();
        activateAvatarSelection();
        deactivate();
        return;
    }
    if (!m_pendingCreationFinished)
        return;
    m_pendingCreationFinished = false;

    void *const player = SwgCuiAvatarCreationHelper::getCreature();
    Unicode::String playerName;
    if (!player)
    {
        if (!SwgCuiAvatarCreationHelper::wasLastCreationAutomatic(playerName))
        {
            Warning("No player");
            return;
        }
    }
    else
        playerName = SwgCuiCreationUtil::objectName(player);
    SwgCuiLoginConfig &config = SwgCuiLoginConfig::get();
    config.launcherAvatarName.clear();
    config.launcherClusterId = static_cast<int>(CuiLoginManager::getConnectedClusterId());
    config.avatarName = Unicode::wideToNarrow(playerName);
    config.centralServerName = CuiLoginManager::getConnectedClusterName();
    config.nextAutoConnectToGameServer = true;
    activateAvatarSelection();
    SwgCuiAvatarCreationHelper::purgePool(false);
    deactivate();
}
