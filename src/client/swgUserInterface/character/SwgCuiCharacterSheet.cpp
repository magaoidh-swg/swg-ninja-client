// SwgCuiCharacterSheet.cpp -- see SwgCuiCharacterSheet.h.
#include "SwgCuiCharacterSheet.h"

#include "Callback.h"
#include "CuiManager.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "GameMessages.h"
#include "Log.h"
#include "Message.h"
#include "SwgCuiCharacterHost.h"
#include "SwgCuiCharacterStringIds.h"
#include "SwgCuiCharacterTable.h"
#include "SwgCuiCharacterUtil.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UITableModelDefault.h"
#include "UIWidget.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include <chrono>

#include <cstdio>
#include <cstring>

namespace
{
    // the shared state of the original's statics: whether the sheet may be shown, the seconds until it may (initially 2.0f) and the force power values the text shows
    bool s_enabled = false;
    float s_enableTimer = 2.0f;
    int s_shownForceCurrent = 0;
    int s_shownForceMax = 0;
    // new code, no counterpart in the original: [ClientImprovements] fastCharacterSheet (setShowOnAnswer)
    bool s_showOnAnswer = false;

    // diagnostics (new code, both paths): the timings of the session's first opening for its "SwgCuiCharacterSheet: first opening" log lines -- the page's
    // build (createInto: the duplicate of the page and the constructor), its activation and the wait until the page is shown
    typedef std::chrono::steady_clock DiagnosticClock;
    double s_firstBuildMs = -1.0;
    bool s_firstOpeningTimed = false;
    DiagnosticClock::time_point s_firstActivation;

    double millisecondsSince(const DiagnosticClock::time_point &start)
    {
        return std::chrono::duration<double, std::milli>(DiagnosticClock::now() - start).count();
    }

    // the hidden first opening is shown (update's 2 s timer, or fastCharacterSheet's answer); `reason` goes into the log line
    void showFirstOpening(UIPage &page, const char *reason)
    {
        s_enabled = true;
        page.SetVisible(true);
        if (s_firstOpeningTimed)
            Log::write("SwgCuiCharacterSheet: first opening shown %.0f ms after its activation (%s)", millisecondsSince(s_firstActivation), reason);
    }


    const char *const cs_factionNamesTable = "faction/faction_names";
    const char *const cs_planetTable = "planet_n";
    const char *const cs_invalidBankLocation = "INVALID_BANK_LOCATION";
    const char *const cs_pageName = "/PDA.CharacterSheet";
    const char *const cs_requestCharacterSheetInfo = "requestCharacterSheetInfo";

    const uint32_t cs_crcImperial = 0xdb4acc54u;     // -0x24b533ac
    const uint32_t cs_crcRebel = 0x16148850u;

    Unicode::String widenString(const char *text) { return SwgCuiCharacterUtil::widen(text); }

    // the "%g,%g,%g" text of a vector (the floats are passed to sprintf as doubles)
    Unicode::String formatVector(const NetworkVector &v)
    {
        char buffer[128];
        std::snprintf(buffer, sizeof(buffer), "%g,%g,%g", static_cast<double>(v.x), static_cast<double>(v.y), static_cast<double>(v.z));
        return widenString(buffer);
    }

    // StringId(table = "planet_n", text = planet).localize()
    Unicode::String localizePlanet(const std::string &planet)
    {
        return StringId(cs_planetTable, planet).localize();
    }

    // the bytes of a message payload, as the Receiver hands them over (MessageDispatch::Message<Archive::ByteStream>)
    bool payloadOf(const MessageDispatch::MessageBase &message, Archive::ReadIterator &out)
    {
        typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
        const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
        if (!payload)
            return false;
        out = payload->getValue().begin();
        return true;
    }
}

bool SwgCuiCharacterSheet::isShowEnabled() { return s_enabled; }

void SwgCuiCharacterSheet::resetEnabledTimerForTest()
{
    s_enabled = false;
    s_enableTimer = 2.0f;
    s_shownForceCurrent = 0;
    s_shownForceMax = 0;
    s_firstBuildMs = -1.0;
    s_firstOpeningTimed = false;
}
void SwgCuiCharacterSheet::setShowOnAnswer(bool on) { s_showOnAnswer = on; }

bool SwgCuiCharacterSheet::isShowOnAnswer() { return s_showOnAnswer; }


SwgCuiCharacterSheet::SwgCuiCharacterSheet(UIPage &page)
: CuiMediator("SwgCuiCharacterSheet", page),
  UIEventCallback(),
  m_receiver(*this, &SwgCuiCharacterSheet::receiveMessage),
  m_tabs(nullptr),
  m_rank(nullptr),
  m_attributeTable(nullptr),
  m_textCharacterName(nullptr),
  m_textShockWounds(nullptr),
  m_imageFoodBar(nullptr),
  m_imageFoodBarBack(nullptr),
  m_imageDrinkBar(nullptr),
  m_imageDrinkBarBack(nullptr),
  m_textPvp(nullptr),
  m_title(nullptr),
  m_bornDate(nullptr),
  m_species(nullptr),
  m_playedTime(nullptr),
  m_home(nullptr),
  m_married(nullptr),
  m_bio(nullptr),
  m_bankLocation(nullptr),
  m_bindLocation(nullptr),
  m_lotsAvailable(nullptr),
  m_guild(nullptr),
  m_guildAbbreviation(nullptr),
  m_title2(nullptr),
  m_badges(nullptr),
  m_factionRebelText(nullptr),
  m_factionImperialText(nullptr),
  m_buttonStatMigration(nullptr),
  m_forcePowerBar(nullptr),
  m_forcePowerText(nullptr),
  m_badgeWords(),
  m_tableFactions(nullptr),
  m_factions(),
  m_callback(new MessageDispatch::Callback)
{
    getCodeDataObject(TUIButton, m_buttonStatMigration, "buttonStatMigration", false);
    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);
    getCodeDataObject(TUITable, m_tableFactions, "tableFactions", false);
    getCodeDataObject(TUIImage, m_forcePowerBar, "forcePowerBar", false);
    getCodeDataObject(TUIText, m_forcePowerText, "forcePowerText", false);
    UIPage *pageAttributes = nullptr;
    UIPage *pageFactions = nullptr;                                                         // looked up (it must exist) and never used again
    getCodeDataObject(TUIPage, pageAttributes, "pageAttributes", false);
    getCodeDataObject(TUIPage, pageFactions, "pageFactions", false);
    getCodeDataObject(TUIText, m_textCharacterName, "textCharacterName", false);
    getCodeDataObject(TUIText, m_rank, "rank", false);
    getCodeDataObject(TUIText, m_textShockWounds, "textShockWounds", false);
    getCodeDataObject(TUIImage, m_imageFoodBar, "imageFoodBar", false);
    getCodeDataObject(TUIImage, m_imageFoodBarBack, "imageFoodBarBack", false);
    getCodeDataObject(TUIImage, m_imageDrinkBar, "imageDrinkBar", false);
    getCodeDataObject(TUIImage, m_imageDrinkBarBack, "imageDrinkBarBack", false);
    getCodeDataObject(TUIText, m_textPvp, "textPvp", false);
    getCodeDataObject(TUIText, m_factionRebelText, "factionRebelText", false);
    getCodeDataObject(TUIText, m_factionImperialText, "factionImperialText", false);
    SwgCuiCharacterUtil::clearText(*m_textCharacterName);
    SwgCuiCharacterUtil::clearText(*m_rank);
    SwgCuiCharacterUtil::clearText(*m_textShockWounds);

    m_attributeTable = SwgCuiCharacterHost::get().createAttributeTable(*pageAttributes);
    if (m_attributeTable)
    {
        SwgCuiCharacterHost::get().setAttributeTableFlag(*m_attributeTable, true);
        m_attributeTable->fetch();
    }

    SwgCuiCharacterUtil::clearText(*m_textPvp);
    SwgCuiCharacterUtil::clearText(*m_factionRebelText);
    SwgCuiCharacterUtil::clearText(*m_factionImperialText);
    getCodeDataObject(TUIText, m_title, "title", false);
    getCodeDataObject(TUIText, m_bornDate, "bornDate", false);
    getCodeDataObject(TUIText, m_species, "species", false);
    getCodeDataObject(TUIText, m_home, "home", false);
    getCodeDataObject(TUIText, m_playedTime, "playedTime", false);
    getCodeDataObject(TUIText, m_married, "married", false);
    getCodeDataObject(TUIText, m_bio, "bio", false);
    getCodeDataObject(TUIText, m_badges, "badges", false);
    getCodeDataObject(TUIText, m_bankLocation, "bankLocation", false);
    getCodeDataObject(TUIText, m_bindLocation, "bindLocation", false);
    getCodeDataObject(TUIText, m_lotsAvailable, "lotsAvailable", false);
    getCodeDataObject(TUIText, m_guild, "guild", false);
    getCodeDataObject(TUIText, m_guildAbbreviation, "guildAbbreviation", false);
    getCodeDataObject(TUIText, m_title2, "title", false);
    SwgCuiCharacterUtil::clearText(*m_title);
    SwgCuiCharacterUtil::clearText(*m_bornDate);
    SwgCuiCharacterUtil::clearText(*m_species);
    SwgCuiCharacterUtil::clearText(*m_home);
    SwgCuiCharacterUtil::clearText(*m_playedTime);
    SwgCuiCharacterUtil::clearText(*m_married);
    SwgCuiCharacterUtil::clearText(*m_bio);
    m_bio->SetEditable(false);
    SwgCuiCharacterUtil::clearText(*m_bankLocation);
    SwgCuiCharacterUtil::clearText(*m_bindLocation);
    SwgCuiCharacterUtil::clearText(*m_lotsAvailable);
    SwgCuiCharacterUtil::clearText(*m_guild);
    SwgCuiCharacterUtil::clearText(*m_guildAbbreviation);
    SwgCuiCharacterUtil::clearText(*m_title2);
    SwgCuiCharacterUtil::clearText(*m_badges);
    m_badges->SetPreLocalized(true);
    m_forcePowerBar->SetVisible(false);
    m_forcePowerText->SetPreLocalized(true);
    SwgCuiCharacterUtil::clearText(*m_forcePowerText);

    setState(MS_closeable);                                                                 // states |= 4
    setState(MS_closeDeactivates);                                                          // states |= 0x4000
    if (hasState(MS_iconifiable))
        removeState(MS_iconifiable);                                                        // states &= ~1

    SwgCuiCharacterUtil::clearText(*m_bornDate);
    SwgCuiCharacterUtil::clearText(*m_playedTime);
    const Unicode::String unknown = SwgCuiCharacterStringIds::charsheet_unknown().localize();
    m_bankLocation->SetLocalText(unknown);
    m_bindLocation->SetLocalText(unknown);
    m_lotsAvailable->SetLocalText(unknown);

    m_tabs->SetActiveTab(-1);                                                               // force a change notification
    m_tabs->SetActiveTab(0);
    updateFactions();
    m_imageFoodBar->SetWidth(0);
    m_imageDrinkBar->SetWidth(0);
}

SwgCuiCharacterSheet::~SwgCuiCharacterSheet()
{
    if (m_attributeTable)
        m_attributeTable->release();
    m_attributeTable = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

SwgCuiCharacterSheet *SwgCuiCharacterSheet::createInto(UIPage &parent)
{
    const DiagnosticClock::time_point start = DiagnosticClock::now();                       // diagnostics (see s_firstBuildMs)
    UIPage *const page = CuiMediatorFactory::duplicateInto(parent, cs_pageName);
    if (!page)
        return nullptr;
    SwgCuiCharacterSheet *const sheet = new SwgCuiCharacterSheet(*page);
    if (s_firstBuildMs < 0.0)
        s_firstBuildMs = millisecondsSince(start);
    return sheet;
}

void SwgCuiCharacterSheet::performActivate()
{
    SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
    CuiManagersHost &game = CuiManagersHost::get();

    const bool hidden = !game.isOfflineMode() && !s_enabled;
    if (hidden)
        getPage().SetVisible(false);
    // diagnostics (new code): the session's first hidden opening is timed from here
    const bool timeThisOpening = hidden && !s_firstOpeningTimed;
    const DiagnosticClock::time_point activationStart = DiagnosticClock::now();
    if (timeThisOpening)
    {
        s_firstOpeningTimed = true;
        s_firstActivation = activationStart;
    }
    CuiManager::requestPointer(true);

    SwgCuiCharacterCreatureInfo creature;
    const bool hasCreature = host.getPlayerCreatureInfo(creature);
    if (!hasCreature)
    {
        m_textCharacterName->SetLocalText(Unicode::String());
        m_rank->SetLocalText(Unicode::String());                                            // the empty string global
    }
    else
    {
        game.sendNetworkMessage(FactionRequestMessage(), true);                             // GameNetwork::send
        m_textCharacterName->SetLocalText(creature.name);                                   // ClientObject::getLocalizedName
        if (creature.hasSpecies)
            m_species->SetText(creature.speciesName);
        m_rank->SetLocalText(creature.rankName);
    }

    SwgCuiCharacterGhostInfo ghost;
    const bool hasGhost = host.getPlayerGhostInfo(ghost);
    if (hasGhost)
    {
        m_bornDate->SetLocalText(SwgCuiCharacterUtil::formatInt("%d", ghost.birthDate));
        m_playedTime->SetLocalText(SwgCuiCharacterUtil::formatInt("%d", ghost.playedTime));
    }

    if (hasCreature)
        m_textShockWounds->SetPropertyInteger(UIText::PropertyName::LocalText, creature.shockWounds);

    m_callback->connect(*this, &SwgCuiCharacterSheet::onBiographyRetrieved, static_cast<SwgCuiCharacterMessages::BiographyRetrieved *>(nullptr));

    if (hasGhost)
    {
        if (!ghost.biographyRetrieved)
            host.requestBiography();
        else
            m_bio->SetLocalText(ghost.biography);
        host.requestBadges();
    }

    m_home->SetText(SwgCuiCharacterStringIds::charsheet_homeless().localize());
    m_married->SetText(SwgCuiCharacterStringIds::charsheet_unmarried().localize());

    m_receiver.connectToMessage("PlayerMoneyResponse");
    m_receiver.connectToMessage("FactionResponseMessage");
    m_receiver.connectToMessage("GuildResponseMessage");
    m_receiver.connectToMessage("BadgesResponseMessage");
    m_receiver.connectToMessage("CharacterSheetResponseMessage");
    sendRequests();
    setIsUpdating(true);
    if (m_attributeTable)
        m_attributeTable->activate(nullptr);
    updateFactions();
    updateForcePower();
    updateBars();
    m_buttonStatMigration->AddCallback(this);

    if (timeThisOpening)
        Log::write("SwgCuiCharacterSheet: first opening: the page built in %.1f ms, activated in %.1f ms; hidden until %s", s_firstBuildMs,
                   millisecondsSince(activationStart),
                   s_showOnAnswer ? "the server's character sheet answer, at most 2 s ([ClientImprovements] fastCharacterSheet)" : "2 s have passed (v1.0)");
}

void SwgCuiCharacterSheet::performDeactivate()
{
    setIsUpdating(false);
    if (m_attributeTable)
        m_attributeTable->deactivate();
    m_callback->disconnect(*this, &SwgCuiCharacterSheet::onBiographyRetrieved, static_cast<SwgCuiCharacterMessages::BiographyRetrieved *>(nullptr));   // the loop over the receivers
    m_receiver.disconnectFromMessage("CharacterSheetResponseMessage");
    m_receiver.disconnectFromMessage("BadgesResponseMessage");
    m_receiver.disconnectFromMessage("GuildResponseMessage");
    m_receiver.disconnectFromMessage("FactionResponseMessage");
    m_receiver.disconnectFromMessage("PlayerMoneyResponse");
    CuiManager::requestPointer(false);
    m_buttonStatMigration->RemoveCallback(this);
}

void SwgCuiCharacterSheet::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
    SwgCuiCharacterCreatureInfo creature;
    if (host.getPlayerCreatureInfo(creature))
    {
        if (m_attributeTable)
            host.updateAttributeTable(*m_attributeTable);
        m_textShockWounds->SetPropertyInteger(UIText::PropertyName::LocalText, creature.shockWounds);
    }

    if (!CuiManagersHost::get().isOfflineMode() && !s_enabled)
    {
        // the timer runs down by dt; the sheet is shown once it is spent (a NaN timer never shows it)
        s_enableTimer = s_enableTimer - deltaTimeSecs;
        if (!(s_enableTimer > 0.0f) && !(s_enableTimer != s_enableTimer))
            showFirstOpening(getPage(), "the 2 s timer ran out");
    }

    updateForcePower();
    updateBars();
}

void SwgCuiCharacterSheet::updateForcePower()
{
    SwgCuiCharacterGhostInfo ghost;
    if (SwgCuiCharacterHost::get().getPlayerGhostInfo(ghost) && ghost.maxForcePower > 0)
    {
        const int maxPower = ghost.maxForcePower;
        const int power = ghost.forcePower;
        if (s_shownForceCurrent != power || s_shownForceMax != maxPower)
        {
            m_forcePowerText->SetLocalText(SwgCuiCharacterUtil::formatInt("%d/%d", power, maxPower));
        }
        s_shownForceMax = maxPower;
        s_shownForceCurrent = power;
        m_forcePowerBar->SetVisible(true);
        const UIWidget *const parent = m_forcePowerBar->GetParentWidget();
        const int parentWidth = parent ? parent->GetSize().x : 0;
        m_forcePowerBar->SetWidth(SwgCuiCharacterUtil::ftolDivMul(power, maxPower, parentWidth));   // trunc(power / max * width)
        return;
    }
    m_forcePowerBar->SetVisible(false);
}

void SwgCuiCharacterSheet::updateBars()
{
    SwgCuiCharacterGhostInfo ghost;
    if (!SwgCuiCharacterHost::get().getPlayerGhostInfo(ghost))
        return;
    // filling / max, clamped to [0, 1] (the compares leave a NaN alone), times the width of the back image, truncated
    const UIWidget *const foodBack = m_imageFoodBarBack;
    m_imageFoodBar->SetWidth(SwgCuiCharacterUtil::ftolFractionOfWidth(ghost.food, ghost.foodMax, foodBack->GetSize().x));
    const UIWidget *const drinkBack = m_imageDrinkBarBack;
    m_imageDrinkBar->SetWidth(SwgCuiCharacterUtil::ftolFractionOfWidth(ghost.drink, ghost.drinkMax, drinkBack->GetSize().x));
}

void SwgCuiCharacterSheet::updateGuild(const std::string &guildName, const std::string &guildAbbreviation)
{
    SwgCuiCharacterCreatureInfo creature;
    if (SwgCuiCharacterHost::get().getPlayerCreatureInfo(creature))
    {
        if (guildName.empty())
            m_textCharacterName->SetLocalText(creature.name);
        else
        {
            // "<name> <guild>" with the abbreviation in square brackets when there is one: the string globals " <", ">", ""
            Unicode::String text = creature.name;
            text += widenString(" <");
            text += SwgCuiCharacterUtil::widen(guildName);
            text += widenString(">");
            if (!guildAbbreviation.empty())
            {
                text += widenString(" [");
                text += SwgCuiCharacterUtil::widen(guildAbbreviation);
                text += widenString("]");
            }
            m_textCharacterName->SetLocalText(text);
        }
    }
    m_guild->SetLocalText(SwgCuiCharacterUtil::widen(guildName));
    m_title2->SetLocalText(SwgCuiCharacterUtil::widen(guildAbbreviation));                  // the original writes the second "title" widget, not "guildAbbreviation"
}

void SwgCuiCharacterSheet::updateFactions()
{
    UITableModelDefault *const model = SwgCuiCharacterTable::begin(*m_tableFactions);
    if (!model)
        return;
    for (std::map<std::string, int>::const_iterator i = m_factions.begin(); i != m_factions.end(); ++i)
    {
        const std::string key = Unicode::toLower(i->first);
        Unicode::String name;
        StringId(cs_factionNamesTable, key).localize(name);
        SwgCuiCharacterTable::appendCell(*model, 0, key.c_str(), name);
        SwgCuiCharacterTable::appendCell(*model, 1, nullptr, SwgCuiCharacterUtil::formatInt("%d", i->second));
    }
    SwgCuiCharacterTable::end(*m_tableFactions, model, false);                              // no sort
}

void SwgCuiCharacterSheet::updateBadges()
{
    SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
    SwgCuiCharacterUtil::clearText(*m_badges);

    std::vector<Unicode::String> earned;
    host.getBadgeNames(m_badgeWords, false, earned);
    Unicode::String text = m_badges->GetLocalText();
    text += SwgCuiCharacterStringIds::charsheet_badges_earned().localize();
    text.push_back(static_cast<Unicode::String::value_type>('\n'));
    m_badges->SetLocalText(text);
    if (earned.empty())
    {
        text = m_badges->GetLocalText();
        text += widenString("\\>025");
        text += SwgCuiCharacterStringIds::charsheet_badges_none().localize();
        text += widenString("\\>000");
        text.push_back(static_cast<Unicode::String::value_type>('\n'));
        m_badges->SetLocalText(text);
    }
    else
    {
        for (std::vector<Unicode::String>::const_iterator i = earned.begin(); i != earned.end(); ++i)
        {
            text = m_badges->GetLocalText();
            text += widenString("\\#pcontrast1 x\\>025");
            text += *i;
            text += widenString("\\>000\\#.");
            text.push_back(static_cast<Unicode::String::value_type>('\n'));
            m_badges->SetLocalText(text);
        }
    }

    text = m_badges->GetLocalText();
    text += SwgCuiCharacterStringIds::charsheet_badges_unearned().localize();
    text.push_back(static_cast<Unicode::String::value_type>('\n'));
    m_badges->SetLocalText(text);

    // the bits the player does not own: an empty mask counts as 15 words of zeroes, every word is inverted
    std::vector<uint32_t> inverted(m_badgeWords);
    if (m_badgeWords.empty())
        inverted.assign(15, 0u);
    for (std::vector<uint32_t>::iterator w = inverted.begin(); w != inverted.end(); ++w)
        *w = ~*w;
    std::vector<Unicode::String> unearned;
    host.getBadgeNames(inverted, true, unearned);
    if (unearned.empty())
    {
        text = m_badges->GetLocalText();
        text += widenString("\\>025");
        text += SwgCuiCharacterStringIds::charsheet_badges_all().localize();
        text += widenString("\\>000");
        text.push_back(static_cast<Unicode::String::value_type>('\n'));
        m_badges->SetLocalText(text);
    }
    else
    {
        for (std::vector<Unicode::String>::const_iterator i = unearned.begin(); i != unearned.end(); ++i)
        {
            if (!host.isBadgeNameDisplayed(*i))
                continue;
            text = m_badges->GetLocalText();
            text += widenString("\\>025");
            text += *i;
            text += widenString("\\>000");
            text.push_back(static_cast<Unicode::String::value_type>('\n'));
            m_badges->SetLocalText(text);
        }
    }
}

void SwgCuiCharacterSheet::sendRequests()
{
    CuiManagersHost &game = CuiManagersHost::get();
    game.sendNetworkMessage(StomachRequestMessage(), true);
    game.sendNetworkMessage(PlayerMoneyRequest(), true);
    if (game.hasPlayer())
        game.sendNetworkMessage(GuildRequestMessage(game.getPlayerNetworkId().getValue()), true);   // with Game::getPlayer()->getNetworkId()
    game.enqueueCommand(std::string(cs_requestCharacterSheetInfo), NetworkId::cms_invalid, Unicode::String());
}

void SwgCuiCharacterSheet::OnButtonPressed(UIWidget *context)
{
    if (context != m_buttonStatMigration)
        return;
    CuiManagersHost &game = CuiManagersHost::get();
    if (!game.hasPlayer())                                                                  // Game::getPlayer
        return;
    SwgCuiCharacterMessages::emitShowStatMigration(game.getPlayerNetworkId());              // Transceiver<const NetworkId &, ShowStatMigration>, the inlined emit
}

void SwgCuiCharacterSheet::onBiographyRetrieved(const SwgCuiCharacterMessages::BiographyPayload &payload)
{
    CuiManagersHost &game = CuiManagersHost::get();
    SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
    const PlayerObject *const ghost = payload.second;
    if (ghost && game.isPlayerObject(ghost))                                                // Game::getPlayerObject() == payload.second
    {
        SwgCuiCharacterGhostInfo info;
        if (host.getPlayerGhostInfo(info))
            m_bio->SetLocalText(info.biography);
    }
}

void SwgCuiCharacterSheet::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    CuiManagersHost &game = CuiManagersHost::get();
    Archive::ReadIterator ri;

    if (message.isType("FactionResponseMessage"))
    {
        if (!payloadOf(message, ri))
            return;
        const FactionResponseMessage response(ri);
        m_factionRebelText->SetLocalText(SwgCuiCharacterUtil::formatInt("%d", response.getStanding0()));
        m_factionImperialText->SetLocalText(SwgCuiCharacterUtil::formatInt("%d", response.getStanding1()));
        const std::vector<std::string> &names = response.getNames();
        const std::vector<float> &values = response.getValues();
        if (names.size() == values.size())
        {
            m_factions.clear();
            for (size_t i = 0; i < names.size(); ++i)
                m_factions[names[i]] = SwgCuiCharacterUtil::ftolTruncate(static_cast<double>(values[i]));   // the float truncated (the low dword)
        }
        updateFactions();
        return;
    }
    if (message.isType("GuildResponseMessage"))
    {
        if (!payloadOf(message, ri))
            return;
        const GuildResponseMessage response(ri);
        if (game.hasPlayer() && game.getPlayerNetworkId().getValue() == response.getId())
            updateGuild(response.getName(), response.getAbbrev());
        return;
    }
    if (message.isType("PlayerMoneyResponse"))
    {
        if (!payloadOf(message, ri))
            return;
        const PlayerMoneyResponse response(ri);                                             // unpacked and dropped, the sheet shows no money
        (void)response;
        return;
    }
    if (message.isType("BadgesResponseMessage"))
    {
        if (!payloadOf(message, ri))
            return;
        const BadgesResponseMessage response(ri);
        if (game.hasPlayerCreature() && game.getPlayerNetworkId().getValue() == response.getPlayerId())
        {
            m_badgeWords = response.getBitmasks();
            updateBadges();
        }
        return;
    }
    if (message.isType("CharacterSheetResponseMessage"))
    {
        if (!payloadOf(message, ri))
            return;
        const CharacterSheetResponseMessage response(ri);

        m_lotsAvailable->SetLocalText(SwgCuiCharacterUtil::formatInt("%d", response.lotsRemaining()));

        // bind: "x,y,z, <planet>" (the position, ", " and the localized planet), "unknown" without a planet
        if (response.bindPlanet().empty())
            m_bindLocation->SetLocalText(SwgCuiCharacterStringIds::charsheet_unknown().localize());
        else
        {
            Unicode::String text = formatVector(response.bindLocation());
            text += widenString(", ");
            text += localizePlanet(response.bindPlanet());
            m_bindLocation->SetLocalText(text);
        }

        // bank: the planet only.  The original writes "unknown" for an empty / invalid planet into the BIND widget and not into the bank widget
        const std::string &bankPlanet = response.bankPlanet();
        if (bankPlanet.empty() || bankPlanet == cs_invalidBankLocation)
            m_bindLocation->SetLocalText(SwgCuiCharacterStringIds::charsheet_unknown().localize());
        else
            m_bankLocation->SetLocalText(localizePlanet(bankPlanet));

        // home: "x,y,z, <planet>", "homeless" without a planet
        if (response.homePlanet().empty())
            m_home->SetLocalText(SwgCuiCharacterStringIds::charsheet_homeless().localize());
        else
        {
            Unicode::String text = formatVector(response.homeLocation());
            text += widenString(", ");
            text += localizePlanet(response.homePlanet());
            m_home->SetLocalText(text);
        }

        // faction crc and status -> "pvp" text
        const uint32_t crc = static_cast<uint32_t>(response.factionCrc());
        const int status = response.factionStatus();
        const StringId *faction = nullptr;
        if (crc == cs_crcImperial)
        {
            if (status == 0) faction = &SwgCuiCharacterStringIds::charsheet_faction_imperialonleave();
            else if (status == 1) faction = &SwgCuiCharacterStringIds::charsheet_faction_imperialcovert();
            else if (status == 2) faction = &SwgCuiCharacterStringIds::charsheet_faction_imperialdeclared();
        }
        else if (crc == 0)
            faction = &SwgCuiCharacterStringIds::charsheet_faction_neutral();
        else if (crc == cs_crcRebel)
        {
            if (status == 0) faction = &SwgCuiCharacterStringIds::charsheet_faction_rebelonleave();
            else if (status == 1) faction = &SwgCuiCharacterStringIds::charsheet_faction_rebelcovert();
            else if (status == 2) faction = &SwgCuiCharacterStringIds::charsheet_faction_rebeldeclared();
        }
        if (faction)
            m_textPvp->SetText(faction->localize());

        // spouse: "unmarried" for an empty name
        if (response.spouse().empty())
            m_married->SetLocalText(SwgCuiCharacterStringIds::charsheet_unmarried().localize());
        else
            m_married->SetLocalText(Unicode::String(response.spouse().begin(), response.spouse().end()));

        // new code, [ClientImprovements] fastCharacterSheet: the hidden first opening is shown now that the server's answer has filled it (v1.0: only the
        // 2 s timer of update shows it)
        if (s_showOnAnswer && !s_enabled && !game.isOfflineMode())
            showFirstOpening(getPage(), "the server's character sheet answer arrived, [ClientImprovements] fastCharacterSheet");
        return;
    }
}
