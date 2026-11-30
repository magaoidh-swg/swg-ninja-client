// SwgCuiToolbar.cpp -- see SwgCuiToolbar.h.
#include "SwgCuiToolbar.h"

#include "UIColorEffector.h"

#include "ClientMacroManager.h"
#include "ClientObject.h"
#include "Command.h"
#include "CommandTable.h"
#include "CrcString.h"
#include "ClientEffectMessages.h"
#include "CuiIconManager.h"
#include "CuiIconViewer.h"
#include "CuiInventoryManager.h"
#include "CuiMediatorFactory.h"
#include "CuiSoundManager.h"
#include "Fatal.h"
#include "Callback.h"
#include "Message.h"
#include "Receiver.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIString.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UIWidgetStyle.h"
#include "ToolbarWidgets.h"
#include "UIVolumePage.h"

#include <cstdio>
#include <cstring>

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the action ids of the toolbar (CuiActions::toolbarPaneNext / Prev, toolbarPane00 .. 07, toolbarSlot00 .. 23: statics of this TU)
namespace
{
    const char *const cs_actionPaneNext = "toolbarPaneNext";
    const char *const cs_actionPanePrev = "toolbarPanePrev";
    const char *const cs_actionPane[8] = { "toolbarPane00", "toolbarPane01", "toolbarPane02", "toolbarPane03", "toolbarPane04", "toolbarPane05", "toolbarPane06", "toolbarPane07" };
    const char *const cs_actionSlot[24] = {
        "toolbarSlot00", "toolbarSlot01", "toolbarSlot02", "toolbarSlot03", "toolbarSlot04", "toolbarSlot05", "toolbarSlot06", "toolbarSlot07",
        "toolbarSlot08", "toolbarSlot09", "toolbarSlot10", "toolbarSlot11", "toolbarSlot12", "toolbarSlot13", "toolbarSlot14", "toolbarSlot15",
        "toolbarSlot16", "toolbarSlot17", "toolbarSlot18", "toolbarSlot19", "toolbarSlot20", "toolbarSlot21", "toolbarSlot22", "toolbarSlot23" };

    // the popup menu item names / labels
    const char *const cs_menuItemUse = "toolbar_item_use";
    const char *const cs_menuActionPerform = "toolbar_action_perform";
    const char *const cs_menuItemRemove = "toolbar_item_remove";
    const char *const cs_menuCommandDescribe = "toolbar_command_describe";
    const char *const cs_menuItemInfo = "toolbar_item_info";
    const char *const cs_menuSeparatorInsert = "toolbar_separator_insert";
    const char *const cs_menuSeparatorRemove = "toolbar_separator_remove";
    const char *const cs_menuItemBind = "toolbar_item_bind";

    // the settings keys (statics)
    const char *const cs_settingNumPanes = "numPanes";
    const char *const cs_settingNumItems = "numItems";
    const char *const cs_settingItemCmd = "itemCmd";
    const char *const cs_settingItemStr = "itemStr";
    const char *const cs_settingItemType = "itemType";
    const char *const cs_settingItemId = "itemId";

    UIString wide(const std::string &s) { return UIUnicode::narrowToWide(s); }

    std::string keyFor(const char *prefix, int a)                // "%s_%d"
    {
        char buffer[0x80];
        std::snprintf(buffer, sizeof(buffer), "%s_%d", prefix, a);
        return buffer;
    }
    std::string keyFor(const char *prefix, int a, int b)         // "%s_%d_%d"
    {
        char buffer[0x80];
        std::snprintf(buffer, sizeof(buffer), "%s_%d_%d", prefix, a, b);
        return buffer;
    }

    SwgCuiToolbar *s_activeToolbar[2] = { nullptr, nullptr };    // scene * 8
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
class SwgCuiToolbar::SwgCuiToolbarAction : public SwgCuiToolbarHost::Action              // vtable; performAction
{
public:
    explicit SwgCuiToolbarAction(SwgCuiToolbar &toolbar) : m_toolbar(&toolbar) {}        // the toolbar at +4
    virtual bool performAction(const std::string &id, const Unicode::String &) const
    {
        if (id == cs_actionPaneNext)
        {
            m_toolbar->nextPane();
            return true;
        }
        if (id == cs_actionPanePrev)
        {
            m_toolbar->prevPane();
            return true;
        }
        for (int i = 0; i < 8; ++i)
            if (id == cs_actionPane[i])
            {
                m_toolbar->switchToPane(i);
                return true;
            }
        for (int i = 0; i < 24; ++i)
            if (id == cs_actionSlot[i])
            {
                m_toolbar->performToolbarAction(i);
                return true;
            }
        return false;
    }

private:
    SwgCuiToolbar *m_toolbar;
};

class SwgCuiToolbar::KeybindingChangedCallbackReceiver : public CallbackReceiver
{
public:
    explicit KeybindingChangedCallbackReceiver(SwgCuiToolbar &toolbar) : m_toolbar(&toolbar) {}
    virtual void performCallback()
    {
        if (m_toolbar)
            m_toolbar->onKeybindingsChanged();
    }
    void clear() { m_toolbar = nullptr; }
    virtual ~KeybindingChangedCallbackReceiver() {}

private:
    SwgCuiToolbar *m_toolbar;
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiToolbar::SwgCuiToolbar(UIPage &page, bool spaceScene)
: CuiMediator("SwgCuiToolbar", page),
  UIEventCallback(),
  MessageDispatch::Receiver(),
  m_volumePage(nullptr),
  m_tabs(nullptr),
  m_action(nullptr),
  m_toolbarItemPanes(nullptr),
  m_draggingPane(-1),
  m_draggingSlot(-1),
  m_dragCounter(0),
  m_popupPoint(),
  m_popupSlot(-1),
  m_sampleItemPage(nullptr),
  m_sampleSeparatorWidget(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_iconMargin(),
  m_effectorUse(nullptr),
  m_effectorUseChild(nullptr),
  m_sendEquipToolbar(false),
  m_volumeKeyBindings(nullptr),
  m_textPane(nullptr),
  m_mouseDownOnSlot(-1),
  m_lastSize(),
  m_palIconFlashColor(),
  m_sampleItemButton(nullptr),
  m_playerIsSetup(false),
  m_toolbarHasLocalSettings(false),
  m_spaceScene(spaceScene),
  m_keybindingReceiver(nullptr)
{
    s_activeToolbar[m_spaceScene ? 1 : 0] = nullptr;

    // the two colour effectors that flash a slot when it is used: UIColorEffector(white, 3.0 seconds); the child one recolours the "icon" palette target
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (host.createColorEffector)
    {
        m_effectorUse = host.createColorEffector(UIColor::white, 3.0f);
        m_effectorUseChild = host.createColorEffector(UIColor::white, 3.0f);
    }
    else
    {
        m_effectorUse = new UIColorEffector(UIColor::white, 3.0f, false, false, false);        // white, 3.0, background false, tint false, icon false
        m_effectorUseChild = new UIColorEffector(UIColor::white, 3.0f, false, false, false);
    }
    if (m_effectorUse)
        m_effectorUse->Attach(nullptr);
    if (m_effectorUseChild)
        m_effectorUseChild->Attach(nullptr);
    if (m_effectorUse)
        getPage().AddChild(m_effectorUse);                                                // vtable +0x40 of the page
    if (m_effectorUseChild)
    {
        getPage().AddChild(m_effectorUseChild);
        m_effectorUseChild->SetPropertyNarrow(UILowerString("PalTarget"), "icon");
    }

    m_toolbarItemPanes = new ToolbarItemPaneVector(DefaultPaneCount, ToolbarItemPane(DefaultItemCountPerPane));

    getCodeDataObject(TUIVolumePage, m_volumePage, "volumePage", false);
    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);
    getCodeDataObject(TUIPage, m_sampleItemPage, "sampleItemPage", false);
    getCodeDataObject(TUIButton, m_sampleItemButton, "sampleItemButton", false);
    getCodeDataObject(TUIWidget, m_sampleSeparatorWidget, "sampleSeparatorWidget", false);
    getCodeDataObject(TUIVolumePage, m_volumeKeyBindings, "volumeKeyBindings", false);
    getCodeDataObject(TUIText, m_textPane, "textPane", false);

    UIBaseObject *const codeData = const_cast<UIBaseObject *>(getCodeData());
    if (codeData)
    {
        codeData->GetPropertyRect(UILowerString("iconMargin"), m_iconMargin);
        UINarrowString flash;
        codeData->GetPropertyNarrow(UILowerString("iconFlashColor"), flash);
        m_palIconFlashColor = UILowerString(flash);
    }

    m_sampleItemPage->Attach(nullptr);
    m_sampleSeparatorWidget->Attach(nullptr);
    m_sampleItemPage->SetVisible(false);                                                  // only the item page is hidden (vtable +0xb4 on +0xbc)

    setupTabData();
    m_textPane->SetPreLocalized(true);

    connectToMessage("Game::SCENE_CHANGED");                                              // the EGame::SCENE_CHANGED symbol + 1
    connectToMessage("NewbieTutorialRequest");

    m_action = new SwgCuiToolbarAction(*this);
    SwgCuiToolbarHost::addAction(cs_actionPaneNext, m_action);                            // 34 actions in all
    SwgCuiToolbarHost::addAction(cs_actionPanePrev, m_action);
    for (int i = 0; i < 8; ++i)
        SwgCuiToolbarHost::addAction(cs_actionPane[i], m_action);
    for (int i = 0; i < 24; ++i)
        SwgCuiToolbarHost::addAction(cs_actionSlot[i], m_action);

    // the CommandAdded / CommandRemoved / PlayerSetup transceivers (callbacks) are connected by the glue
    // that owns the CreatureObject messages; see onCommandAdded / onCommandRemoved / onPlayerSetup

    setupDefaults();
    registerMediatorObject(*m_volumePage, true);
    registerMediatorObject(*m_tabs, true);
    m_tabs->SetActiveTab(0);

    // the toolbar listens to every widget already on the volume page
    const UIPage::UIObjectList &children = m_volumePage->GetChildrenRef();
    for (UIPage::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        if ((*i)->IsA(TUIWidget))
            static_cast<UIWidget *>(*i)->AddCallback(static_cast<UIEventCallback *>(this));

    m_keybindingReceiver = new KeybindingChangedCallbackReceiver(*this);
}

SwgCuiToolbar::~SwgCuiToolbar()
{
    if (s_activeToolbar[m_spaceScene ? 1 : 0] == this)
        s_activeToolbar[m_spaceScene ? 1 : 0] = nullptr;
    clearWidgets();
    m_effectorUse = nullptr;
    m_effectorUseChild = nullptr;
    delete m_callback;
    m_callback = nullptr;
    deactivate();
    if (m_action)
    {
        SwgCuiToolbarHost::removeAction(m_action);
        delete m_action;
    }
    m_action = nullptr;
    m_volumePage = nullptr;
    m_tabs = nullptr;
    if (m_keybindingReceiver)
    {
        m_keybindingReceiver->clear();
        delete m_keybindingReceiver;
    }
    m_keybindingReceiver = nullptr;
    delete m_toolbarItemPanes;
    m_toolbarItemPanes = nullptr;
}

SwgCuiToolbar *SwgCuiToolbar::getActiveToolbar(bool spaceScene)
{
    return s_activeToolbar[spaceScene ? 1 : 0];
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiToolbar::performActivate()
{
    updateKeyBindings();
    m_lastSize = UIPoint::zero;                                                           // 34 (UIPoint::zero: stores 0 there; one is)
    setIsUpdating(true);
    // the callback (repopulateSlots) on ClientMacroManager's Changed and Reset transceivers: a macro that was created
    // modified or erased updates the slots that show it
    m_callback->connect(*this, &SwgCuiToolbar::onMacrosChangedReset, static_cast<ClientMacroManager::Messages::Changed *>(nullptr));
    m_callback->connect(*this, &SwgCuiToolbar::onMacrosChangedReset, static_cast<ClientMacroManager::Messages::Reset *>(nullptr));

    s_activeToolbar[m_spaceScene ? 1 : 0] = this;
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (Callback *const prefs = host.getKeybindingCallbackPreferences ? host.getKeybindingCallbackPreferences() : nullptr)
        prefs->attachReceiver(*m_keybindingReceiver);
    if (Callback *const map = host.getKeybindingCallbackInputMap ? host.getKeybindingCallbackInputMap() : nullptr)
        map->attachReceiver(*m_keybindingReceiver);
}

void SwgCuiToolbar::performDeactivate()
{
    setIsUpdating(false);
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (Callback *const prefs = host.getKeybindingCallbackPreferences ? host.getKeybindingCallbackPreferences() : nullptr)
        prefs->detachReceiver(*m_keybindingReceiver);
    if (Callback *const map = host.getKeybindingCallbackInputMap ? host.getKeybindingCallbackInputMap() : nullptr)
        map->detachReceiver(*m_keybindingReceiver);
    m_callback->disconnect(*this, &SwgCuiToolbar::onMacrosChangedReset, static_cast<ClientMacroManager::Messages::Changed *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiToolbar::onMacrosChangedReset, static_cast<ClientMacroManager::Messages::Reset *>(nullptr));
    s_activeToolbar[m_spaceScene ? 1 : 0] = nullptr;
}

// the scene changed -> repopulate; the tutorial asks for the toolbar to be equipped -> remember to answer on the next drop into it
void SwgCuiToolbar::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    if (message.isType("Game::SCENE_CHANGED"))
    {
        repopulateSlots();
        return;
    }
    if (message.isType("NewbieTutorialRequest"))
    {
        typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
        const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
        if (payload)
        {
            Archive::ReadIterator ri = payload->getValue().begin();
            const NewbieTutorialRequest request(ri);
            if (request.getRequest() == "equipToolbar")
                m_sendEquipToolbar = true;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the index of `widget` among the volume page's children that take input (the slot widgets); -1 with a warning when it is not one of them
int SwgCuiToolbar::discoverToolbarSlot(UIWidget *widget) const
{
    if (!widget)
        return -1;
    int index = 0;
    const UIPage::UIObjectList &children = m_volumePage->GetChildrenRef();
    for (UIPage::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        if (!(*i)->IsA(TUIWidget))
            continue;
        UIWidget *const w = static_cast<UIWidget *>(*i);
        if (w->HasAttribute(UIWidget::BF_GetsInput))
        {
            if (w == widget)
                return index;
            ++index;
        }
    }
    Warning("the toolbar widget wasn't on the toolbar.\n");
    return -1;
}

// sprintf("%d", slot) names the child
UIWidget *SwgCuiToolbar::getToolbarItemWidget(int slot) const
{
    char name[0x40];
    std::snprintf(name, sizeof(name), "%d", slot);
    return dynamic_cast<UIWidget *>(m_volumePage->GetChild(name));
}

CuiDragInfo *SwgCuiToolbar::getToolbarItem(int pane, int slot)
{
    if (slot < 0 || pane < 0)
        return nullptr;
    if (static_cast<size_t>(pane) >= m_toolbarItemPanes->size())
    {
        Warning("the pane request (%d) for the toolbar was > data vector size (%d)", pane, static_cast<int>(m_toolbarItemPanes->size()));
        return nullptr;
    }
    ToolbarItemPane &items = (*m_toolbarItemPanes)[static_cast<size_t>(pane)];
    if (static_cast<size_t>(slot) >= items.size())
    {
        Warning("toolbar action slot requested (%d) > size of items data vector (%d)", slot, static_cast<int>(items.size()));
        return nullptr;
    }
    return &items[static_cast<size_t>(slot)];
}

CuiDragInfo *SwgCuiToolbar::getToolbarItem(int slot)
{
    int pane = static_cast<int>(m_tabs->GetActiveTab());
    if (pane < 0 && m_tabs->GetTabCount() != 0)
    {
        pane = 0;
        m_tabs->SetActiveTab(0);
    }
    return getToolbarItem(pane, slot);
}

int SwgCuiToolbar::getCurrentPane() const
{
    return static_cast<int>(m_tabs->GetActiveTab());
}

void SwgCuiToolbar::setToolbarItem(int pane, int slot, const CuiDragInfo &item)
{
    if (pane < 0 || slot < 0)
        return;
    CuiDragInfo *const dest = getToolbarItem(pane, slot);
    if (!dest)
        return;
    *dest = item;
    if (pane == static_cast<int>(m_tabs->GetActiveTab()))
        populateSlot(slot);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiToolbar::nextPane()
{
    const int count = static_cast<int>(m_tabs->GetTabCount());
    if (count > 0)
    {
        int pane = static_cast<int>(m_tabs->GetActiveTab()) + 1;
        if (pane >= count)
            pane = 0;
        m_tabs->SetActiveTab(pane);
    }
}

void SwgCuiToolbar::prevPane()
{
    const int count = static_cast<int>(m_tabs->GetTabCount());
    if (count > 0)
    {
        int pane = static_cast<int>(m_tabs->GetActiveTab()) - 1;
        if (pane < 0)
            pane = count - 1;
        m_tabs->SetActiveTab(pane);
    }
}

void SwgCuiToolbar::switchToPane(int pane)
{
    if (pane == static_cast<int>(m_tabs->GetActiveTab()))
        return;
    const int count = static_cast<int>(m_tabs->GetTabCount());
    if (pane >= 0 && pane < count)
        m_tabs->SetActiveTab(pane);
    else
        CuiSoundManager::play("negative");
}

// flashes the slot, then performs the entry; an empty slot or a failed perform plays the negative sound
bool SwgCuiToolbar::performToolbarAction(int slot)
{
    CuiDragInfo *const item = getToolbarItem(static_cast<int>(m_tabs->GetActiveTab()), slot);
    if (!item)
        return false;

    if (UIWidget *const widget = getToolbarItemWidget(slot))
    {
        SwgCuiToolbarHost::cancelEffector(m_effectorUse, widget);
        static const UIColor flash(0x88, 0x88, 0x88, 0xff);
        widget->SetColor(flash, false);
        SwgCuiToolbarHost::executeEffector(m_effectorUse, widget);
    }
    if (item->type == CuiDragInfoTypes::CDIT_none)
    {
        CuiSoundManager::play("negative");
        return false;
    }
    bool performed = false;
    if (SwgCuiToolbarHost::services().performDragInfo)
        performed = SwgCuiToolbarHost::services().performDragInfo(*item);
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiToolbar::performToolbarAction: executing a drag info (CuiMessageQueueManager, the radial default action; hook not installed)");
    if (!performed)
    {
        Warning("SwgCuiToolbar::performToolbarAction (%d) failed", slot);
        CuiSoundManager::play("negative");
        return false;
    }
    CuiSoundManager::play("select_popup");
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the widget that shows an entry: a button with the command's icon, a button for an existing macro, a 3D icon for an object the player carries; a sample
// item page for everything else
UIWidget *SwgCuiToolbar::createToolbarWidget(const CuiDragInfo &item)
{
    UIWidget *widget = nullptr;
    if (item.type == CuiDragInfoTypes::CDIT_command || (item.type == CuiDragInfoTypes::CDIT_macro && ClientMacroManager::findMacroData(item.cmd)))
    {
        if (UIImageStyle *const iconStyle = CuiIconManager::findIconImageStyle(item))
        {
            UIButton *const button = dynamic_cast<UIButton *>(m_sampleItemButton->DuplicateObject());     // vtable +0x6c
            if (button)
            {
                button->SetAutoPressByDrag(false);
                if (UIButtonStyle *const buttonStyle = CuiIconManager::findButtonStyle(item))
                    button->SetStyle(buttonStyle);
                button->SetIcon(iconStyle);
                widget = button;
            }
        }
    }
    else if (item.type == CuiDragInfoTypes::CDIT_object)
    {
        if (ClientObject *const object = item.getClientObject())
        {
            if (CuiInventoryManager::isOnCreature(*object))
            {
                if (CuiIconViewer *const viewer = CuiIconManager::createObjectIcon(*object, CuiDragInfo::DragTypes::GameObject))
                {
                    viewer->setDrawName(false);
                    viewer->setFitDistanceFactor(0.8f);
                    viewer->setRotateSpeed(0.5f);
                    UIWidget &viewerWidget = viewer->widget();
                    viewerWidget.SetContextCapable(true, true);
                    viewerWidget.SetContextCapable(false, false);
                    viewerWidget.SetPropertyNarrow(UILowerString("TextStyleBottom"), CuiIconManager::getFontPathSmall());
                    viewerWidget.SetName("Tool3dObj");
                    widget = &viewerWidget;
                    CuiIconManager::registerObjectIcon(*viewer, nullptr);
                    widget->SetParent(UIManager::gUIManager().GetRootPage());
                    widget->SetPropertyNarrow(UILowerString("PalBgTint"), "back1");
                    if (UIButtonStyle *const buttonStyle = CuiIconManager::findButtonStyle(item))
                    {
                        buttonStyle->ApplyToWidget(*widget);
                        widget->SetBackgroundOpacity(1.0f);
                        widget->SetPropertyBoolean(CuiIconManager::Properties::ModifyBackgroundOpacity, false);
                    }
                    else
                    {
                        widget->SetBackgroundOpacity(0.0f);
                        widget->RemoveProperty(CuiIconManager::Properties::ModifyBackgroundOpacity);
                    }
                    widget->Link();                                                       // vtable +0x68
                    widget->SetParent(nullptr);
                }
            }
        }
    }

    if (!widget)
        widget = dynamic_cast<UIWidget *>(m_sampleItemPage->DuplicateObject());
    if (widget)
        item.setWidget(*widget);
    return widget;
}

void SwgCuiToolbar::populateSlot(int slot)
{
    CuiDragInfo *const item = getToolbarItem(slot);
    if (!item)
        return;
    UIWidget *const slotWidget = getToolbarItemWidget(slot);
    if (!slotWidget)
        return;

    if (CuiIconViewer *const oldViewer = dynamic_cast<CuiIconViewer *>(slotWidget))
        CuiIconManager::unregisterObjectIcon(*oldViewer);

    if (item->type == CuiDragInfoTypes::CDIT_macro)
    {
        if (const ClientMacroManager::Data *const macro = ClientMacroManager::findMacroData(item->cmd))
        {
            item->name = wide(macro->userDefinedName);
            item->str = macro->commandString;
        }
        else
            item->type = CuiDragInfoTypes::CDIT_none;
    }

    UIWidget *widget = createToolbarWidget(*item);
    if (!widget)
    {
        widget = dynamic_cast<UIWidget *>(m_sampleItemPage->DuplicateObject());
        widget->CopyPropertiesFrom(*slotWidget);                                          // vtable +0x3c
    }
    widget->SetVisible(true);
    widget->SetEnabled(true);
    widget->SetGetsInput(true);
    widget->SetDragable(true);
    widget->SetProperty(UILowerString("DragAccepts"), wide("GameObject,Command,Macro"));
    widget->SetAbsorbsInput(true);
    widget->SetContextCapable(true, true);
    widget->SetOpacityRelativeMin(1.0f);                                                  // +0x20
    widget->AddCallback(static_cast<UIEventCallback *>(this));
    widget->SetLocation(UIPoint(m_iconMargin.left, m_iconMargin.top), false);
    widget->SetSize(UISize(slotWidget->GetSize().x - m_iconMargin.left - m_iconMargin.right, slotWidget->GetSize().y - m_iconMargin.top - m_iconMargin.bottom));     // vtable +0x78
    widget->SetName(slotWidget->GetName());
    slotWidget->SetVisible(false);
    m_volumePage->Pack();                                                                 // vtable +0xec
    m_volumePage->InsertChildBefore(widget, slotWidget);                                  // vtable +0xe8
    slotWidget->RemoveCallback(static_cast<UIEventCallback *>(this));
    m_volumePage->RemoveChild(slotWidget);                                                // vtable +0x44
    m_volumePage->Pack();
    widget->Link();                                                                       // vtable +0x68
}

// the pane number text (one based: push active tab + 1 to the "%d" formatter), then every slot of the first pane
void SwgCuiToolbar::repopulateSlots()
{
    char number[0x40];
    std::snprintf(number, sizeof(number), "%d", static_cast<int>(m_tabs->GetActiveTab()) + 1);
    m_textPane->SetLocalText(wide(number));
    const int count = m_toolbarItemPanes->empty() ? 0 : static_cast<int>((*m_toolbarItemPanes)[0].size());
    for (int i = 0; i < count; ++i)
        populateSlot(i);
}

// stops listening to every widget of the page and unregisters the 3D icons, then clears the page
void SwgCuiToolbar::clearWidgets()
{
    const UIPage::UIObjectList children = m_volumePage->GetChildrenRef();
    for (UIPage::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        if (!(*i)->IsA(TUIWidget))
            continue;
        UIWidget *const w = static_cast<UIWidget *>(*i);
        w->RemoveCallback(static_cast<UIEventCallback *>(this));
        if (CuiIconViewer *const viewer = dynamic_cast<CuiIconViewer *>(w))
            CuiIconManager::unregisterObjectIcon(*viewer);
    }
    m_volumePage->Clear();                                                                // vtable +0xf0
}

// one tab per pane, labelled with its number
void SwgCuiToolbar::setupTabData()
{
    m_tabs->Clear();
    const int count = static_cast<int>(m_toolbarItemPanes->size());
    for (int i = 0; i < count; ++i)
    {
        char number[0x40];
        std::snprintf(number, sizeof(number), "%d", i);
        m_tabs->AppendTab(wide(number), nullptr);
    }
}

// separators only show while the bar is wider than its minimum width
void SwgCuiToolbar::updateFromSizes()
{
    UIPage &page = getPage();
    const bool wide = page.GetMinimumSize().x < page.GetSize().x;
    const UIPage::UIObjectList &children = m_volumePage->GetChildrenRef();
    for (UIPage::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        if ((*i)->IsA(TUIWidget))
        {
            UIWidget *const w = static_cast<UIWidget *>(*i);
            if (!w->HasAttribute(UIWidget::BF_GetsInput))
                w->SetVisible(wide);
        }
    m_volumePage->Pack();
    const UIPage::UIObjectList &keys = m_volumeKeyBindings->GetChildrenRef();
    for (UIPage::UIObjectList::const_iterator i = keys.begin(); i != keys.end(); ++i)
        if ((*i)->IsA(TUIWidget) && !(*i)->IsA(TUIText))
            static_cast<UIWidget *>(*i)->SetVisible(wide);
    m_volumeKeyBindings->Pack();
    m_lastSize = page.GetSize();
}

// the first toolbar of a character: attack on pane 1, movement and posture commands and the emotes on panes 0 and 2
void SwgCuiToolbar::setupDefaults()
{
    CuiDragInfo item;
    item.type = CuiDragInfoTypes::CDIT_command;
    item.cmd.clear();
    item.str = "/attack";
    setToolbarItem(1, 0, item);
    item.str = "/follow";
    setToolbarItem(0, 10, item);
    item.str = "/stopFollow";
    setToolbarItem(0, 11, item);
    const bool space = SwgCuiToolbarHost::services().isHudSceneTypeSpace ? SwgCuiToolbarHost::services().isHudSceneTypeSpace() : false;
    if (!space)
    {
        static const struct { int pane, slot; const char *command; } defaults[] = {
            // slot 1 is "/kneel", slot 2 "/sit"
            { 0, 0, "/stand" }, { 0, 1, "/kneel" }, { 0, 2, "/sit" }, { 0, 3, "/prone" }, { 0, 4, "/burstRun" },
            { 2, 0, "/beckon" }, { 2, 1, "/bow" }, { 2, 2, "/smile" }, { 2, 3, "/cheer" }, { 2, 4, "/agree" }, { 2, 5, "/disagree" },
            { 2, 6, "/shrug" }, { 2, 7, "/laugh" }, { 2, 8, "/mood happy" }, { 2, 9, "/mood angry" }, { 2, 10, "/mood sad" }, { 2, 11, "/mood none" } };
        for (size_t i = 0; i < sizeof(defaults) / sizeof(defaults[0]); ++i)
        {
            item.str = defaults[i].command;
            setToolbarItem(defaults[i].pane, defaults[i].slot, item);
        }
    }
    repopulateSlots();
}

// the key binding text under every slot ("CMD_uiToolbarSlot%02d")
void SwgCuiToolbar::updateKeyBindings()
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (host.hasGameInputMap ? !host.hasGameInputMap() : false)
    {
        Warning("No inputmap");
        return;
    }
    if (!host.getKeyBindingString)
    {
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiToolbar::updateKeyBindings: the game input map (Game::getGameInputMap; hook not installed)");
        return;
    }
    int index = 0;
    const UIPage::UIObjectList &children = m_volumeKeyBindings->GetChildrenRef();
    for (UIPage::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIText *const text = dynamic_cast<UIText *>(*i);
        if (!text)
            continue;
        char command[0x40];
        std::snprintf(command, sizeof(command), "CMD_uiToolbarSlot%02d", index);
        UIString binding;
        if (!host.getKeyBindingString(command, binding))
            Warning("no binding string for [%s]", command);
        else
        {
            text->SetPreLocalized(true);
            text->SetLocalText(binding);
        }
        ++index;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiToolbar::OnTabbedPaneChanged(UIWidget *context)
{
    if (context == m_tabs)
    {
        m_mouseDownOnSlot = -1;
        repopulateSlots();
    }
}

void SwgCuiToolbar::OnVolumePageSelectionChanged(UIWidget *)
{
}

bool SwgCuiToolbar::OnMessage(UIWidget *context, const UIMessage &msg)
{
    UIPage &page = getPage();
    switch (msg.Type)
    {
    case UIMessage::ContextRequest:                                                      // 0x16: the slot menu
        if (context->GetParent() == m_volumePage || context == m_volumePage)
        {
            m_popupPoint = msg.MouseCoords;
            m_popupSlot = -1;
            UIPopupMenu *const popup = UIPopupMenu::CreatePopupMenu(page);                // the page's popup style
            if (!popup)
                return true;
            if (context != m_volumePage && context->GetParent() == m_volumePage && context->HasAttribute(UIWidget::BF_AbsorbsInput))
            {
                const int slot = discoverToolbarSlot(context);
                m_popupSlot = slot;
                if (slot < 0)
                    return false;
                CuiDragInfo *const item = getToolbarItem(slot);
                if (item)
                {
                    bool describable = true;
                    if (item->type == CuiDragInfoTypes::CDIT_object)
                    {
                        if (item->getClientObject())
                            popup->AddItem(cs_menuItemUse, std::string("Use Item"));
                    }
                    else if (item->type != CuiDragInfoTypes::CDIT_none)
                    {
                        popup->AddItem(cs_menuActionPerform, std::string("Perform Action"));
                        if (item->type == CuiDragInfoTypes::CDIT_command && item->str.empty())
                        {
                            if (item->cmd.empty())
                                describable = false;
                            else
                            {
                                std::string text;
                                SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
                                describable = host.getInputMapCommandText ? host.getInputMapCommandText(item->cmd, text) : false;
                                if (describable)
                                    describable = text.compare(0, 4, "/ui ") != 0;
                            }
                        }
                    }
                    popup->AddItem(cs_menuItemRemove, std::string("Remove"));
                    if (describable)
                        popup->AddItem(cs_menuCommandDescribe, std::string("Describe"));
                }
            }
            // world location + mouse + UIPoint::one: the menu opens one pixel below and right of the cursor
            const UIPoint world = context->GetWorldLocation();
            popup->SetLocation(UIPoint(world.x + msg.MouseCoords.x + UIPoint::one.x, world.y + msg.MouseCoords.y + UIPoint::one.y), false);
            popup->AddCallback(static_cast<UIEventCallback *>(this));
            UIMenuContext::PushContextWidget(popup, 0, true);
            return false;
        }
        break;

    case UIMessage::DragStart:                                                           // 0x19
        if (context->GetParent() == m_volumePage)
        {
            m_mouseDownOnSlot = -1;
            if (context->HasAttribute(UIWidget::BF_AbsorbsInput))
            {
                const int slot = discoverToolbarSlot(context);
                if (slot < 0)
                    return false;
                m_draggingPane = static_cast<int>(m_tabs->GetActiveTab());
                if (m_draggingPane < 0)
                    return false;
                if (!getToolbarItem(m_draggingPane, slot))
                    return false;
                m_draggingSlot = slot;
                m_dragCounter = UIManager::gUIManager().GetDragCounter();                 // UIManager +0xd4 (read directly, as the original)
            }
            return false;
        }
        break;

    case UIMessage::DragEnd:                                                             // 0x1a
        if (context->GetParent() == m_volumePage)
        {
            UIWidget *const source = msg.DragSource;
            if (source != context && source->GetParent() != context)
            {
                const int slot = discoverToolbarSlot(context);
                if (slot < 0)
                    return false;
                const int dragCounterNow = UIManager::gUIManager().GetDragCounter();      // UIManager +0xd4
                if (m_dragCounter != dragCounterNow)
                {
                    // dropped from outside the toolbar
                    if (!msg.DragObject)
                        return false;
                    CuiDragInfo item(*msg.DragObject);
                    setToolbarItem(static_cast<int>(m_tabs->GetActiveTab()), slot, item);
                    saveSettings();                                                       // vtable slot 5
                    if (m_sendEquipToolbar)
                    {
                        m_sendEquipToolbar = false;
                        if (SwgCuiToolbarHost::services().sendNewbieTutorialResponse)
                            SwgCuiToolbarHost::services().sendNewbieTutorialResponse("equipToolbar");
                        else
                            SwgCuiToolbarHost::reportUnimplemented("SwgCuiToolbar: NewbieTutorialResponse send (hook not installed)");
                    }
                    return false;
                }
                // moved inside the toolbar: the dragged entry goes to the target slot and the source slot is emptied
                CuiDragInfo *const dragged = getToolbarItem(m_draggingPane, m_draggingSlot);
                if (!dragged)
                    return false;
                const CuiDragInfo copy(*dragged);
                setToolbarItem(static_cast<int>(m_tabs->GetActiveTab()), slot, copy);
                setToolbarItem(m_draggingPane, m_draggingSlot, CuiDragInfo());
                saveSettings();
                return false;
            }
            return false;
        }
        break;

    case UIMessage::DragOver:                                                            // 0x1c
        context->SetDropFlagOk(false);
        if (context->GetParent() == m_volumePage)
        {
            UIWidget *const source = msg.DragSource;
            if (source != context && source->GetParent() != context)
            {
                if (!msg.DragObject)
                    return false;
                CuiDragInfo item(*msg.DragObject);
                ClientObject *const object = item.getClientObject();
                const bool ok = object ? CuiInventoryManager::isOnCreature(*object) : true;
                context->SetDropFlagOk(ok);
                return false;
            }
            return false;
        }
        break;

    case UIMessage::LeftMouseDoubleClick:                                                // 0xb
        if (context->GetParent() == m_volumePage)
        {
            discoverToolbarSlot(context);
            return false;
        }
        break;

    case UIMessage::LeftMouseDown:                                                       // 7
        if (context->GetParent() == m_volumePage)
        {
            const int slot = discoverToolbarSlot(context);
            if (slot >= 0)
            {
                m_mouseDownOnSlot = slot;
                return false;
            }
        }
        break;

    case UIMessage::LeftMouseUp:                                                         // 0xe
        if (context->GetParent() == m_volumePage)
        {
            const int slot = discoverToolbarSlot(context);
            if (slot >= 0)
            {
                if (m_mouseDownOnSlot == slot)
                    performToolbarAction(slot);
                m_mouseDownOnSlot = -1;
                return false;
            }
        }
        break;

    default:
        break;
    }
    return true;
}

void SwgCuiToolbar::OnPopupMenuSelection(UIWidget *context)
{
    const UIPopupMenu *const popup = dynamic_cast<const UIPopupMenu *>(context);
    if (!popup)
        return;
    const std::string &selected = popup->GetSelectedName();
    if (selected == cs_menuItemRemove)
    {
        if (m_popupSlot < 0)
            return;
        const int pane = static_cast<int>(m_tabs->GetActiveTab());
        if (pane < 0)
            return;
        setToolbarItem(pane, m_popupSlot, CuiDragInfo());
        saveSettings();                                                                   // vtable slot 5
        return;
    }
    if (selected == cs_menuItemUse || selected == cs_menuActionPerform)
    {
        if (m_popupSlot >= 0)
            performToolbarAction(m_popupSlot);
        return;
    }
    if (selected == cs_menuItemInfo || selected == cs_menuSeparatorInsert || selected == cs_menuSeparatorRemove || selected == cs_menuItemBind)
        return;                                                                           // the entries exist as names but have no handler in this build
    if (selected == cs_menuCommandDescribe && m_popupSlot >= 0)
    {
        CuiDragInfo *const item = getToolbarItem(m_popupSlot);
        if (!item)
            return;
        if (item->type == CuiDragInfoTypes::CDIT_object)
        {
            SwgCuiToolbarHost::performAction("examine", wide(item->objectId.getValueString()));
            return;
        }
        if (item->type == CuiDragInfoTypes::CDIT_command)
        {
            if (!item->str.empty())
            {
                SwgCuiToolbarHost::performAction("commandBrowserString", wide(item->str));
                return;
            }
            if (!item->cmd.empty())
            {
                std::string text;
                SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
                if (!(host.getInputMapCommandText && host.getInputMapCommandText(item->cmd, text)))
                {
                    Warning("SwgCuiToolbar desctibe on bad entry");
                    return;
                }
                SwgCuiToolbarHost::performAction("commandBrowserString", wide(text));
                return;
            }
            // a command entry with neither a string nor a name falls through to the macro browser call in the original
        }
        else if (item->type != CuiDragInfoTypes::CDIT_macro)
            return;
        SwgCuiToolbarHost::performAction("commandBrowserMacro", wide(item->cmd));
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// object entries follow their object: gone or no longer carried -> the entry is cleared (once the player is set up) and the slot repopulated
void SwgCuiToolbar::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    const int pane = static_cast<int>(m_tabs->GetActiveTab());
    if (pane >= 0 && static_cast<size_t>(pane) < m_toolbarItemPanes->size())
    {
        ToolbarItemPane &items = (*m_toolbarItemPanes)[static_cast<size_t>(pane)];
        for (size_t slot = 0; slot < items.size(); ++slot)
        {
            CuiDragInfo &item = items[slot];
            if (item.type != CuiDragInfoTypes::CDIT_object)
                continue;
            UIWidget *const widget = getToolbarItemWidget(static_cast<int>(slot));
            const bool isViewer = widget && !widget->IsA(TUIPage);                         // not a page = the 3D icon
            ClientObject *const object = item.getClientObject();
            if (!object)
            {
                if (m_playerIsSetup)
                    item.clear();
                if (isViewer)
                    populateSlot(static_cast<int>(slot));
            }
            else
            {
                const bool carried = CuiInventoryManager::isOnCreature(*object);
                if (!isViewer)
                {
                    if (carried)
                        populateSlot(static_cast<int>(slot));
                }
                else if (!carried)
                {
                    item.clear();
                    populateSlot(static_cast<int>(slot));
                }
            }
        }
        // the width test sits inside the active pane guard in the original
        if (getPage().GetSize().x != m_lastSize.x)
            updateFromSizes();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiToolbar::saveSettings() const
{
    CuiMediator::saveSettings();
    const std::string &owner = getMediatorDebugName();
    const int numPanes = static_cast<int>(m_toolbarItemPanes->size());
    SwgCuiToolbarHost::settingsSaveInteger(owner, cs_settingNumPanes, numPanes);
    int paneIndex = 0;
    int firstPaneItems = 0;
    for (ToolbarItemPaneVector::const_iterator pane = m_toolbarItemPanes->begin(); pane != m_toolbarItemPanes->end(); ++pane, ++paneIndex)
    {
        const int items = static_cast<int>(pane->size());
        if (paneIndex == 0)
            firstPaneItems = items;
        else if (items != firstPaneItems)
        {
            Warning("SwgCuiToolbar error saving toolbar.  Pane [%d] has [%d] items, but first panes had [%d] items.", paneIndex, items, firstPaneItems);
            break;
        }
        SwgCuiToolbarHost::settingsSaveInteger(owner, keyFor(cs_settingNumItems, paneIndex), items);
        int slot = 0;
        for (ToolbarItemPane::const_iterator it = pane->begin(); it != pane->end(); ++it, ++slot)
        {
            const char *const typeName = CuiDragInfo::getDragTypeString(it->type);
            if (!typeName)
            {
                // an empty slot is written as four empty values
                SwgCuiToolbarHost::settingsSaveData(owner, keyFor(cs_settingItemType, paneIndex, slot), std::string());
                SwgCuiToolbarHost::settingsSaveData(owner, keyFor(cs_settingItemCmd, paneIndex, slot), std::string());
                SwgCuiToolbarHost::settingsSaveData(owner, keyFor(cs_settingItemStr, paneIndex, slot), std::string());
                SwgCuiToolbarHost::settingsSaveData(owner, keyFor(cs_settingItemId, paneIndex, slot), std::string());
                continue;
            }
            SwgCuiToolbarHost::settingsSaveData(owner, keyFor(cs_settingItemType, paneIndex, slot), typeName);
            if (!it->cmd.empty())
                SwgCuiToolbarHost::settingsSaveData(owner, keyFor(cs_settingItemCmd, paneIndex, slot), it->cmd);
            if (!it->str.empty())
                SwgCuiToolbarHost::settingsSaveData(owner, keyFor(cs_settingItemStr, paneIndex, slot), it->str);
            if (it->objectId.isValid())
                SwgCuiToolbarHost::settingsSaveData(owner, keyFor(cs_settingItemId, paneIndex, slot), it->objectId.getValueString());
        }
    }
    if (paneIndex != numPanes)
        Warning("SwgCuiToolbar could not save all the toolbar panes, loaded %d of %d", paneIndex, numPanes);
}

void SwgCuiToolbar::loadSettings()
{
    CuiMediator::loadSettings();
    const std::string &owner = getMediatorDebugName();
    int numPanes = 0;
    if (!SwgCuiToolbarHost::settingsLoadInteger(owner, cs_settingNumPanes, numPanes))
        return;

    m_toolbarHasLocalSettings = true;
    // the panes are rebuilt empty, then filled from the settings
    m_toolbarItemPanes->assign(static_cast<size_t>(numPanes > 0 ? numPanes : 0), ToolbarItemPane());
    setupTabData();

    int paneIndex = 0;
    int firstPaneItems = 0;
    for (ToolbarItemPaneVector::iterator pane = m_toolbarItemPanes->begin(); pane != m_toolbarItemPanes->end(); ++pane, ++paneIndex)
    {
        int numItems = 0;
        if (!SwgCuiToolbarHost::settingsLoadInteger(owner, keyFor(cs_settingNumItems, paneIndex), numItems))
        {
            Warning("SwgCuiToolbar could not load num items for pane %d", paneIndex);
            break;
        }
        if (paneIndex == 0)
            firstPaneItems = numItems;
        else if (numItems != firstPaneItems)
        {
            Warning("SwgCuiToolbar error loading toolbar.  Pane [%d] has [%d] items, but first panes had [%d] items.", paneIndex, numItems, firstPaneItems);
            break;
        }
        pane->assign(static_cast<size_t>(numItems > 0 ? numItems : 0), CuiDragInfo());
        int slot = 0;
        for (ToolbarItemPane::iterator it = pane->begin(); it != pane->end(); ++it, ++slot)
        {
            std::string typeName;
            SwgCuiToolbarHost::settingsLoadData(owner, keyFor(cs_settingItemType, paneIndex, slot), typeName);
            if (typeName.empty())
                continue;
            const CuiDragInfoTypes::Type type = CuiDragInfo::getDragType(typeName);
            if (type == CuiDragInfoTypes::CDIT_none)
            {
                Warning("SwgCuiToolbar loaded invalid drag type item [%s] for toolbar pane %d, item %d", typeName.c_str(), paneIndex, slot);
                continue;
            }
            it->type = type;
            std::string value;
            SwgCuiToolbarHost::settingsLoadData(owner, keyFor(cs_settingItemCmd, paneIndex, slot), value);
            it->cmd = value;
            value.clear();
            SwgCuiToolbarHost::settingsLoadData(owner, keyFor(cs_settingItemStr, paneIndex, slot), value);
            it->str = value;
            value.clear();
            // only the load result is tested; a loaded empty value parses to the zero id
            if (SwgCuiToolbarHost::settingsLoadData(owner, keyFor(cs_settingItemId, paneIndex, slot), value))
                it->objectId = CachedNetworkId(value);
            else if (type == CuiDragInfoTypes::CDIT_object)
                Warning("SwgCuiToolbar loaded type object but could not find NetworkId for toolbar pane %d, item %d", paneIndex, slot);
        }
    }
    if (paneIndex != numPanes)
        Warning("SwgCuiToolbar could not load all the toolbar panes, loaded %d of %d", paneIndex, numPanes);
    repopulateSlots();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// CommandTable::getCommand(normalizeAndCalculate(name)) is not the null command and its
// visibleToClients (Command +0x6c) is at least 2 (the commands that go on the toolbar)
bool SwgCuiToolbar::isToolbarCommand(const std::string &commandName)
{
    const Command &command = CommandTable::getCommand(CrcString::normalizeAndCalculate(commandName.c_str()));
    return !command.isNull() && command.m_visibleToClients >= 2;                                                  // cmp [eax+0x6c], 2; jl
}

// a command the character has just learned goes into the first empty slot of the current pane (unless it is on the toolbar already)
void SwgCuiToolbar::onCommandAdded(bool isLocalPlayer, const std::string &commandName)
{
    if (!isLocalPlayer)
    {
        Warning("received command added for non-player");
        return;
    }
    if (!isToolbarCommand(commandName))
        return;
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();

    if (host.showCommandAcquiredMessage)
        host.showCommandAcquiredMessage(commandName);                                     // ui_skl:command_acquired_prose
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiToolbar::onCommandAdded: the command acquired message (hook not installed)");

    const std::string text = "/" + commandName;
    for (ToolbarItemPaneVector::const_iterator pane = m_toolbarItemPanes->begin(); pane != m_toolbarItemPanes->end(); ++pane)
        for (ToolbarItemPane::const_iterator it = pane->begin(); it != pane->end(); ++it)
            if (it->str == text)
                return;

    const int current = static_cast<int>(m_tabs->GetActiveTab());
    if (current < 0 || static_cast<size_t>(current) >= m_toolbarItemPanes->size())
        return;
    const ToolbarItemPane &items = (*m_toolbarItemPanes)[static_cast<size_t>(current)];
    for (size_t slot = 0; slot < items.size(); ++slot)
    {
        if (items[slot].type == CuiDragInfoTypes::CDIT_none)
        {
            CuiDragInfo item;
            item.type = CuiDragInfoTypes::CDIT_command;
            item.str = text;
            setToolbarItem(current, static_cast<int>(slot), item);
            return;
        }
    }
}

// a command the character lost is cleared from every slot that holds it -- unless the player's command list (CreatureObject +0x2ac, searched with
// still holds the name (another skill still grants it)
void SwgCuiToolbar::onCommandRemoved(bool isLocalPlayer, const std::string &commandName)
{
    if (!isToolbarCommand(commandName) || !isLocalPlayer)
        return;
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (host.playerHasCommand)
    {
        if (host.playerHasCommand(commandName))
            return;
    }
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiToolbar::onCommandRemoved: the player's command list test (CreatureObject +0x2ac; playerHasCommand hook not installed): the entries are cleared");
    const std::string text = "/" + commandName;
    bool changed = false;
    for (ToolbarItemPaneVector::iterator pane = m_toolbarItemPanes->begin(); pane != m_toolbarItemPanes->end(); ++pane)
        for (ToolbarItemPane::iterator it = pane->begin(); it != pane->end(); ++it)
            if (it->str == text)
            {
                it->clear();
                changed = true;
            }
    if (changed)
        repopulateSlots();
}

// a character that has played less than ten minutes gets all its commands on the toolbar
void SwgCuiToolbar::onPlayerSetup(bool isLocalPlayer, bool gameFlagNotSetup, int playedTimeSeconds, const std::vector<std::string> &commands)
{
    if (gameFlagNotSetup)
        m_playerIsSetup = true;
    if (isLocalPlayer && !m_toolbarHasLocalSettings)
    {
        m_toolbarHasLocalSettings = true;
        if (static_cast<float>(playedTimeSeconds) < 600.0f)
            for (size_t i = 0; i < commands.size(); ++i)
                onCommandAdded(true, commands[i]);
    }
}

void SwgCuiToolbar::onMacrosChangedReset()
{
    repopulateSlots();
}

void SwgCuiToolbar::onMacrosChangedReset(const bool &)
{
    onMacrosChangedReset();
}

SwgCuiToolbarHost::Action *SwgCuiToolbar::getAction() const
{
    return m_action;
}
