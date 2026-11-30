// SwgCuiCommunity_Personal.h -- the "Personal" page of the community window: the match making preference (what the player looks for) and profile (what the player is)
// lists with their category / type combo boxes, the searchable check box and the sensitivity slider, and the interval of the automatic search.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_PERSONAL_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_PERSONAL_H

#include "MatchMakingId.h"
#include "SwgCuiCommunity.h"

#include <set>
#include <utility>
#include <vector>

class CuiMessageBox;
class UIButton;
class UICheckbox;
class UIComboBox;
class UIList;
class UISliderbar;
class UIText;
namespace MessageDispatch { class Callback; }

class SwgCuiCommunity::Personal : public CuiMediator, public UIEventCallback
{
public:
    typedef std::set<std::string> CategoryEntries;
    typedef std::vector<std::pair<std::string, std::string> > TypeEntries;     // (type, category)

    Personal(UIPage &page, const SwgCuiCommunity &communityPage);

    virtual void OnGenericSelectionChanged(UIWidget *context);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnSliderbarChanged(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);

    void onClearPreferenceList(const CuiMessageBox &messageBox);
    void onClearProfileList(const CuiMessageBox &messageBox);

    // ---- private in the original; public for the tests ---------------------------------------------------------------------------------------------------
    void populateTypeComboBoxFromCategoryComboBox(UIComboBox &typeComboBox, UIComboBox &categoryComboBox, UIList &list) const;
    void addItemToListFromCategoryAndType(UIList &list, UIComboBox &categoryComboBox, UIComboBox &typeComboBox);
    void removeAllItemsFromList(UIList &list);
    void removeSelectedItemsFromList(UIList &list);
    void setMatchMakingId(const UIList &list, const MatchMakingId &matchMakingId);
    void synchronizeMatchMakingPersonalId() const;
    void removeCategory(MatchMakingId &matchMakingId, const std::string &categoryName);
    void rebuildTypeComboBox(UIComboBox &categoryComboBox);
    void rebuildList(UIList &list);
    void highlightItem(UIList &list, const std::string &typeName);
    const MatchMakingId &getMatchMakingId(const UIList &list) const;

    UIButton *getPreferenceButtonRemove() const { return m_preferenceButtonRemove; }
    UIButton *getPreferenceButtonAdd() const { return m_preferenceButtonAdd; }
    UIButton *getPreferenceButtonReset() const { return m_preferenceButtonReset; }
    UIComboBox *getPreferenceComboCategory() const { return m_preferenceComboCategory; }
    UIComboBox *getPreferenceComboType() const { return m_preferenceComboType; }
    UIComboBox *getPreferenceComboTime() const { return m_preferenceComboTime; }
    UIList *getPreferenceList() const { return m_preferenceList; }
    UIButton *getProfileButtonRemove() const { return m_profileButtonRemove; }
    UIButton *getProfileButtonAdd() const { return m_profileButtonAdd; }
    UIButton *getProfileButtonReset() const { return m_profileButtonReset; }
    UIComboBox *getProfileComboCategory() const { return m_profileComboCategory; }
    UIComboBox *getProfileComboType() const { return m_profileComboType; }
    UICheckbox *getProfileCheckSearchable() const { return m_profileCheckSearchable; }
    UIText *getProfileTextSensitive() const { return m_profileTextSensitive; }
    UISliderbar *getProfileSliderbarSensitive() const { return m_profileSliderbarSensitive; }
    UIList *getProfileList() const { return m_profileList; }
    const MatchMakingId &getPersonalId() const { return m_matchMakingPersonalId; }

    static const CategoryEntries &getCategoryEntries();
    static const TypeEntries &getTypeEntries();
    static void resetStaticsForTest();                                         // the process state of the image at startup

protected:
    virtual ~Personal();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    Personal(const Personal &);
    Personal &operator=(const Personal &);

    UIButton *m_preferenceButtonRemove;                                        // +0x88 "prefButtonRemove"
    UIButton *m_preferenceButtonAdd;                                           // +0x8c "prefButtonAdd"
    UIButton *m_preferenceButtonReset;                                         // +0x90 "buttonPrefReset"
    UIComboBox *m_preferenceComboCategory;                                     // +0x94 "prefComboCategory"
    UIComboBox *m_preferenceComboType;                                         // +0x98 "prefComboType"
    UIComboBox *m_preferenceComboTime;                                         // +0x9c "prefCombotime"
    UIList *m_preferenceList;                                                  // +0xa0 "prefListAll"
    UIButton *m_profileButtonRemove;                                           // +0xa4 "profileButtonRemove"
    UIButton *m_profileButtonAdd;                                              // +0xa8 "profileButtonAdd"
    UIButton *m_profileButtonReset;                                            // +0xac "buttonProfileReset"
    UIComboBox *m_profileComboCategory;                                        // +0xb0 "profileComboCategory"
    UIComboBox *m_profileComboType;                                            // +0xb4 "profileComboType"
    UICheckbox *m_profileCheckSearchable;                                      // +0xb8 "profileCheck"
    UIText *m_profileTextSensitive;                                            // +0xbc "sensitivePercent"
    UISliderbar *m_profileSliderbarSensitive;                                  // +0xc0 "sensitiveSlider"
    UIList *m_profileList;                                                     // +0xc4 "profileListAll"
    MatchMakingId m_matchMakingPersonalId;                                     // +0xc8
    const SwgCuiCommunity &m_communityMediator;                                // +0xd8
    MessageDispatch::Callback *m_callBack;                                     // +0xdc
};

#endif
