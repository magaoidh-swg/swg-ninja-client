// SwgCuiCommunity_Personal.cpp -- see SwgCuiCommunity_Personal.h.
#include "SwgCuiCommunity_Personal.h"

#include "Crc.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsCommunity.h"
#include "DataTable.h"
#include "Iff.h"
#include "IffSource.h"
#include "MatchMakingManager.h"
#include "StringId.h"
#include "SwgCuiCommunityHost.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>

// the out-of-line definitions below name the class through this alias
using Page = SwgCuiCommunity::Personal;

namespace
{
    Page::CategoryEntries s_categories;   // every category name of the matchmaking table
    Page::TypeEntries s_types;            // the (type, category) pair of every row

    // the automatic search intervals of the time combo box, by item index (600 is 0x44160000)
    float const cs_searchIntervals[] = { 0.0f, 120.0f, 300.0f, 600.0f };
    long const cs_searchIntervalCount = 4;

    // profile categories that hold one selection only, in the order the original tests them (strstr)
    char const *const cs_exclusiveCategories[] = { "blood_type", "gender", "zodiac" };

    // the first exclusive category named inside `category`, or null
    char const *exclusiveCategoryIn(std::string const &category)
    {
        for (char const *const name : cs_exclusiveCategories)
        {
            if (std::strstr(category.c_str(), name) != nullptr)
                return name;
        }
        return nullptr;
    }

    // a row name of the "ui_cmnty" string table (the table name is the static std::string), localized
    Unicode::String communityText(std::string const &name)
    {
        return StringId("ui_cmnty", name).localize();
    }

    MatchMakingId::Bit asBit(int index)
    {
        return static_cast<MatchMakingId::Bit>(index);
    }

    void emptyAll(std::initializer_list<UIComboBox *> boxes)
    {
        for (UIComboBox *const box : boxes)
            box->Clear();   // vtable +0xf0
    }

    // a yes / no box for a reset button whose answer goes to `answer`
    void askToClear(UIList &target, StringId const &question, MessageDispatch::Callback &callbacks, Page &page, void (Page::*answer)(CuiMessageBox const &))
    {
        if (target.GetRowCount() <= 0)
            return;
        if (CuiMessageBox *const box = CuiMessageBox::createYesNoBox(question.localize()))
            callbacks.connect(box->getTransceiverClosed(), page, answer);
    }
}

Page::CategoryEntries const &Page::getCategoryEntries() { return s_categories; }
Page::TypeEntries const &Page::getTypeEntries() { return s_types; }

void Page::resetStaticsForTest()
{
    s_categories.clear();
    s_types.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

Page::Personal(UIPage &tabPage, SwgCuiCommunity const &owner)
    : CuiMediator("SwgCuiCommunity_Personal", tabPage),
      UIEventCallback(),
      m_preferenceButtonRemove(nullptr),
      m_preferenceButtonAdd(nullptr),
      m_preferenceButtonReset(nullptr),
      m_preferenceComboCategory(nullptr),
      m_preferenceComboType(nullptr),
      m_preferenceComboTime(nullptr),
      m_preferenceList(nullptr),
      m_profileButtonRemove(nullptr),
      m_profileButtonAdd(nullptr),
      m_profileButtonReset(nullptr),
      m_profileComboCategory(nullptr),
      m_profileComboType(nullptr),
      m_profileCheckSearchable(nullptr),
      m_profileTextSensitive(nullptr),
      m_profileSliderbarSensitive(nullptr),
      m_profileList(nullptr),
      m_matchMakingPersonalId(),
      m_communityMediator(owner),
      m_callBack(new MessageDispatch::Callback)
{
    // each control is registered for callbacks as soon as it is found
    auto bind = [this](UITypeID type, auto *&control, char const *name)
    {
        getCodeDataObject(type, control, name, false);
        registerMediatorObject(*control, true);
    };

    // the preference side
    bind(TUIButton, m_preferenceButtonRemove, "prefButtonRemove");          // type 0xe
    bind(TUIButton, m_preferenceButtonAdd, "prefButtonAdd");
    bind(TUIButton, m_preferenceButtonReset, "buttonPrefReset");
    bind(TUIComboBox, m_preferenceComboCategory, "prefComboCategory");      // type 0x10
    bind(TUIComboBox, m_preferenceComboType, "prefComboType");
    bind(TUIComboBox, m_preferenceComboTime, "prefCombotime");
    bind(TUIList, m_preferenceList, "prefListAll");                         // type 0x17

    // the profile side; the type combo box is looked up and registered twice, as the original does
    bind(TUIButton, m_profileButtonRemove, "profileButtonRemove");
    bind(TUIButton, m_profileButtonAdd, "profileButtonAdd");
    bind(TUIButton, m_profileButtonReset, "buttonProfileReset");
    bind(TUIComboBox, m_profileComboCategory, "profileComboCategory");
    bind(TUIComboBox, m_profileComboType, "profileComboType");
    bind(TUIComboBox, m_profileComboType, "profileComboType");
    bind(TUICheckbox, m_profileCheckSearchable, "profileCheck");           // type 0xf
    bind(TUIText, m_profileTextSensitive, "sensitivePercent");             // type 0x23
    bind(TUISliderbar, m_profileSliderbarSensitive, "sensitiveSlider");    // type 0x1e
    UISliderbar &slider = *m_profileSliderbarSensitive;
    slider.SetLowerLimit(80, true);
    slider.SetUpperLimit(100, true);
    bind(TUIList, m_profileList, "profileListAll");

    // the matchmaking table (optional); every page appends its rows to the statics again, as the original does
    Iff source;
    if (IffSource::open("datatables/matchmaking/matchmaking.iff", source, true))
    {
        DataTable table;
        table.load(source);
        int const rows = table.getNumRows();
        for (int row = 0; row < rows; ++row)
        {
            std::string const &categoryName = table.getStringValue("category", row);
            std::string const &typeName = table.getStringValue("type", row);
            s_categories.insert(categoryName);
            s_types.push_back(Page::TypeEntries::value_type(typeName, categoryName));
        }
    }

    // the player's own profile id seeds the page; "searchable" means not anonymous
    MatchMakingId playerProfile;
    if (!SwgCuiCommunityHost::get().getPlayerPersonalMatchMakingId(playerProfile))
        return;
    m_matchMakingPersonalId = playerProfile;
    bool const anonymous = m_matchMakingPersonalId.isBitSet(MatchMakingId::B_anonymous);
    m_profileCheckSearchable->SetChecked(!anonymous, true);
}

Page::~Personal()
{
    MessageDispatch::Callback *const callbacks = m_callBack;
    m_callBack = nullptr;
    delete callbacks;

    m_preferenceButtonRemove = m_preferenceButtonAdd = m_preferenceButtonReset = nullptr;
    m_preferenceComboCategory = m_preferenceComboType = m_preferenceComboTime = nullptr;
    m_preferenceList = nullptr;
    m_profileButtonRemove = m_profileButtonAdd = m_profileButtonReset = nullptr;
    m_profileComboCategory = m_profileComboType = nullptr;
    m_profileCheckSearchable = nullptr;
    m_profileTextSensitive = nullptr;
    m_profileSliderbarSensitive = nullptr;
    m_profileList = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

void Page::performActivate()
{
    UIComboBox &wantedCategories = *m_preferenceComboCategory;
    UIComboBox &ownCategories = *m_profileComboCategory;

    // both category boxes list every category; the profile box marks the exclusive ones with " <one selection only>"
    emptyAll({ &wantedCategories, &ownCategories });
    UIDataSource *const wantedItems = wantedCategories.GetDataSource();
    UIDataSource *const ownItems = ownCategories.GetDataSource();
    if (wantedItems != nullptr && ownItems != nullptr)
    {
        for (std::string const &categoryName : s_categories)
        {
            Unicode::String ownLabel = communityText(categoryName);
            if (exclusiveCategoryIn(categoryName) != nullptr)
            {
                ownLabel.push_back(static_cast<Unicode::unicode_char_t>(' '));
                ownLabel += CuiStringIdsCommunity::one_selection_only().localize();
            }
            m_communityMediator.addItem(*wantedItems, communityText(categoryName), categoryName);
            m_communityMediator.addItem(*ownItems, ownLabel, categoryName);
        }
    }
    for (UIComboBox *const box : { &wantedCategories, &ownCategories })
        box->SetSelectedIndex(0, true);
    for (UIComboBox *const box : { &wantedCategories, &ownCategories })
        rebuildTypeComboBox(*box);
    for (UIList *const shown : { m_preferenceList, m_profileList })
        rebuildList(*shown);

    // the sensitivity as a rounded percentage (the fraction * 100.0f + 0.5f, truncated),
    // then SetValue(value, false); the label follows (slot 18).  The fraction is in 0 .. 1, so float arithmetic rounds as the 24 bit x87 does.
    UISliderbar &slider = *m_profileSliderbarSensitive;
    slider.SetValue(static_cast<long>(MatchMakingManager::getSensitivity() * 100.0f + 0.5f), false);
    OnSliderbarChanged(&slider);

    // the search interval items: the localized StringId text, named by the StringId's own text member (StringId + 0xc)
    UIComboBox &intervals = *m_preferenceComboTime;
    intervals.Clear();
    for (StringId const *const label : { &CuiStringIdsCommunity::search_time_never(), &CuiStringIdsCommunity::search_time_2_minutes(),
                                         &CuiStringIdsCommunity::search_time_5_minutes(), &CuiStringIdsCommunity::search_time_10_minutes() })
        intervals.AddItem(label->localize(), label->getText());

    // the item of the current interval; anything else selects "never"
    long current = 0;
    for (long item = 1; item < cs_searchIntervalCount && current == 0; ++item)
    {
        if (MatchMakingManager::getUpdateTime() == cs_searchIntervals[item])
            current = item;
    }
    intervals.SetSelectedIndex(current, true);
}

// the combo boxes are emptied and the profile id goes to the server when it changed
void Page::performDeactivate()
{
    emptyAll({ m_preferenceComboCategory, m_preferenceComboType, m_preferenceComboTime, m_profileComboCategory, m_profileComboType });
    synchronizeMatchMakingPersonalId();
}

void Page::OnGenericSelectionChanged(UIWidget *widget)
{
    if (widget == m_preferenceComboCategory || widget == m_profileComboCategory)
    {
        UIComboBox &changed = (widget == m_preferenceComboCategory) ? *m_preferenceComboCategory : *m_profileComboCategory;
        rebuildTypeComboBox(changed);
        return;
    }
    if (widget != m_preferenceComboTime)
        return;

    // an index outside the four items keeps the current interval
    float interval = MatchMakingManager::getUpdateTime();
    long const item = m_preferenceComboTime->GetSelectedIndex();   // combo +0x15c
    if (item >= 0 && item < cs_searchIntervalCount)
        interval = cs_searchIntervals[item];
    MatchMakingManager::setUpdateTime(interval);
}

// each side has remove / add / reset; reset asks first
void Page::OnButtonPressed(UIWidget *widget)
{
    UIList &wanted = *m_preferenceList;
    UIList &own = *m_profileList;

    if (widget == m_preferenceButtonRemove)
        removeSelectedItemsFromList(wanted);
    else if (widget == m_preferenceButtonAdd)
        addItemToListFromCategoryAndType(wanted, *m_preferenceComboCategory, *m_preferenceComboType);
    else if (widget == m_preferenceButtonReset)
        askToClear(wanted, CuiStringIdsCommunity::clear_preference_confirmation(), *m_callBack, *this, &Page::onClearPreferenceList);
    else if (widget == m_profileButtonRemove)
        removeSelectedItemsFromList(own);
    else if (widget == m_profileButtonAdd)
        addItemToListFromCategoryAndType(own, *m_profileComboCategory, *m_profileComboType);
    else if (widget == m_profileButtonReset)
        askToClear(own, CuiStringIdsCommunity::clear_profile_confirmation(), *m_callBack, *this, &Page::onClearProfileList);
}

// the label shows the slider value ("%3d"); the sensitivity is value / upper limit (the plain upper limit when it is not
// positive).  The ints load exactly and the quotient rounds to a float either way.
void Page::OnSliderbarChanged(UIWidget *widget)
{
    if (widget != m_profileSliderbarSensitive)
        return;
    UISliderbar &slider = *m_profileSliderbarSensitive;

    char digits[256];
    std::sprintf(digits, "%3d", static_cast<int>(slider.GetValue()));   // slider +0x164
    m_profileTextSensitive->SetText(Unicode::narrowToWide(digits));

    float fraction = static_cast<float>(slider.GetUpperLimit());        // slider +0x15c
    if (fraction > 0.0f)
        fraction = static_cast<float>(slider.GetValue()) / fraction;
    MatchMakingManager::setSensitivity(fraction);
}

// searchable clears the anonymous bit (bit 0x7f), not searchable sets it
void Page::OnCheckboxSet(UIWidget *widget)
{
    if (widget != m_profileCheckSearchable)
        return;
    m_matchMakingPersonalId.resetBit(MatchMakingId::B_anonymous);
}

void Page::OnCheckboxUnset(UIWidget *widget)
{
    if (widget != m_profileCheckSearchable)
        return;
    m_matchMakingPersonalId.setBit(MatchMakingId::B_anonymous);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

// the type box offers the types of the selected category that the list's id does not have yet, sorted by their localized
// text, or the "no more selections" item; the first item is selected
void Page::populateTypeComboBoxFromCategoryComboBox(UIComboBox &types, UIComboBox &categories, UIList &target) const
{
    std::string categoryName;
    categories.GetSelectedIndexName(categoryName);
    if (categoryName.empty())
        return;

    types.Clear();

    std::map<Unicode::String, std::string> offered;
    MatchMakingId const &present = getMatchMakingId(target);
    for (auto const &entry : s_types)
    {
        if (entry.second != categoryName)
            continue;
        if (!present.isBitSet(asBit(m_communityMediator.getMatchMakingTypeIndex(entry.first))))
            offered.insert(std::make_pair(communityText(entry.first), entry.first));
    }

    if (offered.empty())
        types.AddItem(CuiStringIdsCommunity::no_more_selections().localize(), std::string());
    for (auto const &item : offered)
        types.AddItem(item.first, item.second);
    types.SetSelectedIndex(0, true);
}

// adds the selected type's bit to the list's id (for an exclusive profile category its other types go first), then refreshes the type box and
// the list and highlights the new row
void Page::addItemToListFromCategoryAndType(UIList &target, UIComboBox &categories, UIComboBox &types)
{
    std::string typeName;
    types.GetSelectedIndexName(typeName);
    if (typeName.empty())
        return;

    MatchMakingId::Bit const bit = asBit(m_communityMediator.getMatchMakingTypeIndex(typeName));
    if (getMatchMakingId(target).isBitSet(bit))
        return;

    MatchMakingId updated(getMatchMakingId(target));
    if (&categories == m_profileComboCategory)
    {
        std::string categoryName;
        categories.GetSelectedIndexName(categoryName);
        if (char const *const exclusive = exclusiveCategoryIn(categoryName))
            removeCategory(updated, exclusive);
    }
    updated.setBit(bit);
    setMatchMakingId(target, updated);

    rebuildTypeComboBox(categories);
    rebuildList(target);
    highlightItem(target, typeName);
}

void Page::removeAllItemsFromList(UIList &target)
{
    target.Clear();
    setMatchMakingId(target, MatchMakingId());
    rebuildList(target);
    UIComboBox *const categories = (&target == m_preferenceList) ? m_preferenceComboCategory : (&target == m_profileList) ? m_profileComboCategory : nullptr;
    if (categories != nullptr)
        rebuildTypeComboBox(*categories);
}

// removes the selected rows and names their types; each type's bit is cleared in the list's id
void Page::removeSelectedItemsFromList(UIList &target)
{
    SwgCuiCommunity::StringVector removed;
    m_communityMediator.removeSelectedItemsFromList(target, removed);
    for (std::string const &typeName : removed)
    {
        MatchMakingId updated(getMatchMakingId(target));
        updated.resetBit(asBit(m_communityMediator.getMatchMakingTypeIndex(typeName)));
        setMatchMakingId(target, updated);
    }

    UIComboBox *const categories = (&target == m_preferenceList) ? m_preferenceComboCategory : (&target == m_profileList) ? m_profileComboCategory : nullptr;
    if (categories != nullptr)
        rebuildTypeComboBox(*categories);
}

// the profile list edits the page's own id, every other list the manager's preference id
MatchMakingId const &Page::getMatchMakingId(UIList const &target) const
{
    bool const ownProfile = &target == m_profileList;
    return ownProfile ? m_matchMakingPersonalId : MatchMakingManager::getPreferenceId();
}

// for the profile, MatchMakingManager::setPreferenceId for the preference list, nothing for any other list
void Page::setMatchMakingId(UIList const &target, MatchMakingId const &id)
{
    if (&target == m_profileList)
    {
        m_matchMakingPersonalId = id;
        return;
    }
    if (&target == m_preferenceList)
        MatchMakingManager::setPreferenceId(id);
}

// a profile id that differs from the PlayerObject's is sent as "setMatchMakingPersonalId <ints>"
void Page::synchronizeMatchMakingPersonalId() const
{
    SwgCuiCommunityHost &host = SwgCuiCommunityHost::get();
    MatchMakingId current;
    if (!host.getPlayerPersonalMatchMakingId(current) || !(m_matchMakingPersonalId != current))
        return;

    std::string packed;
    m_matchMakingPersonalId.packIntString(packed);
    host.enqueueCommand(std::string("setMatchMakingPersonalId"), Unicode::narrowToWide(packed));
}

// clears the bit of every type of the category
void Page::removeCategory(MatchMakingId &id, std::string const &categoryName)
{
    for (auto const &entry : s_types)
    {
        if (entry.second == categoryName)
            id.resetBit(asBit(m_communityMediator.getMatchMakingTypeIndex(entry.first)));
    }
}

// one sorted row "<category> -> <type>" per type whose bit the list's id has, named by the type
void Page::rebuildList(UIList &target)
{
    MatchMakingId const &id = getMatchMakingId(target);
    target.Clear();
    for (auto const &entry : s_types)
    {
        if (!id.isBitSet(asBit(m_communityMediator.getMatchMakingTypeIndex(entry.first))))
            continue;
        Unicode::String row = communityText(entry.second);
        row += Unicode::narrowToWide(" -> ");
        row += communityText(entry.first);
        m_communityMediator.addItemToSortedList(target, row, entry.first);
    }
}

// the type box and the list that belong to a category box
void Page::rebuildTypeComboBox(UIComboBox &categories)
{
    if (&categories == m_preferenceComboCategory)
        populateTypeComboBoxFromCategoryComboBox(*m_preferenceComboType, categories, *m_preferenceList);
    else if (&categories == m_profileComboCategory)
        populateTypeComboBoxFromCategoryComboBox(*m_profileComboType, categories, *m_profileList);
}

// the first row whose text is the type name is selected and scrolled to
void Page::highlightItem(UIList &target, std::string const &typeName)
{
    int const rows = target.GetRowCount();
    for (int row = 0; row < rows; ++row)
    {
        std::string text;
        target.GetText(row, text);
        if (text != typeName)
            continue;
        target.SelectRow(row);
        target.ScrollToRow(row);
        return;
    }
}

// "yes" empties the list
void Page::onClearPreferenceList(CuiMessageBox const &box)
{
    if (box.completedAffirmative())
        removeAllItemsFromList(*m_preferenceList);
}

void Page::onClearProfileList(CuiMessageBox const &box)
{
    if (box.completedAffirmative())
        removeAllItemsFromList(*m_profileList);
}
