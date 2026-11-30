// SwgCuiSkills2ProfessionGraph.h -- the skill box graph of one profession: a grid of buttons (one per skill box) in one of five layouts, the novice and master
// boxes, and the texts that name the professions before the novice box and after the master box.
//
// The five layouts are described by four tables of the original: the number of rows,
// the number of boxes per row (four ints per layout), the number of texts for the professions before the novice box and after the
// master box.  Layout 1 is 1x4, 2 is 2x4, 3 is 3x4, 4 is 4x4 (the default) and 5 the pyramid of ten boxes.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 MessageDispatch::Callback * | +0x8c buttonNovice | +0x90 buttonMaster | +0x94 int graphType
//   | +0x98 UIButton * boxes[4][10] | +0x138 UIText * disciplineNext[4][6] | +0x198 UIText * next[4] | +0x1a8 UIText * prev[4] | +0x1b8 buttonStyleAcquired
//   | +0x1bc buttonStyleUnavailable | +0x1c0 UISize last page size | +0x1c8 UIPage * bars[4][10] | +0x268 barNovice | +0x26c barMaster | +0x270 DummyPage *  (sizeof 0x274)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISKILLS2PROFESSIONGRAPH_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISKILLS2PROFESSIONGRAPH_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "UITypes.h"

#include <string>

class CreatureObject;
class PlayerObject;
class SkillObject;
class UIButton;
class UIButtonStyle;
class UIPage;
class UIText;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiSkills2ProfessionGraph : public CuiMediator, public UIEventCallback
{
public:
    static const int cs_maxRows = 4;
    static const int cs_maxColumns = 10;
    static const int cs_maxDisciplineTexts = 6;
    static const int cs_maxProfessionTexts = 4;

    // the layout tables; `type` outside 1 .. 5 answers 0
    static int getRowCount(int type);
    static int getBoxCount(int type, int row);                         // the table entry type * 4 + row
    static int getPrevTextCount(int type);
    static int getNextTextCount(int type);

    SwgCuiSkills2ProfessionGraph(UIPage &page, int graphType);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);   // double click on a profession name selects that profession
    virtual void OnButtonPressed(UIWidget *context);                   // a skill box button selects its skill

    // lays the boxes of the profession (a SkillObject of the selected profession name) into the grid and names the professions around it
    void onSelectedProfessionChanged(const std::string &professionName);
    // the box button of the selected skill is shown pressed
    void onSelectedSkillChanged(const std::string &skillName);
    void onSkillsChanged(const CreatureObject &creature);
    void onExperienceChanged(const PlayerObject &player);

    // fills one box button (text, tooltip, style, enabled) and its experience bar from `skill`; a null skill clears the box
    void updateBox(UIButton &button, UIPage &bar, const SkillObject *skill);
    // names a profession in one of the texts around the grid; a null skill hides the text
    void updateText(UIText &text, const SkillObject *skill, bool first);
    // when the page changed size the experience bars are moved under their buttons again
    void checkRelayout();
    void relayout();

    int getGraphType() const { return m_graphType; }
    UIButton *getButtonNovice() const { return m_buttonNovice; }
    UIButton *getButtonMaster() const { return m_buttonMaster; }
    UIButton *getBox(int row, int column) const { return m_boxes[row][column]; }
    UIPage *getBar(int row, int column) const { return m_bars[row][column]; }
    UIText *getTextNext(int index) const { return m_textNext[index]; }
    UIText *getTextPrev(int index) const { return m_textPrev[index]; }
    UIText *getTextDisciplineNext(int row, int index) const { return m_textDisciplineNext[row][index]; }
    UIPage *getBarNovice() const { return m_barNovice; }
    UIPage *getBarMaster() const { return m_barMaster; }

protected:
    virtual ~SwgCuiSkills2ProfessionGraph();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSkills2ProfessionGraph();
    SwgCuiSkills2ProfessionGraph(const SwgCuiSkills2ProfessionGraph &);
    SwgCuiSkills2ProfessionGraph &operator=(const SwgCuiSkills2ProfessionGraph &);

    MessageDispatch::Callback *m_callback;                             // +0x88
    UIButton *m_buttonNovice;                                          // +0x8c  "buttonNovice"
    UIButton *m_buttonMaster;                                          // +0x90  "buttonMaster"
    int m_graphType;                                                   // +0x94
    UIButton *m_boxes[cs_maxRows][cs_maxColumns];                      // +0x98  "buttonDiscipline_<row>_<column>"
    UIText *m_textDisciplineNext[cs_maxRows][cs_maxDisciplineTexts];   // +0x138 "textDisciplineNext_<row>_<index>"
    UIText *m_textNext[cs_maxProfessionTexts];                         // +0x198 "textNext_<index>"
    UIText *m_textPrev[cs_maxProfessionTexts];                         // +0x1a8 "textPrev_<index>"
    UIButtonStyle *m_styleAcquired;                                    // +0x1b8 "buttonStyleAcquired"
    UIButtonStyle *m_styleUnavailable;                                 // +0x1bc "buttonStyleUnavailable"
    UISize m_lastPageSize;                                             // +0x1c0
    UIPage *m_bars[cs_maxRows][cs_maxColumns];                         // +0x1c8 duplicates of "barExp"
    UIPage *m_barNovice;                                               // +0x268
    UIPage *m_barMaster;                                               // +0x26c
    UIPage *m_dummyPage;                                               // +0x270
};

#endif
