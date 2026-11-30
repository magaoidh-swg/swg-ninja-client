// SwgCuiSkills2Profession.cpp -- see SwgCuiSkills2Profession.h.
#include "SwgCuiSkills2Profession.h"

#include "Command.h"
#include "CommandTable.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "CuiManagersHost.h"
#include "CuiSkillManager.h"
#include "DraftSchematicGroupManager.h"
#include "DraftSchematicInfo.h"
#include "DraftSchematicManager.h"
#include "Fatal.h"
#include "ObjectTemplateList.h"
#include "PlayerObject.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "SwgCuiCharacterHost.h"
#include "SwgCuiCharacterMessages.h"
#include "SwgCuiCharacterTable.h"
#include "SwgCuiCharacterUtil.h"
#include "SwgCuiSkills2ProfessionGraph.h"
#include "Transceiver.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIData.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace
{
    // the page names of the five graph layouts (pointer table, entries 1 .. 5)
    const char *const cs_graphPageNames[6] = {"", "pageGraph1x4", "pageGraph2x4", "pageGraph3x4", "pageGraph4x4", "pageGraphPyramid"};

    const int cs_maxSkillPoints = 250;                  // CreatureObject::getMaxSkillPoints (mov eax, 0xfa)

    // 0 -- the first eight characters equal "private_" without regard to case
    bool startsWithPrivate(const std::string &name)
    {
        static const char *const prefix = "private_";
        for (size_t i = 0; i < 8; ++i)
        {
            const unsigned char a = i < name.size() ? static_cast<unsigned char>(name[i]) : 0;
            if (std::tolower(a) != std::tolower(static_cast<unsigned char>(prefix[i])))
                return false;
            if (a == 0)
                return true;
        }
        return true;
    }

    // fild numerator; fdiv dword [total as float]; fstp dword: the ratios of the skill point bars are stored as floats.  The total was converted with
    // fild qword (an unsigned 32 bit value with a zero high dword) and stored as a float first; the quotient is rounded to the precision of the control word.
    float pointsRatio(double numerator, unsigned int denominator)
    {
        const double total = static_cast<double>(static_cast<float>(static_cast<double>(denominator)));   // fild qword; fstp dword [ebp-0x14]
        const double q = X87::precision24() ? X87::div24(numerator, total) : numerator / total;
        return static_cast<float>(q);
    }

    // fld width(float); fmul ratio(float); __ftol -- the product is rounded to the precision of the control word (24 bits in the retail client)
    int barWidth(int width, float ratio)
    {
        X87::Rounder r;
        return SwgCuiCharacterUtil::ftolTruncate(r(static_cast<double>(static_cast<float>(width)) * static_cast<double>(ratio)));
    }
}

SwgCuiSkills2Profession::SwgCuiSkills2Profession(UIPage &page)
: CuiMediator("SwgCuiSkills2Profession", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_textProfName(nullptr),
  m_textSkillName(nullptr),
  m_tableSkillMods(nullptr),
  m_tableCommands(nullptr),
  m_buttonSurrender(nullptr),
  m_pageLearningCost(nullptr),
  m_pageLearningRecover(nullptr),
  m_pageLearningCurrent(nullptr),
  m_textSurrender(nullptr),
  m_textAcquire(nullptr),
  m_textSkillPoints(nullptr),
  m_textExpRequired(nullptr),
  m_iconPathDraftGranted(),
  m_iconPathDraftRevoked(),
  m_barExp(nullptr),
  m_graphType(4)                                                                    // mov [esi+0xf0], 4 (the 4x4 graph until a profession says otherwise)
{
    for (int i = 0; i < 6; ++i)
        m_graphs[i] = nullptr;

    for (int type = 1; type < 6; ++type)                                            // one graph mediator per layout
    {
        UIPage *graphPage = nullptr;
        getCodeDataObject(TUIPage, graphPage, cs_graphPageNames[type], false);
        m_graphs[type] = new SwgCuiSkills2ProfessionGraph(*graphPage, type);
        m_graphs[type]->fetch();
    }

    getCodeDataObject(TUIText, m_textProfName, "textProfName", false);
    getCodeDataObject(TUIText, m_textSkillName, "textSkillName", false);
    getCodeDataObject(TUITable, m_tableSkillMods, "tableSkillMods", false);
    getCodeDataObject(TUITable, m_tableCommands, "tableCommands", false);
    getCodeDataObject(TUIButton, m_buttonSurrender, "buttonSurrender", false);
    getCodeDataObject(TUIPage, m_pageLearningCost, "pageLearningCost", false);
    getCodeDataObject(TUIPage, m_pageLearningRecover, "pageLearningRecover", false);
    getCodeDataObject(TUIPage, m_pageLearningCurrent, "pageLearningCurrent", false);
    getCodeDataObject(TUIText, m_textSurrender, "textSurrender", false);
    getCodeDataObject(TUIText, m_textAcquire, "textAcquire", false);
    getCodeDataObject(TUIText, m_textSkillPoints, "textSkillPoints", false);
    getCodeDataObject(TUIText, m_textExpRequired, "textExpRequired", false);
    getCodeDataObject(TUIPage, m_barExp, "barExp", false);

    // the draft schematic icons (vtable slot 13 of the code data: GetProperty); the original resolves both paths as image styles and drops the result
    if (const UIBaseObject *const codeData = getCodeData())
    {
        codeData->GetProperty(UILowerString("iconPathDraftGranted"), m_iconPathDraftGranted);
        codeData->GetProperty(UILowerString("iconPathDraftRevoked"), m_iconPathDraftRevoked);
    }
    getPage().GetObjectFromPath(m_iconPathDraftGranted, TUIImageStyle);
    getPage().GetObjectFromPath(m_iconPathDraftRevoked, TUIImageStyle);

    m_textSurrender->SetPreLocalized(true);
    m_textAcquire->SetPreLocalized(true);
    m_textSkillPoints->SetPreLocalized(true);
    m_textExpRequired->SetPreLocalized(true);
    m_textProfName->SetPreLocalized(true);
    m_textSkillName->SetPreLocalized(true);

    updateSkillMods();
    updateCommands();
    registerMediatorObject(*m_buttonSurrender, true);
}

SwgCuiSkills2Profession::~SwgCuiSkills2Profession()
{
    delete m_callback;
    m_callback = nullptr;
    for (int type = 1; type < 6; ++type)
    {
        if (m_graphs[type])
            m_graphs[type]->release();
        m_graphs[type] = nullptr;
    }
}

void SwgCuiSkills2Profession::performActivate()
{
    m_callback->connect(*this, &SwgCuiSkills2Profession::onSelectedSkillChanged, static_cast<CuiSkillManager::Messages::SelectedSkillChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSkills2Profession::onSelectedProfessionChanged, static_cast<CuiSkillManager::Messages::SelectedProfessionChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSkills2Profession::onSkillsChanged, static_cast<CreatureObject::Messages::SkillsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSkills2Profession::onExperienceChanged, static_cast<SwgCuiCharacterMessages::ExperienceChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSkills2Profession::onJediStateChanged, static_cast<SwgCuiCharacterMessages::JediStateChanged *>(nullptr));

    if (m_graphType != 0)
    {
        SwgCuiSkills2ProfessionGraph *const graph = (m_graphType >= 1 && m_graphType <= 5) ? m_graphs[m_graphType] : nullptr;
        if (!graph)
            Warning("Bad graph in activate");
        else if (!graph->isActive())                                                // states & 0x800
        {
            graph->activate(nullptr);
            onSelectedSkillChanged(CuiSkillManager::getSelectedSkill());
            onSelectedProfessionChanged(CuiSkillManager::getSelectedProfession());
        }
    }
}

void SwgCuiSkills2Profession::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiSkills2Profession::onSelectedSkillChanged, static_cast<CuiSkillManager::Messages::SelectedSkillChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSkills2Profession::onSelectedProfessionChanged, static_cast<CuiSkillManager::Messages::SelectedProfessionChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSkills2Profession::onSkillsChanged, static_cast<CreatureObject::Messages::SkillsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSkills2Profession::onExperienceChanged, static_cast<SwgCuiCharacterMessages::ExperienceChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSkills2Profession::onJediStateChanged, static_cast<SwgCuiCharacterMessages::JediStateChanged *>(nullptr));

    if (m_graphType != 0)
    {
        SwgCuiSkills2ProfessionGraph *const graph = (m_graphType >= 1 && m_graphType <= 5) ? m_graphs[m_graphType] : nullptr;
        if (!graph)
            Warning("Bad graph in deactivate");
        else if (graph->isActive())
            graph->deactivate();
    }
}

void SwgCuiSkills2Profession::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonSurrender)
        CuiSkillManager::surrenderSelectedSkill(false);
}

void SwgCuiSkills2Profession::onSkillsChanged(const CreatureObject &creature)
{
    if (CuiManagersHost::get().isPlayer(&creature))
    {
        onSelectedSkillChanged(CuiSkillManager::getSelectedSkill());
        onSelectedProfessionChanged(CuiSkillManager::getSelectedProfession());
    }
    if (m_graphType != 0 && m_graphs[m_graphType] && m_graphs[m_graphType]->isActive())
        m_graphs[m_graphType]->onSkillsChanged(creature);
}

void SwgCuiSkills2Profession::onExperienceChanged(const PlayerObject &player)
{
    if (CuiManagersHost::get().isPlayerObject(&player))
    {
        onSelectedSkillChanged(CuiSkillManager::getSelectedSkill());
        onSelectedProfessionChanged(CuiSkillManager::getSelectedProfession());
    }
}

void SwgCuiSkills2Profession::onJediStateChanged(const PlayerObject &player)
{
    if (CuiManagersHost::get().isPlayerObject(&player))
        onSelectedProfessionChanged(CuiSkillManager::getSelectedProfession());
    if (m_graphType != 0 && m_graphs[m_graphType] && m_graphs[m_graphType]->isActive())
        m_graphs[m_graphType]->onExperienceChanged(player);
}

void SwgCuiSkills2Profession::onSelectedProfessionChanged(const std::string &professionName)
{
    if (professionName.empty())
    {
        if (m_graphType != 0 && m_graphs[m_graphType] && m_graphs[m_graphType]->isActive())
            m_graphs[m_graphType]->deactivate();
        m_graphType = 0;
        SwgCuiCharacterUtil::clearText(*m_textProfName);
        return;
    }

    Unicode::String localized;
    CuiSkillManager::localizeSkillName(professionName, localized);
    m_textProfName->SetLocalText(localized);
    const SkillObject *const profession = SkillManager::getInstance().getSkill(professionName);
    if (!profession)
        return;

    const int type = profession->getGraphType();
    if (type != m_graphType)
    {
        if (m_graphs[m_graphType] == nullptr)
            Warning("null pointer in SwgCuiSkills2Profession::onSelectedProfessionChanged");
        if (type >= 1 && type <= 5 && m_graphs[type])
            m_graphs[type]->activate(nullptr);
        if (m_graphType != 0 && m_graphs[m_graphType] && m_graphs[m_graphType]->isActive())
            m_graphs[m_graphType]->deactivate();
        m_graphType = type;
        return;
    }
    m_graphs[m_graphType]->onSelectedProfessionChanged(CuiSkillManager::getSelectedProfession());
}

void SwgCuiSkills2Profession::onSelectedSkillChanged(const std::string &skillName)
{
    SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
    CuiManagersHost &game = CuiManagersHost::get();

    if (skillName.empty())
        SwgCuiCharacterUtil::clearText(*m_textSkillName);
    else
    {
        Unicode::String localized;
        CuiSkillManager::localizeSkillName(skillName, localized);
        m_textSkillName->SetLocalText(localized);
    }
    updateSkillMods();
    updateCommands();

    m_textSurrender->SetVisible(false);                                             // vtable +0xb4
    m_textAcquire->SetVisible(false);
    m_textExpRequired->SetVisible(false);
    m_barExp->SetVisible(false);
    m_buttonSurrender->SetEnabled(false);
    m_pageLearningCost->SetEnabled(false);
    m_pageLearningRecover->SetEnabled(false);

    if (!game.hasPlayerCreature())                                                  // je -- return, the graph is not told either
        return;
    {
        const int total = cs_maxSkillPoints;
        const int remaining = total - host.getTotalSkillPoints();
        // both are converted with fild qword over an unsigned dword and a zero high dword
        const float ratio = pointsRatio(static_cast<double>(static_cast<unsigned int>(remaining)), static_cast<unsigned int>(total));
        const UIWidget *const currentParent = m_pageLearningCurrent->GetParentWidget();
        const int parentWidth = currentParent ? currentParent->GetSize().x : 0;
        m_pageLearningCurrent->SetWidth(barWidth(parentWidth, ratio));              // vtable +0x7c
        m_textSkillPoints->SetLocalText(SwgCuiCharacterUtil::formatInt("%d/%d", remaining, total));   // "%d/%d" (remaining, total)

        const SkillObject *const skill = SkillManager::getInstance().getSkill(skillName);
        if (skill)
        {
            const float costRatio = pointsRatio(static_cast<double>(skill->getPointsRequired()), static_cast<unsigned int>(total));   // fild dword (signed)
            const int currentWidth = m_pageLearningCurrent->GetSize().x;            // +0x34, after the SetWidth above
            if (game.playerHasSkill(skill))
            {
                m_buttonSurrender->SetEnabled(true);
                Unicode::String text;
                CuiSkillManager::formatSkillPointsDescription(*skill, text, true);
                m_textSurrender->SetVisible(true);
                m_textSurrender->SetLocalText(text);
                m_pageLearningRecover->SetEnabled(true);
                m_pageLearningRecover->SetWidth(barWidth(parentWidth, costRatio));
                const UIPoint recoverLocation(currentWidth - m_pageLearningRecover->GetSize().x, m_pageLearningRecover->GetLocation().y);
                m_pageLearningRecover->SetLocation(recoverLocation, false);         // the refund bar hangs off the end of the bar of the points in use
            }
            else
            {
                Unicode::String text;
                CuiSkillManager::formatSkillPointsDescription(*skill, text, false);
                m_textAcquire->SetVisible(true);
                m_textAcquire->SetLocalText(text);

                CuiSkillManager::StringVector experience;
                CuiSkillManager::formatSkillExpDescriptions(*skill, experience, true, false);
                // je: without an experience requirement text the rest (surrender button, cost bar) is skipped and only the graph is told
                if (!experience.empty())
                {
                    m_textExpRequired->SetVisible(true);
                    m_textExpRequired->SetLocalText(experience.front());
                    if (CuiSkillManager::arePrerequisiteSkillsOwned(*skill))
                    {
                        const SkillObject::ExperiencePair *const requirement = skill->getPrerequisiteExperience();
                        if (requirement)
                        {
                            const UIWidget *const barParent = m_barExp->GetParentWidget();
                            const int barParentWidth = barParent ? barParent->GetSize().x : 0;
                            const int cost = requirement->second.first;
                            if (cost > 0)
                            {
                                int current = 0;
                                if (!game.getPlayerExperience(requirement->first, current))
                                    current = 0;
                                m_barExp->SetVisible(true);
                                if (current < cost)
                                {
                                    m_barExp->SetWidth(SwgCuiCharacterUtil::ftolMulDiv(current, barParentWidth, cost));   // fild; fimul; fidiv; __ftol
                                    m_barExp->SetColor(UIColor::yellow, false);
                                }
                                else
                                {
                                    m_barExp->SetWidth(barParentWidth);
                                    m_barExp->SetColor(UIColor::green, false);
                                }
                            }
                        }
                    }
                    m_buttonSurrender->SetEnabled(false);
                    m_pageLearningCost->SetEnabled(true);
                    m_pageLearningCost->SetWidth(barWidth(parentWidth, costRatio));
                    const UIPoint costLocation(currentWidth, m_pageLearningCost->GetLocation().y);
                    m_pageLearningCost->SetLocation(costLocation, false);           // the cost bar continues where the bar of the points in use ends
                }
            }
        }
    }

    if (m_graphType != 0 && m_graphs[m_graphType] && m_graphs[m_graphType]->isActive())
        m_graphs[m_graphType]->onSelectedSkillChanged(skillName);
}

void SwgCuiSkills2Profession::updateSkillMods()
{
    UITableModelDefault *const model = SwgCuiCharacterTable::begin(*m_tableSkillMods);
    if (!model)
        return;
    if (const SkillObject *const skill = CuiSkillManager::getSelectedSkillObject())
    {
        const SkillObject::GenericModVector &mods = skill->getStatisticModifiers();
        for (SkillObject::GenericModVector::const_iterator i = mods.begin(); i != mods.end(); ++i)
        {
            if (startsWithPrivate(i->first))
                continue;
            Unicode::String name;
            CuiSkillManager::localizeSkillModName(i->first, name);
            UIData *const cell0 = SwgCuiCharacterTable::appendCell(*model, 0, i->first.c_str(), name);
            UIData *const cell1 = SwgCuiCharacterTable::appendCell(*model, 1, nullptr, SwgCuiCharacterUtil::formatInt("%+d", i->second));
            Unicode::String description;
            CuiSkillManager::localizeSkillModDesc(i->first, description);
            name.push_back(static_cast<Unicode::String::value_type>('\n'));
            name += description;
            if (cell0)
                cell0->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, name);
            if (cell1)
                cell1->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, name);
        }
    }
    SwgCuiCharacterTable::end(*m_tableSkillMods, model);
}

void SwgCuiSkills2Profession::updateCommands()
{
    UITableModelDefault *const model = SwgCuiCharacterTable::begin(*m_tableCommands);
    if (!model)
        return;
    if (const SkillObject *const skill = CuiSkillManager::getSelectedSkillObject())
    {
        const SkillObject::StringVector &commands = skill->getCommandsProvided();
        for (SkillObject::StringVector::const_iterator i = commands.begin(); i != commands.end(); ++i)
        {
            const std::string lowered = Unicode::toLower(*i);
            std::string token;
            size_t end = 0;
            Unicode::getFirstToken(lowered, 0, end, token, "+");
            if (startsWithPrivate(token))
                continue;

            const Command &command = CommandTable::getCommand(Crc::normalizeAndCalculate(token.c_str()));
            std::string iconPath;
            if (!command.isNull())
            {
                if (command.m_visibleToClients <= 1)                                // *(command + 0x6c)
                    continue;
                iconPath = SwgCuiCharacterHost::get().getCommandIconPath(lowered);  // CuiDragInfo type 2 + CuiIconManager
            }
            Unicode::String icon;
            for (size_t c = 0; c < iconPath.size(); ++c)
                icon.push_back(static_cast<Unicode::String::value_type>(static_cast<unsigned char>(iconPath[c])));

            UIData *const cell0 = SwgCuiCharacterTable::appendCell(*model, 0, lowered.c_str(), icon);
            Unicode::String text;
            CuiSkillManager::localizeCmdName(lowered, text);
            UIData *const cell1 = SwgCuiCharacterTable::appendCell(*model, 1, nullptr, text);
            CuiSkillManager::localizeCmdDescription(lowered, text);
            if (cell0)
                cell0->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, text);
            if (cell1)
                cell1->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, text);
        }
        addSchematicRows(*model, skill->getSchematicsGranted(), true);
        addSchematicRows(*model, skill->getSchematicsRevoked(), false);
    }
    SwgCuiCharacterTable::end(*m_tableCommands, model, true, 1);                   // sortOnColumn(1, SD_up) -- the localized names, not the icon column
}

void SwgCuiSkills2Profession::addSchematicRows(UITableModelDefault &model, const std::vector<std::string> &groups, bool granted)
{
    const char sign = granted ? '+' : '-';                                          // '+' + 2 * (granted == 0)
    const UIString &icon = granted ? m_iconPathDraftGranted : m_iconPathDraftRevoked;
    for (std::vector<std::string>::const_iterator g = groups.begin(); g != groups.end(); ++g)
    {
        const std::string group = Unicode::toLower(*g);
        DraftSchematicGroupManager::SchematicVector schematics;
        if (!DraftSchematicGroupManager::getSchematicsForGroup(group, schematics))
        {
            Warning("SwgCuiSkills2Profession skill calls for invalid schematic group [%s]", group.c_str());
            continue;
        }
        for (DraftSchematicGroupManager::SchematicVector::const_iterator s = schematics.begin(); s != schematics.end(); ++s)
        {
            const ObjectTemplateList::ConstCharCrcString templateName = ObjectTemplateList::lookUp(s->second);
            std::string key(1, sign);
            key += templateName.text;        // the appended name
            UIData *const cell0 = SwgCuiCharacterTable::appendCell(model, 0, key.c_str(), icon);

            const DraftSchematicInfo *const info = DraftSchematicManager::cacheDraftSchematic(*s);
            if (!info)
            {
                Warning("SwgCuiSkills2Profession unable to find draft schematic [%lu]", static_cast<unsigned long>(s->first));
                SwgCuiCharacterTable::appendCell(model, 1, nullptr, SwgCuiCharacterUtil::widen(templateName.text));
                continue;
            }
            Unicode::String text(1, static_cast<Unicode::String::value_type>(sign));
            text += info->getLocalizedName();
            UIData *const cell1 = SwgCuiCharacterTable::appendCell(model, 1, nullptr, text);

            Unicode::String description;
            SwgCuiCharacterHost::get().getDraftSchematicDescription(*info, description);   // DraftSchematicInfo::formatDescription(header, description, attributes, true, false)
            Unicode::String tooltip = text;                                         // the header the original builds is overwritten by the name text
            tooltip.push_back(static_cast<Unicode::String::value_type>('\n'));
            tooltip += description;
            if (cell0)
                cell0->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, tooltip);
            if (cell1)
                cell1->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, tooltip);
        }
    }
}
