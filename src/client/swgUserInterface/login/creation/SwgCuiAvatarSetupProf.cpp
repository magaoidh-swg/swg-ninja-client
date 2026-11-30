// SwgCuiAvatarSetupProf.cpp -- see SwgCuiAvatarSetupProf.h.
#include "SwgCuiAvatarSetupProf.h"

#include "CuiLoginManager.h"
#include "Fatal.h"
#include "SwgCuiAvatarCreationHelper.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCreationUtil.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "UIButton.h"
#include "UIComboBox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITable.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UIUtils.h"

#include <algorithm>
#include <string>

namespace
{
    SwgCuiCreationHost::Services &host() { return SwgCuiCreationHost::services(); }

    const char *const kSharedHumanMale = "object/creature/player/shared_human_male.iff";
    const char *const kJedi = "jedi";
    const char *const kAcceptGroup = "accept";
    const char *const kRejectGroup = "reject";
    const UILowerString &localDescProperty()
    {
        static const UILowerString property("localdesc");
        return property;
    }
}

SwgCuiAvatarSetupProf::SwgCuiAvatarSetupProf(UIPage &page)
: CuiMediator("SwgCuiAvatarSetupProf", page),
  UIEventCallback(),
  m_buttonBack(nullptr),
  m_buttonNext(nullptr),
  m_combo(nullptr),
  m_pageDescription(nullptr),
  m_textDescription(nullptr),
  m_pageSkills(nullptr),
  m_textSkills(nullptr),
  m_listSkills(nullptr),
  m_pageAttributes(nullptr),
  m_textAttributes(nullptr),
  m_tableAttributes(nullptr),
  m_viewer(nullptr),
  m_selectedIndex(0),
  m_creatures(),
  m_turntable(nullptr),
  m_lastSelectedAttribute(0),
  m_transitionFinished(false)
{
    getCodeDataObject(TUIButton, m_buttonBack, "buttonBack", false);
    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);
    getCodeDataObject(TUIComboBox, m_combo, "combo", false);
    getCodeDataObject(TUIPage, m_pageDescription, "pageDescription", false);
    getCodeDataObject(TUIText, m_textDescription, "textDescription", false);
    getCodeDataObject(TUIPage, m_pageSkills, "pageSkills", false);
    getCodeDataObject(TUIText, m_textSkills, "textSkills", false);
    getCodeDataObject(TUIList, m_listSkills, "listSkills", false);
    getCodeDataObject(TUIPage, m_pageAttributes, "pageAttributes", false);
    getCodeDataObject(TUIText, m_textAttributes, "textAttributes", false);
    getCodeDataObject(TUITable, m_tableAttributes, "tableAttributes", false);
    getCodeDataObject(TUIWidget, m_viewer, "viewer", false);

    if (host().viewerSetCameraLodBias)
        host().viewerSetCameraLodBias(m_viewer, 10.0f);
    if (host().viewerSetCameraLodBiasOverride)
        host().viewerSetCameraLodBiasOverride(m_viewer, true);
    if (host().viewerSetCameraPitch)
        host().viewerSetCameraPitch(m_viewer, 0.3f);
    m_turntable = SwgCuiCreationUtil::turntableCreate(m_viewer);

    m_textAttributes->SetPreLocalized(true);
    m_textSkills->SetPreLocalized(true);
    m_textDescription->SetPreLocalized(true);

    registerMediatorObject(*m_buttonBack, true);
    registerMediatorObject(*m_buttonNext, true);
    registerMediatorObject(*m_combo, true);
    registerMediatorObject(*m_pageDescription, true);
    registerMediatorObject(*m_textDescription, true);
    registerMediatorObject(*m_pageSkills, true);
    registerMediatorObject(*m_listSkills, true);
    registerMediatorObject(*m_pageAttributes, true);
    registerMediatorObject(*m_tableAttributes, true);
    registerMediatorObject(*m_viewer, true);
    registerMediatorObject(getPage(), true);
}

SwgCuiAvatarSetupProf::~SwgCuiAvatarSetupProf()
{
    SwgCuiCreationUtil::turntableDestroy(m_turntable);
    m_turntable = nullptr;
    m_creatures.clear();
    m_buttonBack = nullptr;
    m_buttonNext = nullptr;
    m_combo = nullptr;
    m_pageDescription = nullptr;
    m_textDescription = nullptr;
    m_pageSkills = nullptr;
    m_textSkills = nullptr;
    m_listSkills = nullptr;
    m_pageAttributes = nullptr;
    m_textAttributes = nullptr;
    m_tableAttributes = nullptr;
    m_viewer = nullptr;
}

void SwgCuiAvatarSetupProf::removeCreaturesFromViewer()
{
    for (size_t i = 0; i < m_creatures.size(); ++i)
        if (m_creatures[i])
            SwgCuiCreationUtil::viewerRemoveObject(m_viewer, m_creatures[i]);
    m_creatures.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarSetupProf::performActivate()
{
    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);

    const std::string lastProfession = SwgCuiAvatarCreationHelper::getProfession();
    void *current = SwgCuiAvatarCreationHelper::getCreature();
    if (!current)
    {
        current = host().createCreature ? host().createCreature(kSharedHumanMale) : nullptr;
        SwgCuiAvatarCreationHelper::setCreature(current);
    }

    if (current)
    {
        UIDataSource *comboDataSource = m_combo->GetDataSource();
        if (!comboDataSource)
        {
            m_combo->SetDataSource(new UIDataSource);
            comboDataSource = m_combo->GetDataSource();
        }
        comboDataSource->Clear();

        const std::vector<std::string> professions = host().getProfessionNames ? host().getProfessionNames() : std::vector<std::string>();
        if (!host().getProfessionNames)
            SwgCuiCreationHost::unimplemented("SwgCuiAvatarSetupProf::performActivate: PlayerCreationManager::getProfessionVector (SwgCuiCreationHost::Services::getProfessionNames)");
        if (professions.empty())
            Warning("No professions available");

        int numProfessions = 0;
        if (CuiLoginManager::canCreateRegularCharacter())
            numProfessions += static_cast<int>(professions.size()) - 1;
        m_creatures.reserve(static_cast<size_t>(std::max(numProfessions, 0)));

        int indexSelection = 0;
        SwgCuiAvatarCreationHelper::CreatureVector cv;
        SwgCuiAvatarCreationHelper::getCreaturesFromPool(cv, static_cast<int>(professions.size()));
        if (professions.size() == cv.size())
        {
            int index = 0;
            for (size_t p = 0; p < professions.size(); ++p, ++index)
            {
                const std::string &professionName = professions[p];
                if (professionName == kJedi)
                {
                    --index;                                                        // prevent the index from incrementing on this loop
                    continue;
                }
                if (lastProfession == professionName)
                    indexSelection = index;
                const bool skillExists = host().professionSkillExists ? host().professionSkillExists(professionName) : true;
                if (skillExists)
                {
                    UIData *const data = new UIData;
                    data->SetName(professionName);
                    data->SetProperty(UIList::DataProperties::LOCALTEXT,
                                      SwgCuiLoginUtil::toUIString(host().localizeSkillName ? host().localizeSkillName(professionName) : Unicode::narrowToWide(professionName)));
                    comboDataSource->AddChild(data);
                    void *const duplicate = cv[static_cast<size_t>(index)];
                    if (duplicate)
                    {
                        if (host().setupPlayer)
                            host().setupPlayer(duplicate, professionName);          // PlayerCreationManagerClient::setupPlayer
                        else
                            SwgCuiCreationHost::unimplemented("SwgCuiAvatarSetupProf::performActivate: PlayerCreationManagerClient::setupPlayer (SwgCuiCreationHost::Services::setupPlayer)");
                        SwgCuiCreationUtil::viewerAddObject(m_viewer, duplicate);
                    }
                    m_creatures.push_back(duplicate);
                }
                else
                    Warning("Unable to find profession: [%s] for profession selection", professionName.c_str());
                m_combo->SetSelectedIndex(indexSelection, true);
            }
        }
    }

    SwgCuiCreationUtil::turntableArrange(m_turntable);
    SwgCuiCreationUtil::turntableTurnTo(m_turntable, -1, false);
    updateProfessionInfo(false);
    m_listSkills->SelectRow(0);
    m_tableAttributes->SelectRow(-1);
    UITableModelDefault *const model = dynamic_cast<UITableModelDefault *>(m_tableAttributes->GetTableModel());
    if (model)
    {
        m_tableAttributes->SelectRow(model->GetVisualDataRowIndex(static_cast<int>(m_lastSelectedAttribute)));
        OnGenericSelectionChanged(m_tableAttributes);
    }
    m_transitionFinished = false;
    m_viewer->SetVisible(false);                                                    // vtable +0xb4
    setIsUpdating(true);
}

void SwgCuiAvatarSetupProf::performDeactivate()
{
    setIsUpdating(false);
    setPointerInputActive(false);
    setKeyboardInputActive(false);
    setInputToggleActive(true);
    for (size_t i = 0; i < m_creatures.size(); ++i)
        SwgCuiCreationUtil::viewerRemoveObject(m_viewer, m_creatures[i]);          // the original does not skip null entries
    m_creatures.clear();
    SwgCuiCreationUtil::viewerSetPaused(m_viewer, true);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarSetupProf::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonBack)
    {
        removeCreaturesFromViewer();
        SwgCuiLoginHost::startTransition("AvatarSetupProf", "AvatarCustomize");
    }
    else if (context == m_buttonNext)
        SwgCuiLoginHost::startTransition("AvatarSetupProf", "AvatarSummary");
}

bool SwgCuiAvatarSetupProf::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == m_viewer)
    {
        if (msg.Type == UIMessage::LeftMouseDown)
        {
            void *const object = SwgCuiCreationUtil::viewerGetObjectAt(m_viewer, msg.MouseCoords.x, msg.MouseCoords.y);
            if (object)
            {
                const std::vector<void *>::iterator found = std::find(m_creatures.begin(), m_creatures.end(), object);
                if (found != m_creatures.end())
                    m_combo->SetSelectedIndex(static_cast<long>(found - m_creatures.begin()), true);
                return false;
            }
        }
    }
    else if (context == &getPage())
    {
        if (msg.Type == UIMessage::KeyDown)
        {
            if (msg.Keystroke == UIMessage::RightArrow)
            {
                const int itemCount = m_combo->GetItemCount();
                long index = m_combo->GetSelectedIndex() - 1;
                if (index < 0)
                    index = itemCount - 1;
                m_combo->SetSelectedIndex(index, true);
                return false;
            }
            if (msg.Keystroke == UIMessage::LeftArrow)
            {
                const int itemCount = m_combo->GetItemCount();
                long index = m_combo->GetSelectedIndex() + 1;
                if (index >= itemCount)
                    index = 0;
                m_combo->SetSelectedIndex(index, true);
                return false;
            }
        }
    }
    return true;
}

void SwgCuiAvatarSetupProf::OnShow(UIWidget *context)
{
    if (context == m_pageDescription)
        updateProfessionInfo(false);
    else if (context == m_pageSkills)
        OnGenericSelectionChanged(m_listSkills);
    else if (context == m_pageAttributes)
        OnGenericSelectionChanged(m_tableAttributes);
}

void SwgCuiAvatarSetupProf::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_combo)
    {
        updateProfessionInfo(true);
    }
    else if (context == m_listSkills)
    {
        const UIData *const data = m_listSkills->GetDataAtRow(m_listSkills->GetLastSelectedRow());
        if (data)
        {
            Unicode::String localDesc;
            if (host().localizeSkillDescription)
                localDesc = host().localizeSkillDescription(data->GetName());
            m_textSkills->SetLocalText(SwgCuiLoginUtil::toUIString(localDesc));
        }
    }
    else if (context == m_tableAttributes)
    {
        const UITableModelDefault *const model = dynamic_cast<UITableModelDefault *>(m_tableAttributes->GetTableModel());
        if (model)
        {
            const long rowVis = m_tableAttributes->GetLastSelectedRow();
            m_lastSelectedAttribute = model->GetLogicalDataRowIndex(static_cast<int>(rowVis));
            const UIData *const data = model->GetCellDataVisual(static_cast<int>(rowVis), 0);
            if (data)
            {
                UIString localDesc;
                data->GetProperty(localDescProperty(), localDesc);
                m_textAttributes->SetLocalText(localDesc);
            }
            else
                m_textAttributes->SetLocalText(UIString());
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarSetupProf::updateProfessionInfo(bool playSound)
{
    const int oldSelectedIndex = m_selectedIndex;
    m_selectedIndex = static_cast<int>(std::max(0L, m_combo->GetSelectedIndex()));
    const UIData *const data = m_combo->GetDataAtIndex(m_selectedIndex);
    const UIData *const oldData = m_combo->GetDataAtIndex(oldSelectedIndex);
    const std::string profession = data ? data->GetName() : std::string();
    const std::string oldProfession = oldData ? oldData->GetName() : std::string();
    SwgCuiAvatarCreationHelper::setProfession(profession);

    if (!(m_selectedIndex < static_cast<int>(m_creatures.size()) && oldSelectedIndex < static_cast<int>(m_creatures.size())))
        return;
    void *const creature = m_creatures[static_cast<size_t>(m_selectedIndex)];
    if (!creature)
    {
        Warning("no creature");
        return;
    }
    SwgCuiAvatarCreationHelper::setCreature(creature);
    SwgCuiCreationUtil::turntableTurnTo(m_turntable, m_selectedIndex, playSound);
    std::string emote;
    if (host().findRandomEmote && host().findRandomEmote(kAcceptGroup, profession, emote) && host().playEmote)
        host().playEmote(creature, emote);

    if (oldSelectedIndex >= 0 && oldSelectedIndex != m_selectedIndex)
    {
        void *const oldCreature = m_creatures[static_cast<size_t>(oldSelectedIndex)];
        if (oldCreature)
        {
            std::string oldEmote;
            if (host().findRandomEmote && host().findRandomEmote(kRejectGroup, oldProfession, oldEmote) && host().playEmote)
                host().playEmote(oldCreature, oldEmote);
        }
    }

    Unicode::String description;
    if (host().localizeSkillDescription)
        description = host().localizeSkillDescription(SwgCuiAvatarCreationHelper::getProfession());
    m_textDescription->SetLocalText(SwgCuiLoginUtil::toUIString(description));

    // ---- the starting skills ----------------------------------------------------------------------------------------------------------------------------
    {
        UIDataSource *dataSource = m_listSkills->GetDataSource();
        if (!dataSource)
        {
            m_listSkills->SetDataSource(new UIDataSource);
            dataSource = m_listSkills->GetDataSource();
        }
        dataSource->Clear();
        const std::vector<std::string> skills = host().getSkillNames ? host().getSkillNames(creature) : std::vector<std::string>();      // creature +0x604
        for (size_t i = 0; i < skills.size(); ++i)
        {
            UIData *const skillData = new UIData;
            skillData->SetName(skills[i]);                                          // skill name
            skillData->SetProperty(UIList::DataProperties::LOCALTEXT,
                                   SwgCuiLoginUtil::toUIString(host().localizeSkillName ? host().localizeSkillName(skills[i]) : Unicode::narrowToWide(skills[i])));
            dataSource->AddChild(skillData);
        }
        m_listSkills->SelectRow(0);
    }

    // ---- the attributes ---------------------------------------------------------------------------------------------------------------------------------
    UITableModelDefault *const model = dynamic_cast<UITableModelDefault *>(m_tableAttributes->GetTableModel());
    if (model)
    {
        UITable::FloatVector proportions;
        m_tableAttributes->GetColumnWidthProportions(proportions);
        m_tableAttributes->SetTableModel(nullptr);
        for (int i = 0; i < 9; ++i)                                                 // PlayerCreationManager::cms_numberOfAttributes
        {
            const int value = host().getAttribute ? host().getAttribute(creature, i) : 0;       // creature +0x410 + 4 * i
            UIWidget *displayWidget = nullptr;
            model->GetValueAtWidget(i, 2, displayWidget);                           // vtable +0x80
            UIData *const cellData = model->GetCellDataLogical(i, 1);
            if (cellData)
            {
                UIString str;
                UIUtils::FormatLong(str, value);
                cellData->SetProperty(UITableModelDefault::DataProperties::Value, str);
            }
            if (displayWidget)
            {
                UIString str;
                UIUtils::FormatLong(str, value);
                displayWidget->SetProperty(UITableModel::DataProperties::WidgetValue, str);
                UIWidget *const valueWidget = dynamic_cast<UIWidget *>(displayWidget->GetChild("value"));
                if (valueWidget)
                    valueWidget->SetWidth((displayWidget->GetWidth() * value) / 1000);
            }
        }
        m_tableAttributes->SetTableModel(model);
        m_tableAttributes->RestoreColumnWidthProportions(proportions);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarSetupProf::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (m_transitionFinished)
        return;
    bool finished = true;
    float radius = 0.0f;
    for (size_t i = 0; i < m_creatures.size(); ++i)
    {
        void *const creature = m_creatures[i];
        const bool available = SwgCuiAvatarCreationHelper::areAllDetailLevelsAvailable(creature);
        if (!available || !finished)
            finished = false;
        else
        {
            finished = true;
            const float myRadius = host().getAppearanceSphereRadius ? host().getAppearanceSphereRadius(creature) : 0.0f;
            radius = std::max(radius, myRadius);
        }
    }
    if (!finished)
        return;
    SwgCuiCreationUtil::turntableArrange(m_turntable);
    SwgCuiCreationUtil::turntableTurnTo(m_turntable, -1, false);
    SwgCuiCreationUtil::viewerSetCameraLookAt(m_viewer, 0.0f, radius, 0.0f);
    SwgCuiCreationUtil::viewerSetPaused(m_viewer, false);
    m_viewer->SetVisible(true);                                                     // vtable +0xb4
    UITableModelDefault *const model = dynamic_cast<UITableModelDefault *>(m_tableAttributes->GetTableModel());
    if (model)
    {
        m_tableAttributes->SelectRow(model->GetVisualDataRowIndex(static_cast<int>(m_lastSelectedAttribute)));
        OnGenericSelectionChanged(m_tableAttributes);
    }
    SwgCuiCreationUtil::viewerRefreshZoom(m_viewer);
    m_transitionFinished = true;
    SwgCuiLoginHost::signalTransitionReady("AvatarSetupProf");
}
