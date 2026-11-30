// SwgCuiQuestJournal.cpp -- see SwgCuiQuestJournal.h.
#include "SwgCuiQuestJournal.h"

#include "Callback.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "CuiManager.h"
#include "DatapadExternals.h"
#include "PlayerObject.h"
#include "QuestJournalManager.h"
#include "StringId.h"
#include "SwgCuiDatapadHost.h"
#include "SwgCuiDatapadMessages.h"
#include "SwgCuiDatapadStringIds.h"
#include "SwgCuiDatapadUtil.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIDataSourceContainer.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"

#include <cstdio>
#include <cstdlib>

const char *const SwgCuiQuestJournal::MediatorName = "WS_QuestJournal";
const char *const SwgCuiQuestJournal::PagePath = "/pda.Quest";

namespace
{
    // the properties of the nodes of the trees (static initialisers)
    const UILowerString cs_propQuestName("QuestNameProperty");
    const UILowerString cs_propQuestCrc("QuestCrcProperty");
    const UILowerString cs_propTaskId("TaskIdProperty");
    const UILowerString cs_propText("Text");
    const UILowerString cs_propSelectable("Selectable");
    const UILowerString cs_propColorIndex("ColorIndex");
    const UILowerString cs_propIcon("Icon");
    const UILowerString cs_propExpanded("Expanded");
    const UILowerString cs_propShowIcon("ShowIcon");
    const char *const cs_iconGranted = "/styles.icon.misc.granted";
    const char *const cs_keyCompleted = "completed";
    const char *const cs_taskSeparator = ":";

    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    UIString appendSeparated(UIString a, const char *separator, const UIString &b)
    {
        a += SwgCuiDatapadUtil::widen(separator);
        a += b;
        return a;
    }
}

SwgCuiQuestJournal::SwgCuiQuestJournal(UIPage &page)
: CuiMediator("SwgCuiQuestJournal", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_checkShowMission(nullptr),
  m_descQuest(nullptr),
  m_counterSample(nullptr),
  m_timerSample(nullptr),
  m_listCategories(nullptr),
  m_treeQuests(nullptr),
  m_buttonOk(nullptr),
  m_firstActivation(true),
  m_descriptionComp(nullptr),
  m_elapsed(0.0f)
{
    getCodeDataObject(TUICheckbox, m_checkShowMission, "checkShowMission", false);
    getCodeDataObject(TUIText, m_descQuest, "descQuest", false);
    getCodeDataObject(TUIText, m_counterSample, "counterSample", false);
    getCodeDataObject(TUIText, m_timerSample, "counterSample", false);
    getCodeDataObject(TUITreeView, m_listCategories, "listCategories", false);                           // type 0x25
    getCodeDataObject(TUITreeView, m_treeQuests, "treeQuests", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOK", false);
    getCodeDataObject(TUIComposite, m_descriptionComp, "descriptionComp", false);                        // type 0x11
    registerMediatorObject(*m_checkShowMission, true);
    registerMediatorObject(*m_listCategories, true);
    registerMediatorObject(*m_treeQuests, true);
    registerMediatorObject(*m_buttonOk, true);
    m_descQuest->SetPreLocalized(true);
    m_counterSample->SetPreLocalized(true);
    clearText(*m_counterSample);
    m_timerSample->SetPreLocalized(true);
    clearText(*m_timerSample);
    setState(MS_closeable);                                                                              // states |= 4
    setState(MS_closeDeactivates);                                                                       // states |= 0x4000
    SwgCuiDatapadHost::get().treeClear(*m_treeQuests);
    setIsUpdating(true);
    m_callback->connect(*this, &SwgCuiQuestJournal::onCountersChanged, static_cast<QuestJournalManager::Messages::CountersChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiQuestJournal::onTimersChanged, static_cast<QuestJournalManager::Messages::TimersChanged *>(nullptr));
}

SwgCuiQuestJournal::~SwgCuiQuestJournal()
{
    m_callback->disconnect(*this, &SwgCuiQuestJournal::onCountersChanged, static_cast<QuestJournalManager::Messages::CountersChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiQuestJournal::onTimersChanged, static_cast<QuestJournalManager::Messages::TimersChanged *>(nullptr));
    delete m_callback;
    m_callback = nullptr;
    QuestJournalManager::clearTimerData();
    setIsUpdating(false);
    clearRows();
    m_checkShowMission = nullptr;
    m_descQuest = nullptr;
    m_counterSample = nullptr;
    m_timerSample = nullptr;
    m_listCategories = nullptr;
    m_treeQuests = nullptr;
    m_buttonOk = nullptr;
    m_descriptionComp = nullptr;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ activation
void SwgCuiQuestJournal::performActivate()
{
    if (m_descQuest)
        clearText(*m_descQuest);
    if (m_counterSample)
        clearText(*m_counterSample);
    if (m_timerSample)
        clearText(*m_timerSample);
    m_callback->connect(*this, &SwgCuiQuestJournal::onActiveQuestsChanged, static_cast<SwgCuiDatapadMessages::ActiveQuestsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiQuestJournal::onCompletedQuestsChanged, static_cast<SwgCuiDatapadMessages::CompletedQuestsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiQuestJournal::onQuestsChanged, static_cast<SwgCuiDatapadMessages::QuestsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiQuestJournal::onPlayerSetup, static_cast<CreatureObject::Messages::PlayerSetup *>(nullptr));
    CuiManager::requestPointer(true);
    refresh();
    if (m_firstActivation)
    {
        m_firstActivation = false;
        SwgCuiDatapadHost::get().treeSelectRow(*m_listCategories, 0);
        OnGenericSelectionChanged(m_listCategories);                                                     // callback slot 27
    }
}

void SwgCuiQuestJournal::performDeactivate()
{
    CuiManager::requestPointer(false);
    m_callback->disconnect(*this, &SwgCuiQuestJournal::onActiveQuestsChanged, static_cast<SwgCuiDatapadMessages::ActiveQuestsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiQuestJournal::onCompletedQuestsChanged, static_cast<SwgCuiDatapadMessages::CompletedQuestsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiQuestJournal::onQuestsChanged, static_cast<SwgCuiDatapadMessages::QuestsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiQuestJournal::onPlayerSetup, static_cast<CreatureObject::Messages::PlayerSetup *>(nullptr));
}

void SwgCuiQuestJournal::onPlayerSetup(const CreatureObject &creature)
{
    if (&creature == DatapadExternals::hooks().getPlayerCreature())
        refresh();
}

void SwgCuiQuestJournal::onActiveQuestsChanged(const PlayerObject &player)
{
    if (&player == DatapadExternals::hooks().getPlayerObject())
        refresh();
}

void SwgCuiQuestJournal::onCompletedQuestsChanged(const PlayerObject &player)
{
    if (&player == DatapadExternals::hooks().getPlayerObject())
        refresh();
}

void SwgCuiQuestJournal::onQuestsChanged(const PlayerObject &player)
{
    if (&player == DatapadExternals::hooks().getPlayerObject())
        refresh();
}

void SwgCuiQuestJournal::onCountersChanged(const bool &)
{
    updateDetails();
}

void SwgCuiQuestJournal::onTimersChanged(const bool &)
{
    updateDetails();
}

void SwgCuiQuestJournal::refresh()
{
    if (!DatapadExternals::hooks().getPlayerObject())
    {
        close();                                                                                         // vtable +8
        return;
    }
    fillCategories();
    fillQuests();
    updateDetails();
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the selection
Unicode::String SwgCuiQuestJournal::selectedCategoryName()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    UIBaseObject *const node = host.treeGetNodeAt(*m_listCategories, host.treeGetSelectedRow(*m_listCategories));
    if (!node)
        return Unicode::String();                                                                        // the static empty string
    UIString text;
    node->GetProperty(cs_propText, text);                                                                // vtable +0x34
    return SwgCuiDatapadUtil::fromUi(text);
}

std::string SwgCuiQuestJournal::selectedQuestName()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    UIBaseObject *const node = host.treeGetNodeAt(*m_treeQuests, host.treeGetSelectedRow(*m_treeQuests));
    if (!node)
        return std::string();                                                                            // the static empty string
    std::string name;
    node->GetPropertyNarrow(cs_propQuestName, name);
    return name;
}

uint32_t SwgCuiQuestJournal::selectedQuestCrc()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    UIBaseObject *const node = host.treeGetNodeAt(*m_treeQuests, host.treeGetSelectedRow(*m_treeQuests));
    UIString text;
    if (node)
        node->GetProperty(cs_propQuestCrc, text);                                                        // vtable +0x34
    return Crc::normalizeAndCalculate(SwgCuiDatapadUtil::narrow(text).c_str());
}

int SwgCuiQuestJournal::selectedTaskId()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    UIBaseObject *const node = host.treeGetNodeAt(*m_treeQuests, host.treeGetSelectedRow(*m_treeQuests));
    int task = -1;
    if (node)
        node->GetPropertyInteger(cs_propTaskId, task);
    return task;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the trees
void SwgCuiQuestJournal::fillCategories()
{
    if (!DatapadExternals::hooks().getPlayerObject())
        return;
    std::vector<Unicode::String> categories;
    SwgCuiDatapadHost::get().getQuestCategories(m_checkShowMission->IsChecked() == false, categories);
    UIDataSourceContainer *const root = new UIDataSourceContainer;
    for (std::vector<Unicode::String>::const_iterator c = categories.begin(); c != categories.end(); ++c)
    {
        UIDataSourceContainer *const node = new UIDataSourceContainer;
        node->SetProperty(cs_propText, SwgCuiDatapadUtil::toUi(*c));                                     // vtable +0x2c
        node->SetPropertyBoolean(cs_propSelectable, true);
        root->AddChild(node);                                                                            // vtable +0x40
    }
    SwgCuiDatapadHost::get().treeSetContainer(*m_listCategories, root, true);
}

void SwgCuiQuestJournal::fillQuests()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    UIDataSourceContainer *const container = host.treeGetContainer(*m_treeQuests);                       // tree +0x120
    if (container)
        container->Attach(nullptr);                                                                      // vtable +0x10
    host.treeSetContainer(*m_treeQuests, nullptr, true);
    if (container)
        container->Clear();                                                                              // vtable +0x74
    const Unicode::String category = selectedCategoryName();
    if (!DatapadExternals::hooks().getPlayerObject())
    {
        // without a player the original leaves the tree without its container (the re-attach below is inside the player branch);
        // the container it keeps one reference to is unreachable, so it is released here
        if (container)
            container->Detach(nullptr);
        return;
    }
    if (container)
    {
        m_treeQuests->SetPropertyBoolean(cs_propShowIcon, true);
        const bool excludeCompleted = !m_checkShowMission->IsChecked();
        std::vector<SwgCuiDatapadQuestEntry> quests;
        host.getQuestsOfCategory(category, excludeCompleted, quests);
        for (std::vector<SwgCuiDatapadQuestEntry>::const_iterator q = quests.begin(); q != quests.end(); ++q)
        {
            if (!q->visible)                                                                             // record +0x40
                continue;
            UIDataSourceContainer *const node = new UIDataSourceContainer;
            node->SetProperty(cs_propText, SwgCuiDatapadUtil::toUi(q->summary));                         // record +0x1c
            node->SetPropertyBoolean(cs_propSelectable, true);
            if (q->isActive)                                                                             // record +0x48
                node->SetPropertyInteger(cs_propColorIndex, 1);
            else
            {
                node->SetPropertyInteger(cs_propColorIndex, 2);
                node->SetProperty(cs_propIcon, SwgCuiDatapadUtil::widen(cs_iconGranted));                // vtable +0x2c
            }
            node->SetPropertyBoolean(cs_propExpanded, false);
            node->SetProperty(cs_propQuestName, SwgCuiDatapadUtil::widen(q->name));
            node->SetProperty(cs_propQuestCrc, SwgCuiDatapadUtil::widen(q->name));
            node->SetPropertyInteger(cs_propTaskId, q->taskId);                                          // record +0x4c

            std::vector<SwgCuiDatapadQuestEntry> tasks;
            host.getQuestTasks(q->name, excludeCompleted, tasks);
            for (std::vector<SwgCuiDatapadQuestEntry>::const_iterator t = tasks.begin(); t != tasks.end(); ++t)
            {
                if (!t->visible)
                    continue;
                UIDataSourceContainer *const child = new UIDataSourceContainer;
                child->SetProperty(cs_propText, SwgCuiDatapadUtil::toUi(t->summary));
                child->SetPropertyBoolean(cs_propSelectable, true);
                if (t->isActive)
                {
                    child->SetPropertyInteger(cs_propColorIndex, 1);
                    node->SetPropertyInteger(cs_propColorIndex, 1);                                      // an active task colours its quest
                }
                else
                {
                    child->SetPropertyInteger(cs_propColorIndex, 2);
                    child->SetProperty(cs_propIcon, SwgCuiDatapadUtil::widen(cs_iconGranted));
                }
                child->SetPropertyBoolean(cs_propExpanded, false);
                child->SetProperty(cs_propQuestName, SwgCuiDatapadUtil::widen(t->name));                 // the full name of the task
                std::string questPart = t->name;                                                         // cut at the first ':'
                const size_t colon = questPart.find(cs_taskSeparator);
                if (colon != std::string::npos)
                    questPart.erase(colon);
                child->SetProperty(cs_propQuestCrc, SwgCuiDatapadUtil::widen(questPart));
                child->SetPropertyInteger(cs_propTaskId, t->taskId);
                node->AddChild(child);
            }
            container->AddChild(node);
        }
    }
    host.treeSetContainer(*m_treeQuests, container, true);
    if (container)
        container->Detach(nullptr);                                                                      // vtable +0x14
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the details
void SwgCuiQuestJournal::clearRows()
{
    for (std::vector<UIWidget *>::iterator i = m_counterRows.begin(); i != m_counterRows.end(); ++i)
        m_descriptionComp->RemoveChild(*i);                                                              // vtable +0x44
    m_counterRows.clear();
    for (std::vector<UIWidget *>::iterator i = m_timerRows.begin(); i != m_timerRows.end(); ++i)
        m_descriptionComp->RemoveChild(*i);
    m_timerRows.clear();
}

void SwgCuiQuestJournal::updateDetails()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    const std::string name = selectedQuestName();
    m_descQuest->SetLocalText(SwgCuiDatapadUtil::toUi(host.getQuestDescription(name)));
    const uint32_t crc = selectedQuestCrc();
    const int taskId = selectedTaskId();
    const std::vector<QuestJournalManager::CounterData> counters = QuestJournalManager::getCounters(crc, taskId);
    clearRows();
    if (taskId != -1 && DatapadExternals::hooks().getPlayerObject() && !host.questTaskIsComplete(crc, taskId))
    {
        for (std::vector<QuestJournalManager::CounterData>::const_iterator c = counters.begin(); c != counters.end(); ++c)
        {
            // "<source>: <counter>/<max>" with the source name looked up as a string id
            UIString text = SwgCuiDatapadUtil::toUi(StringId(SwgCuiDatapadUtil::narrow(UIString(c->sourceName.begin(), c->sourceName.end()))).localize());
            text = appendSeparated(text, ": ", SwgCuiDatapadUtil::formatInt("%d", c->counter));
            text = appendSeparated(text, "/", SwgCuiDatapadUtil::formatInt("%d", c->counterMax));
            UIText *const row = static_cast<UIText *>(m_counterSample->DuplicateObject());               // vtable +0x6c
            if (row)
            {
                row->SetVisible(true);                                                                   // vtable +0xb4
                row->SetLocalText(text);
                m_descriptionComp->AddChild(row);                                                        // vtable +0x40
                m_counterRows.push_back(row);
            }
        }
        const std::vector<QuestJournalManager::TimerData> timers = QuestJournalManager::getTimers(crc, taskId);
        if (!DatapadExternals::hooks().getPlayerObject())
            return;                                                                                      // this early return skips the Link (vtable +0x68)
        for (std::vector<QuestJournalManager::TimerData>::const_iterator t = timers.begin(); t != timers.end(); ++t)
        {
            const int remaining = t->playedTimeTimerEnd - DatapadExternals::hooks().questPlayedTime();   // +0xc minus the played time
            if (remaining <= 0)
                continue;
            UIString text = SwgCuiDatapadUtil::toUi(StringId(SwgCuiDatapadUtil::narrow(UIString(t->sourceName.begin(), t->sourceName.end()))).localize());
            text += SwgCuiDatapadUtil::widen(" ");
            text += SwgCuiDatapadUtil::toUi(host.formatTimeDuration(remaining));
            text += SwgCuiDatapadUtil::widen(".");
            UIText *const row = static_cast<UIText *>(m_timerSample->DuplicateObject());
            if (row)
            {
                row->SetVisible(true);
                row->SetLocalText(text);
                m_descriptionComp->AddChild(row);
                m_timerRows.push_back(row);
            }
        }
    }
    m_descriptionComp->Link();                                                                           // vtable +0x68
}

void SwgCuiQuestJournal::updateRows(float deltaTimeSecs)
{
    m_elapsed = m_elapsed + deltaTimeSecs;
    if (1.0f <= m_elapsed)
    {
        if (isActive())                                                                                  // states & 0x800
            updateDetails();
        m_elapsed = 0.0f;
    }
}

void SwgCuiQuestJournal::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    updateRows(deltaTimeSecs);
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ events and settings
void SwgCuiQuestJournal::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_listCategories)
    {
        fillQuests();
        updateDetails();
        return;
    }
    if (context == m_treeQuests)
        updateDetails();
}

void SwgCuiQuestJournal::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
        closeThroughWorkspace();
}

void SwgCuiQuestJournal::OnCheckboxSet(UIWidget *context)
{
    if (context == m_checkShowMission)
    {
        saveSettings();                                                                                  // vtable +0x14
        refresh();
    }
}

void SwgCuiQuestJournal::OnCheckboxUnset(UIWidget *context)
{
    OnCheckboxSet(context);
}

void SwgCuiQuestJournal::saveSettings() const
{
    CuiMediator::saveSettings();
    SwgCuiDatapadHost::get().settingsSaveBoolean(getMediatorDebugName(), cs_keyCompleted, m_checkShowMission->IsChecked());
}

void SwgCuiQuestJournal::loadSettings()
{
    CuiMediator::loadSettings();
    bool completed = false;
    if (SwgCuiDatapadHost::get().settingsLoadBoolean(getMediatorDebugName(), cs_keyCompleted, completed))
    {
        m_checkShowMission->SetChecked(completed, true);
        refresh();
    }
}
