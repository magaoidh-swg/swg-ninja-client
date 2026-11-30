// SwgCuiCommunity_Character.cpp -- see SwgCuiCommunity_Character.h.
#include "SwgCuiCommunity_Character.h"

#include "CuiSkillManager.h"
#include "CuiStringIdsCommunity.h"
#include "Game.h"
#include "GameLanguageManager.h"
#include "GameMessages.h"
#include "MatchMakingManager.h"
#include "Message.h"
#include "NetworkId.h"
#include "Object.h"
#include "SkillObject.h"
#include "SwgCuiCharacterHost.h"
#include "SwgCuiCharacterUtil.h"
#include "SwgCuiCommunityHost.h"
#include "SwgCuiCommunityMessages.h"
#include "Transceiver.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"

#include <map>

SwgCuiCommunity::Character::Character(UIPage &page, const SwgCuiCommunity &communityMediator)
: CuiMediator("SwgCuiCommunity_Character", page),                                               // name
  UIEventCallback(),
  m_receiver(*this, &SwgCuiCommunity::Character::receiveMessage),
  m_communityMediator(communityMediator),
  m_nameText(nullptr),
  m_birthDateText(nullptr),
  m_birthPlanetText(nullptr),
  m_speciesText(nullptr),
  m_bioText(nullptr),
  m_lookingForGroupCheckBox(nullptr),
  m_characterSearchableCheckBox(nullptr),
  m_helperCheckBox(nullptr),
  m_rolePlayCheckBox(nullptr),
  m_awayFromKeyBoardCheckBox(nullptr),
  m_displayingFactionRankCheckBox(nullptr),
  m_titleComboBox(nullptr),
  m_languageComboBox(nullptr),
  m_badgesList(nullptr),
  m_callBack(new MessageDispatch::Callback),
  m_biography()
{
    m_callBack->connect(*this, &SwgCuiCommunity::Character::onBiographyRetrieved, static_cast<SwgCuiCharacterMessages::BiographyRetrieved *>(nullptr));
    m_callBack->connect(*this, &SwgCuiCommunity::Character::onWhoStatusChanged, static_cast<SwgCuiCommunityMessages::WhoStatusChanged *>(nullptr));
    m_callBack->connect(*this, &SwgCuiCommunity::Character::onSpokenLanguageChanged, static_cast<SwgCuiCommunityMessages::SpokenLanguageChanged *>(nullptr));

    getCodeDataObject(TUIText, m_nameText, "textName", false);
    registerMediatorObject(*m_nameText, true);

    getCodeDataObject(TUIText, m_birthDateText, "textBirthDate", false);
    registerMediatorObject(*m_birthDateText, true);
    SwgCuiCharacterUtil::clearText(*m_birthDateText);

    getCodeDataObject(TUIText, m_birthPlanetText, "textBirthPlanet", false);
    registerMediatorObject(*m_birthPlanetText, true);
    SwgCuiCharacterUtil::clearText(*m_birthPlanetText);

    getCodeDataObject(TUIText, m_speciesText, "textSpecies", false);
    registerMediatorObject(*m_speciesText, true);

    getCodeDataObject(TUIText, m_bioText, "textBio", false);
    registerMediatorObject(*m_bioText, true);
    m_bioText->SetEditable(false);
    m_bioText->SetMaxLines(-1);
    m_bioText->SetMaxLength(1024);

    getCodeDataObject(TUICheckbox, m_lookingForGroupCheckBox, "checkGroup", false);
    registerMediatorObject(*m_lookingForGroupCheckBox, true);
    getCodeDataObject(TUICheckbox, m_characterSearchableCheckBox, "checkMakeSearchable", false);
    registerMediatorObject(*m_characterSearchableCheckBox, true);
    getCodeDataObject(TUICheckbox, m_helperCheckBox, "checkNewbie", false);
    registerMediatorObject(*m_helperCheckBox, true);
    getCodeDataObject(TUICheckbox, m_rolePlayCheckBox, "checkRolePlayer", false);
    registerMediatorObject(*m_rolePlayCheckBox, true);
    getCodeDataObject(TUICheckbox, m_awayFromKeyBoardCheckBox, "checkAwayFromKeyboard", false);
    registerMediatorObject(*m_awayFromKeyBoardCheckBox, true);
    getCodeDataObject(TUICheckbox, m_displayingFactionRankCheckBox, "checkDisplayingFactionRank", false);
    registerMediatorObject(*m_displayingFactionRankCheckBox, true);

    getCodeDataObject(TUIComboBox, m_titleComboBox, "comboTitle", false);
    registerMediatorObject(*m_titleComboBox, true);
    getCodeDataObject(TUIComboBox, m_languageComboBox, "comboLanguage", false);
    registerMediatorObject(*m_languageComboBox, true);
    getCodeDataObject(TUIList, m_badgesList, "listBadges", false);
    registerMediatorObject(*m_badgesList, true);
}

SwgCuiCommunity::Character::~Character()
{
    delete m_callBack;
    m_callBack = nullptr;
    m_nameText = nullptr;
    m_speciesText = nullptr;
    m_bioText = nullptr;
    m_lookingForGroupCheckBox = nullptr;
    m_characterSearchableCheckBox = nullptr;
    m_helperCheckBox = nullptr;
    m_rolePlayCheckBox = nullptr;
    m_awayFromKeyBoardCheckBox = nullptr;
    m_displayingFactionRankCheckBox = nullptr;
    m_titleComboBox = nullptr;
    m_languageComboBox = nullptr;
    m_badgesList = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiCommunity::Character::performActivate()
{
    SwgCuiCommunityHost &host = SwgCuiCommunityHost::get();

    Unicode::String text;
    if (host.getPlayerName(text))
        m_nameText->SetLocalText(text);
    if (host.getPlayerSpeciesName(text))
    {
        m_speciesText->SetPreLocalized(true);
        m_speciesText->SetLocalText(text);
    }

    // the biography is requested once; when the server has answered it fills the text
    const bool hasPlayerObject = host.hasPlayerObject();
    if (hasPlayerObject)
    {
        host.requestBiography();
        Unicode::String biography;
        if (host.haveBiography(biography))
        {
            m_bioText->SetLocalText(biography);
            m_bioText->SetEditable(true);
            m_biography = biography;
        }
    }

    // the titles: "none" and the titles of the skills of the player, sorted by the localized text
    m_titleComboBox->Clear();                                                                     // vtable +0xf0
    NetworkId creatureId;
    if (host.getPlayerCreatureId(creatureId))                                                     // the original: dynamic_cast<CreatureObject *>(Game::getPlayer())
    {
        std::vector<const SkillObject *> skills;
        host.getPlayerSkills(skills);                                           // the skill set of the creature (+0x604)
        SwgCuiCommunity::UnicodeStringToStringIdMap titles;
        for (size_t i = 0; i < skills.size(); ++i)
        {
            const SkillObject *const skill = skills[i];
            if (skill && skill->isTitle())
            {
                Unicode::String localizedTitle;
                CuiSkillManager::localizeSkillTitle(skill->getSkillName(), localizedTitle);
                titles.insert(std::make_pair(localizedTitle, skill->getSkillName()));
            }
        }

        UIDataSource *const dataSource = m_titleComboBox->GetDataSource();
        if (dataSource)
        {
            m_communityMediator.addItem(*dataSource, CuiStringIdsCommunity::no_title().localize(), std::string());
            for (SwgCuiCommunity::UnicodeStringToStringIdMap::const_iterator i = titles.begin(); i != titles.end(); ++i)
                m_communityMediator.addItem(*dataSource, i->first, i->second);
        }

        // select the title of the player
        bool found = false;
        if (hasPlayerObject)
        {
            const std::string title = host.getPlayerTitle();
            const int itemCount = m_titleComboBox->GetItemCount();
            for (int index = 0; index < itemCount && !found; ++index)
            {
                std::string name;
                if (m_titleComboBox->GetIndexName(index, name) && name == title)
                {
                    m_titleComboBox->SetSelectedIndex(index, true);
                    found = true;
                }
            }
        }
        if (!found)
            m_titleComboBox->SetSelectedIndex(0, true);
    }

    // the check boxes
    m_lookingForGroupCheckBox->SetChecked(MatchMakingManager::isLookingForGroup(), true);
    m_characterSearchableCheckBox->SetChecked(!MatchMakingManager::isAnonymous(), true);
    m_helperCheckBox->SetChecked(MatchMakingManager::isHelper(), true);
    m_rolePlayCheckBox->SetChecked(MatchMakingManager::isRolePlay(), true);
    m_awayFromKeyBoardCheckBox->SetChecked(MatchMakingManager::isAwayFromKeyBoard(), true);
    m_displayingFactionRankCheckBox->SetChecked(MatchMakingManager::isDisplayingFactionRank(), true);

    populateLanguages();

    if (hasPlayerObject)
        host.requestBadges();

    m_receiver.connectToMessage("BadgesResponseMessage");
}

void SwgCuiCommunity::Character::performDeactivate()
{
    // the biography is sent to the server when the player changed the text
    const Unicode::String &biographyWidgetText = m_bioText->GetLocalText();                       // text +0x114
    if (m_biography != biographyWidgetText)
    {
        SwgCuiCommunityHost &host = SwgCuiCommunityHost::get();
        if (host.hasPlayerObject())
            host.setPlayerBiography(biographyWidgetText, true);
    }
    m_receiver.disconnectFromMessage("BadgesResponseMessage");
}

void SwgCuiCommunity::Character::OnCheckboxSet(UIWidget *context)
{
    SwgCuiCommunityHost &host = SwgCuiCommunityHost::get();
    if (!host.hasPlayerObject())
        return;
    if (context == m_lookingForGroupCheckBox)
        host.toggleFlag(SwgCuiCommunityHost::F_lookingForGroup);
    else if (context == m_characterSearchableCheckBox)
        host.toggleFlag(SwgCuiCommunityHost::F_searchable);
    else if (context == m_helperCheckBox)
        host.toggleFlag(SwgCuiCommunityHost::F_helper);
    else if (context == m_rolePlayCheckBox)
        host.toggleFlag(SwgCuiCommunityHost::F_rolePlay);
    else if (context == m_awayFromKeyBoardCheckBox)
        host.toggleFlag(SwgCuiCommunityHost::F_awayFromKeyBoard);
    else if (context == m_displayingFactionRankCheckBox)
        host.toggleFlag(SwgCuiCommunityHost::F_displayingFactionRank);
}

void SwgCuiCommunity::Character::OnCheckboxUnset(UIWidget *context)
{
    OnCheckboxSet(context);                                                                       // the two functions are identical
}

void SwgCuiCommunity::Character::onBiographyRetrieved(const SwgCuiCharacterMessages::BiographyPayload &biographyOwner)
{
    // only the biography of the local player is of interest
    const Object *const localPlayer = Game::getPlayer();
    const NetworkId &networkId = biographyOwner.first;
    if (localPlayer && biographyOwner.second && localPlayer->getNetworkId() == networkId)
    {
        SwgCuiCommunityHost &host = SwgCuiCommunityHost::get();
        Unicode::String biography;
        if (host.haveBiography(biography))
        {
            m_bioText->SetLocalText(biography);
            m_bioText->SetEditable(true);
            m_biography = biography;
        }
    }
}

void SwgCuiCommunity::Character::onWhoStatusChanged(const MatchMakingId &matchMakingId)
{
    // the who id changed from a source other than this page: no callbacks
    m_lookingForGroupCheckBox->SetChecked(matchMakingId.isBitSet(MatchMakingId::B_lookingForGroup), false);
    m_characterSearchableCheckBox->SetChecked(!matchMakingId.isBitSet(MatchMakingId::B_anonymous), false);
    m_helperCheckBox->SetChecked(matchMakingId.isBitSet(MatchMakingId::B_helper), false);
    m_rolePlayCheckBox->SetChecked(matchMakingId.isBitSet(MatchMakingId::B_rolePlay), false);
    m_awayFromKeyBoardCheckBox->SetChecked(matchMakingId.isBitSet(MatchMakingId::B_awayFromKeyBoard), false);
    m_displayingFactionRankCheckBox->SetChecked(matchMakingId.isBitSet(MatchMakingId::B_displayingFactionRank), false);
}

void SwgCuiCommunity::Character::onSpokenLanguageChanged(const int &)
{
    populateLanguages();
}

void SwgCuiCommunity::Character::OnGenericSelectionChanged(UIWidget *context)
{
    SwgCuiCommunityHost &host = SwgCuiCommunityHost::get();
    if (context == m_titleComboBox)
    {
        if (host.hasPlayerObject())
        {
            std::string title;
            m_titleComboBox->GetSelectedIndexName(title);
            host.setPlayerTitle(title);
        }
    }
    else if (context == m_languageComboBox)
    {
        if (host.hasPlayerObject())
        {
            std::string language;
            m_languageComboBox->GetSelectedIndexName(language);
            host.setPlayerSpokenLanguage(GameLanguageManager::getLanguageId(language));
        }
    }
}

void SwgCuiCommunity::Character::populateLanguages()
{
    SwgCuiCommunityHost &host = SwgCuiCommunityHost::get();
    if (!host.hasPlayerObject())
        return;

    m_languageComboBox->Clear();
    std::vector<std::string> languages;
    GameLanguageManager::getLanguages(languages);
    int itemCount = 0;
    for (std::vector<std::string>::const_iterator i = languages.begin(); i != languages.end(); ++i)
    {
        const int languageId = GameLanguageManager::getLanguageId(*i);
        if (host.playerSpeaksLanguage(languageId))
        {
            Unicode::String localized;
            GameLanguageManager::getLocalizedLanguageName(languageId, localized);
            m_languageComboBox->AddItem(localized, *i);
            ++itemCount;
            if (host.getPlayerSpokenLanguage() == languageId)
                m_languageComboBox->SetSelectedIndex(itemCount, true);                            // the index is the count after the add, as in the original
        }
    }
}

void SwgCuiCommunity::Character::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    if (!message.isType("BadgesResponseMessage"))
        return;

    typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
    const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
    if (!payload)
        return;
    Archive::ReadIterator ri = payload->getValue().begin();
    const BadgesResponseMessage response(ri);

    NetworkId playerId;
    if (SwgCuiCommunityHost::get().getPlayerCreatureId(playerId) && playerId.getValue() == response.getPlayerId())
    {
        m_badgesList->Clear();
        std::vector<Unicode::String> names;
        SwgCuiCharacterHost::get().getBadgeNames(response.getBitmasks(), false, names);
        for (size_t i = 0; i < names.size(); ++i)
            m_badgesList->AddRow(names[i], std::string());
    }
}
