// SwgCuiCommandBrowser.cpp -- see SwgCuiCommandBrowser.h.
#include "SwgCuiCommandBrowser.h"

#include "ClientMacroManager.h"
#include "Command.h"
#include "CommandHost.h"
#include "CommandTable.h"
#include "Crc.h"
#include "CreatureObject.h"
#include "CuiDialogsUtil.h"
#include "CuiDragInfo.h"
#include "CuiIconManager.h"
#include "CuiManager.h"
#include "CuiSkillManager.h"
#include "CuiSocialsManager.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "Game.h"
#include "GameDataText.h"
#include "MoodManager.h"
#include "MoodManagerClient.h"
#include "PlayerObject.h"
#include "SocialsManager.h"
#include "StringId.h"
#include "SwgCuiToolbarHost.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIImage.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIStyle.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UIVolumePage.h"
#include "UIWidgetStyle.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <vector>

namespace
{
    // the data names of the tabs (the statics)
    const char *const cs_tabNames[9] =
    {
        nullptr,
        "@ui_command:command_tab_combat",
        "@ui_command:command_tab_social",
        "@ui_command:command_tab_mood",
        "@ui_command:command_tab_space",
        "@ui_command:command_tab_astromech",
        "@ui_command:command_tab_chatter",
        "@ui_command:command_tab_macro",
        "@ui_command:command_tab_other"
    };

    const char *const cs_forcePauseChat = "chatterSpeech";
    const char *const cs_tokenDelimiter = "+";
    const char *const cs_whitespace = " \n\r\t";                            // as narrow characters

    int stricmpAscii(const std::string &a, const char *b)
    {
        size_t i = 0;
        for (; i < a.size() && b[i]; ++i)
        {
            const int ca = std::tolower(static_cast<unsigned char>(a[i]));
            const int cb = std::tolower(static_cast<unsigned char>(b[i]));
            if (ca != cb)
                return ca < cb ? -1 : 1;
        }
        if (i < a.size())
            return 1;
        return b[i] ? -1 : 0;
    }

    std::string lower(const std::string &s) { return Unicode::toLower(s); }

    // the command line without the leading forced pause "/pause 0.25;"
    std::string withoutForcePause(const std::string &commandString)
    {
        const std::string &pause = ClientMacroManager::getForcePauseCommand();
        if (!pause.empty() && commandString.compare(0, pause.size(), pause) == 0)
            return commandString.substr(pause.size());
        return commandString;
    }

    Unicode::String uiText(const char *text) { return StringId("ui", text).localize(); }

    bool localize(const std::string &commandName, Unicode::String &out)                                  // CuiSkillManager::localizeCmdName
    {
        return CuiSkillManager::localizeCmdName(commandName, out);
    }

    // "#RRGGBB" -> UIColor (the colour of a macro is parsed but the icon does not use it)
    bool parseColor(const std::string &colorString, UIColor &color)
    {
        return UIUtils::ParseColor(Unicode::narrowToWide(colorString), color);
    }

    void performNewMacroAction(const Unicode::String &params)
    {
        std::function<void(const std::string &, const Unicode::String &)> &performAction = SwgCuiToolbarHost::services().performAction;
        if (performAction)
            performAction(SwgCuiCommandBrowser::NewMacroAction, params);
        else
            CommandHost::reportUnimplemented("CuiActionManager::performAction for \"newMacro\": SwgCuiToolbarHost::services.performAction is not installed");
    }

    // ChildMovementDirection::Bottom
    const UIBaseObject::ChildMovementDirection kMoveBottom = UIBaseObject::Bottom;
}

const char *const SwgCuiCommandBrowser::IconChildName = "icon";
const char *const SwgCuiCommandBrowser::LowerDisplayNameProperty = "LowerDisplayName";
const char *const SwgCuiCommandBrowser::NewMacroAction = "newMacro";

const char *SwgCuiCommandBrowser::getTabName(int category)
{
    return category >= 1 && category <= 8 ? cs_tabNames[category] : nullptr;
}

// the chain of case insensitive comparisons
int SwgCuiCommandBrowser::categoryOfTabName(const std::string &tabName)
{
    for (int category = 1; category <= 8; ++category)
        if (stricmpAscii(tabName, cs_tabNames[category]) == 0)
            return category;
    return C_None;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiCommandBrowser::SwgCuiCommandBrowser(UIPage &page)
: CuiMediator("SwgCuiCommandBrowser", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_buttonNewMacro(nullptr),
  m_buttonEditMacro(nullptr),
  m_buttonDeleteMacro(nullptr),
  m_volume(nullptr),
  m_macroVolume(nullptr),
  m_tabs(nullptr),
  m_textName(nullptr),
  m_textDesc(nullptr),
  m_sample(nullptr),
  m_info(nullptr),
  m_category(C_Combat),
  m_shipCrc(Crc::normalizeAndCalculate("ship"))
{
    getCodeDataObject(TUIButton, m_buttonNewMacro, "buttonNewMacro", false);
    getCodeDataObject(TUIButton, m_buttonEditMacro, "buttonEditMacro", false);
    getCodeDataObject(TUIButton, m_buttonDeleteMacro, "buttonDeleteMacro", false);
    getCodeDataObject(TUIVolumePage, m_volume, "volume", false);
    getCodeDataObject(TUIVolumePage, m_macroVolume, "macrovolume", false);
    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);
    getCodeDataObject(TUIText, m_textName, "textName", false);
    getCodeDataObject(TUIText, m_textDesc, "textDesc", false);
    getCodeDataObject(TUIPage, m_sample, "sample", false);
    getCodeDataObject(TUIPage, m_info, "info", false);

    m_sample->SetVisible(false);                                                     // vtable +0xb4
    setState(MS_closeable);                                                          // states |= 4
    setState(MS_closeDeactivates);                                                   // states |= 0x4000
    m_tabs->SetActiveTab(-1L);
    m_volume->Clear();                                                               // vtable +0xf0
    m_macroVolume->Clear();
    CuiDialogsUtil::clearText(*m_textName);
    CuiDialogsUtil::clearText(*m_textDesc);
    m_textName->SetPreLocalized(true);
    m_textDesc->SetPreLocalized(true);

    if (!Game::isSpaceInterface())
    {
        // on the ground interface the space, astromech and chatter tabs do not exist
        if (UIDataSource *const dataSource = m_tabs->GetDataSource())
        {
            const int hidden[3] = { C_Space, C_Astromech, C_Chatter };
            for (int i = 0; i < 3; ++i)
                if (UIBaseObject *const data = dataSource->GetChild(cs_tabNames[hidden[i]]))     // vtable +0x4c
                    dataSource->RemoveChild(data);                                   // vtable +0x44
        }
    }
}

SwgCuiCommandBrowser::~SwgCuiCommandBrowser()
{
    delete m_callback;
    m_callback = nullptr;
    m_buttonNewMacro = m_buttonEditMacro = m_buttonDeleteMacro = nullptr;
    m_volume = m_macroVolume = nullptr;
    m_tabs = nullptr;
    m_textName = m_textDesc = nullptr;
    m_sample = nullptr;
    m_info = nullptr;
}

void SwgCuiCommandBrowser::performActivate()
{
    CuiManager::requestPointer(true);
    m_callback->connect(*this, &SwgCuiCommandBrowser::onCommandsChanged, static_cast<SwgCuiCommandBrowserMessages::CommandsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiCommandBrowser::onCommandAdded, static_cast<SwgCuiCommandBrowserMessages::CommandAdded *>(nullptr));
    m_callback->connect(*this, &SwgCuiCommandBrowser::onCommandRemoved, static_cast<SwgCuiCommandBrowserMessages::CommandRemoved *>(nullptr));
    m_callback->connect(*this, &SwgCuiCommandBrowser::onMacroAdded, static_cast<ClientMacroManager::Messages::Added *>(nullptr));
    m_callback->connect(*this, &SwgCuiCommandBrowser::onMacroRemoved, static_cast<ClientMacroManager::Messages::Removed *>(nullptr));
    m_callback->connect(*this, &SwgCuiCommandBrowser::onMacroModified, static_cast<ClientMacroManager::Messages::Modified *>(nullptr));
    UIEventCallback *const callback = this;
    m_volume->AddCallback(callback);
    m_macroVolume->AddCallback(callback);
    m_tabs->AddCallback(callback);
    m_buttonNewMacro->AddCallback(callback);
    m_buttonEditMacro->AddCallback(callback);
    m_buttonDeleteMacro->AddCallback(callback);
    if (m_tabs->GetActiveTab() < 0)
    {
        m_tabs->SetActiveTab(0L);
        updateDescription();
    }
    else
    {
        rebuildList();
        updateDescription();
    }
}

void SwgCuiCommandBrowser::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiCommandBrowser::onCommandsChanged, static_cast<SwgCuiCommandBrowserMessages::CommandsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCommandBrowser::onCommandAdded, static_cast<SwgCuiCommandBrowserMessages::CommandAdded *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCommandBrowser::onCommandRemoved, static_cast<SwgCuiCommandBrowserMessages::CommandRemoved *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCommandBrowser::onMacroAdded, static_cast<ClientMacroManager::Messages::Added *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCommandBrowser::onMacroRemoved, static_cast<ClientMacroManager::Messages::Removed *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCommandBrowser::onMacroModified, static_cast<ClientMacroManager::Messages::Modified *>(nullptr));
    UIEventCallback *const callback = this;
    m_volume->RemoveCallback(callback);
    m_macroVolume->RemoveCallback(callback);
    m_tabs->RemoveCallback(callback);
    m_buttonNewMacro->RemoveCallback(callback);
    m_buttonEditMacro->RemoveCallback(callback);
    m_buttonDeleteMacro->RemoveCallback(callback);
    CuiManager::requestPointer(false);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the drag info of an icon cell is read from its "icon" child
bool SwgCuiCommandBrowser::getDragInfo(UIBaseObject &cell, CuiDragInfo &info)
{
    UIBaseObject *const icon = cell.GetObjectFromPath(IconChildName);
    if (!icon)
        return false;
    info.set(*icon);
    return true;
}

bool SwgCuiCommandBrowser::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Type != UIMessage::LeftMouseDoubleClick || !context)
        return true;
    UIBaseObject *const parent = context->GetParent();                               // widget +0x14
    if ((parent == m_volume || parent == m_macroVolume) && context->IsA(TUIPage))
    {
        CuiDragInfo info;
        if (getDragInfo(*context, info))
        {
            std::function<bool(const CuiDragInfo &)> &perform = SwgCuiToolbarHost::services().performDragInfo;
            if (perform)
                perform(info);
            else
                CommandHost::reportUnimplemented("SwgCuiCommandBrowser: executing a dragged command: SwgCuiToolbarHost::services.performDragInfo is not installed");
            return false;
        }
        Warning("Unable to find drag command");
    }
    return true;
}

void SwgCuiCommandBrowser::OnTabbedPaneChanged(UIWidget *context)
{
    if (context != m_tabs)
        return;
    std::string name;
    m_tabs->GetTabName(m_tabs->GetActiveTab(), name);
    m_category = categoryOfTabName(name);
    rebuildList();
    updateDescription();
}

void SwgCuiCommandBrowser::OnVolumePageSelectionChanged(UIWidget *context)
{
    if (context == m_volume || context == m_macroVolume)
        updateDescription();
}

void SwgCuiCommandBrowser::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonNewMacro)
    {
        performNewMacroAction(Unicode::String());
        return;
    }
    UIWidget *const selected = m_macroVolume->GetLastSelectedChild();                // macroVolume +0x158
    if (context == m_buttonEditMacro)
    {
        if (selected && selected->IsVisible())
        {
            const ClientMacroManager::Data *const macro = ClientMacroManager::findMacroData(selected->GetName());
            if (!macro)
            {
                Warning("SwgCuiCommandBrowser unable to find macro data to edit [%s]", selected->GetName().c_str());
                return;
            }
            // "<name> <userDefinedName> <icon> <colour> <command text>" with the forced pause stripped from the text
            std::string params = selected->GetName();
            params += ' ';
            params += macro->userDefinedName;
            params += ' ';
            params += macro->icon;
            params += ' ';
            params += macro->color;
            params += ' ';
            params += withoutForcePause(macro->commandString);
            performNewMacroAction(Unicode::utf8ToWide(params));
            return;
        }
        Warning("SwgCuiCommandBrowser Attempt to edit macro with nothing selected.");
        return;
    }
    if (context == m_buttonDeleteMacro)
    {
        if (selected && selected->IsVisible())
        {
            ClientMacroManager::eraseMacro(selected->GetName(), true);
            rebuildList();
            updateDescription();
            ClientMacroManager::save();                                              // saveText
            return;
        }
        Warning("SwgCuiCommandBrowser attempt to delete macro with nothing selected.");
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiCommandBrowser::updateDescription()
{
    UIWidget *selected = nullptr;
    if (m_category == C_Macro)
    {
        selected = m_macroVolume->GetLastSelectedChild();
        const bool usable = selected && selected->IsVisible();
        m_buttonEditMacro->SetEnabled(usable);
        m_buttonDeleteMacro->SetEnabled(usable);
    }
    else
        selected = m_volume->GetLastSelectedChild();

    CuiDialogsUtil::clearText(*m_textName);
    CuiDialogsUtil::clearText(*m_textDesc);
    if (!selected)
    {
        m_info->SetVisible(false);
        return;
    }
    m_info->SetVisible(true);

    CuiDragInfo info;
    if (!getDragInfo(*selected, info))
        return;

    if (info.name.empty())
    {
        // a command: the name and description come from the command's StringIds ("cmd_n" / "cmd_d" of CuiSkillManager)
        if (info.cmd.empty())
        {
            // a command line ("/combat_attack"): the leading '/' is dropped; name and description are set whether or not the strings exist
            std::string commandName = lower(info.str);
            if (!commandName.empty() && commandName[0] == '/')
                commandName.erase(0, 1);
            Unicode::String text;
            CuiSkillManager::localizeCmdName(commandName, text);
            m_textName->SetLocalText(text);
            CuiSkillManager::localizeCmdDescription(commandName, text);              // the same buffer
            m_textDesc->SetLocalText(text);
        }
        else
        {
            const std::string commandName = lower(info.cmd);
            Unicode::String text;
            if (CuiSkillManager::localizeCmdName(commandName, text))
            {
                m_textName->SetLocalText(text);
                if (CuiSkillManager::localizeCmdDescription(commandName, text))
                    m_textDesc->SetLocalText(text);
            }
            else
                m_textName->SetLocalText(text);
        }
    }
    else
    {
        if (selected->IsVisible())
            m_textName->SetLocalText(info.name);
        if (m_category == C_Mood)
        {
            Unicode::String description;
            CuiStringVariablesManager::process(StringId("ui", "mood_desc_prose"), Unicode::String(), info.name, Unicode::String(), description);       // source empty, target = the mood's name
            const uint32_t mood = MoodManagerClient::getMoodByName(info.name);
            std::string animation;
            if (MoodManagerClient::getMoodEmoteAnimation(mood, animation))
            {
                description.push_back(u'\n');
                description += uiText("mood_desc_has_animation");
            }
            m_textDesc->SetLocalText(description);
        }
        else if (m_category == C_Macro)
        {
            const std::string text = withoutForcePause(info.str);
            if (selected->IsVisible())
                m_textDesc->SetLocalText(Unicode::utf8ToWide(text));
        }
    }
    if (UIPage *const parent = dynamic_cast<UIPage *>(m_textDesc->GetParentWidget()))
        parent->Pack();                                                              // vtable +0xec
}

void SwgCuiCommandBrowser::hideCells(UIPage &page)
{
    const UIBaseObject::UIObjectList &children = page.GetChildrenRef();
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIWidget *const cell = static_cast<UIWidget *>(*i);
        cell->SetVisible(false);
        cell->SetEnabled(false);
    }
    page.SetPackDirty(true);
}

bool SwgCuiCommandBrowser::commandIsShown(const std::string &commandLine) const
{
    std::string token;
    size_t end = 0;
    Unicode::getFirstToken(commandLine, 0, end, token, cs_tokenDelimiter);
    const Command &command = CommandTable::getCommand(Crc::normalizeAndCalculate(token.c_str()));
    if (command.isNull() || command.m_visibleToClients < 2)
        return false;
    // a combat command belongs to one of the four combat command groups
    static const uint32_t s_combatGroups[4] = { Crc::normalizeAndCalculate("combat_ranged"), Crc::normalizeAndCalculate("combat_melee"),
                                                Crc::normalizeAndCalculate("combat_general"), Crc::normalizeAndCalculate("combat_non_loop") };
    const bool combat = command.m_commandGroup == s_combatGroups[0] || command.m_commandGroup == s_combatGroups[1] || command.m_commandGroup == s_combatGroups[2] ||
                        command.m_commandGroup == s_combatGroups[3];
    static const uint32_t s_astromechCrc = Crc::normalizeAndCalculate("astromech");
    const uint32_t group = command.m_displayGroup;
    const bool ship = group == m_shipCrc;
    const bool other = !(combat || ship || group == s_astromechCrc);
    switch (m_category)
    {
        case C_Combat:    return combat;
        case C_Space:     return ship;
        case C_Astromech: return group == s_astromechCrc;
        case C_Other:     return other;
        default:          return false;
    }
}

void SwgCuiCommandBrowser::rebuildList()
{
    CuiDialogsUtil::clearText(*m_textName);
    CuiDialogsUtil::clearText(*m_textDesc);
    hideCells(*m_volume);
    hideCells(*m_macroVolume);

    const std::vector<std::string> *playerCommands = nullptr;
    if (CommandHost::services().getPlayerCommands)
        playerCommands = CommandHost::services().getPlayerCommands();
    else if (const CreatureObject *const player = Game::getPlayerCreature())
        playerCommands = &player->getCommands();                                     // CreatureObject::getCommands (the ghost's list, else the static empty one)
    if (!playerCommands)
        return;

    if (m_category == C_Combat || m_category == C_Space || m_category == C_Other || m_category == C_Astromech)
    {
        // the commands the player has that belong to the tab, plus the commands the command table shows to everybody
        std::vector<std::string> commands = *playerCommands;
        commands.erase(std::remove_if(commands.begin(), commands.end(), [this](const std::string &c) { return !commandIsShown(c); }), commands.end());
        const CommandTable::CommandMap &table = CommandTable::getCommandMap();
        for (CommandTable::CommandMap::const_iterator i = table.begin(); i != table.end(); ++i)
            if (i->second.m_visibleToClients > 2)
                commands.push_back(i->second.m_commandName);

        // sorted by the localized lower case name; the entries of equal names collapse to one
        std::vector<Unicode::String> names;
        std::map<Unicode::String, std::string> byName;
        for (std::vector<std::string>::const_iterator c = commands.begin(); c != commands.end(); ++c)
        {
            Unicode::String name;
            localize(lower(*c), name);
            names.push_back(name);
            byName[name] = *c;
        }
        std::sort(names.begin(), names.end());
        names.erase(std::unique(names.begin(), names.end()), names.end());
        for (std::vector<Unicode::String>::const_iterator n = names.begin(); n != names.end(); ++n)
        {
            const std::string &command = byName[*n];
            if (commandIsShown(command))
                addCommandIcon(command, nullptr);
        }
    }
    else if (m_category == C_Social)
    {
        SocialsManager::StringIntMap socials;
        SocialsManager::getCanonicalSocials(socials);
        std::vector<Unicode::String> names;
        std::map<Unicode::String, std::string> byName;
        for (SocialsManager::StringIntMap::const_iterator s = socials.begin(); s != socials.end(); ++s)
        {
            Unicode::String name;
            localize(lower(s->first), name);
            names.push_back(name);
            byName[name] = s->first;
        }
        std::sort(names.begin(), names.end());
        names.erase(std::unique(names.begin(), names.end()), names.end());
        for (std::vector<Unicode::String>::const_iterator n = names.begin(); n != names.end(); ++n)
        {
            const std::string &social = byName[*n];
            const SocialsManager::StringIntMap::const_iterator found = socials.find(social);
            addSocialIcon(social, found != socials.end() ? found->second : 0);
        }
    }
    else if (m_category == C_Mood)
    {
        MoodManager::StringIntMap moods;
        MoodManager::getCanonicalMoods(moods);
        std::vector<Unicode::String> names;
        std::map<Unicode::String, std::string> byName;
        for (MoodManager::StringIntMap::const_iterator m = moods.begin(); m != moods.end(); ++m)
        {
            Unicode::String name;
            localize(lower(m->first), name);
            names.push_back(name);
            byName[name] = m->first;
        }
        std::sort(names.begin(), names.end());
        names.erase(std::unique(names.begin(), names.end()), names.end());
        for (std::vector<Unicode::String>::const_iterator n = names.begin(); n != names.end(); ++n)
        {
            const std::string &mood = byName[*n];
            Unicode::String displayName;
            localize(lower(mood), displayName);
            addMoodIcon(mood, displayName);
        }
    }
    else if (m_category == C_Macro)
    {
        const ClientMacroManager::MacroDataVector &macros = ClientMacroManager::getMacroDataVector();
        for (ClientMacroManager::MacroDataVector::const_iterator m = macros.begin(); m != macros.end(); ++m)
        {
            UIColor color;
            parseColor(m->color, color);
            addMacroIcon(m->name, m->userDefinedName, m->commandString, m->icon, nullptr);
        }
    }
    else if (m_category == C_Chatter)
    {
        const std::vector<std::string> &phrases = CommandHost::services().getChatterSpeechCommands ? CommandHost::services().getChatterSpeechCommands() : ChatterSpeech::getCommands();
        for (std::vector<std::string>::const_iterator p = phrases.begin(); p != phrases.end(); ++p)
            addChatterIcon(std::string(cs_forcePauseChat) + cs_tokenDelimiter + *p);       // "chatterSpeech" + "+" + phrase
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiCommandBrowser::addSocialIcon(const std::string &name, uint32_t socialId)
{
    if (socialId == CuiSocialsManager::getWhisperSocialId())
        return;
    CuiDragInfo info;
    info.type = CuiDragInfoTypes::CDIT_command;
    info.str = "/" + name;
    info.commandValue = 0.0f;
    info.commandValueValid = true;
    placeIcon(name, info, nullptr, *m_volume, nullptr);
}

void SwgCuiCommandBrowser::addChatterIcon(const std::string &commandLine)
{
    CuiDragInfo info;
    info.type = CuiDragInfoTypes::CDIT_command;
    info.str = "/" + commandLine;
    info.commandValue = 0.0f;
    info.commandValueValid = true;
    placeIcon(commandLine, info, nullptr, *m_volume, nullptr);
}

void SwgCuiCommandBrowser::addMoodIcon(const std::string &name, const Unicode::String &displayName)
{
    static const std::string s_moodPrefix = "/" + Unicode::wideToNarrow(MoodManagerClient::getMoodCommand()) + " ";
    CuiDragInfo info;
    info.type = CuiDragInfoTypes::CDIT_command;
    info.str = s_moodPrefix + name;
    info.commandValue = 0.0f;
    info.commandValueValid = true;
    info.name = displayName;
    placeIcon(name, info, nullptr, *m_volume, nullptr);
}

void SwgCuiCommandBrowser::addMacroIcon(const std::string &macroName, const std::string &userDefinedName, const std::string &commandString, const std::string &icon, UIWidget *insertBefore)
{
    CuiDragInfo info;
    info.type = CuiDragInfoTypes::CDIT_macro;
    info.cmd = macroName;
    info.str = commandString;
    info.name = Unicode::utf8ToWide(userDefinedName);
    UIImageStyle *const style = CuiIconManager::findIcon(icon);
    if (UIWidget *const cell = placeIcon(userDefinedName, info, insertBefore, *m_macroVolume, style))
        cell->SetName(macroName);
}

void SwgCuiCommandBrowser::addCommandIcon(const std::string &name, UIWidget *insertBefore)
{
    CuiDragInfo info;
    info.type = CuiDragInfoTypes::CDIT_command;
    info.str = "/" + name;
    placeIcon(name, info, insertBefore, *m_volume, nullptr);
}

UIWidget *SwgCuiCommandBrowser::findAndSelectCell(const std::string &name, UIPage &volume)
{
    const UIBaseObject::UIObjectList &children = volume.GetChildrenRef();
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIWidget *const cell = static_cast<UIWidget *>(*i);
        if (stricmpAscii(cell->GetName(), name.c_str()) == 0)
        {
            UIVolumePage &page = static_cast<UIVolumePage &>(volume);
            page.SetSelection(cell, true);
            volume.ForcePackChildren();
            // the icon is scrolled into view
            const UIRect rect(cell->GetLocation().x - page.GetScrollLocation().x, cell->GetLocation().y - page.GetScrollLocation().y,
                              cell->GetLocation().x + cell->GetSize().x + page.GetScrollLocation().x, cell->GetLocation().y + cell->GetSize().y + page.GetScrollLocation().y);
            page.EnsureRectVisible(rect);
            return cell;
        }
    }
    return nullptr;
}

UIWidget *SwgCuiCommandBrowser::placeIcon(const std::string &name, CuiDragInfo &info, UIWidget *insertBefore, UIPage &volume, UIImageStyle *style)
{
    // a hidden cell given as the anchor is reused as the cell itself
    UIWidget *const reuse = (insertBefore && !insertBefore->IsVisible()) ? insertBefore : nullptr;
    UIWidget *found = nullptr;
    UIWidget *const cell = createCell(name, info, reuse, volume, found, style);
    if (cell)
    {
        UIWidget *anchor = insertBefore ? insertBefore : found;
        if (anchor != cell)
        {
            cell->Attach(nullptr);                                                   // vtable +0x10
            if (cell->GetParent() == &volume)
                volume.RemoveChild(cell);                                            // vtable +0x44
            // vtable +0xe4 (the "insert before" function of the UI page: the anchor is the cell the new one goes in front of; none: appended)
            static_cast<UIVolumePage &>(volume).InsertChildBefore(cell, anchor);
            cell->Detach(nullptr);                                                   // vtable +0x14
        }
        cell->Link();                                                                // vtable +0x68
        cell->SetOpacity(0.0f);                                                      // piVar2[7] = 0: the widget's opacity (+0x1c), the cell fades in
        cell->SetEnabled(false);
        cell->SetEnabled(true);                                                      // twice: the sample's OnEnableEffector "/effectors.opacity.slow.fadefull" fades the cell in
        // nothing else happens here in the original.  A fallback that set the opacity to 1 when the number of running effectors had not grown was wrong: a reused
        // cell still had its previous fade running, SetEnabled(false) cancelled it (-1) and SetEnabled(true) started the new one (+1), so the count stayed equal and the
        // fade was cut short ("the cell is shown at full opacity at once")
    }
    return cell;
}

UIWidget *SwgCuiCommandBrowser::createCell(const std::string &name, CuiDragInfo &info, UIWidget *hiddenCell, UIPage &volume, UIWidget *&reusable, UIImageStyle *style)
{
    reusable = nullptr;
    UIWidget *cell = hiddenCell;
    if (!cell)
    {
        // the first hidden child of the volume is reused
        const UIBaseObject::UIObjectList &children = volume.GetChildrenRef();
        for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        {
            UIWidget *const child = static_cast<UIWidget *>(*i);
            if (!child->IsVisible())
            {
                reusable = child;
                cell = child;
                break;
            }
        }
        if (!cell)
        {
            // none: a duplicate of the sample cell
            cell = dynamic_cast<UIWidget *>(m_sample->DuplicateObject());           // vtable +0x6c, __RTDynamicCast UIBaseObject -> UIPage
            if (!cell)
                return nullptr;
        }
    }
    info.setWidget(*cell);

    UIBaseObject *const icon = cell->GetChild(IconChildName);                        // vtable +0x4c
    cell->SetCustomDragWidget(icon);
    if (UIImage *const image = dynamic_cast<UIImage *>(icon))
    {
        const bool temporaryParent = cell->GetParent() == nullptr;
        if (temporaryParent)
            cell->SetParent(&volume);                                                // the style lookups need the cell below the page
        info.setWidget(*image);
        image->SetDragable(false);
        UIImageStyle *const iconStyle = style ? style : CuiIconManager::findIconImageStyle(info);
        image->SetStyle(iconStyle);
        if (UIButtonStyle *const frame = CuiIconManager::findButtonStyle(info))
        {
            frame->ApplyToWidget(*image);
            image->SetBackgroundOpacity(1.0f);
        }
        else
            image->SetBackgroundOpacity(0.0f);
        cell->Link();                                                                // vtable +0x68
        if (temporaryParent)
            cell->SetParent(nullptr);
    }

    // the label: the drag info's name, else the localized name of the command (the text of the command line up to the first '+')
    Unicode::String text;
    if (info.name.empty())
    {
        std::string token;
        size_t end = 0;
        Unicode::getFirstToken(name, 0, end, token, cs_tokenDelimiter);
        localize(lower(name), text);
        (void)token;
    }
    else
        text = info.name;

    if (UIText *const label = dynamic_cast<UIText *>(cell->GetChild("text")))        // vtable +0x4c
    {
        label->SetPreLocalized(true);
        label->SetLocalText(text);
    }
    cell->SetProperty(UILowerString(LowerDisplayNameProperty), Unicode::toLower(text));           // vtable +0x2c
    cell->SetActivated(false);
    cell->SetVisible(true);                                                          // vtable +0xb4
    cell->SetName(name);
    return cell;
}

UIWidget *SwgCuiCommandBrowser::findInsertCell(UIPage &volume, const Unicode::String &displayName, bool &exists)
{
    const Unicode::String key = Unicode::toLower(displayName);
    const UIBaseObject::UIObjectList &children = volume.GetChildrenRef();
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIWidget *const cell = static_cast<UIWidget *>(*i);
        if (!cell->IsVisible())
            return cell;                                                             // a free cell
        UIString text;
        if (!cell->GetProperty(UILowerString(LowerDisplayNameProperty), text))       // vtable +0x34
            return cell;
        if (key < text)
            return cell;                                                             // insert before the first greater entry
        if (text.size() == key.size() && text == key)
        {
            exists = true;
            return cell;
        }
    }
    return nullptr;
}

void SwgCuiCommandBrowser::removeCell(const std::string &name, UIPage &volume)
{
    const UIBaseObject::UIObjectList &children = volume.GetChildrenRef();
    int visibleCount = 0;
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        if (static_cast<UIWidget *>(*i)->IsVisible())
            ++visibleCount;
    int index = 0;
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i, ++index)
    {
        UIWidget *const cell = static_cast<UIWidget *>(*i);
        if (!cell->IsVisible())
            break;                                                                    // the visible cells come first
        if (cell->GetName() == name)
        {
            cell->SetVisible(false);
            volume.MoveChild(cell, kMoveBottom);                                     // vtable +100
            m_macroVolume->SetSelectionIndex(-1);                                    // always the macro volume, like the original
            if (visibleCount != 1)
                m_macroVolume->SetSelectionIndex(visibleCount == index + 1 ? index - 1 : index);
            break;
        }
    }
    volume.SetPackDirty(true);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiCommandBrowser::onCommandAdded(const SwgCuiCommandBrowserMessages::CommandAdded::Payload &payload)
{
    const std::string &command = payload.second;
    if (!commandIsShown(command))
        return;
    Unicode::String name;
    localize(lower(command), name);
    bool exists = false;
    UIWidget *const anchor = findInsertCell(*m_volume, name, exists);
    if (!exists)
    {
        addCommandIcon(command, anchor);
        m_volume->SetPackDirty(true);
    }
}

void SwgCuiCommandBrowser::onCommandRemoved(const SwgCuiCommandBrowserMessages::CommandRemoved::Payload &payload)
{
    if (commandIsShown(payload.second))
        removeCell(payload.second, *m_volume);
}

void SwgCuiCommandBrowser::onMacroAdded(const std::string &macroName)
{
    if (m_category != C_Macro)
        return;
    const ClientMacroManager::Data *const macro = ClientMacroManager::findMacroData(macroName);
    if (!macro)
        return;
    bool exists = false;
    UIWidget *const anchor = findInsertCell(*m_macroVolume, Unicode::utf8ToWide(macro->userDefinedName), exists);
    UIColor color;
    parseColor(macro->color, color);
    addMacroIcon(macro->name, macro->userDefinedName, withoutForcePause(macro->commandString), macro->icon, anchor);
    m_macroVolume->SetPackDirty(true);
}

void SwgCuiCommandBrowser::onMacroRemoved(const std::string &macroName)
{
    if (m_category == C_Macro)
        removeCell(macroName, *m_macroVolume);
}

void SwgCuiCommandBrowser::onMacroModified(const std::string &macroName)
{
    if (m_category == C_Macro)
    {
        onMacroRemoved(macroName);
        onMacroAdded(macroName);
        updateDescription();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiCommandBrowser::selectCommandString(const std::string &text)
{
    std::string line = text;
    if (line.empty())
        return;
    if (line[0] == '/')
        line.erase(0, 1);
    std::string mapped;
    if (CommandHost::services().findInputMapCommandText && CommandHost::services().findInputMapCommandText(line, mapped))
        selectCommand(mapped);
    else
        selectCommand(line);
}

void SwgCuiCommandBrowser::selectMacro(const std::string &macroName)
{
    m_tabs->SetActiveTab(std::string(cs_tabNames[C_Macro]));
    if (!findAndSelectCell(macroName, *m_macroVolume))
        Warning("SwgCuiCommandBrowser unable to select macro entry [%s]", macroName.c_str());
}

void SwgCuiCommandBrowser::selectCommand(const std::string &commandLine)
{
    std::string line = commandLine;
    if (line.empty())
        return;
    if (line[0] == '/')
        line.erase(0, 1);

    std::string token;
    size_t end = 0;
    if (Unicode::getFirstToken(line, 0, end, token, cs_whitespace))
    {
        static const std::string s_moodCommand = Unicode::wideToNarrow(MoodManagerClient::getMoodCommand());
        if (stricmpAscii(token, s_moodCommand.c_str()) == 0)
        {
            std::string rest = end == std::string::npos ? std::string() : line.substr(end);
            const size_t first = rest.find_first_not_of(cs_whitespace);
            const size_t last = rest.find_last_not_of(cs_whitespace);
            rest = first == std::string::npos ? std::string() : rest.substr(first, last - first + 1);       // trimWhitespace
            m_tabs->SetActiveTab(std::string(cs_tabNames[C_Mood]));
            if (!findAndSelectCell(rest, *m_volume))
                Warning("SwgCuiCommandBrowser unable to select mood entry [%s]", rest.c_str());
            return;
        }
    }

    if (SocialsManager::getSocialTypeByName(line) != 0)
    {
        m_tabs->SetActiveTab(std::string(cs_tabNames[C_Social]));
        if (!findAndSelectCell(line, *m_volume))
            Warning("SwgCuiCommandBrowser unable to select social entry [%s]", line.c_str());
        return;
    }

    std::string commandToken;
    size_t commandEnd = 0;
    Unicode::getFirstToken(line, 0, commandEnd, commandToken, cs_tokenDelimiter);
    const Command &command = CommandTable::getCommand(Crc::normalizeAndCalculate(commandToken.c_str()));
    if (!command.isNull())
    {
        if (command.m_visibleToClients < 2)
        {
            Warning("SwgCuiCommandBrowser tried to select invalid cmd [%s] original=(%s)", line.c_str(), commandLine.c_str());
            return;
        }
        static const uint32_t s_combatGroups[4] = { Crc::normalizeAndCalculate("combat_ranged"), Crc::normalizeAndCalculate("combat_melee"),
                                                    Crc::normalizeAndCalculate("combat_general"), Crc::normalizeAndCalculate("combat_non_loop") };
        if (command.m_commandGroup == s_combatGroups[0] || command.m_commandGroup == s_combatGroups[1] || command.m_commandGroup == s_combatGroups[2] ||
            command.m_commandGroup == s_combatGroups[3])
        {
            m_tabs->SetActiveTab(std::string(cs_tabNames[C_Combat]));
            if (!findAndSelectCell(line, *m_volume))
                Warning("SwgCuiCommandBrowser unable to select command table entry [%s]", line.c_str());
            return;
        }
    }
    m_tabs->SetActiveTab(std::string(cs_tabNames[C_Other]));
    if (!findAndSelectCell(line, *m_volume))
        Warning("SwgCuiCommandBrowser unable to select other cmd entry [%s]", line.c_str());
}
