// SwgCuiCharacterSheet.h -- the character sheet window ("/PDA.CharacterSheet"): name, species, rank, born date, played time, food / drink / force bars, faction standing
// table, bank / bind / home location, lots, guild, spouse, biography and badges.
//
// Original layout (sizeof 0x130): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 MessageDispatch::Receiver (0xc) | +0x94 CachedNetworkId * (the player creature watcher)
//   | +0x98 UITabbedPane "tabs" | +0x9c UIText "rank" | +0xa0 CuiCreatureAttributeTable * (page "pageAttributes") | +0xa4 UIText "textCharacterName" | +0xa8 UIText "textShockWounds"
//   | +0xac UIImage "imageFoodBar" | +0xb0 "imageFoodBarBack" | +0xb4 "imageDrinkBar" | +0xb8 "imageDrinkBarBack" | +0xbc UIText "textPvp" | +0xc0 "title" | +0xc4 "bornDate"
//   | +0xc8 "species" | +0xcc "playedTime" | +0xd0 "home" | +0xd4 "married" | +0xd8 "bio" | +0xdc "bankLocation" | +0xe0 "bindLocation" | +0xe4 "lotsAvailable" | +0xe8 "guild"
//   | +0xec "guildAbbreviation" | +0xf0 "title" (the same name as +0xc0) | +0xf4 "badges" | +0xf8 "factionRebelText" | +0xfc "factionImperialText" | +0x100 UIButton
//   "buttonStatMigration" | +0x104 UIImage "forcePowerBar" | +0x108 UIText "forcePowerText" | +0x10c (padding, never touched) | +0x110 std::vector<uint32> badge words
//   | +0x11c UITable "tableFactions" | +0x120 std::map<std::string,int> faction standing | +0x12c MessageDispatch::Callback *
// The reconstruction keeps the members in the same order; the creature watcher (+0x94) is replaced by a query of the player creature through SwgCuiCharacterHost, which
// answers from Game::getPlayerCreature (the watcher always pointed at that creature).
// The first opening of a session (not in offline mode) stays hidden for 2 s of the sheet's updates (isShowEnabled below): that wait is the lag of the first
// opening.  The "SwgCuiCharacterSheet: first opening" log lines (diagnostics, new code, both paths) time the page's build, its activation and the wait;
// [ClientImprovements] fastCharacterSheet shows it once the server's answer has arrived (setShowOnAnswer below).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERSHEET_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERSHEET_H

#include "CuiMediator.h"
#include "Receiver.h"
#include "UIEventCallback.h"

#include "SwgCuiCharacterMessages.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

class UIButton;
class UIImage;
class UIPage;
class UITabbedPane;
class UIText;
class UIWidget;
namespace MessageDispatch { class Callback; class Emitter; class MessageBase; }

class SwgCuiCharacterSheet : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiCharacterSheet(UIPage &page);

    // a duplicate of "/PDA.CharacterSheet" below `parent` (UIPage::DuplicateInto), then the constructor; nullptr when the page cannot be duplicated
    static SwgCuiCharacterSheet *createInto(UIPage &parent);

    virtual void update(float deltaTimeSecs);
    virtual void OnButtonPressed(UIWidget *context);                   // the stat migration button emits Messages::ShowStatMigration with the player's id

    // Receiver slot 1: FactionResponseMessage, GuildResponseMessage, PlayerMoneyResponse (read and dropped), BadgesResponseMessage, CharacterSheetResponseMessage
    void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    // PlayerCreatureController::Messages::BiographyRetrieved: the local player's biography text goes into "bio"
    void onBiographyRetrieved(const SwgCuiCharacterMessages::BiographyPayload &payload);

    // the Messages namespace of the original: SwgCuiCharacterMessages::ShowStatMigration (payload `const NetworkId &`)

    // the pieces the update functions run
    void updateForcePower();
    void updateBars();
    void updateGuild(const std::string &guildName, const std::string &guildAbbreviation);
    void updateFactions();
    void updateBadges();
    static void sendRequests();

    // read-only views for the tests
    UIText *getTextCharacterName() const { return m_textCharacterName; }
    UIText *getTextRank() const { return m_rank; }
    UIText *getTextShockWounds() const { return m_textShockWounds; }
    UIText *getTextPvp() const { return m_textPvp; }
    UIText *getTextBornDate() const { return m_bornDate; }
    UIText *getTextSpecies() const { return m_species; }
    UIText *getTextPlayedTime() const { return m_playedTime; }
    UIText *getTextHome() const { return m_home; }
    UIText *getTextMarried() const { return m_married; }
    UIText *getTextBio() const { return m_bio; }
    UIText *getTextBankLocation() const { return m_bankLocation; }
    UIText *getTextBindLocation() const { return m_bindLocation; }
    UIText *getTextLotsAvailable() const { return m_lotsAvailable; }
    UIText *getTextGuild() const { return m_guild; }
    UIText *getTextGuildAbbreviation() const { return m_guildAbbreviation; }
    UIText *getTextTitle2() const { return m_title2; }
    UIText *getTextBadges() const { return m_badges; }
    UIText *getTextFactionRebel() const { return m_factionRebelText; }
    UIText *getTextFactionImperial() const { return m_factionImperialText; }
    UIText *getTextForcePower() const { return m_forcePowerText; }
    UIImage *getImageFoodBar() const { return m_imageFoodBar; }
    UIImage *getImageDrinkBar() const { return m_imageDrinkBar; }
    UIImage *getForcePowerBar() const { return m_forcePowerBar; }
    UIButton *getButtonStatMigration() const { return m_buttonStatMigration; }
    UIWidget *getTableFactions() const { return m_tableFactions; }
    const std::map<std::string, int> &getFactions() const { return m_factions; }
    const std::vector<uint32_t> &getBadgeWords() const { return m_badgeWords; }
    CuiMediator *getAttributeTable() const { return m_attributeTable; }
    MessageDispatch::Receiver &getReceiver() { return m_receiver; }

    // the sheet stays hidden until two seconds after the first update when not in offline mode; shared by every sheet
    static bool isShowEnabled();
    static void resetEnabledTimerForTest();
    // [ClientImprovements] fastCharacterSheet (new code, an improvement; no counterpart in the original).  The client's start up sets it (ClientMain); off -- the
    // default here -- is the v1.0 path.  On: the hidden first opening is shown as soon as the server's CharacterSheetResponseMessage has filled the sheet (one round
    // trip) instead of only when the 2 s timer above has run out; the timer still shows it when no answer comes.  Later openings are not affected (shown at once
    // in both paths).
    static void setShowOnAnswer(bool on);
    static bool isShowOnAnswer();


protected:
    virtual ~SwgCuiCharacterSheet();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiCharacterSheet();
    SwgCuiCharacterSheet(const SwgCuiCharacterSheet &);
    SwgCuiCharacterSheet &operator=(const SwgCuiCharacterSheet &);

    MessageDispatch::MemberFunctionReceiver<SwgCuiCharacterSheet> m_receiver;   // +0x88
    UITabbedPane *m_tabs;                                              // +0x98
    UIText *m_rank;                                                    // +0x9c
    CuiMediator *m_attributeTable;                                     // +0xa0
    UIText *m_textCharacterName;                                       // +0xa4
    UIText *m_textShockWounds;                                         // +0xa8
    UIImage *m_imageFoodBar;                                           // +0xac
    UIImage *m_imageFoodBarBack;                                       // +0xb0
    UIImage *m_imageDrinkBar;                                          // +0xb4
    UIImage *m_imageDrinkBarBack;                                      // +0xb8
    UIText *m_textPvp;                                                 // +0xbc
    UIText *m_title;                                                   // +0xc0
    UIText *m_bornDate;                                                // +0xc4
    UIText *m_species;                                                 // +0xc8
    UIText *m_playedTime;                                              // +0xcc
    UIText *m_home;                                                    // +0xd0
    UIText *m_married;                                                 // +0xd4
    UIText *m_bio;                                                     // +0xd8
    UIText *m_bankLocation;                                            // +0xdc
    UIText *m_bindLocation;                                            // +0xe0
    UIText *m_lotsAvailable;                                           // +0xe4
    UIText *m_guild;                                                   // +0xe8
    UIText *m_guildAbbreviation;                                       // +0xec
    UIText *m_title2;                                                  // +0xf0
    UIText *m_badges;                                                  // +0xf4
    UIText *m_factionRebelText;                                        // +0xf8
    UIText *m_factionImperialText;                                     // +0xfc
    UIButton *m_buttonStatMigration;                                   // +0x100
    UIImage *m_forcePowerBar;                                          // +0x104
    UIText *m_forcePowerText;                                          // +0x108
    std::vector<uint32_t> m_badgeWords;                                // +0x110
    UIWidget *m_tableFactions;                                         // +0x11c
    std::map<std::string, int> m_factions;                             // +0x120
    MessageDispatch::Callback *m_callback;                             // +0x12c
};

#endif
