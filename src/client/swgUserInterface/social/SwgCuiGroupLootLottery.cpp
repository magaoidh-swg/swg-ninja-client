// SwgCuiGroupLootLottery.cpp -- see SwgCuiGroupLootLottery.h.
#include "SwgCuiGroupLootLottery.h"

#include "ClientObject.h"
#include "CuiManager.h"
#include "CuiRadialMenuManager.h"
#include "Fatal.h"
#include "SwgCuiContainerProviderDefault.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <algorithm>
#include <string>

namespace
{
    std::vector<SwgCuiGroupLootLottery *> s_windows;
    const UIPoint s_cascadeOffset(20, 40);
    bool s_manipulationRegistered = false;

    // __ftol: a 64 bit truncating fistp, the callers keep the low dword; NaN / out of range gives the integer indefinite (low dword 0)
    int ftolTruncate(double v)
    {
        if (!(v > -9223372036854775809.0 && v < 9223372036854775808.0))
            return 0;
        return static_cast<int>(static_cast<unsigned int>(static_cast<unsigned long long>(static_cast<long long>(v)) & 0xffffffffull));
    }
}

const float SwgCuiGroupLootLottery::TimeoutSeconds = 30.0f;

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiGroupLootLotteryNamespace::IconCallback::overrideTooltip(const ClientObject &, Unicode::String &) const {}
bool SwgCuiGroupLootLotteryNamespace::IconCallback::overrideDoubleClick(const UIWidget &) const { return false; }

SwgCuiGroupLootLotteryNamespace::ContainerFilter::ContainerFilter()
: SwgCuiInventoryContainerFilter(new IconCallback)
{
}

SwgCuiGroupLootLotteryNamespace::ContainerFilter::~ContainerFilter()
{
    delete iconCallback;
    iconCallback = nullptr;
}

bool SwgCuiGroupLootLotteryNamespace::ContainerFilter::overrideMessage(const UIWidget *, const UIMessage &msg) const
{
    const int type = static_cast<int>(msg.Type);
    if (type >= 24 && type <= 29)                                                   // DragFirst .. DragLast
        return true;
    if (type >= 11 && type <= 13)                                                   // the three mouse double clicks
        return true;
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiGroupLootLottery::SwgCuiGroupLootLottery(UIPage &page, ClientObject *container)
: UIEventCallback(),
  CuiMediator("SwgCuiGroupLootLottery", page),
  m_buttonNone(nullptr),
  m_buttonSelection(nullptr),
  m_buttonAll(nullptr),
  m_timerHolster(nullptr),
  m_timer(nullptr),
  m_viewer(nullptr),
  m_provider(new SwgCuiContainerProviderDefault),
  m_filter(new SwgCuiGroupLootLotteryNamespace::ContainerFilter),
  m_elapsed(0.0f)
{
    getCodeDataObject(TUIButton, m_buttonNone, "buttonNone", false);
    getCodeDataObject(TUIButton, m_buttonSelection, "buttonSelection", false);
    getCodeDataObject(TUIButton, m_buttonAll, "buttonAll", false);
    getCodeDataObject(TUIPage, m_timerHolster, "timerHolster", false);
    getCodeDataObject(TUIPage, m_timer, "timer", false);
    registerMediatorObject(*m_buttonNone, true);
    registerMediatorObject(*m_buttonSelection, true);
    registerMediatorObject(*m_buttonAll, true);
    registerMediatorObject(*m_timerHolster, true);
    registerMediatorObject(*m_timer, true);

    UIPage *containerPage = nullptr;
    getCodeDataObject(TUIPage, containerPage, "ContainerPage", false);
    m_viewer = SocialHost::get().createLotteryViewer(*containerPage);
    if (m_viewer)
    {
        m_viewer->getMediator().fetch();
        m_viewer->setProvider(m_provider);
        m_viewer->setFilter(m_filter);
    }
    // The slot name is built, the static empty string of the STLport basic_string default constructor (the address is
    // read by over two hundred string constructors; the bytes the export shows at it belong to the table around it): the loot is the content of the container, not of a slot
    m_provider->setContainerObject(container, std::string());

    setState(MS_closeable);
    setState(MS_closeDeactivates);
    if (!s_manipulationRegistered)
    {
        CuiRadialMenuManager::registerCanBeManipulated(&SwgCuiGroupLootLottery::canBeManipulated);
        s_manipulationRegistered = true;
    }
}

SwgCuiGroupLootLottery::~SwgCuiGroupLootLottery()
{
    m_buttonNone = nullptr;
    m_buttonSelection = nullptr;
    m_buttonAll = nullptr;
    m_timerHolster = nullptr;
    m_timer = nullptr;
    if (m_viewer)
    {
        m_viewer->setProvider(nullptr);
        m_viewer->setFilter(nullptr);
        m_viewer->getMediator().release();
        m_viewer = nullptr;
    }
    delete m_provider;                                                              // virtual deleting destructor
    m_provider = nullptr;
    delete m_filter;                                                                // virtual deleting destructor
    m_filter = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiGroupLootLottery::performActivate()
{
    CuiMediator::performActivate();
    CuiManager::requestPointer(true);
    setIsUpdating(true);
    if (m_viewer)
    {
        m_viewer->getMediator().activate(nullptr);
        if (UIWidget *const parent = m_viewer->getMediator().getPage().GetParentWidget())
            if (UIPage *const parentPage = dynamic_cast<UIPage *>(parent))
                parentPage->Pack();
    }
    s_windows.push_back(this);
}

void SwgCuiGroupLootLottery::performDeactivate()
{
    if (m_viewer)
        m_viewer->getMediator().deactivate();
    setIsUpdating(false);
    CuiMediator::performDeactivate();
    CuiManager::requestPointer(false);
    std::vector<SwgCuiGroupLootLottery *>::iterator it = std::find(s_windows.begin(), s_windows.end(), this);
    if (it != s_windows.end())
        s_windows.erase(it);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiGroupLootLottery::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonNone)
        sendSelection(0);
    else if (context == m_buttonSelection)
        sendSelection(1);
    else if (context == m_buttonAll)
        sendSelection(2);
}

void SwgCuiGroupLootLottery::update(float deltaTimeSecs)
{
    // the timeout compare (30.0f) uses the x87 sum, rounded only to the precision control
    // the member gets the same sum rounded to a float
    const X87::Rounder q;
    const X87::Ext sum = q.e(deltaTimeSecs) + static_cast<double>(m_elapsed);
    m_elapsed = sum.toFloat();
    if (sum > static_cast<double>(TimeoutSeconds))
        sendSelection(1);
    // the bar counts DOWN: (1.0f - elapsed / 30.0f) * the width of the timer holster, truncated by __ftol -- the width of the timer
    // is the remaining fraction of the holster's width, truncated; the height stays the timer's own
    const X87::Ext remaining = 1.0 - q.e(m_elapsed) / static_cast<double>(TimeoutSeconds);
    const X87::Ext width = remaining * static_cast<double>(m_timerHolster->GetSize().x);
    const UISize size(static_cast<UIScalar>(ftolTruncate(width.v)), m_timer->GetSize().y);
    m_timer->SetSize(size);
    m_timer->SetMaximumSize(size);
    m_timer->SetMinimumSize(size);
    if (m_viewer && getContainerObject() == nullptr)
        closeNextFrame();                                                           // the container is gone
}

ClientObject *SwgCuiGroupLootLottery::getContainerObject() const
{
    return m_viewer ? m_provider->getContainerObject() : nullptr;
}

bool SwgCuiGroupLootLottery::containsObject(const Object *object) const
{
    if (!m_viewer || !object)
        return false;
    SwgCuiContainerProvider::ObjectWatcherVector objects;
    m_provider->getObjectVector(objects);
    for (SwgCuiContainerProvider::ObjectWatcherVector::const_iterator i = objects.begin(); i != objects.end(); ++i)
    {
        if (i->getPointer() == object)
            return true;
    }
    return false;
}

void SwgCuiGroupLootLottery::sendSelection(int scheme)
{
    if (!m_viewer)
        return;
    std::vector<NetworkId> ids;
    if (scheme == 1)
    {
        std::vector<Object *> selected;
        m_viewer->getSelectedObjects(selected);
        for (std::vector<Object *>::const_iterator i = selected.begin(); i != selected.end(); ++i)
            if (*i)
                ids.push_back((*i)->getNetworkId());
    }
    else if (scheme == 2)
    {
        SwgCuiContainerProvider::ObjectWatcherVector objects;
        m_provider->getObjectVector(objects);
        for (SwgCuiContainerProvider::ObjectWatcherVector::const_iterator i = objects.begin(); i != objects.end(); ++i)
            if (i->getPointer())
                ids.push_back(i->getPointer()->getNetworkId());
    }
    ClientObject *const container = getContainerObject();
    const NetworkId containerId = container ? container->getNetworkId() : NetworkId::cms_invalid;
    SocialHost &host = SocialHost::get();
    if (host.hasPlayerCreature())
    {
        host.sendLotterySelection(containerId, ids);                                // controller message 0x43f with the flags 0x23
        closeNextFrame();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiGroupLootLottery *SwgCuiGroupLootLottery::create(UIPage &rootPage, ClientObject *container)
{
    UIBaseObject *const found = rootPage.GetObjectFromPath("/PDA.lottery", TUIPage);
    UIPage *const page = dynamic_cast<UIPage *>(found);
    if (!page)
        return nullptr;
    SwgCuiGroupLootLottery *const window = new SwgCuiGroupLootLottery(*page, container);
    if (!s_windows.empty() && s_windows.back() != nullptr)
    {
        const UIPage &previous = s_windows.back()->getPage();
        UIPoint location(previous.GetLocation().x + s_cascadeOffset.x, previous.GetLocation().y + s_cascadeOffset.y);
        window->getPage().SetLocation(location, false);
    }
    return window;
}

SwgCuiGroupLootLottery *SwgCuiGroupLootLottery::find(const ClientObject *container)
{
    for (std::vector<SwgCuiGroupLootLottery *>::const_iterator i = s_windows.begin(); i != s_windows.end(); ++i)
    {
        SwgCuiGroupLootLottery *const window = *i;
        if (window)
        {
            const ClientObject *const own = window->getContainerObject();
            if (own && own == container)
                return window;
        }
    }
    return nullptr;
}

bool SwgCuiGroupLootLottery::closeFor(const ClientObject *container)
{
    SwgCuiGroupLootLottery *const window = find(container);
    if (!window)
        return false;
    window->sendSelection(1);
    return true;
}

bool SwgCuiGroupLootLottery::canBeManipulated(const Object *object)
{
    for (std::vector<SwgCuiGroupLootLottery *>::const_iterator i = s_windows.begin(); i != s_windows.end(); ++i)
    {
        if (*i && (*i)->containsObject(object))
            return false;
    }
    return true;
}

size_t SwgCuiGroupLootLottery::getOpenWindowCount() { return s_windows.size(); }
const UIPoint &SwgCuiGroupLootLottery::getCascadeOffset() { return s_cascadeOffset; }
