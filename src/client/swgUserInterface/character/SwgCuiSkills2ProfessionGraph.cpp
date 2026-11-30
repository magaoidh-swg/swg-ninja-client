// SwgCuiSkills2ProfessionGraph.cpp -- see SwgCuiSkills2ProfessionGraph.h.
#include "SwgCuiSkills2ProfessionGraph.h"

#include "CreatureObject.h"
#include "CuiManagersHost.h"
#include "CuiSkillManager.h"
#include "CuiStringIdsSkill.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "PlayerObject.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "SwgCuiCharacterMessages.h"
#include "SwgCuiCharacterUtil.h"
#include "Transceiver.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace
{
    // The layout tables of the image (rows, boxes, previous, next); entry 0 is the unused "no layout" slot.
    const int cs_rows[6] = {-1, 1, 2, 3, 4, 1};
    const int cs_boxes[6][4] = {{-1, -1, -1, -1}, {4, 0, 0, 0}, {4, 4, 0, 0}, {4, 4, 4, 0}, {4, 4, 4, 4}, {10, 0, 0, 0}};
    const int cs_prevTexts[6] = {-1, 1, 2, 3, 4, 1};
    const int cs_nextTexts[6] = {-1, 1, 2, 3, 4, 1};

    typedef std::vector<const SkillObject *> SkillVector;

    // the profession a skill belongs to (the first profession box on the way up)
    const SkillObject *findProfession(const SkillObject *skill)
    {
        while (skill)
        {
            if (skill->isProfession())
                return skill;
            skill = skill->getPrevSkill();
        }
        return nullptr;
    }

    bool endsWith(const std::string &text, const char *suffix)
    {
        const size_t n = std::char_traits<char>::length(suffix);
        return text.size() > n && text.compare(text.size() - n, n, suffix) == 0;
    }

    // every loaded skill, in a fixed order (the original walks its STLport hash_map in bucket order, which std::unordered_map does not reproduce)
    SkillVector allSkills()
    {
        SkillVector skills;
        const std::unordered_map<std::string, SkillObject *> &map = SkillManager::getInstance().getSkillMap();
        for (std::unordered_map<std::string, SkillObject *>::const_iterator i = map.begin(); i != map.end(); ++i)
            skills.push_back(i->second);
        std::sort(skills.begin(), skills.end(), [](const SkillObject *a, const SkillObject *b) { return a && b ? a->getSkillName() < b->getSkillName() : a < b; });
        return skills;
    }

    bool insertSorted(SkillVector &sorted, const SkillObject *skill)     // false when the skill is already in the vector
    {
        SkillVector::iterator it = std::lower_bound(sorted.begin(), sorted.end(), skill, std::less<const SkillObject *>());
        if (it != sorted.end() && !(skill < *it))
            return false;
        sorted.insert(it, skill);
        return true;
    }
}

// SwgCuiSkills2ProfessionGraphNamespace::DummyPage (vtable, 0x12c bytes, +0x128 the owning graph): a page that is invisible but gets rendered with the rest of the
// window, so the graph notices that its page was resized (Render)
class SwgCuiSkills2ProfessionGraphDummyPage : public UIPage
{
public:
    explicit SwgCuiSkills2ProfessionGraphDummyPage(SwgCuiSkills2ProfessionGraph *owner) : UIPage(), m_owner(owner) {}
    virtual UIStyle *GetStyle() const { return nullptr; }
    virtual void Render(UICanvas &canvas) const
    {
        UIPage::Render(canvas);
        if (m_owner)
            m_owner->checkRelayout();
    }
    void detach() { m_owner = nullptr; }                                            // the destructor clears +0x128

protected:
    virtual ~SwgCuiSkills2ProfessionGraphDummyPage() {}

private:
    SwgCuiSkills2ProfessionGraph *m_owner;
};

int SwgCuiSkills2ProfessionGraph::getRowCount(int type) { return type >= 1 && type <= 5 ? cs_rows[type] : 0; }
int SwgCuiSkills2ProfessionGraph::getBoxCount(int type, int row) { return type >= 1 && type <= 5 && row >= 0 && row < 4 ? cs_boxes[type][row] : 0; }
int SwgCuiSkills2ProfessionGraph::getPrevTextCount(int type) { return type >= 1 && type <= 5 ? cs_prevTexts[type] : 0; }
int SwgCuiSkills2ProfessionGraph::getNextTextCount(int type) { return type >= 1 && type <= 5 ? cs_nextTexts[type] : 0; }

SwgCuiSkills2ProfessionGraph::SwgCuiSkills2ProfessionGraph(UIPage &page, int graphType)
: CuiMediator("SwgCuiSkills2ProfessionGraph", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_buttonNovice(nullptr),
  m_buttonMaster(nullptr),
  m_graphType(graphType),
  m_textNext(),
  m_textPrev(),
  m_styleAcquired(nullptr),
  m_styleUnavailable(nullptr),
  m_lastPageSize(0, 0),
  m_barNovice(nullptr),
  m_barMaster(nullptr),
  m_dummyPage(nullptr)
{
    if (graphType == 0 || graphType > 5)
        Warning("Warning: invalid profession graph type %d, assuming 4x4 graph", graphType);
    if (m_graphType == 0 || m_graphType > 5)
        m_graphType = 4;
    for (int r = 0; r < cs_maxRows; ++r)
    {
        for (int c = 0; c < cs_maxColumns; ++c)
        {
            m_boxes[r][c] = nullptr;
            m_bars[r][c] = nullptr;
        }
        for (int c = 0; c < cs_maxDisciplineTexts; ++c)
            m_textDisciplineNext[r][c] = nullptr;
    }

    getCodeDataObject(TUIButton, m_buttonNovice, "buttonNovice", false);
    getCodeDataObject(TUIButton, m_buttonMaster, "buttonMaster", false);

    // the experience bar template is duplicated once per box (and for the novice and master boxes) and hidden
    UIPage *barTemplate = nullptr;
    getCodeDataObject(TUIPage, barTemplate, "barExp", false);
    barTemplate->SetGetsInput(false);
    const int rows = getRowCount(m_graphType);
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < getBoxCount(m_graphType, r); ++c)
        {
            UIPage *const bar = static_cast<UIPage *>(barTemplate->DuplicateObject());     // vtable +0x6c
            m_bars[r][c] = bar;
            getPage().InsertChildAfter(bar, nullptr);                               // vtable +0xe8
        }
    m_barNovice = static_cast<UIPage *>(barTemplate->DuplicateObject());
    getPage().InsertChildAfter(m_barNovice, nullptr);
    m_barMaster = static_cast<UIPage *>(barTemplate->DuplicateObject());
    getPage().InsertChildAfter(m_barMaster, nullptr);
    barTemplate->SetVisible(false);                                                 // vtable +0xb4

    char name[0x80];
    for (int r = 0; r < rows; ++r)
    {
        for (int c = 0; c < getBoxCount(m_graphType, r); ++c)
        {
            std::snprintf(name, sizeof(name), "buttonDiscipline_%d_%d", r, c);
            getCodeDataObject(TUIButton, m_boxes[r][c], name, false);
            m_boxes[r][c]->SetIsToggleButton(true);
            registerMediatorObject(*m_boxes[r][c], true);
        }
        for (int c = 0; c < cs_maxDisciplineTexts; ++c)
        {
            std::snprintf(name, sizeof(name), "textDisciplineNext_%d_%d", r, c);
            getCodeDataObject(TUIText, m_textDisciplineNext[r][c], name, false);
            registerMediatorObject(*m_textDisciplineNext[r][c], true);
            m_textDisciplineNext[r][c]->SetPreLocalized(true);
        }
    }
    for (int i = 0; i < getNextTextCount(m_graphType); ++i)
    {
        std::snprintf(name, sizeof(name), "textNext_%d", i);
        getCodeDataObject(TUIText, m_textNext[i], name, false);
        registerMediatorObject(*m_textNext[i], true);
        m_textNext[i]->SetPreLocalized(true);
    }
    for (int i = 0; i < getPrevTextCount(m_graphType); ++i)
    {
        std::snprintf(name, sizeof(name), "textPrev_%d", i);
        getCodeDataObject(TUIText, m_textPrev[i], name, false);
        registerMediatorObject(*m_textPrev[i], true);
        m_textPrev[i]->SetPreLocalized(true);
    }
    registerMediatorObject(*m_buttonNovice, true);
    registerMediatorObject(*m_buttonMaster, true);
    getCodeDataObject(TUIButtonStyle, m_styleAcquired, "buttonStyleAcquired", false);
    getCodeDataObject(TUIButtonStyle, m_styleUnavailable, "buttonStyleUnavailable", false);

    // the page that tells the graph when it was resized
    SwgCuiSkills2ProfessionGraphDummyPage *const dummy = new SwgCuiSkills2ProfessionGraphDummyPage(this);
    dummy->SetName("DummyPage");
    dummy->SetVisible(true);
    dummy->SetOpacity(1.0f);                                                        // [+0x1c] = 0x3f800000
    dummy->SetBackgroundOpacity(0.0f);
    dummy->SetSize(UISize(100, 100));
    m_dummyPage = dummy;
    getPage().AddChild(dummy);                                                      // vtable +0x40
}

SwgCuiSkills2ProfessionGraph::~SwgCuiSkills2ProfessionGraph()
{
    delete m_callback;
    m_callback = nullptr;
    if (m_dummyPage)
        static_cast<SwgCuiSkills2ProfessionGraphDummyPage *>(m_dummyPage)->detach();   // *(dummy + 0x128) = 0
}

void SwgCuiSkills2ProfessionGraph::performActivate()
{
    m_callback->connect(*this, &SwgCuiSkills2ProfessionGraph::onExperienceChanged, static_cast<SwgCuiCharacterMessages::ExperienceChanged *>(nullptr));
    onSelectedProfessionChanged(CuiSkillManager::getSelectedProfession());
    onSelectedSkillChanged(CuiSkillManager::getSelectedSkill());
}

void SwgCuiSkills2ProfessionGraph::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiSkills2ProfessionGraph::onExperienceChanged, static_cast<SwgCuiCharacterMessages::ExperienceChanged *>(nullptr));
}

bool SwgCuiSkills2ProfessionGraph::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context->IsA(TUIText) && msg.Type == UIMessage::LeftMouseDoubleClick)       // type 0x23, message 0xb
    {
        CuiSkillManager::setSelectedProfession(context->GetName());
        CuiSkillManager::setSelectedSkill(std::string());
        return false;
    }
    return true;
}

void SwgCuiSkills2ProfessionGraph::OnButtonPressed(UIWidget *context)
{
    CuiSkillManager::setSelectedSkill(context->GetName());
    const UIButton *const button = static_cast<const UIButton *>(context);
    if (!button->IsToggleDown())                                                    // (bits & 0x20) == 0 || (bits & 0x800) == 0
        onSelectedSkillChanged(context->GetName());
}

void SwgCuiSkills2ProfessionGraph::onSkillsChanged(const CreatureObject &creature)
{
    if (CuiManagersHost::get().isPlayer(&creature))
        onSelectedProfessionChanged(CuiSkillManager::getSelectedProfession());
}

void SwgCuiSkills2ProfessionGraph::onExperienceChanged(const PlayerObject &player)
{
    if (CuiManagersHost::get().isPlayerObject(&player))
        onSelectedProfessionChanged(CuiSkillManager::getSelectedProfession());
}

void SwgCuiSkills2ProfessionGraph::onSelectedSkillChanged(const std::string &skillName)
{
    const bool novice = m_buttonNovice->GetName() == skillName;
    const bool master = m_buttonMaster->GetName() == skillName;
    m_buttonNovice->SetIsToggleDown(novice);
    m_buttonNovice->SetActivated(novice);
    m_buttonMaster->SetIsToggleDown(master);
    m_buttonMaster->SetActivated(master);
    const int rows = getRowCount(m_graphType);
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < getBoxCount(m_graphType, r); ++c)
        {
            const bool same = m_boxes[r][c]->GetName() == skillName;
            m_boxes[r][c]->SetIsToggleDown(same);
            m_boxes[r][c]->SetActivated(same);
        }
}

void SwgCuiSkills2ProfessionGraph::onSelectedProfessionChanged(const std::string &professionName)
{
    if (professionName.empty())
        return;
    const SkillObject *const profession = SkillManager::getInstance().getSkill(professionName);
    if (!profession)
        return;
    if (profession->getGraphType() != m_graphType)
        return;

    // clear every box, bar and text
    const int rows = getRowCount(m_graphType);
    for (int r = 0; r < rows; ++r)
    {
        for (int c = 0; c < getBoxCount(m_graphType, r); ++c)
            updateBox(*m_boxes[r][c], *m_bars[r][c], nullptr);
        if (r < getNextTextCount(m_graphType))
            for (int k = 0; k < cs_maxDisciplineTexts; ++k)
                m_textDisciplineNext[r][k]->SetVisible(false);
    }
    for (int i = 0; i < getNextTextCount(m_graphType); ++i)
        updateText(*m_textNext[i], nullptr, false);
    for (int i = 0; i < getPrevTextCount(m_graphType); ++i)
        updateText(*m_textPrev[i], nullptr, false);

    // lay the boxes out
    const SkillObject *grid[cs_maxRows][cs_maxColumns] = {};                        // local_e8 (40 pointers)
    const SkillObject *noviceBox = nullptr;                                         // local_18
    const SkillObject *masterBox = nullptr;                                         // local_30
    int row = 0;                                                                    // local_2c
    const SkillObject::SkillVector &boxes = profession->getNextSkillBoxes();
    for (SkillObject::SkillVector::const_iterator b = boxes.begin(); b != boxes.end(); ++b)
    {
        const SkillObject *box = *b;
        if (box->isGodOnly())
            continue;
        if (box->getNextSkillBoxes().empty())
        {
            const std::string &name = box->getSkillName();
            if (endsWith(name, "_master"))
            {
                updateBox(*m_buttonMaster, *m_barMaster, box);
                masterBox = box;
            }
            else if (endsWith(name, "_novice"))
            {
                updateBox(*m_buttonNovice, *m_barNovice, box);
                noviceBox = box;
            }
            else
                Warning("SwgCuiSkills2ProfessionGraph confused by skill [%s]", name.c_str());
        }
        else if (row < rows)
        {
            int column = 0;                                                         // local_14
            while (box)
            {
                updateBox(*m_boxes[row][column], *m_bars[row][column], box);
                grid[row][column] = box;
                if (getBoxCount(m_graphType, row) - 1 <= column)
                    break;
                const SkillObject::SkillVector &children = box->getNextSkillBoxes();
                if (children.size() == 1)
                    box = children.back();
                else
                    Warning("SwgCuiSkills2ProfessionGraph found unexpected children [%d] of [%s]", static_cast<int>(children.size()), box->getSkillName().c_str());
                ++column;
            }
            ++row;
        }
        else
            Warning("SwgCuiSkills2ProfessionGraph found too many disciplines [%s] for [%s]", box->getSkillName().c_str(), profession->getSkillName().c_str());
    }

    // the professions before the novice box: the professions of its prerequisites
    if (noviceBox)
    {
        SkillVector seen;
        const SkillObject::SkillVector &prerequisites = noviceBox->getPrerequisiteSkills();
        int index = 0;                                                              // local_14
        for (SkillObject::SkillVector::const_iterator p = prerequisites.begin(); p != prerequisites.end() && index <= 3; ++p, ++index)
        {
            const SkillObject *const owner = findProfession(*p);
            if (!owner)
                Warning("could not find profession for pre req [%s]", (*p)->getSkillName().c_str());
            else if (insertSorted(seen, owner))
                updateText(*m_textPrev[index], owner, index == 0);
        }
    }

    // the professions after the master box and after the last box of every discipline
    const SkillVector everything = allSkills();
    if (masterBox)
    {
        int index = 0;
        for (SkillVector::const_iterator s = everything.begin(); s != everything.end() && index < 4; ++s)
        {
            if (!*s)
                continue;
            const SkillObject::SkillVector &prerequisites = (*s)->getPrerequisiteSkills();
            for (SkillObject::SkillVector::const_iterator p = prerequisites.begin(); p != prerequisites.end(); ++p)
            {
                if (index > 3)
                    break;
                if (*p == masterBox)
                {
                    if (const SkillObject *const owner = findProfession(*s))
                    {
                        updateText(*m_textNext[index], owner, index == 0);
                        ++index;
                    }
                    else
                        Warning("could not find profession for master pre req [%s]", (*s)->getSkillName().c_str());
                }
            }
        }
    }
    for (int r = 0; r < rows; ++r)
    {
        const SkillObject *const last = grid[r][getBoxCount(m_graphType, r) - 1];
        if (!last)
            continue;
        int index = 0;
        for (SkillVector::const_iterator s = everything.begin(); s != everything.end() && index < cs_maxDisciplineTexts; ++s)
        {
            if (!*s || *s == masterBox)
                continue;
            const SkillObject::SkillVector &prerequisites = (*s)->getPrerequisiteSkills();
            for (SkillObject::SkillVector::const_iterator p = prerequisites.begin(); p != prerequisites.end(); ++p)
                if (*p == last)
                {
                    if (const SkillObject *const owner = findProfession(*s))
                    {
                        updateText(*m_textDisciplineNext[r][index], owner, index == 0);
                        ++index;
                        break;
                    }
                    Warning("could not find profession for master pre req [%s]", (*s)->getSkillName().c_str());
                }
        }
    }
    onSelectedSkillChanged(CuiSkillManager::getSelectedSkill());
}

void SwgCuiSkills2ProfessionGraph::updateText(UIText &text, const SkillObject *skill, bool first)
{
    if (!skill)
    {
        text.SetVisible(false);                                                     // vtable +0xb4
        return;
    }
    text.SetVisible(true);
    text.SetName(skill->getSkillName());
    Unicode::String name;
    CuiSkillManager::localizeSkillName(*skill, name);
    Unicode::String label;
    if (first)
        label = CuiStringIdsSkill::skill_to_prefix().localize() + name;
    else
        label = name;
    text.SetLocalText(label);
    text.SetOpacity(1.0f);                                                          // [+0x1c] = 0x3f800000
    text.SetVisible(true);
    Unicode::String tooltip;
    CuiStringVariablesManager::process(CuiStringIdsSkill::tooltip_skill_link_prose(), name, Unicode::String(), Unicode::String(), tooltip);
    text.SetLocalTooltip(tooltip);
}

void SwgCuiSkills2ProfessionGraph::updateBox(UIButton &button, UIPage &bar, const SkillObject *skill)
{
    CuiManagersHost &game = CuiManagersHost::get();
    if (!skill || !game.hasPlayerCreature())
    {
        button.SetText(UIString());
        button.SetLocalTooltip(UIString());
        button.SetStyle(m_styleUnavailable);
        button.SetEnabled(false);
        bar.SetVisible(false);
    }
    else
    {
        if (skill->getGraphType() != m_graphType)
            return;

        // the label: the localized name, the first ':' turned into a line break
        Unicode::String label;
        CuiSkillManager::localizeSkillName(*skill, label);
        const size_t colon = label.find(static_cast<Unicode::String::value_type>(':'));
        if (colon != Unicode::String::npos)
            label[colon] = static_cast<Unicode::String::value_type>('\n');
        button.SetText(label);

        // the tooltip: [title,] description, blank line, skill points, [experience requirements]
        Unicode::String tooltip;
        if (skill->isTitle())
        {
            Unicode::String title;
            CuiSkillManager::localizeSkillTitle(skill->getSkillName(), title);
            tooltip = SwgCuiCharacterUtil::widen("\\#pcontrast1 (") + title + SwgCuiCharacterUtil::widen(")\\#.\n\n");
        }
        Unicode::String description;
        CuiSkillManager::localizeSkillDescription(*skill, description);
        tooltip += description;
        tooltip.push_back(static_cast<Unicode::String::value_type>('\n'));
        tooltip.push_back(static_cast<Unicode::String::value_type>('\n'));
        const bool owned = game.playerHasSkill(skill);
        Unicode::String points;
        CuiSkillManager::formatSkillPointsDescription(*skill, points, owned);
        tooltip += points;
        tooltip.push_back(static_cast<Unicode::String::value_type>('\n'));
        if (!owned)
        {
            CuiSkillManager::StringVector requirements;
            CuiSkillManager::formatSkillExpDescriptions(*skill, requirements, true, true);
            for (CuiSkillManager::StringVector::const_iterator i = requirements.begin(); i != requirements.end(); ++i)
            {
                tooltip += *i;
                tooltip.push_back(static_cast<Unicode::String::value_type>('\n'));
            }
        }
        button.SetLocalTooltip(tooltip);
        button.SetName(skill->getSkillName());
        bar.SetVisible(false);

        if (owned)
        {
            button.SetStyle(m_styleAcquired);
            button.SetEnabled(true);
        }
        else
        {
            const bool prerequisitesOwned = CuiSkillManager::arePrerequisiteSkillsOwned(*skill);
            button.SetStyle(m_styleUnavailable);
            const UIBaseObject::UIObjectList &children = bar.GetChildrenRef();
            if (prerequisitesOwned && !children.empty())
            {
                UIWidget *const fill = static_cast<UIWidget *>(children.front());   // the first child
                const SkillObject::ExperiencePair *const requirement = skill->getPrerequisiteExperience();
                if (requirement)
                {
                    const int barHeight = bar.GetSize().y;                          // bar +0x38
                    const int cost = requirement->second.first;
                    if (cost > 0)
                    {
                        int current = 0;
                        if (!game.getPlayerExperience(requirement->first, current))
                            current = 0;
                        bar.SetVisible(true);
                        if (cost <= current)
                        {
                            fill->SetHeight(barHeight);                             // vtable +0x80
                            fill->SetColor(UIColor::green, false);
                            fill->SetLocation(UIPoint(fill->GetLocation().x, 0), false);
                            button.SetEnabled(true);
                            button.Link();                                          // vtable +0x68
                            return;
                        }
                        const int height = SwgCuiCharacterUtil::ftolMulDiv(current, barHeight, cost);   // fild; fimul; fidiv; __ftol
                        fill->SetHeight(height);
                        fill->SetLocation(UIPoint(fill->GetLocation().x, barHeight - height), false);
                        fill->SetColor(UIColor::yellow, false);
                    }
                }
            }
            button.SetEnabled(true);
        }
    }
    button.Link();                                                                  // vtable +0x68
}

void SwgCuiSkills2ProfessionGraph::checkRelayout()
{
    const UISize &size = getPage().GetSize();                                       // page +0x34 / +0x38
    if (size.x == m_lastPageSize.x && size.y == m_lastPageSize.y)
        return;
    m_lastPageSize = size;
    relayout();
}

void SwgCuiSkills2ProfessionGraph::relayout()
{
    getPage().ForcePackChildren();
    const UIPoint pageLocation = getPage().GetWorldLocation();
    const int originX = pageLocation.x - 2;
    const int originY = pageLocation.y - 2;
    const int rows = getRowCount(m_graphType);
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < getBoxCount(m_graphType, r); ++c)
        {
            UIButton *const button = m_boxes[r][c];
            UIPage *const bar = m_bars[r][c];
            bar->SetHeight(button->GetSize().y - 8);                                // vtable +0x80
            const UIPoint buttonLocation = button->GetWorldLocation();
            bar->SetLocation(UIPoint(buttonLocation.x - originX, buttonLocation.y - originY), false);
        }
    m_barNovice->SetHeight(m_buttonNovice->GetSize().y - 8);
    {
        const UIPoint location = m_buttonNovice->GetWorldLocation();
        m_barNovice->SetLocation(UIPoint(location.x - originX, location.y - originY), false);
    }
    m_barMaster->SetHeight(m_buttonMaster->GetSize().y - 8);
    {
        const UIPoint location = m_buttonMaster->GetWorldLocation();
        m_barMaster->SetLocation(UIPoint(location.x - originX, location.y - originY), false);
    }
}
