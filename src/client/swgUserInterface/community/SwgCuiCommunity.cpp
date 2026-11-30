// SwgCuiCommunity.cpp -- see SwgCuiCommunity.h.
#include "SwgCuiCommunity.h"

#include "CreatureObject.h"
#include "CuiManager.h"
#include "DataTable.h"
#include "Game.h"
#include "Iff.h"
#include "IffSource.h"
#include "SkillObject.h"
#include "SwgCuiCommunity_Character.h"
#include "SwgCuiCommunity_Friend.h"
#include "SwgCuiCommunity_History.h"
#include "SwgCuiCommunity_Ignore.h"
#include "SwgCuiCommunity_Personal.h"
#include "SwgCuiCommunity_Search.h"
#include "CuiSkillManager.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITabbedPane.h"

#include <algorithm>
#include <cstring>
#include <type_traits>

// the out-of-line definitions below name the class through this alias
using Community = SwgCuiCommunity;

char const *const Community::PagePath = "/Community.main";

namespace
{
    // the rows of `list` that are selected, in row order; the vector is reserved for every row first
    std::vector<UIData *> selectedRows(UIList &list)
    {
        std::vector<UIData *> picked;
        picked.reserve(static_cast<size_t>(list.GetRowCount()));
        for (int row = 0; row < list.GetRowCount(); ++row)
        {
            if (list.IsRowSelected(row))
                picked.push_back(list.GetDataAtRow(row));
        }
        return picked;
    }

    // a list row: its LOCALTEXT property and its name
    UIData *makeRow(Unicode::String const &label, std::string const &name)
    {
        UIData *const row = new UIData;
        row->SetProperty(UIList::DataProperties::LOCALTEXT, label);
        row->SetName(name);
        return row;
    }

    bool rowLabel(UIData &row, Unicode::String &label)
    {
        return row.GetProperty(UIList::DataProperties::LOCALTEXT, label);   // vtable +0x34
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

// CuiMediator named "SwgCuiCommunity": the six tab mediators in tab order, the done button, the tab pane, then the
// matchmaking type rows
Community::SwgCuiCommunity(UIPage &windowPage)
    : CuiMediator("SwgCuiCommunity", windowPage),
      UIEventCallback(),
      m_doneButton(nullptr),
      m_personalMediator(nullptr),
      m_historyMediator(nullptr),
      m_characterMediator(nullptr),
      m_searchMediator(nullptr),
      m_friendMediator(nullptr),
      m_ignoreMediator(nullptr),
      m_tabs(nullptr),
      m_matchMakingTypeIndexes(nullptr)
{
    std::fill(m_mediators, m_mediators + M_count, nullptr);

    // the sub page (type 0x19), a new mediator on it, its first reference and its tab slot
    auto adopt = [this](char const *pageName, auto *&slot, Mediator tab)
    {
        UIPage *subPage = nullptr;
        getCodeDataObject(TUIPage, subPage, pageName, false);
        using Child = std::remove_pointer_t<std::remove_reference_t<decltype(slot)>>;
        slot = new Child(*subPage, *this);
        slot->fetch();
        m_mediators[tab] = slot;
    };
    adopt("pagePersonal", m_personalMediator, M_personal);      // 0xe0 bytes
    adopt("pageHistory", m_historyMediator, M_history);         // 0x94 bytes
    adopt("pageCharacter", m_characterMediator, M_character);   // 0xec bytes
    adopt("pageSearch", m_searchMediator, M_search);            // 0xf4 bytes
    adopt("pageFriend", m_friendMediator, M_friend);
    adopt("pageIgnore", m_ignoreMediator, M_ignore);            // 0xa4 bytes

    // the done button and the tab pane (type 0x22), each registered for callbacks
    auto bind = [this](UITypeID type, auto *&control, char const *name)
    {
        getCodeDataObject(type, control, name, false);
        registerMediatorObject(*control, true);
    };
    bind(TUIButton, m_doneButton, "buttonDone");
    bind(TUITabbedPane, m_tabs, "tabs");
    // 1 first so that selecting tab 0 is a change
    for (int tab : { -1, 0 })
        m_tabs->SetActiveTab(tab);

    for (MediatorStates state : { MS_closeable, MS_closeDeactivates })
        setState(state);

    // type name (column 1) -> row; Iff(path, false) makes a missing table fatal
    DataTable table;
    Iff source;
    IffSource::open("datatables/matchmaking/matchmaking.iff", source, false);
    table.load(source);
    m_matchMakingTypeIndexes = new StringToIntMap;
    int const rows = table.getNumRows();
    for (int row = 0; row < rows; ++row)
        m_matchMakingTypeIndexes->insert(StringToIntMap::value_type(table.getStringValue(1, row), row));
}

// the mediators are released in tab order
Community::~SwgCuiCommunity()
{
    auto drop = [](auto *&mediator)
    {
        mediator->release();
        mediator = nullptr;
    };
    drop(m_personalMediator);
    drop(m_historyMediator);
    drop(m_characterMediator);
    drop(m_searchMediator);
    drop(m_friendMediator);
    drop(m_ignoreMediator);

    m_doneButton = nullptr;
    m_tabs = nullptr;
    StringToIntMap *const typeRows = m_matchMakingTypeIndexes;
    m_matchMakingTypeIndexes = nullptr;
    delete typeRows;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

// the current tab is (re)activated through the tab callback (slot 22)
void Community::performActivate()
{
    OnTabbedPaneChanged(m_tabs);
    CuiManager::requestPointer(true);
}

void Community::performDeactivate()
{
    CuiManager::requestPointer(false);
    // the tab slots hold the six mediators in the order the original deactivates them (personal .. ignore)
    for (CuiMediator *const child : m_mediators)
        child->deactivate();
}

void Community::OnButtonPressed(UIWidget *widget)
{
    if (widget == m_doneButton)
        deactivate();
}

// a copy of "/Community.main" (type 0x19) is added to the parent, moved to the top, linked and centered
Community *Community::createInto(UIPage *host)
{
    UIBaseObject *const prototype = host->GetObjectFromPath(PagePath, TUIPage);
    UIBaseObject *const instance = prototype->DuplicateObject();   // vtable +0x6c
    host->AddChild(instance);                                      // vtable +0x40
    host->MoveChild(instance, UIBaseObject::Top);                  // vtable +100, direction 2
    instance->Link();                                              // vtable +0x68

    UIPage &windowPage = *static_cast<UIPage *>(instance);
    windowPage.Center();
    return new Community(windowPage);
}

int Community::getMatchMakingTypeIndex(std::string const &typeName) const
{
    return findTypeIndex(m_matchMakingTypeIndexes, typeName);
}

// the body: the row of the type, 0 when the map or the type is missing
int Community::findTypeIndex(StringToIntMap const *rows, std::string const &typeName)
{
    if (rows == nullptr)
        return 0;
    StringToIntMap::const_iterator const hit = rows->find(typeName);
    return (hit == rows->end()) ? 0 : hit->second;
}

size_t Community::getMatchMakingTypeCount() const
{
    return (m_matchMakingTypeIndexes != nullptr) ? m_matchMakingTypeIndexes->size() : 0;
}

// a valid tab activates its mediator after every other one is deactivated
void Community::OnTabbedPaneChanged(UIWidget *widget)
{
    if (widget != m_tabs)
        return;
    long const active = m_tabs->GetActiveTab();
    if (active < 0 || active >= static_cast<long>(M_count))
        return;

    for (int tab = 0; tab < static_cast<int>(M_count); ++tab)
    {
        if (tab != m_tabs->GetActiveTab())
            m_mediators[tab]->deactivate();
    }
    CuiMediator *const shown = m_mediators[m_tabs->GetActiveTab()];
    shown->activate();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

// the names of the selected rows replace `names`, and those rows leave the data source (vtable +0x44)
void Community::removeSelectedItemsFromList(UIList &target, StringVector &names) const
{
    UIDataSource *const source = target.GetDataSource();   // list +0x120
    if (source == nullptr)
        return;
    std::vector<UIData *> const picked = selectedRows(target);

    names.clear();
    names.reserve(picked.size());
    for (UIData *const row : picked)
    {
        if (row == nullptr)
            continue;
        names.push_back(row->GetName());   // data +8
        source->RemoveChild(row);
    }
}

// as with the LOCALTEXT labels; a row without a label stays in the list
void Community::removeSelectedItemsFromList(UIList &target, UnicodeStringVector &labels) const
{
    UIDataSource *const source = target.GetDataSource();
    if (source == nullptr)
        return;
    std::vector<UIData *> const picked = selectedRows(target);

    labels.clear();
    labels.reserve(picked.size());
    for (UIData *const row : picked)
    {
        Unicode::String label;
        if (row == nullptr || !rowLabel(*row, label))
            continue;
        labels.push_back(label);
        source->RemoveChild(row);
    }
}

// the list is rebuilt sorted by label (a std::map, so an existing label keeps its first name) with the new item in it; the last row named like
// the new item is selected and scrolled to
void Community::addItemToSortedList(UIList &target, Unicode::String const &label, std::string const &name) const
{
    using SortedRows = std::map<Unicode::String, std::string>;
    SortedRows sorted;
    for (int row = 0; row < target.GetRowCount(); ++row)
    {
        UIData *const item = target.GetDataAtRow(row);
        Unicode::String existing;
        if (item != nullptr && rowLabel(*item, existing))
            sorted.insert(SortedRows::value_type(existing, item->GetName()));
    }
    sorted.insert(SortedRows::value_type(label, name));

    UIDataSource *const source = target.GetDataSource();
    if (source == nullptr)
        return;

    // detached while it is refilled
    target.Clear();
    source->Attach(nullptr);        // vtable +0x10
    target.SetDataSource(nullptr);

    long position = 0;
    long chosen = -1;
    for (auto const &entry : sorted)
    {
        if (entry.second == name)
            chosen = position;
        source->AddChild(makeRow(entry.first, entry.second));   // vtable +0x40
        ++position;
    }

    target.SetDataSource(source);
    source->Detach(nullptr);      // vtable +0x14

    if (chosen < 0)
        return;
    target.SelectRow(chosen);
    target.ScrollToRow(static_cast<int>(chosen));
}

// dynamic_cast<CreatureObject *>(Game::getPlayer)
CreatureObject *Community::getLocalCreatureObject() const
{
    Object *const player = Game::getPlayer();
    return dynamic_cast<CreatureObject *>(player);
}

void Community::addItem(UIDataSource &items, Unicode::String const &label, std::string const &name) const
{
    items.AddChild(makeRow(label, name));
}

// walks the skill tree depth first; every non-jedi skill box (strstr with "jedi") that is a title adds its localized
// skill name (this build localizes the name, not a title text) -> skill name, and its next boxes are visited
void Community::getProfessionTitles(SkillObject::SkillVector const &boxes, UnicodeStringToStringIdMap &titles) const
{
    for (SkillObject const *const skill : boxes)
    {
        if (skill == nullptr || std::strstr(skill->getSkillName().c_str(), "jedi") != nullptr)
            continue;

        if (skill->isTitle())
        {
            Unicode::String title;
            CuiSkillManager::localizeSkillName(*skill, title);
            titles.insert(UnicodeStringToStringIdMap::value_type(title, skill->getSkillName()));
        }

        SkillObject::SkillVector const &next = skill->getNextSkillBoxes();
        if (!next.empty())
            getProfessionTitles(next, titles);
    }
}
