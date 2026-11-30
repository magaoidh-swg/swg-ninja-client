// CuiDataDrivenPage.cpp -- see CuiDataDrivenPage.h.
#include "CuiDataDrivenPage.h"

#include "CuiDataDrivenPageListener.h"
#include "CuiDataDrivenPageManager.h"
#include "CuiManager.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "CuiWorkspaceIcon.h"
#include "Fatal.h"
#include "ProsePackageManagerClient.h"
#include "SuiCommand.h"
#include "SuiEventTypes.h"
#include "SuiMessages.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UILoader.h"
#include "UILowerString.h"
#include "UIPage.h"

#include <algorithm>
#include <cwchar>
#include <memory>

namespace
{
    const char *const cs_mediatorData = "MediatorData";
    const char *const cs_icon = "CuiDataDrivenPage";                                  // the workspace icon's name
    const char *const cs_titleWidget = "bg.caption.lbltitle";
    const char *const cs_titleProperty = "text";

    int stricmpAscii(const char *a, const char *b)
    {
        for (;; ++a, ++b)
        {
            const unsigned ca = UICType::toLower(static_cast<unsigned char>(*a));
            const unsigned cb = UICType::toLower(static_cast<unsigned char>(*b));
            if (ca != cb)
                return ca < cb ? -1 : 1;
            if (ca == 0)
                return 0;
        }
    }

    // UIPage::FindDefaultButton / FindCancelButton: the first visible, enabled, input getting button of the page with the flag; with `recurse`
    // the page that has the keyboard focus is searched first, then (after the direct children) every sub page that is visible, enabled and gets input
    bool isUsable(const UIWidget &w)
    {
        return w.IsVisible() && w.GetsInput() && w.IsEnabled();
    }

    UIButton *findButton(UIPage &page, bool recurse, bool wantDefault)
    {
        if (recurse)
        {
            UIWidget *const focused = const_cast<UIWidget *>(page.GetWidgetWithKeyboardFocus());
            if (focused && focused->IsA(TUIPage))
                if (UIButton *const found = findButton(static_cast<UIPage &>(*focused), recurse, wantDefault))
                    return found;
        }
        const UIBaseObject::UIObjectList &children = page.GetChildrenRef();
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            UIBaseObject *const child = *it;
            if (child->IsA(TUIButton))
            {
                UIButton *const button = static_cast<UIButton *>(child);
                if ((wantDefault ? button->IsDefaultButton() : button->IsCancelButton()) && isUsable(*button))
                    return button;
            }
        }
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            UIBaseObject *const child = *it;
            if (child->IsA(TUIPage) && isUsable(*static_cast<UIWidget *>(child)))
                if (UIButton *const found = findButton(static_cast<UIPage &>(*child), recurse, wantDefault))
                    return found;
        }
        return nullptr;
    }
}

CuiDataDrivenPage::CuiDataDrivenPage(const std::string &name, UIPage &page, int clientPageId)
: CuiMediator(name.c_str(), page),
  m_codeDataPairs(new std::vector<std::pair<std::string, std::string> >),
  m_pageId(clientPageId),
  m_ok(false),
  m_mediators(nullptr),
  m_subscribedEvents(nullptr),
  m_listener(nullptr),
  m_initializedWithPageData(false),
  m_windowNameFound(false),
  m_nextEventSubscriptionIndex(0),
  m_closed(false)
{
    UIButton *const okButton = findButton(page, false, true);
    UIButton *const cancelButton = findButton(page, false, false);

    // the "MediatorData" UIData names the sub mediators: property name = mediator type name, value = the path of the page (below the data) it works on
    UIData *const mediatorData = dynamic_cast<UIData *>(page.GetChild(cs_mediatorData));
    if (mediatorData)
    {
        UIBaseObject::UIPropertyNameVector names;
        mediatorData->GetPropertyNames(names, false);
        for (UIBaseObject::UIPropertyNameVector::const_iterator it = names.begin(); it != names.end(); ++it)
        {
            if (*it == UIBaseObject::PropertyName::Name)
                continue;
            std::string value;
            if (!mediatorData->GetPropertyNarrow(*it, value))
                continue;
            UIPage *const mediatorPage = dynamic_cast<UIPage *>(mediatorData->GetObjectFromPath(value.c_str(), TUIPage));
            if (!mediatorPage)
            {
                Warning("specified mediator page '%s' not found", value.c_str());
                continue;
            }
            CuiMediator *const mediator = CuiMediatorFactory::create(it->c_str(), *mediatorPage);
            if (!mediator)
            {
                Warning("unable to create specified mediator: %s", it->c_str());
                continue;
            }
            mediator->fetch();
            if (!m_mediators)
                m_mediators = new std::vector<CuiMediator *>;
            m_mediators->push_back(mediator);
        }
    }

    // the icon the workspace shows for the page while it is iconified: 32 x 32 at (0, 64)
    CuiWorkspaceIcon *const icon = new CuiWorkspaceIcon(this);
    icon->SetName(cs_icon);
    icon->SetSize(UISize(32, 32));
    icon->SetBackgroundColor(UIColor(0, 0, 0, 0x32));                                // keeps the alpha: the 0x32 of the original constant is dropped there
    icon->SetLocation(0, 0x40);

    if (okButton)
        registerMediatorObject(*okButton, true);
    if (cancelButton)
        registerMediatorObject(*cancelButton, true);
    setState(MS_closeable);                                                          // states |= 4
    setIcon(icon, static_cast<UIEventCallback *>(icon));

    m_listener = new CuiDataDrivenPageListener(this, okButton, cancelButton, getButtonClose());   // the mediator's own close button: CuiMediator +0x30
    page.AddCallback(m_listener);
    m_subscribedEvents = new EventSubscriptionMap;
}

CuiDataDrivenPage::~CuiDataDrivenPage()
{
    delete m_codeDataPairs;
    m_codeDataPairs = nullptr;
    if (m_mediators)
    {
        for (std::vector<CuiMediator *>::iterator it = m_mediators->begin(); it != m_mediators->end(); ++it)
            (*it)->release();
        delete m_mediators;
        m_mediators = nullptr;
    }
    if (m_listener)
    {
        getPage().RemoveCallback(m_listener);
        delete m_listener;
        m_listener = nullptr;
    }
    delete m_subscribedEvents;
    m_subscribedEvents = nullptr;
}

UIEventCallback *CuiDataDrivenPage::getCallbackObject()
{
    return m_listener;
}

void CuiDataDrivenPage::performActivate()
{
    CuiManager::requestPointer(true);
    m_ok = false;
    if (m_mediators)
        for (std::vector<CuiMediator *>::iterator it = m_mediators->begin(); it != m_mediators->end(); ++it)
            (*it)->activate(nullptr);
}

void CuiDataDrivenPage::performDeactivate()
{
    if (m_mediators)
        for (std::vector<CuiMediator *>::iterator it = m_mediators->begin(); it != m_mediators->end(); ++it)
            (*it)->deactivate();
    CuiManager::requestPointer(false);
}

bool CuiDataDrivenPage::close()
{
    if (!m_closed)
    {
        m_closed = true;
        onEvent(SuiEventTypes::SET_onClosedCancel, nullptr);                         // the cancel notification goes to the server
    }
    CuiDataDrivenPageManager::removePage(*this, true);
    deactivate();
    return false;
}

void CuiDataDrivenPage::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
}

void CuiDataDrivenPage::handleMediatorPropertiesChanged()
{
    if (m_mediators)
        for (std::vector<CuiMediator *>::iterator it = m_mediators->begin(); it != m_mediators->end(); ++it)
            (*it)->handleMediatorPropertiesChanged();
}

void CuiDataDrivenPage::addCodeDataPair(const std::string &first, const std::string &second)
{
    m_codeDataPairs->push_back(std::make_pair(first, second));
}

void CuiDataDrivenPage::onEvent(int eventType, const UIWidget *widget)
{
    if (!hasState(MS_active) && eventType != SuiEventTypes::SET_onClosedOk && eventType != SuiEventTypes::SET_onClosedCancel)    // states & 0x800, 9 and 10
        return;

    std::string relativePath;
    if (widget)
        getPage().GetPathTo(relativePath, widget);
    const EventSubscriptionMap::const_iterator found = m_subscribedEvents->find(std::make_pair(eventType, relativePath));
    if (found == m_subscribedEvents->end())
        return;

    const EventSubscription &subscription = found->second;
    SuiEventNotification notification(getPageId(), subscription.eventSubscriptionIndex, static_cast<int>(subscription.subscribedProperties.size()));
    for (std::vector<SubscribedProperty>::const_iterator it = subscription.subscribedProperties.begin(); it != subscription.subscribedProperties.end(); ++it)
    {
        UIBaseObject *const object = getPage().GetObjectFromPath(it->first.c_str());
        if (!object)
            continue;
        UIString value;
        if (object->GetProperty(UILowerString(it->second.c_str()), value))
            notification.addSubscribedProperty(value);
    }
    CuiManagersHost::get().sendNetworkMessage(notification, true);                   // GameNetwork::send
}

void CuiDataDrivenPage::processPageData(const SuiPageData &pageData)
{
    const bool isInitialize = !m_initializedWithPageData;
    if (isInitialize)
        m_initializedWithPageData = true;

    bool setProperties = false;
    const SuiPageData::SuiCommandVector &commands = pageData.getCommands();
    for (SuiPageData::SuiCommandVector::const_iterator it = commands.begin(); it != commands.end(); ++it)
    {
        if (!isInitialize && it->getType() == SuiCommand::SCT_subscribeToEvent)
            continue;
        if (it->getType() == SuiCommand::SCT_setProperty)
            setProperties = true;
        executeCommand(*it);
    }
    if (m_windowNameFound)
        setSettingsAutoSizeLocation(true, true);
    if (setProperties)
        handleMediatorPropertiesChanged();                                           // vtable slot 7
    setAssociatedObjectId(pageData.getAssociatedObjectId());
    setMaxRangeFromObject(pageData.getMaxRangeFromObject());
}

void CuiDataDrivenPage::expandTokens(std::string &input) const
{
    if (input.empty())
        return;
    size_t pos = input.find('%');
    if (pos == std::string::npos)
        return;
    std::string result;
    result.append(input, 0, std::min(pos, input.size()));
    Unicode::String value;
    for (;;)
    {
        const size_t start = pos + 1;
        if (input.size() <= start)
            return;
        const size_t end = input.find('%', start);
        if (end == std::string::npos)
            return;
        value.clear();
        const std::string name = input.substr(start, end - 1);                       // sic: the count is end - 1, not end - start
        getCodeDataString(name.c_str(), value);
        result.append(UIUnicode::wideToNarrow(value));
        pos = input.find('%', end + 1);
        result.append(input, end + 1, pos);                                          // sic: the count is the next position
        if (pos == std::string::npos)
            break;
    }
    input = result;
}

void CuiDataDrivenPage::expandTokens(Unicode::String &input) const
{
    if (input.empty())
        return;
    size_t pos = input.find(u'%');
    if (pos == Unicode::String::npos)
        return;
    Unicode::String result;
    result.append(input, 0, std::min(pos, input.size()));
    Unicode::String value;
    for (;;)
    {
        const size_t start = pos + 1;
        if (input.size() <= start)
            return;
        const size_t end = input.find(u'%', start);
        if (end == Unicode::String::npos)
            return;
        value.clear();
        const std::string name = UIUnicode::wideToNarrow(input.substr(start, end));  // sic: the count is end
        getCodeDataString(name.c_str(), value);
        result.append(value);
        pos = input.find(u'%', end + 1);
        result.append(input, end + 1, pos);                                          // sic: the count is the next position
        if (pos == Unicode::String::npos)
            break;
    }
    input = result;
}

bool CuiDataDrivenPage::splitAtNul(Unicode::String &value)
{
    if (value.empty())
        return false;
    const size_t nul = value.find(static_cast<Unicode::unicode_char_t>(0));
    if (nul == Unicode::String::npos)
        return false;
    Unicode::String head = value.substr(0, nul);
    const Unicode::String tail = value.substr(nul + 1);
    if (!tail.empty())
    {
        Unicode::String packages;
        ProsePackageManagerClient::appendAllProsePackages(tail, packages, -1, -1);
        head.append(packages);
        value = head;
        return true;
    }
    value = head;
    return false;
}

void CuiDataDrivenPage::executeCommand(const SuiCommand &command)
{
    std::string widgetPath = command.getTargetWidget();
    expandTokens(widgetPath);

    switch (command.getType())
    {
    case SuiCommand::SCT_clearDataSource:
    {
        UIBaseObject *const object = getPage().GetObjectFromPath(widgetPath.c_str(), TUIDataSource);
        if (object)
            static_cast<UIDataSourceBase *>(object)->Clear();                        // vtable slot 29
        break;
    }

    case SuiCommand::SCT_clearDataSourceContainer:
    {
        UIBaseObject *const object = getPage().GetObjectFromPath(widgetPath.c_str(), TUIDataSourceContainer);
        if (object)
            static_cast<UIDataSourceBase *>(object)->Clear();
        break;
    }

    case SuiCommand::SCT_addChildWidget:
    {
        UILoader loader;
        UIBaseObject *const parent = getPage().GetObjectFromPath(widgetPath.c_str(), TUIWidget);
        std::string widgetType;
        std::string widgetName;
        command.getAddChildWidget(widgetType, widgetName);
        expandTokens(widgetType);
        expandTokens(widgetName);
        UIBaseObject *const newWidget = loader.CreateObject(widgetType.c_str());
        if (!newWidget)
        {
            Warning("SuiCommand::SCT_addChildWidget invalid widget type [%s]", widgetType.c_str());
            break;
        }
        newWidget->SetName(widgetName);
        if (!parent)
        {
            Warning("No such parent widget: [%s]", widgetPath.c_str());
            newWidget->Attach(nullptr);                                              // (the original leaks the new object here)
            newWidget->Detach(nullptr);
            break;
        }
        parent->AddChild(newWidget);                                                 // vtable slot 16
        break;
    }

    case SuiCommand::SCT_setProperty:
    {
        std::string propertyName;
        Unicode::String propertyValue;
        command.getSetProperty(propertyName, propertyValue);
        const bool hadPackages = splitAtNul(propertyValue);
        expandTokens(propertyName);
        if (!hadPackages)
            expandTokens(propertyValue);
        // the title text of the window names the mediator (settings key)
        if (stricmpAscii(widgetPath.c_str(), cs_titleWidget) == 0 && stricmpAscii(propertyName.c_str(), cs_titleProperty) == 0)
        {
            std::string windowName = UIUnicode::wideToNarrow(propertyValue);
            expandTokens(windowName);
            // CuiMediator::setMediatorDebugName assigns the debug name member (CuiMediator +4)
            const_cast<std::string &>(getMediatorDebugName()) = windowName;
            m_windowNameFound = true;
        }
        UIBaseObject *const target = getPage().GetObjectFromPath(widgetPath.c_str());
        if (target)
            target->SetProperty(UILowerString(propertyName.c_str()), propertyValue);     // vtable slot 11
        break;
    }

    case SuiCommand::SCT_addDataItem:
    {
        UIBaseObject *const dataSource = getPage().GetObjectFromPath(widgetPath.c_str(), TUIDataSource);
        std::string itemName;
        Unicode::String itemValue;
        command.getAddDataItem(itemName, itemValue);
        expandTokens(itemName);
        expandTokens(itemValue);
        if (!dataSource)
        {
            Warning("Bad data source name in addDataItem: [%s]", widgetPath.c_str());
            break;
        }
        UIData *const item = new UIData;
        item->SetProperty(UILowerString(itemName.c_str()), itemValue);
        dataSource->AddChild(item);
        break;
    }

    case SuiCommand::SCT_subscribeToEvent:
    {
        UIBaseObject *const target = getPage().GetObjectFromPath(widgetPath.c_str(), TUIWidget);
        int eventType = 0;
        std::string callback;
        command.getSubscribeToEventCallback(eventType, callback);
        if (target && !isRegisteredMediatorObject(*target))
            registerMediatorObject(*target, true);
        SuiCommand::WidgetPropertyVector widgetProperties;
        command.getPropertySubscriptionsForEvent(widgetProperties);
        EventSubscription subscription;
        subscription.subscribedProperties.reserve(widgetProperties.size());
        for (SuiCommand::WidgetPropertyVector::iterator it = widgetProperties.begin(); it != widgetProperties.end(); ++it)
        {
            expandTokens(it->widgetName);
            expandTokens(it->propertyName);
            subscription.subscribedProperties.push_back(std::make_pair(it->widgetName, it->propertyName));
        }
        subscription.eventSubscriptionIndex = m_nextEventSubscriptionIndex;
        // std::map::insert: a subscription that already exists keeps its first index; the index counter advances either way
        m_subscribedEvents->insert(std::make_pair(std::make_pair(eventType, widgetPath), subscription));
        ++m_nextEventSubscriptionIndex;
        break;
    }

    case SuiCommand::SCT_addDataSourceContainer:
    {
        UIBaseObject *const parent = getPage().GetObjectFromPath(widgetPath.c_str(), TUIDataSourceContainer);
        std::string containerName;
        Unicode::String containerValue;
        command.getAddDataSourceContainer(containerName, containerValue);
        expandTokens(containerName);
        expandTokens(containerValue);
        if (!parent)
        {
            Warning("Bad data source name in addDataSourceContainer: [%s]", widgetPath.c_str());
            break;
        }
        UIDataSourceContainer *const container = new UIDataSourceContainer;
        container->SetProperty(UILowerString(containerName.c_str()), containerValue);
        parent->AddChild(container);
        break;
    }

    case SuiCommand::SCT_none:
    default:
        Warning("Invalid SuiCommand::Type found: %d", static_cast<int>(command.getType()));
        break;
    }
}
