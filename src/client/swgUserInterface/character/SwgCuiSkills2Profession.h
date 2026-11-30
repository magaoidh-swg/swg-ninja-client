// SwgCuiSkills2Profession.h -- the page of the selected profession: its skill graph (one of five layouts), the selected skill's name, the modifiers and commands it
// gives, what it costs and the surrender button.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 MessageDispatch::Callback * | +0x8c [unused] +0x90 .. +0xa0 SwgCuiSkills2ProfessionGraph * graphs[1..5]
//   | +0xa4 textProfName | +0xa8 textSkillName | +0xac tableSkillMods (UITable) | +0xb0 tableCommands | +0xb4 buttonSurrender | +0xb8 pageLearningCost
//   | +0xbc pageLearningRecover | +0xc0 pageLearningCurrent | +0xc4 textSurrender | +0xc8 textAcquire | +0xcc textSkillPoints | +0xd0 textExpRequired
//   | +0xd4 UIString iconPathDraftGranted | +0xe0 UIString iconPathDraftRevoked | +0xec barExp (UIPage) | +0xf0 int current graph type (0 none)  (sizeof 0xf4)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISKILLS2PROFESSION_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISKILLS2PROFESSION_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "UIString.h"

#include <string>
#include <vector>

class CreatureObject;
class PlayerObject;
class SwgCuiSkills2ProfessionGraph;
class UIButton;
class UIPage;
class UIText;
class UITableModelDefault;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiSkills2Profession : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiSkills2Profession(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);                   // the surrender button -> CuiSkillManager::surrenderSelectedSkill(false)

    // the selected skill's name, modifiers and commands, the skill point bars and the cost / refund texts; then the graph is told
    void onSelectedSkillChanged(const std::string &skillName);
    // the profession's name; the graph of its type is shown (the previous one hidden); an empty name closes the graph
    void onSelectedProfessionChanged(const std::string &professionName);

    void onSkillsChanged(const CreatureObject &creature);
    void onExperienceChanged(const PlayerObject &player);
    void onJediStateChanged(const PlayerObject &player);

    // the modifiers of the selected skill (table rows: localized name, "%+d" of the value; tooltip: name, "\n", description)
    void updateSkillMods();
    // the commands of the selected skill and, the schematics it grants ('+') and revokes ('-')
    void updateCommands();

    int getGraphType() const { return m_graphType; }
    SwgCuiSkills2ProfessionGraph *getGraph(int type) const { return type >= 1 && type <= 5 ? m_graphs[type] : nullptr; }
    UIWidget *getTableSkillMods() const { return m_tableSkillMods; }
    UIWidget *getTableCommands() const { return m_tableCommands; }

protected:
    virtual ~SwgCuiSkills2Profession();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSkills2Profession();
    SwgCuiSkills2Profession(const SwgCuiSkills2Profession &);
    SwgCuiSkills2Profession &operator=(const SwgCuiSkills2Profession &);

    // one row per schematic of every group of `groups`: column 0 the draft icon (cell name = '+' or '-' and the schematic template name), column 1 the
    // sign and the schematic name; tooltip: the schematic description
    void addSchematicRows(UITableModelDefault &model, const std::vector<std::string> &groups, bool granted);

    MessageDispatch::Callback *m_callback;                             // +0x88
    SwgCuiSkills2ProfessionGraph *m_graphs[6];                         // +0x8c (index 0 unused) .. +0xa0
    UIText *m_textProfName;                                            // +0xa4  "textProfName"
    UIText *m_textSkillName;                                           // +0xa8  "textSkillName"
    UIWidget *m_tableSkillMods;                                        // +0xac  "tableSkillMods" (TUITable)
    UIWidget *m_tableCommands;                                         // +0xb0  "tableCommands"
    UIButton *m_buttonSurrender;                                       // +0xb4  "buttonSurrender"
    UIPage *m_pageLearningCost;                                        // +0xb8  "pageLearningCost"
    UIPage *m_pageLearningRecover;                                     // +0xbc  "pageLearningRecover"
    UIPage *m_pageLearningCurrent;                                     // +0xc0  "pageLearningCurrent"
    UIText *m_textSurrender;                                           // +0xc4  "textSurrender"
    UIText *m_textAcquire;                                             // +0xc8  "textAcquire"
    UIText *m_textSkillPoints;                                         // +0xcc  "textSkillPoints"
    UIText *m_textExpRequired;                                         // +0xd0  "textExpRequired"
    UIString m_iconPathDraftGranted;                                   // +0xd4  property "iconPathDraftGranted"
    UIString m_iconPathDraftRevoked;                                   // +0xe0  property "iconPathDraftRevoked"
    UIPage *m_barExp;                                                  // +0xec  "barExp"
    int m_graphType;                                                   // +0xf0
};

#endif
