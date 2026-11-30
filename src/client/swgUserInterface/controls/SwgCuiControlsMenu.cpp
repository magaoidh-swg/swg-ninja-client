// SwgCuiControlsMenu.cpp -- see SwgCuiControlsMenu.h.
#include "SwgCuiControlsMenu.h"

#include "ClientMacroManager.h"
#include "CuiControlsMenuBindEntry.h"
#include "CuiKeymap.h"
#include "CuiManager.h"
#include "CuiMessageBox.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "CuiStringVariablesManager.h"
#include "CuiWorkspace.h"
#include "Fatal.h"
#include "FreeChaseCamera.h"
#include "InputMap.h"
#include "InputMap_Command.h"
#include "InputScheme.h"
#include "LocalMachineOptionManager.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UITable.h"
#include "UITableModelDefault.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <algorithm>

namespace
{
    // the static strings of the TU
    const char *const cs_allCategory = "all";
    const char *const cs_customCategory = "custom";
    const char *const cs_internalCategory = "internal";
    const char *const cs_pointerToggle = "CMD_uiPointerToggle";
    const char *const cs_optTable = "ui_opt";
    const char *const cs_categoryPrefix = "keybind_category_";
    const char *const cs_macroLoadError = "ERROR LOADING MACRO";
    const char *const cs_saveError = "Unable to save configuration.\n";
    const char *const cs_defaultsError = "Unable to load defaults.\n";
    const char *const cs_bindingChanged = "CuiControlsMenuBindEntry::Messages::UPDATE_BINDING";

    void showInfoBox(const Unicode::String &text) { CuiMessageBox::createInfoBox(text, nullptr, true); }
    Unicode::String uiOptText(const char *text) { return StringId("ui_opt", text).localize(); }

    // the name (UIBaseObject +8) of the data of one cell of the table's first column
    std::string selectedRowName(UITable &table, UITableModelDefault &model)
    {
        const long row = table.GetLastSelectedRow();
        if (UIData *const cell = model.GetCellDataVisual(static_cast<int>(row), 0))
            return cell->GetName();
        return std::string();
    }
}

const char *const SwgCuiControlsMenu::CategoryAll = cs_allCategory;
const char *const SwgCuiControlsMenu::CategoryCustom = cs_customCategory;
const char *const SwgCuiControlsMenu::CategoryInternal = cs_internalCategory;

SwgCuiControlsHost::Services &SwgCuiControlsHost::services()
{
    static Services s_services;
    return s_services;
}

InputMap *SwgCuiControlsHost::getGameInputMap()                                      // Game::getGameInputMap
{
    InputMap *const map = services().getGameInputMap ? services().getGameInputMap() : nullptr;
    return map ? map : InputScheme::getGroundInputMap();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiControlsMenu::InputSchemeCallbackReceiver::performCallback()
{
    if (m_owner)
        m_owner->onSchemeChanged();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiControlsMenu::SwgCuiControlsMenu(UIPage &page)
: CuiMediator("SwgCuiControlsMenu", page),
  UIEventCallback(),
  MessageDispatch::Receiver(),
  m_buttonCancel(nullptr),
  m_buttonOk(nullptr),
  m_buttonApply(nullptr),
  m_buttonDelete(nullptr),
  m_buttonResetDefaults(nullptr),
  m_buttonRebind(nullptr),
  m_entryPage(nullptr),
  m_bindEntry(nullptr),
  m_rebindingMap(nullptr),
  m_inputMap(nullptr),
  m_tableBinds(nullptr),
  m_tableModel(nullptr),
  m_comboPreset(nullptr),
  m_tabBinds(nullptr),
  m_checkMouseMode(nullptr),
  m_checkModalChat(nullptr),
  m_checkChaseCam(nullptr),
  m_checkTurnStrafes(nullptr),
  m_schemeReceiver(new InputSchemeCallbackReceiver(this)),
  m_box(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_selectedCategory()
{
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonApply, "buttonApply", false);
    getCodeDataObject(TUIButton, m_buttonDelete, "buttonDelete", false);
    getCodeDataObject(TUIButton, m_buttonResetDefaults, "buttonResetDefaults", false);
    getCodeDataObject(TUIButton, m_buttonRebind, "buttonRebind", false);
    getCodeDataObject(TUITable, m_tableBinds, "tableBinds", false);
    getCodeDataObject(TUIComboBox, m_comboPreset, "comboPreset", false);
    getCodeDataObject(TUITabbedPane, m_tabBinds, "tabBinds", false);
    getCodeDataObject(TUICheckbox, m_checkMouseMode, "checkMouseMode", false);
    getCodeDataObject(TUICheckbox, m_checkModalChat, "checkModalChat", false);
    getCodeDataObject(TUICheckbox, m_checkChaseCam, "checkChaseCam", false);
    getCodeDataObject(TUICheckbox, m_checkTurnStrafes, "checkTurnStrafes", false);

    m_tableModel = dynamic_cast<UITableModelDefault *>(m_tableBinds->GetTableModel());       // __RTDynamicCast
    if (m_tableModel)
        m_tableModel->ClearData();

    // the "EntryPage" is looked up by hand: a page (type 0x19), FATAL when it is missing
    getCodeDataObject(TUIPage, m_entryPage, "EntryPage", true);
    if (!m_entryPage)
    {
        Fatal("Unable to find CodeData object '%s' from '%s'", "EntryPage", getPage().GetFullPath().c_str());
        return;
    }
    m_entryPage->SetVisible(false);                                                 // vtable +0xb4

    connectToMessage(cs_bindingChanged);
    registerMediatorObject(*m_buttonCancel, true);
    registerMediatorObject(*m_buttonOk, true);
    registerMediatorObject(*m_buttonApply, true);
    registerMediatorObject(*m_buttonDelete, true);
    registerMediatorObject(*m_buttonResetDefaults, true);
    registerMediatorObject(*m_buttonRebind, true);
    registerMediatorObject(*m_tableBinds, true);
    registerMediatorObject(*m_comboPreset, true);
    registerMediatorObject(*m_tabBinds, true);
    registerMediatorObject(*m_checkMouseMode, true);
    registerMediatorObject(*m_checkModalChat, true);
    registerMediatorObject(*m_checkChaseCam, true);
    registerMediatorObject(*m_checkTurnStrafes, true);
    registerMediatorObject(getPage(), true);
    setState(MS_closeable);                                                         // states |= 4
}

SwgCuiControlsMenu::~SwgCuiControlsMenu()
{
    if (m_schemeReceiver)
    {
        m_schemeReceiver->clearOwner();
        if (Callback *const callback = InputScheme::getCallback())
            callback->detachReceiver(*m_schemeReceiver);
        delete m_schemeReceiver;                                                    // vtable +4 (deleting)
    }
    m_schemeReceiver = nullptr;
    m_buttonCancel = m_buttonOk = m_buttonApply = m_buttonDelete = m_buttonResetDefaults = m_buttonRebind = nullptr;
    m_entryPage = nullptr;
    m_bindEntry = nullptr;
    delete m_rebindingMap;                                                          // InputMap deleting destructor
    m_rebindingMap = nullptr;
    m_inputMap = nullptr;
    m_tableBinds = nullptr;
    m_tableModel = nullptr;
    m_comboPreset = nullptr;
    m_tabBinds = nullptr;
    m_checkMouseMode = m_checkModalChat = m_checkChaseCam = m_checkTurnStrafes = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

bool SwgCuiControlsMenu::close()
{
    deactivate();
    return true;
}

void SwgCuiControlsMenu::performActivate()
{
    m_inputMap = SwgCuiControlsHost::getGameInputMap();
    if (m_inputMap)
        m_rebindingMap = m_inputMap->getRebindingMap();
    CuiManager::requestPointer(true);
    fillCategoryTabs();
    fillPresetCombo();
    updateCheckboxes();
    updateBindList();
    m_tableModel->sortOnColumn(0, UITableModel::SD_up);
    if (Callback *const callback = InputScheme::getCallback())
        callback->attachReceiver(*m_schemeReceiver);
}

void SwgCuiControlsMenu::performDeactivate()
{
    if (m_box)
        m_box->closeMessageBox();
    delete m_rebindingMap;
    m_rebindingMap = nullptr;
    CuiManager::requestPointer(false);
    m_tableModel->ClearData();
    if (m_bindEntry)
    {
        m_bindEntry->deactivate();
        m_bindEntry->release();
        m_bindEntry = nullptr;
    }
    if (Callback *const callback = InputScheme::getCallback())
        callback->detachReceiver(*m_schemeReceiver);
    if (LocalMachineOptionManager::isInstalled())
        LocalMachineOptionManager::save();
    if (CurrentUserOptionManager::isInstalled())
        CurrentUserOptionManager::save();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiControlsMenu::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonResetDefaults)
    {
        resetToDefaults();
    }
    else if (context == m_buttonApply)
    {
        apply();
    }
    else if (context == m_buttonOk)
    {
        if (apply())
            close();                                                                 // vtable +8
    }
    else if (context == m_buttonDelete)
    {
        UIData *const cell = m_tableModel->GetCellDataVisual(static_cast<int>(m_tableBinds->GetLastSelectedRow()), 0);
        if (!cell)
            return;
        const InputMap::Command *const command = m_rebindingMap->findCommandByName(cell->GetName().c_str());
        if (command && command->name == cs_pointerToggle)
        {
            Unicode::String text;
            CuiStringVariablesManager::process(StringId("ui", "bind_delete_cannot_delete_prose"), Unicode::String(), CuiKeymap::getCommandName(command->name), Unicode::String(), text);    // source empty, target = the command's name
            showInfoBox(text);
            return;
        }
        if (!command)
            return;                                                                  // (the original dereferences it; every row names a command of the map)
        m_rebindingMap->removeBindings(command);
        updateBindList();
    }
    else if (context == m_buttonCancel)
    {
        close();
    }
    else if (context == m_buttonRebind)
    {
        UIData *const cell = m_tableModel->GetCellDataVisual(static_cast<int>(m_tableBinds->GetLastSelectedRow()), 0);
        if (!cell)
            return;
        const InputMap::Command *const command = m_rebindingMap->findCommandByName(cell->GetName().c_str());
        if (!m_bindEntry)
        {
            m_bindEntry = new CuiControlsMenuBindEntry(*m_entryPage);
            m_bindEntry->fetch();
        }
        m_bindEntry->activate();
        m_bindEntry->setup(m_rebindingMap, command);
        if (CuiWorkspace *const workspace = dynamic_cast<CuiWorkspace *>(getContainingWorkspace()))
            workspace->cancelFocusForMediator(*this);
    }
}

bool SwgCuiControlsMenu::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == m_tableBinds)
    {
        if (msg.Type == UIMessage::KeyDown)
        {
            if (msg.Keystroke == UIMessage::Delete)
            {
                m_buttonDelete->Press();
                return false;
            }
        }
        else if (msg.Type == UIMessage::LeftMouseDoubleClick || (msg.Type == UIMessage::Character && msg.Keystroke == 0x20))
        {
            getPage().ReleaseMouseLock(UIPoint(0, 0));
            m_buttonRebind->Press();
            return false;
        }
    }
    return true;
}

void SwgCuiControlsMenu::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_tableBinds)
    {
        m_buttonDelete->SetEnabled(m_tableBinds->GetLastSelectedRow() > -1);
        m_buttonRebind->SetEnabled(m_tableBinds->GetLastSelectedRow() > -1);
        return;
    }
    if (context == m_comboPreset && m_comboPreset->GetSelectedIndex() >= 0)
    {
        if (UIData *const data = m_comboPreset->GetDataAtIndex(m_comboPreset->GetSelectedIndex()))
            InputScheme::resetFromType(data->GetName(), false);
    }
}

void SwgCuiControlsMenu::OnTabbedPaneChanged(UIWidget *context)
{
    if (context == m_tabBinds)
    {
        updateBindList();
        m_tableModel->sortOnColumn(0, UITableModel::SD_up);
    }
}

void SwgCuiControlsMenu::OnCheckboxSet(UIWidget *context) { onCheckboxChanged(context); }
void SwgCuiControlsMenu::OnCheckboxUnset(UIWidget *context) { onCheckboxChanged(context); }

void SwgCuiControlsMenu::onCheckboxChanged(UIWidget *context)
{
    if (context != m_checkModalChat)
    {
        UICheckbox *const checkbox = dynamic_cast<UICheckbox *>(context);
        const bool checked = checkbox && checkbox->IsChecked();
        if (context == m_checkMouseMode)
            CuiPreferences::setMouseModeDefault(checked);
        else if (context == m_checkTurnStrafes)
            CuiPreferences::setTurnStrafesDuringMouseModeToggle(checked);
        else if (context == m_checkChaseCam)
            FreeChaseCamera::setCameraMode(checked ? 1 : 0);
        return;
    }

    // the modal chat box asks first: the check box keeps the current state until the box is answered
    if (m_box)
        m_box->closeMessageBox();
    const bool modal = CuiPreferences::getModalChat();
    m_checkModalChat->SetChecked(modal, false);
    m_box = CuiMessageBox::createYesNoBox(uiOptText(modal ? "confirm_modeless_chat" : "confirm_modal_chat"), nullptr, true);
    if (m_box)
        m_callback->connect(m_box->getTransceiverClosed(), *this, &SwgCuiControlsMenu::onModalChatBoxClosed);
}

void SwgCuiControlsMenu::onModalChatBoxClosed(const CuiMessageBox &box)
{
    if (&box != m_box)
        return;
    m_box = nullptr;
    if (box.getCompletedButtonType() == CuiMessageBox::GBT_Yes || box.getCompletedButtonType() == CuiMessageBox::GBT_Ok)       // +0x2c == 4 || 1
    {
        CuiPreferences::setModalChat(!CuiPreferences::getModalChat());
        m_checkModalChat->SetChecked(CuiPreferences::getModalChat(), false);
    }
}

void SwgCuiControlsMenu::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    if (message.isType(cs_bindingChanged))
        updateBindList();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiControlsMenu::apply()
{
    if (m_rebindingMap && m_inputMap)
    {
        m_inputMap->applyRebindingMapChanges(*m_rebindingMap);
        if (!m_inputMap->write(nullptr, false))
        {
            showInfoBox(Unicode::narrowToWide(std::string(cs_saveError)));
            return false;
        }
        CuiSettings::save();
    }
    CuiPreferences::signalKeybindingsChanged();
    return true;
}

void SwgCuiControlsMenu::resetToDefaults()
{
    const long selected = m_comboPreset->GetSelectedIndex();
    if (selected < 0)
        return;
    UIData *const data = m_comboPreset->GetDataAtIndex(selected);
    if (!data)
        return;
    if (!InputScheme::resetFromType(data->GetName(), false))
        showInfoBox(Unicode::narrowToWide(std::string(cs_defaultsError)));
}

void SwgCuiControlsMenu::onSchemeChanged()
{
    if (m_bindEntry)
    {
        m_bindEntry->deactivate();
        m_bindEntry->release();
        m_bindEntry = nullptr;
    }
    delete m_rebindingMap;
    m_rebindingMap = nullptr;
    if (m_inputMap)
        m_rebindingMap = m_inputMap->getRebindingMap();
    updateCheckboxes();
    updateBindList();
}

void SwgCuiControlsMenu::updateCheckboxes()
{
    m_checkMouseMode->SetChecked(CuiPreferences::getMouseModeDefault(), false);
    m_checkModalChat->SetChecked(CuiPreferences::getModalChat(), false);
    m_checkChaseCam->SetChecked(FreeChaseCamera::getCameraMode() == 1, false);
    m_checkTurnStrafes->SetChecked(CuiPreferences::getTurnStrafesDuringMouseModeToggle(), false);
}

void SwgCuiControlsMenu::fillPresetCombo()
{
    std::vector<std::string> names;
    InputScheme::getSchemeNames(names);
    UIDataSource *const dataSource = m_comboPreset->GetDataSource();
    if (dataSource)
        dataSource->Clear();                                                         // vtable +0x74
    const std::string &last = InputScheme::getCurrentLastSchemeName();
    long selected = 0;
    for (std::vector<std::string>::const_iterator i = names.begin(); i != names.end(); ++i)
    {
        if (dataSource && !dataSource->GetChild(i->c_str()))                         // vtable +0x4c
            m_comboPreset->AddItem(InputScheme::getSchemeDisplayName(*i), *i);
        if (*i == last)
        {
            // the position of the entry in the combo box's data source (the first entry named like the scheme)
            long index = 0;
            if (dataSource)
            {
                const UIDataSource::UIDataList &list = dataSource->GetDataList();
                for (UIDataSource::UIDataList::const_iterator d = list.begin(); d != list.end(); ++d, ++index)
                    if (*d && (*d)->GetName() == *i)
                        break;
            }
            selected = index;
        }
    }
    m_comboPreset->SetSelectedIndex(selected, true);
}

void SwgCuiControlsMenu::fillCategoryTabs()
{
    m_tabBinds->Clear();                                                             // vtable +0xf0
    if (!m_rebindingMap)
        return;
    const InputMap::StringVector &categories = m_rebindingMap->getCommandCategories();
    long selectedIndex = 0;
    long index = 0;
    for (InputMap::StringVector::const_iterator c = categories.begin(); c != categories.end(); ++c)
    {
        if (*c == cs_internalCategory)
            continue;
        const Unicode::String label = StringId(cs_optTable, std::string(cs_categoryPrefix) + *c).localize();             // "keybind_category_"
        UIData *const tab = m_tabBinds->AppendTab(label, nullptr);
        tab->SetProperty(UITabbedPane::DataProperties::Text, label);                 // vtable +0x2c
        tab->SetName(*c);
        if (*c == m_selectedCategory)
            selectedIndex = index;
        ++index;
    }
    m_tabBinds->SetActiveTab(-1L);
    m_tabBinds->SetActiveTab(selectedIndex);
}

void SwgCuiControlsMenu::updateBindList()
{
    m_buttonDelete->SetEnabled(false);
    m_buttonRebind->SetEnabled(false);

    // the row and the scroll position are restored after the table is rebuilt
    std::string previousName = selectedRowName(*m_tableBinds, *m_tableModel);
    UIPoint scroll = m_tableBinds->GetScrollLocation();                              // table +0x3c / +0x40
    m_tableModel->ClearData();
    if (!m_rebindingMap)
        return;

    m_tableModel->Attach(nullptr);                                                   // vtable +0x10
    m_tableBinds->SetTableModel(nullptr);
    if (UIData *const tab = m_tabBinds->GetTabData(m_tabBinds->GetActiveTab()))
        m_selectedCategory = tab->GetName();
    const bool allCategory = m_selectedCategory == cs_allCategory;
    const bool customCategory = !allCategory && m_selectedCategory == cs_customCategory;

    CuiKeymap::setupShiftNames(m_rebindingMap->getShifts());
    InputMap::CommandBindInfoSet *sets = nullptr;
    const InputMap::uint32 count = m_rebindingMap->getCommandBindings(sets, nullptr);
    if (!sets)
        return;                                                                      // jumps to its end: the table stays without its model (a map without commands)
    for (InputMap::uint32 i = 0; i < count; ++i)
    {
        const InputMap::Command &command = *sets[i].cmd;
        bool include;
        if (!allCategory)
            include = (customCategory && command.userDefined) || command.category == m_selectedCategory;
        else
            include = command.category != cs_internalCategory && command.category != cs_customCategory;
        if (!include)
            continue;

        Unicode::String name;
        Unicode::String description;
        if (!customCategory)
        {
            name = CuiKeymap::getCommandName(command.name);
            description = CuiKeymap::getCommandDescription(command.name);
        }
        else if (const ClientMacroManager::Data *const macro = ClientMacroManager::findMacroData(command.name))
        {
            name = Unicode::narrowToWide(macro->userDefinedName);                    // +0x10
            description = Unicode::narrowToWide(macro->commandString);               // +0x1c
        }
        else
            name = Unicode::narrowToWide(std::string(cs_macroLoadError));
        UIData *const nameCell = m_tableModel->AppendCell(0, command.name.c_str(), name);
        nameCell->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, description);
        Unicode::String binding;
        if (sets[i].numBinds != 0)
            CuiKeymap::formatCommandBindings(sets[i], binding);
        UIData *const bindingCell = m_tableModel->AppendCell(1, command.name.c_str(), binding);
        bindingCell->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, binding);
    }
    delete[] sets;

    m_tableBinds->SetTableModel(m_tableModel);
    m_tableModel->Detach(nullptr);                                                   // vtable +0x14

    // the original selects row -1 only when there was no selection or the table is empty; a selected command that is no longer listed leaves the selection alone
    // (SetTableModel has cleared it already)
    const int rows = previousName.empty() ? 0 : m_tableModel->GetRowCount();
    if (rows < 1)
        m_tableBinds->SelectRow(-1);
    else
    {
        for (int row = 0; row < rows; ++row)
        {
            UIData *const cell = m_tableModel->GetCellDataVisual(row, 0);
            if (cell && cell->GetName() == previousName)
            {
                m_tableBinds->SelectRow(row);
                m_tableBinds->ScrollToPoint(scroll);
                break;
            }
        }
    }
    m_tableBinds->ScrollToPoint(previousName.empty() ? UIPoint(0, 0) : scroll);
    m_buttonDelete->SetEnabled(m_tableBinds->GetLastSelectedRow() > -1);
    m_buttonRebind->SetEnabled(m_tableBinds->GetLastSelectedRow() > -1);
}
