// SwgCuiCommunity_Search.h -- the "Search" page of the community window: species, faction, profession and title combo boxes, the "looking for group", "helper" and
// "role player" check boxes and a "search" button that sends a MatchMakingCharacterPreferenceId to the server (WhoManager::requestWhoMatch); the answer fills a list.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_SEARCH_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_SEARCH_H

#include "MatchMakingCharacterPreferenceId.h"
#include "MatchMakingCharacterResult.h"
#include "SwgCuiCommunity.h"

#include <vector>

class UIButton;
class UICheckbox;
class UIComboBox;
class UIList;
namespace MessageDispatch { class Callback; }

class SwgCuiCommunity::Search : public CuiMediator, public UIEventCallback
{
public:
    Search(UIPage &page, const SwgCuiCommunity &communityMediator);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    void onCharacterMatchRetrieved(const std::vector<MatchMakingCharacterResult> &results);

    // the species ids the combo box offers (0..7, 0x21 and 0x31: is called once for each)
    static const int s_speciesIds[10];

    // ---- private in the original; public for the tests ----------------------------------------------------------------------------------------------------
    UIComboBox *getSpeciesCombo() const { return m_speciesCombo; }
    UIComboBox *getFactionCombo() const { return m_factionCombo; }
    UIComboBox *getProfessionCombo() const { return m_professionCombo; }
    UIComboBox *getTitleCombo() const { return m_titleCombo; }
    UIButton *getSearchButton() const { return m_searchButton; }
    UICheckbox *getGroupCheck() const { return m_groupCheck; }
    UICheckbox *getNewbieCheck() const { return m_newbieCheck; }
    UICheckbox *getRolePlayerCheck() const { return m_rolePlayerCheck; }
    UIList *getResultList() const { return m_resultList; }
    const MatchMakingCharacterPreferenceId &getPreferenceId() const { return m_preferenceId; }
    int getSavedSpecies() const { return m_savedSpecies; }
    int getSavedFaction() const { return m_savedFaction; }
    int getSavedProfession() const { return m_savedProfession; }
    int getSavedTitle() const { return m_savedTitle; }

protected:
    virtual ~Search();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    Search(const Search &);
    Search &operator=(const Search &);

    const SwgCuiCommunity &m_communityMediator;                                                 // +0x88
    UIComboBox *m_speciesCombo;                                                                 // +0x8c "comboSpecies"
    UIComboBox *m_factionCombo;                                                                 // +0x90 "comboFaction"
    UIComboBox *m_professionCombo;                                                              // +0x94 "comboProfession"
    UIComboBox *m_titleCombo;                                                                   // +0x98 "comboTitle"
    UIButton *m_searchButton;                                                                   // +0x9c "buttonSearch"
    UICheckbox *m_groupCheck;                                                                   // +0xa0 "checkGroup"
    UICheckbox *m_newbieCheck;                                                                  // +0xa4 "checkNewbie"
    UICheckbox *m_rolePlayerCheck;                                                              // +0xa8 "checkRolePlayer"
    UIList *m_resultList;                                                                       // +0xac "listSearchResults"
    int m_savedSpecies;                                                                         // +0xb0
    int m_savedFaction;                                                                         // +0xb4
    int m_savedProfession;                                                                      // +0xb8
    int m_savedTitle;                                                                           // +0xbc
    MatchMakingCharacterPreferenceId m_preferenceId;                                            // +0xc0
    MessageDispatch::Callback *m_callBack;                                                      // +0xf0
};

#endif
