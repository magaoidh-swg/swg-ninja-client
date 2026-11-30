// SwgCuiCommunity_Character.h -- the "Character" page of the community window: the name, the species and the biography of the player, the match making flags (looking
// for group, searchable, newbie helper, role player, away from keyboard, display the faction rank), the skill title and the spoken language, and the list of the badges.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_CHARACTER_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_CHARACTER_H

#include "MatchMakingId.h"
#include "Receiver.h"
#include "SwgCuiCharacterMessages.h"
#include "SwgCuiCommunity.h"

class UICheckbox;
class UIComboBox;
class UIList;
class UIText;
namespace MessageDispatch { class Callback; class Emitter; class MessageBase; }

class SwgCuiCommunity::Character : public CuiMediator, public UIEventCallback
{
public:
    Character(UIPage &page, const SwgCuiCommunity &communityMediator);

    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    void onBiographyRetrieved(const SwgCuiCharacterMessages::BiographyPayload &biographyOwner);
    void onWhoStatusChanged(const MatchMakingId &matchMakingId);
    void onSpokenLanguageChanged(const int &language);
    void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);

    void populateLanguages();                                                                   // private in the original

    // ---- read access for the tests (private in the original) ----------------------------------------------------------------------------------------------
    UIText *getNameText() const { return m_nameText; }
    UIText *getBirthDateText() const { return m_birthDateText; }
    UIText *getBirthPlanetText() const { return m_birthPlanetText; }
    UIText *getSpeciesText() const { return m_speciesText; }
    UIText *getBioText() const { return m_bioText; }
    UICheckbox *getLookingForGroupCheckBox() const { return m_lookingForGroupCheckBox; }
    UICheckbox *getCharacterSearchableCheckBox() const { return m_characterSearchableCheckBox; }
    UICheckbox *getHelperCheckBox() const { return m_helperCheckBox; }
    UICheckbox *getRolePlayCheckBox() const { return m_rolePlayCheckBox; }
    UICheckbox *getAwayFromKeyBoardCheckBox() const { return m_awayFromKeyBoardCheckBox; }
    UICheckbox *getDisplayingFactionRankCheckBox() const { return m_displayingFactionRankCheckBox; }
    UIComboBox *getTitleComboBox() const { return m_titleComboBox; }
    UIComboBox *getLanguageComboBox() const { return m_languageComboBox; }
    UIList *getBadgesList() const { return m_badgesList; }
    const Unicode::String &getBiography() const { return m_biography; }
    MessageDispatch::Receiver &getReceiver() { return m_receiver; }

protected:
    virtual ~Character();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    Character(const Character &);
    Character &operator=(const Character &);

    MessageDispatch::MemberFunctionReceiver<Character> m_receiver;                              // +0x88
    const SwgCuiCommunity &m_communityMediator;                                                 // +0x94
    UIText *m_nameText;                                                                         // +0x98 "textName"
    UIText *m_birthDateText;                                                                    // +0x9c "textBirthDate"
    UIText *m_birthPlanetText;                                                                  // +0xa0 "textBirthPlanet"
    UIText *m_speciesText;                                                                      // +0xa4 "textSpecies"
    UIText *m_bioText;                                                                          // +0xa8 "textBio"
    UICheckbox *m_lookingForGroupCheckBox;                                                      // +0xac "checkGroup"
    UICheckbox *m_characterSearchableCheckBox;                                                  // +0xb0 "checkMakeSearchable"
    UICheckbox *m_helperCheckBox;                                                               // +0xb4 "checkNewbie"
    UICheckbox *m_rolePlayCheckBox;                                                             // +0xb8 "checkRolePlayer"
    UICheckbox *m_awayFromKeyBoardCheckBox;                                                     // +0xbc "checkAwayFromKeyboard"
    UICheckbox *m_displayingFactionRankCheckBox;                                                // +0xc0 "checkDisplayingFactionRank"
    UIComboBox *m_titleComboBox;                                                                // +0xc4 "comboTitle"
    UIComboBox *m_languageComboBox;                                                             // +0xc8 "comboLanguage"
    UIList *m_badgesList;                                                                       // +0xcc "listBadges"
    MessageDispatch::Callback *m_callBack;                                                      // +0xd0
    Unicode::String m_biography;                                                                // +0xd4
};

#endif
