// SwgCuiDroidCommand.cpp -- see SwgCuiDroidCommand.h.
//
// Where the original uses an STLport container operation the matching std:: container is used.  Three quirks of the original are kept on purpose and marked:
//   * the droid item set is emptied by the "does the datapad still contain this id" test, which the commit calls while walking that very set (the original walks
//     freed nodes; the walk here is over a copy, which is what the original's stale links produce);
//   * the 10 second give up timer is not rearmed when the pending chips are dropped (only performActivate zeroes it);
//   * the volume bar sizes are computed with the x87 sequence of the original (24 bit precision control in the retail client).
#include "SwgCuiDroidCommand.h"

#include "CachedNetworkId.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "CuiManager.h"
#include "CuiMessageBox.h"
#include "DroidProgramSizeManager.h"
#include "Fatal.h"
#include "NetworkIdManager.h"
#include "ObjectAttributeManager.h"
#include "StringId.h"
#include "SwgCuiDroidCommandHelpers.h"
#include "SwgCuiDroidCommandHost.h"
#include "SwgCuiDroidCommandStrings.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIList.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"
#include "VolumeContainer.h"
#include "X87Precision.h"

#include "CuiDialogsUtil.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace
{
    namespace H = SwgCuiDroidCommandHelpers;
    namespace S = SwgCuiDroidCommandStrings;

    // the translation unit's globals; a function static instead of a namespace scope object so that the first use builds it
    struct Globals
    {
        Globals() : dataBuilt(false), updatingListSelections(false), currentTimer(0.0f), timeSinceRequest(0.0f) {}
        std::set<NetworkId> chipsWithUnknownStatus;
        std::vector<NetworkId> chipsToRemove;
        std::vector<NetworkId> chipsToAdd;
        std::vector<std::string> commands;
        std::set<NetworkId> droidProgrammingChipsInDroidDatapad;
        std::set<NetworkId> droidProgrammingChipsInInventory;
        bool dataBuilt;
        bool updatingListSelections;
        float currentTimer;
        float timeSinceRequest;
    };

    Globals &globals()
    {
        static Globals s_globals;
        return s_globals;
    }

    // __ftol: truncation
    int ftolTruncate(double v) { return static_cast<int>(v); }

    // the rows of a list in order, as the loops of the original read them (the count is read again every pass)
    int rowCount(const UIList &list) { return list.GetRowCount(); }

    // std::string::find / wstring::find with an explicit length, as the original calls them: npos when the needle is not contained
    const std::string::size_type npos = std::string::npos;
}

const char *const SwgCuiDroidCommand::MediatorName = "WS_DroidCommand";
const char *const SwgCuiDroidCommand::PagePath = "/PDA.droidcommand";
const float SwgCuiDroidCommand::PendingPollSeconds = 0.5f;
const float SwgCuiDroidCommand::PendingGiveUpSeconds = 10.0f;

SwgCuiDroidCommand::SwgCuiDroidCommand(UIPage &page)
: UIEventCallback(),
  CuiMediator("SwgCuiDroidCommand", page),                                                          // on this + 4 (name)
  m_callback(new MessageDispatch::Callback),
  m_listLeft(nullptr),
  m_listRight(nullptr),
  m_buttonLoad(nullptr),
  m_buttonUnload(nullptr),
  m_buttonCancel(nullptr),
  m_buttonOk(nullptr),
  m_textLeft(nullptr),
  m_textRight(nullptr),
  m_droidControlDevice(),
  m_volumeHolster(nullptr),
  m_volumeBar(nullptr),
  m_volumeBarDelta(nullptr)
{
    getCodeDataObject(TUIList, m_listLeft, "listLeft", false);
    getCodeDataObject(TUIList, m_listRight, "listRight", false);
    getCodeDataObject(TUIButton, m_buttonLoad, "buttonLoad", false);
    getCodeDataObject(TUIButton, m_buttonUnload, "buttonUnload", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIText, m_textLeft, "textLeft", false);
    getCodeDataObject(TUIText, m_textRight, "textRight", false);
    getCodeDataObject(TUIPage, m_volumeHolster, "volumeHolster", false);
    getCodeDataObject(TUIPage, m_volumeBar, "volumeBar", false);
    getCodeDataObject(TUIPage, m_volumeBarDelta, "volumeBarDelta", false);

    registerMediatorObject(*m_buttonLoad, true);
    registerMediatorObject(*m_buttonUnload, true);
    registerMediatorObject(*m_buttonCancel, true);
    registerMediatorObject(*m_buttonOk, true);

    m_textLeft->SetPreLocalized(true);
    m_textRight->SetPreLocalized(true);
    m_listLeft->SetRenderSeperatorLines(false);
    m_listRight->SetRenderSeperatorLines(false);
    m_volumeBar->SetHeight(0);                                                                      // vtable +0x80
    m_volumeBarDelta->SetHeight(0);
    m_buttonLoad->SetEnabled(false);
    m_buttonUnload->SetEnabled(false);

    clearData();
    setShowFocusedGlowRect(false);                                                                  // CuiMediator +0x80 (this + 0x84)

    buildDroidProgrammingChipsInInventory();
    for (std::set<NetworkId>::const_iterator i = globals().droidProgrammingChipsInInventory.begin(); i != globals().droidProgrammingChipsInInventory.end(); ++i)
        ObjectAttributeManager::requestUpdate(*i, true);
    buildDroidProgrammingChipsInDroidDatapad();
    for (std::set<NetworkId>::const_iterator i = globals().droidProgrammingChipsInDroidDatapad.begin(); i != globals().droidProgrammingChipsInDroidDatapad.end(); ++i)
        ObjectAttributeManager::requestUpdate(*i, true);

    globals().commands.clear();                                                                     // the change lists start empty
    globals().chipsToAdd.clear();
    globals().chipsToRemove.clear();

    setState(MS_closeable);                                                                         // the constructor sets flag bits 0x4 and 0x4000 of the mediator state word
    setState(MS_closeDeactivates);
}

SwgCuiDroidCommand::~SwgCuiDroidCommand()
{
    delete m_callback;                                                                              // vtable slot 0 with 1
    m_callback = nullptr;
    m_listLeft = nullptr;
    m_listRight = nullptr;
    m_buttonLoad = nullptr;
    m_buttonUnload = nullptr;
    m_buttonCancel = nullptr;
    m_buttonOk = nullptr;
    m_textLeft = nullptr;
    m_textRight = nullptr;
    m_droidControlDevice = static_cast<ClientObject *>(nullptr);                                    // WatchedByList::remove
    m_volumeHolster = nullptr;
    m_volumeBar = nullptr;
    m_volumeBarDelta = nullptr;

    globals().droidProgrammingChipsInInventory.clear();                                             // the set is emptied
    globals().dataBuilt = false;
    globals().updatingListSelections = false;
}

void SwgCuiDroidCommand::performActivate()
{
    CuiManager::requestPointer(true);                                                               // after the empty CuiMediator::performActivate

    m_listLeft->AddCallback(this);
    m_listRight->AddCallback(this);

    if (!globals().dataBuilt)
        buildData();

    buildDroidProgrammingChipsInInventory();
    for (std::set<NetworkId>::const_iterator i = globals().droidProgrammingChipsInInventory.begin(); i != globals().droidProgrammingChipsInInventory.end(); ++i)
        ObjectAttributeManager::requestUpdate(*i, true);
    buildDroidProgrammingChipsInDroidDatapad();
    for (std::set<NetworkId>::const_iterator i = globals().droidProgrammingChipsInDroidDatapad.begin(); i != globals().droidProgrammingChipsInDroidDatapad.end(); ++i)
        ObjectAttributeManager::requestUpdate(*i, true);

    globals().currentTimer = 0.0f;
    setIsUpdating(true);
    recalculateVolumes(nullptr, std::string());

    // the container messages (OwnedTransceivers, the callbacks)
    m_callback->connect(*this, &SwgCuiDroidCommand::onObjectAddedToContainer, static_cast<ClientObject::Messages::AddedToContainer *>(nullptr));
    m_callback->connect(*this, &SwgCuiDroidCommand::onObjectRemovedFromContainer, static_cast<ClientObject::Messages::RemovedFromContainer *>(nullptr));
}

void SwgCuiDroidCommand::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiDroidCommand::onObjectRemovedFromContainer, static_cast<ClientObject::Messages::RemovedFromContainer *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiDroidCommand::onObjectAddedToContainer, static_cast<ClientObject::Messages::AddedToContainer *>(nullptr));

    m_listRight->RemoveCallback(this);
    m_listLeft->RemoveCallback(this);

    setIsUpdating(false);
    // CuiMediator::performDeactivate (empty)
    CuiManager::requestPointer(false);
    clearData();
}

// ---- the lists --------------------------------------------------------------------------------------------------------------------------------------------------------------

void SwgCuiDroidCommand::clearData()
{
    m_listLeft->Clear();                                                                            // the list's data source (vtable +0x74)
    m_listRight->Clear();
    CuiDialogsUtil::clearText(*m_textLeft);
    CuiDialogsUtil::clearText(*m_textRight);
    globals().dataBuilt = false;
}

void SwgCuiDroidCommand::buildData()
{
    buildDroidProgrammingChipsInInventory();
    buildDroidProgrammingChipsInDroidDatapad();
    addCommandsToLeftList();
    addChipsInInventoryToLeftList();
    addDroidCommandsToRightList();
    updateCommandStates();
    globals().dataBuilt = true;
}

void SwgCuiDroidCommand::rebuildData()
{
    clearData();
    buildData();
}

// the row is added, then the selection handler of the screen is told about the list
void SwgCuiDroidCommand::addCommand(UIList &list, const Unicode::String &text, const std::string &name)
{
    list.AddRow(text, name);
    OnGenericSelectionChanged(&list);                                                               // vtable +0x6C
}

void SwgCuiDroidCommand::removeCommand(UIList &list, unsigned int row)
{
    list.RemoveRow(static_cast<long>(row));
    OnGenericSelectionChanged(&list);
}

// the commands of the player that contain "droidcommand_", under their localized names in alphabetical order
void SwgCuiDroidCommand::addCommandsToLeftList()
{
    if (!SwgCuiDroidCommandHost::get().getPlayerCreature())
        return;

    const std::vector<std::string> &commands = SwgCuiDroidCommandHost::get().getPlayerCommands();
    std::vector<Unicode::String> names;
    std::map<Unicode::String, std::string> commandByName;                                           // the localized name -> the command
    for (std::vector<std::string>::const_iterator c = commands.begin(); c != commands.end(); ++c)
    {
        if (c->find(S::droidCommandPre()) == npos)
            continue;
        const Unicode::String name = H::getLocalizedDroidCommandName(*c);
        names.push_back(name);
        commandByName[name] = *c;                                                                   // lower bound, insert, assign
    }

    std::sort(names.begin(), names.end());
    for (std::vector<Unicode::String>::const_iterator n = names.begin(); n != names.end(); ++n)
        addCommand(*m_listLeft, *n, commandByName[*n]);
}

// the program chips of the player; a chip with known attributes shows its own name, any other asks for its attributes and shows the querying text
void SwgCuiDroidCommand::addChipsInInventoryToLeftList()
{
    Globals &g = globals();
    ObjectAttributeManager::AttributeVector attributes;
    for (std::set<NetworkId>::const_iterator node = g.droidProgrammingChipsInInventory.begin(); node != g.droidProgrammingChipsInInventory.end(); ++node)
    {
        Object *const object = NetworkIdManager::getObjectById(*node);
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;             // vtable +0x40
        if (!clientObject)
            continue;

        attributes.clear();
        ObjectAttributeManager::getAttributes(clientObject->getNetworkId(), attributes, true, false);
        bool found = false;
        for (ObjectAttributeManager::AttributeVector::const_iterator a = attributes.begin(); a != attributes.end(); ++a)
        {
            if (a->first == S::droidCommandAttributeName())
            {
                addCommand(*m_listLeft, clientObject->getLocalizedName(), node->getValueString());
                found = true;
            }
        }
        if (found)
            continue;

        addCommand(*m_listLeft, S::querying_chip_status().localize(), node->getValueString());
        g.chipsWithUnknownStatus.insert(*node);
    }
}

// the command items of the droid; the name of a row is the id of the item, its text the localized command
void SwgCuiDroidCommand::addDroidCommandsToRightList()
{
    Globals &g = globals();
    ObjectAttributeManager::AttributeVector attributes;
    for (std::set<NetworkId>::const_iterator node = g.droidProgrammingChipsInDroidDatapad.begin(); node != g.droidProgrammingChipsInDroidDatapad.end(); ++node)
    {
        Object *const object = NetworkIdManager::getObjectById(*node);
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;             // vtable +0x44
        if (!clientObject)
            continue;
        if (!H::isAChipInDatapad(clientObject->getNetworkId().getValueString()))
            continue;

        attributes.clear();
        ObjectAttributeManager::getAttributes(clientObject->getNetworkId(), attributes, true, false);
        bool found = false;
        for (ObjectAttributeManager::AttributeVector::const_iterator a = attributes.begin(); a != attributes.end(); ++a)
        {
            if (a->first == S::droidCommandAttributeName())
            {
                addCommand(*m_listRight, H::getLocalizedDroidCommandName(Unicode::wideToNarrow(a->second)), clientObject->getNetworkId().getValueString());
                found = true;
            }
        }
        if (found)
            continue;

        addCommand(*m_listRight, S::querying_chip_status().localize(), clientObject->getNetworkId().getValueString());
        g.chipsWithUnknownStatus.insert(*node);
    }
}

void SwgCuiDroidCommand::buildDroidProgrammingChipsInInventory()
{
    globals().droidProgrammingChipsInInventory.clear();
    ClientObject *const player = SwgCuiDroidCommandHost::get().getPlayerCreature();
    if (player)
        buildDroidProgrammingChipsInInventoryRecursive(*player);
}

// everything the player carries except the bank and the crafting tools' contents; a program chip joins the set
void SwgCuiDroidCommand::buildDroidProgrammingChipsInInventoryRecursive(const ClientObject &object)
{
    if (!SwgCuiDroidCommandHost::get().getPlayerCreature())
        return;
    if (&object == SwgCuiDroidCommandHost::get().getPlayerBank())
        return;
    if (object.getGameObjectType() == S::GOT_tool_crafting)                                         // 0x8001
        return;
    const Container *const container = ContainerInterface::getContainer(static_cast<const Object &>(object));
    if (!container)
        return;

    for (ContainerConstIterator i = container->begin(); i != container->end(); ++i)
    {
        Object *const child = (*i).getObject();
        const ClientObject *const clientObject = child ? static_cast<const Object *>(child)->asClientObject() : nullptr;  // vtable +0x44
        if (!clientObject)
            continue;
        buildDroidProgrammingChipsInInventoryRecursive(*clientObject);
        if (clientObject->getGameObjectType() == S::GOT_misc_droid_programming_chip)
            globals().droidProgrammingChipsInInventory.insert(clientObject->getNetworkId());
    }
}

// the command items in the droid's datapad
void SwgCuiDroidCommand::buildDroidProgrammingChipsInDroidDatapad()
{
    ClientObject *const droid = m_droidControlDevice.getPointer();
    if (!droid)
        return;
    ClientObject *const datapad = H::getDroidDatapad(*droid);
    if (!datapad)
        return;
    const Container *const container = ContainerInterface::getContainer(static_cast<const Object &>(*datapad));
    if (!container)
        return;

    globals().droidProgrammingChipsInDroidDatapad.clear();
    for (ContainerConstIterator i = container->begin(); i != container->end(); ++i)
    {
        Object *const child = (*i).getObject();
        const ClientObject *const clientObject = child ? static_cast<const Object *>(child)->asClientObject() : nullptr;  // vtable +0x44
        if (!clientObject)
            continue;
        if (H::isAChipInDatapad(clientObject->getNetworkId().getValueString()))
            globals().droidProgrammingChipsInDroidDatapad.insert(clientObject->getNetworkId());
    }
}

void SwgCuiDroidCommand::setDroidControlDevice(ClientObject *droid)
{
    if (droid != m_droidControlDevice.getPointer())
        m_droidControlDevice = droid;                                                               // WatchedByList::remove / add

    buildDroidProgrammingChipsInDroidDatapad();
    rebuildData();
    recalculateVolumes(nullptr, std::string());
    for (std::set<NetworkId>::const_iterator i = globals().droidProgrammingChipsInDroidDatapad.begin(); i != globals().droidProgrammingChipsInDroidDatapad.end(); ++i)
        ObjectAttributeManager::requestUpdate(*i, true);
}

// a row of the left list whose command is also on the right list carries the "loaded" marker, any other row does not
void SwgCuiDroidCommand::updateCommandStates()
{
    for (int row = 0; row < rowCount(*m_listLeft); ++row)
    {
        UIString text;
        m_listLeft->GetLocalText(row, text);
        const std::string name = H::getListItemName(*m_listLeft, static_cast<unsigned int>(row));
        const std::string command = H::getDroidCommandNameFromListItemName(name);
        const bool onRight = H::commandNameExistsIn(*m_listRight, command);
        if (!onRight || command.empty())
        {
            const Unicode::String marker = S::loaded().localize();
            const Unicode::String::size_type at = text.find(marker, 0);
            if (at != Unicode::String::npos)
            {
                text.erase(at);
                m_listLeft->SetLocalText(row, text);
            }
        }
        else
        {
            const Unicode::String marker = S::loaded().localize();
            if (text.find(marker, 0) == Unicode::String::npos)
                text += S::loaded().localize();
            m_listLeft->SetLocalText(row, text);
        }
    }
}

// ---- the selection and the buttons ------------------------------------------------------------------------------------------------------------------------------------------

void SwgCuiDroidCommand::OnGenericSelectionChanged(UIWidget *context)
{
    Globals &g = globals();
    if (context == static_cast<UIWidget *>(m_listLeft))
    {
        if (!g.updatingListSelections)
        {
            const unsigned int row = static_cast<unsigned int>(m_listLeft->GetLastSelectedRow());
            H::setCommandDescriptionIntoText(*m_listLeft, row, *m_textLeft);
            const std::string command = H::getDroidCommandNameFromListItemName(H::getListItemName(*m_listLeft, row));
            g.updatingListSelections = true;
            m_listRight->RemoveRowSelection(m_listRight->GetLastSelectedRow());
            const bool fits = recalculateVolumes(m_listLeft, command);
            const bool loaded = H::commandNameExistsIn(*m_listRight, command);
            m_buttonLoad->SetEnabled(!loaded && fits);
            recalculateVolumes(m_listLeft, command);
            g.updatingListSelections = false;
        }
        m_buttonUnload->SetEnabled(false);
    }
    else if (context == static_cast<UIWidget *>(m_listRight))
    {
        if (!g.updatingListSelections)
        {
            g.updatingListSelections = true;
            m_listLeft->RemoveRowSelection(m_listLeft->GetLastSelectedRow());
            m_buttonUnload->SetEnabled(true);
            const unsigned int row = static_cast<unsigned int>(m_listRight->GetLastSelectedRow());
            H::setCommandDescriptionIntoText(*m_listRight, row, *m_textRight);
            const std::string command = H::getDroidCommandNameFromListItemName(H::getListItemName(*m_listRight, row));
            recalculateVolumes(m_listRight, command);
            g.updatingListSelections = false;
        }
        m_buttonLoad->SetEnabled(false);
    }
    else
    {
        if (m_listLeft->GetLastSelectedRow() == -1)
            m_buttonLoad->SetEnabled(false);
        if (m_listRight->GetLastSelectedRow() != -1)
            return;
        m_buttonUnload->SetEnabled(false);
    }
}

void SwgCuiDroidCommand::OnButtonPressed(UIWidget *context)
{
    if (context == static_cast<UIWidget *>(m_buttonLoad))
    {
        const unsigned int row = static_cast<unsigned int>(m_listLeft->GetLastSelectedRow());
        const std::string name = H::getListItemName(*m_listLeft, row);
        const std::string command = H::getDroidCommandNameFromListItemName(name);
        if (H::commandNameExistsIn(*m_listRight, command))                                          // it is on the droid already
            return;
        if (!H::isAChipInInventory(name))
        {
            addSelectedLeftCommandToRightList();
            return;
        }
        // a program chip is used up by the loading: ask first
        if (CuiMessageBox *const box = CuiMessageBox::createYesNoBox(S::load_warning().localize(), nullptr, true))
            m_callback->connect(box->getTransceiverClosed(), *this, &SwgCuiDroidCommand::addChipCallback);
    }
    else if (context == static_cast<UIWidget *>(m_buttonUnload))
    {
        const unsigned int row = static_cast<unsigned int>(m_listRight->GetLastSelectedRow());
        const std::string name = H::getListItemName(*m_listRight, row);
        const std::string command = H::getDroidCommandNameFromListItemName(name);
        if (!SwgCuiDroidCommandHost::get().getPlayerCreature())
            return;
        if (!SwgCuiDroidCommandHost::get().playerHasCommand(command))                               // the player would lose the command
        {
            if (CuiMessageBox *const box = CuiMessageBox::createYesNoBox(S::unload_warning().localize(), nullptr, true))
                m_callback->connect(box->getTransceiverClosed(), *this, &SwgCuiDroidCommand::removeChipCallback);
            return;
        }
        removeSelectedRightCommandFromRightList();
    }
    else if (context == static_cast<UIWidget *>(m_buttonCancel))
    {
        clearData();
        closeThroughWorkspace();
    }
    else if (context == static_cast<UIWidget *>(m_buttonOk))
    {
        sendDataToServer();
    }
}

// a double click (message type 0xB) on a list presses the matching button; the click is consumed (false)
bool SwgCuiDroidCommand::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Type != UIMessage::LeftMouseDoubleClick)
        return true;

    if (context == static_cast<UIWidget *>(m_listLeft))
    {
        const unsigned int row = static_cast<unsigned int>(m_listLeft->GetLastSelectedRow());
        const std::string command = H::getDroidCommandNameFromListItemName(H::getListItemName(*m_listLeft, row));
        if (!recalculateVolumes(m_listLeft, command))
            CuiMessageBox::createInfoBox(S::not_enough_space().localize(), nullptr, true);
        else
            m_buttonLoad->Press();
        return false;
    }
    if (context == static_cast<UIWidget *>(m_listRight))
    {
        m_buttonUnload->Press();
        return false;
    }
    return true;
}

// the selected row of the left list goes to the right list
void SwgCuiDroidCommand::addSelectedLeftCommandToRightList()
{
    if (!recalculateVolumes(nullptr, std::string()))
    {
        CuiMessageBox::createInfoBox(S::not_enough_space().localize(), nullptr, true);
        return;
    }

    const unsigned int row = static_cast<unsigned int>(m_listLeft->GetLastSelectedRow());
    UIString text;
    m_listLeft->GetLocalText(static_cast<int>(row), text);
    const std::string name = H::getListItemName(*m_listLeft, row);

    const Unicode::String marker = S::removed().localize();
    const Unicode::String::size_type at = text.find(marker, 0);
    if (at != Unicode::String::npos)
    {
        removeCommand(*m_listLeft, row);
        text.erase(at);
    }
    addCommand(*m_listRight, text, name);
    updateCommandStates();
    recalculateVolumes(nullptr, std::string());
}

// the selected row of the right list is taken off; a command item the player does not own can be loaded again from the left list ("removed")
void SwgCuiDroidCommand::removeSelectedRightCommandFromRightList()
{
    if (!SwgCuiDroidCommandHost::get().getPlayerCreature())
        return;

    const unsigned int row = static_cast<unsigned int>(m_listRight->GetLastSelectedRow());
    const std::string name = H::getListItemName(*m_listRight, row);
    const std::string command = H::getDroidCommandNameFromListItemName(name);
    if (H::isAChipInDatapad(name) && !SwgCuiDroidCommandHost::get().playerHasCommand(command))
    {
        Unicode::String text = H::getLocalizedDroidCommandName(command);
        text += S::removed().localize();
        addCommand(*m_listLeft, text, name);
    }
    removeCommand(*m_listRight, row);
    updateCommandStates();
    recalculateVolumes(nullptr, std::string());
}

// the yes / ok of the confirmation boxes (CuiMessageBox +0x2C is the button that ended the box: 4 yes, 1 ok)
void SwgCuiDroidCommand::addChipCallback(const CuiMessageBox &box)
{
    if (box.completedAffirmative())
        addSelectedLeftCommandToRightList();
}

void SwgCuiDroidCommand::removeChipCallback(const CuiMessageBox &box)
{
    if (box.completedAffirmative())
        removeSelectedRightCommandFromRightList();
}

// ---- the volume bar -----------------------------------------------------------------------------------------------------------------------------------------------------------

bool SwgCuiDroidCommand::recalculateVolumes(const UIList *highlighted, const std::string &commandName)
{
    if (!m_listLeft || !m_listRight)
        return false;
    ClientObject *const droid = m_droidControlDevice.getPointer();
    if (!droid)
        return false;
    ClientObject *const datapad = H::getDroidDatapad(*droid);
    if (!datapad)
        return false;
    const VolumeContainer *const volume = ContainerInterface::getVolumeContainer(static_cast<const Object &>(*datapad));
    if (!volume)
        return false;

    const int capacity = volume->getTotalVolume();                                                  // +0x24
    int used = 0;
    int delta = 0;
    bool fits = true;
    for (int row = 0; row < rowCount(*m_listRight); ++row)
    {
        const UIData *const data = m_listRight->GetDataAtRow(row);
        if (!data)
            continue;
        const std::string command = H::getDroidCommandNameFromListItemName(data->GetName());
        const int size = DroidProgramSizeManager::getDroidProgramSize(command);
        if (highlighted == m_listRight && commandName == command)
            delta = size;                                                                           // the highlighted right row is not part of the bar, it is the delta
        else
            used += size;
    }
    if (highlighted == m_listLeft)
    {
        const UIData *const data = m_listLeft->GetDataAtRow(m_listLeft->GetLastSelectedRow());
        if (data)
        {
            const std::string command = H::getDroidCommandNameFromListItemName(data->GetName());
            const int size = DroidProgramSizeManager::getDroidProgramSize(command);
            if (H::commandNameExistsIn(*m_listLeft, command) && !H::commandNameExistsIn(*m_listRight, command))
                delta = size;                                                                       // a selection that could be loaded
        }
    }

    used = std::max(used, 0);                                                                       // the stack temporary 0 of the std::max
    if (used + delta > capacity)
        fits = false;

    if (capacity > 0)
    {
        // the original's x87 sequence: fild capacity; fstp float (capacityF); fild used; fdiv capacityF; fstp float (fraction); fild height; fstp float (heightF); fld heightF; fmul fraction;
        // __ftol -> the bar's height; fld 1.0; fsub fraction; fmul heightF; __ftol -> its y; fild delta; fdiv capacityF; fmul heightF; __ftol -> the delta bar's height (the delta
        // fraction stays in the register).  Every arithmetic result is rounded to the precision control (24 bits in the retail client).
        const X87::Rounder q;
        const float capacityF = static_cast<float>(capacity);
        const float fraction = (q.e(static_cast<double>(used)) / static_cast<double>(capacityF)).toFloat();
        const float heightF = static_cast<float>(m_volumeHolster->GetSize().y);                     // +0x38
        const X87::Ext barHeight = q.e(static_cast<double>(heightF)) * static_cast<double>(fraction);
        m_volumeBar->SetHeight(static_cast<UIScalar>(ftolTruncate(barHeight.v)));                   // vtable +0x80
        const X87::Ext barY = (1.0 - q.e(static_cast<double>(fraction))) * static_cast<double>(heightF);
        m_volumeBar->SetLocation(m_volumeBar->GetLocation().x, static_cast<UIScalar>(ftolTruncate(barY.v)), false);

        const X87::Ext deltaHeight = (q.e(static_cast<double>(delta)) / static_cast<double>(capacityF)) * static_cast<double>(heightF);
        m_volumeBarDelta->SetHeight(static_cast<UIScalar>(ftolTruncate(deltaHeight.v)));
        m_volumeBarDelta->SetLocation(m_volumeBarDelta->GetLocation().x, m_volumeBar->GetLocation().y - m_volumeBarDelta->GetSize().y, false);
    }
    return fits;
}

// ---- the pending chips -------------------------------------------------------------------------------------------------------------------------------------------------------

void SwgCuiDroidCommand::setLocalizedNameForChip(const NetworkId &id, const Unicode::String &text)
{
    const std::string name = id.getValueString();
    const int left = H::getRowForListItemName(*m_listLeft, name);
    const int right = H::getRowForListItemName(*m_listRight, name);
    if (left != -1)
        H::setLocalizedListItemName(*m_listLeft, static_cast<unsigned int>(left), text);
    if (right != -1)
        H::setLocalizedListItemName(*m_listRight, static_cast<unsigned int>(right), text);
}

void SwgCuiDroidCommand::removeChipFromLists(const NetworkId &id)
{
    const std::string name = id.getValueString();
    const int left = H::getRowForListItemName(*m_listLeft, name);
    const int right = H::getRowForListItemName(*m_listRight, name);
    if (left != -1)
    {
        removeCommand(*m_listLeft, static_cast<unsigned int>(left));
        updateCommandStates();
        recalculateVolumes(nullptr, std::string());
    }
    if (right != -1)
    {
        removeCommand(*m_listRight, static_cast<unsigned int>(right));
        updateCommandStates();
        recalculateVolumes(nullptr, std::string());
    }
}

void SwgCuiDroidCommand::update(float deltaTimeSecs)
{
    Globals &g = globals();
    if (!g.chipsWithUnknownStatus.empty())
    {
        g.currentTimer = g.currentTimer + deltaTimeSecs;
        g.timeSinceRequest = g.timeSinceRequest + deltaTimeSecs;
        if (PendingPollSeconds < g.timeSinceRequest)                                                // 0.5
        {
            g.timeSinceRequest = 0.0f;
            ObjectAttributeManager::AttributeVector attributes;
            std::set<NetworkId>::iterator outer = g.chipsWithUnknownStatus.begin();
            while (outer != g.chipsWithUnknownStatus.end())
            {
                Object *const object = NetworkIdManager::getObjectById(*outer);
                ClientObject *const clientObject = object ? object->asClientObject() : nullptr;     // vtable +0x40
                if (!clientObject)
                {
                    ++outer;
                    continue;
                }
                attributes.clear();
                ObjectAttributeManager::getAttributes(clientObject->getNetworkId(), attributes, true, false);
                if (attributes.empty())
                {
                    ++outer;
                    continue;
                }

                bool resolved = false;
                std::set<NetworkId>::iterator node = outer;
                for (ObjectAttributeManager::AttributeVector::const_iterator a = attributes.begin(); a != attributes.end(); ++a)
                {
                    outer = node;
                    // after a match the original goes on with the NEXT node of the set for the remaining attributes; when that is the end the original would use the
                    // set's header (undefined behaviour, only with two "droid_command_name" attributes on one chip), so the end is guarded here
                    if (node != g.chipsWithUnknownStatus.end() && a->first == S::droidCommandAttributeName())
                    {
                        const Unicode::String text = H::getLocalizedDroidCommandName(Unicode::wideToNarrow(a->second));
                        setLocalizedNameForChip(*node, text);
                        std::set<NetworkId>::iterator next = node;
                        ++next;
                        outer = next;
                        g.chipsWithUnknownStatus.erase(node);
                        updateCommandStates();
                        resolved = true;
                    }
                    node = outer;
                }
                if (!resolved)
                    ++outer;
            }

            if (PendingGiveUpSeconds <= g.currentTimer)                                             // 10.0
            {
                for (std::set<NetworkId>::const_iterator i = g.chipsWithUnknownStatus.begin(); i != g.chipsWithUnknownStatus.end(); ++i)
                    removeChipFromLists(*i);
                g.chipsWithUnknownStatus.clear();
            }
        }
    }

    m_buttonLoad->SetEnabled(m_listLeft->GetLastSelectedRow() != -1);
    m_buttonUnload->SetEnabled(m_listRight->GetLastSelectedRow() != -1);
}

// ---- the container messages ------------------------------------------------------------------------------------------------------------------------------------------------

void SwgCuiDroidCommand::onObjectAddedToContainer(const ContainerMsg &msg)
{
    ClientObject *const droid = m_droidControlDevice.getPointer();
    if (!droid)
        return;
    ClientObject *const container = msg.first;
    ClientObject *const datapad = H::getDroidDatapad(*droid);
    if (datapad && container == datapad)
        rebuildData();
}

void SwgCuiDroidCommand::onObjectRemovedFromContainer(const ContainerMsg &msg)
{
    ClientObject *const droid = m_droidControlDevice.getPointer();
    if (!droid)
        return;
    ClientObject *const container = msg.first;
    ClientObject *const datapad = H::getDroidDatapad(*droid);
    if (datapad && container == datapad)
        rebuildData();
}

// ---- OK ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------

// some row of the right list is named by the id
bool SwgCuiDroidCommand::chipWillBeInDroid(const NetworkId &id) const
{
    for (int row = 0; row < rowCount(*m_listRight); ++row)
    {
        const UIData *const data = m_listRight->GetDataAtRow(row);
        if (!data)
            continue;
        if (NetworkId(data->GetName()) == id)
            return true;
    }
    return false;
}

bool SwgCuiDroidCommand::isChipCurrentlyInDroid(const NetworkId &id)
{
    ClientObject *const droid = m_droidControlDevice.getPointer();
    if (!droid)
        return false;
    ClientObject *const datapad = H::getDroidDatapad(*droid);
    if (!datapad)
        return false;
    const Container *const container = ContainerInterface::getContainer(static_cast<const Object &>(*datapad));
    if (!container)
        return false;

    globals().droidProgrammingChipsInDroidDatapad.clear();                                          // the quirk: the set is emptied here
    for (ContainerConstIterator i = container->begin(); i != container->end(); ++i)
    {
        const Object *const child = (*i).getObject();
        if (child && child->getNetworkId() == id)
            return true;
    }
    return false;
}

void SwgCuiDroidCommand::sendDataToServer()
{
    Globals &g = globals();
    g.commands.clear();
    g.chipsToAdd.clear();
    g.chipsToRemove.clear();

    for (int row = 0; row < rowCount(*m_listRight); ++row)
    {
        const UIData *const data = m_listRight->GetDataAtRow(row);
        if (!data)
            continue;
        const std::string name = data->GetName();
        if (H::isAChipInInventory(name))
            g.chipsToAdd.push_back(NetworkId(name));
        else if (!H::isAChipInInventoryOrDatapad(name))
            g.commands.push_back(name);
    }

    // the items that were on the droid and are gone from the right list; the original walks the live set, which the first isChipCurrentlyInDroid empties (see the file header)
    const std::vector<NetworkId> items(g.droidProgrammingChipsInDroidDatapad.begin(), g.droidProgrammingChipsInDroidDatapad.end());
    for (std::vector<NetworkId>::const_iterator i = items.begin(); i != items.end(); ++i)
    {
        if (isChipCurrentlyInDroid(*i) && !chipWillBeInDroid(*i))
            g.chipsToRemove.push_back(*i);
    }

    if (g.commands.empty() && g.chipsToAdd.empty() && g.chipsToRemove.empty())
    {
        CuiMessageBox::createInfoBox(S::no_changes().localize(), nullptr, true);
        closeThroughWorkspace();
        return;
    }

    // the confirmation text: the head, then a blank line and one line per command, per chip to add and per program to remove, then a blank line and the tail
    Unicode::String text = S::changes_message_pre().localize();
    const Unicode::String &separator = S::separator();
    bool first = false;
    for (std::vector<std::string>::const_iterator c = g.commands.begin(); c != g.commands.end(); ++c)
    {
        if (!first)
        {
            text += separator;
            first = true;
        }
        text += separator;
        text += S::command_added().localize() + H::getLocalizedDroidCommandName(*c);
    }
    first = false;
    for (std::vector<NetworkId>::const_iterator c = g.chipsToAdd.begin(); c != g.chipsToAdd.end(); ++c)
    {
        if (!first)
        {
            text += separator;
            first = true;
        }
        const std::string command = H::getDroidCommandNameFromListItemName(c->getValueString());
        text += separator;
        text += S::chip_added().localize() + H::getLocalizedDroidCommandName(command);
    }
    first = false;
    for (std::vector<NetworkId>::const_iterator c = g.chipsToRemove.begin(); c != g.chipsToRemove.end(); ++c)
    {
        if (!first)
        {
            text += separator;
            first = true;
        }
        const std::string command = H::getDroidCommandNameFromListItemName(c->getValueString());
        text += separator;
        text += S::chip_removed().localize() + H::getLocalizedDroidCommandName(command);
    }
    text += separator;
    text += separator;
    text += S::changes_message_post().localize();

    if (CuiMessageBox *const box = CuiMessageBox::createYesNoBox(text, nullptr, true))
        m_callback->connect(box->getTransceiverClosed(), *this, &SwgCuiDroidCommand::sendDataToServerChipCallback);
}

void SwgCuiDroidCommand::sendDataToServerChipCallback(const CuiMessageBox &box)
{
    Globals &g = globals();
    if (box.completedAffirmative())
    {
        SwgCuiDroidCommandHost::Programming programming;
        programming.commands = g.commands;
        programming.chipsToAdd = g.chipsToAdd;
        programming.chipsToRemove = g.chipsToRemove;
        if (m_droidControlDevice.getPointer())
            programming.droid = m_droidControlDevice.getPointer()->getNetworkId();
        if (SwgCuiDroidCommandHost::get().sendProgramming(programming))                             // Controller::appendMessage(0x435, 0, data, 0x23)
        {
            clearData();
            closeThroughWorkspace();
        }
    }
    g.commands.clear();
    g.chipsToAdd.clear();
    g.chipsToRemove.clear();
}

// ---- the process-wide state ------------------------------------------------------------------------------------------------------------------------------------------------

const std::set<NetworkId> &SwgCuiDroidCommand::getChipsWithUnknownStatus() { return globals().chipsWithUnknownStatus; }
const std::vector<NetworkId> &SwgCuiDroidCommand::getChipsToRemove() { return globals().chipsToRemove; }
const std::vector<NetworkId> &SwgCuiDroidCommand::getChipsToAdd() { return globals().chipsToAdd; }
const std::vector<std::string> &SwgCuiDroidCommand::getCommands() { return globals().commands; }
const std::set<NetworkId> &SwgCuiDroidCommand::getDroidProgrammingChipsInDroidDatapad() { return globals().droidProgrammingChipsInDroidDatapad; }
const std::set<NetworkId> &SwgCuiDroidCommand::getDroidProgrammingChipsInInventory() { return globals().droidProgrammingChipsInInventory; }
bool SwgCuiDroidCommand::isDataBuilt() { return globals().dataBuilt; }
bool SwgCuiDroidCommand::isUpdatingListSelections() { return globals().updatingListSelections; }
float SwgCuiDroidCommand::getCurrentTimer() { return globals().currentTimer; }
float SwgCuiDroidCommand::getTimeSinceRequest() { return globals().timeSinceRequest; }

void SwgCuiDroidCommand::resetStateForTests()
{
    Globals &g = globals();
    g.chipsWithUnknownStatus.clear();
    g.chipsToRemove.clear();
    g.chipsToAdd.clear();
    g.commands.clear();
    g.droidProgrammingChipsInDroidDatapad.clear();
    g.droidProgrammingChipsInInventory.clear();
    g.dataBuilt = false;
    g.updatingListSelections = false;
    g.currentTimer = 0.0f;
    g.timeSinceRequest = 0.0f;
}
