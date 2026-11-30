// SwgCuiQuestJournal.h -- the quest journal: a tree of the quest categories, a tree of the quests (and their tasks) of the selected category, the text of the selected
// quest or task with its counters and timers, and a check box that adds the completed quests.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 MessageDispatch::Callback * | +0x8c UICheckbox * "checkShowMission" | +0x90 UIText * "descQuest" | +0x94 UIText *
//   "counterSample" | +0x98 UIText * "counterSample" (the same name once more: the template of the timer rows) | +0x9c UITreeView * "listCategories" | +0xa0 UITreeView * "treeQuests" |
//   +0xa4 UIButton * "buttonOK" | +0xa8 bool first activation | +0xac UIComposite * "descriptionComp"  (sizeof 0xb0)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIQUESTJOURNAL_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIQUESTJOURNAL_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace MessageDispatch { class Callback; }
class CreatureObject;
class PlayerObject;
class UIButton;
class UICheckbox;
class UIPage;
class UIText;
class UIWidget;

class SwgCuiQuestJournal : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;       // "WS_QuestJournal"
    static const char *const PagePath;           // "/pda.Quest"

    explicit SwgCuiQuestJournal(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);
    virtual void update(float deltaTimeSecs);
    virtual void saveSettings() const;
    virtual void loadSettings();

    void refresh();
    void updateDetails();
    void fillQuests();
    void fillCategories();
    void updateRows(float deltaTimeSecs);
    void clearRows();

    Unicode::String selectedCategoryName();
    std::string selectedQuestName();
    uint32_t selectedQuestCrc();
    int selectedTaskId();

    UIWidget *getListCategories() const { return m_listCategories; }
    UIWidget *getTreeQuests() const { return m_treeQuests; }
    UIText *getDescQuest() const { return m_descQuest; }
    UICheckbox *getCheckShowMission() const { return m_checkShowMission; }
    UIWidget *getDescriptionComp() const { return m_descriptionComp; }
    const std::vector<UIWidget *> &getCounterRows() const { return m_counterRows; }
    const std::vector<UIWidget *> &getTimerRows() const { return m_timerRows; }
    bool isFirstActivation() const { return m_firstActivation; }

protected:
    virtual ~SwgCuiQuestJournal();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiQuestJournal();
    SwgCuiQuestJournal(const SwgCuiQuestJournal &);
    SwgCuiQuestJournal &operator=(const SwgCuiQuestJournal &);

    void onPlayerSetup(const CreatureObject &creature);
    void onActiveQuestsChanged(const PlayerObject &player);
    void onCompletedQuestsChanged(const PlayerObject &player);
    void onQuestsChanged(const PlayerObject &player);
    void onCountersChanged(const bool &);
    void onTimersChanged(const bool &);

    MessageDispatch::Callback *m_callback;                             // +0x88
    UICheckbox *m_checkShowMission;                                    // +0x8c
    UIText *m_descQuest;                                               // +0x90
    UIText *m_counterSample;                                           // +0x94
    UIText *m_timerSample;                                             // +0x98
    UIWidget *m_listCategories;                                        // +0x9c
    UIWidget *m_treeQuests;                                            // +0xa0
    UIButton *m_buttonOk;                                              // +0xa4
    bool m_firstActivation;                                            // +0xa8
    UIWidget *m_descriptionComp;                                       // +0xac
    std::vector<UIWidget *> m_counterRows;
    std::vector<UIWidget *> m_timerRows;
    float m_elapsed;
};

#endif
