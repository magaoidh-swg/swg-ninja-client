// CuiRadialMenuManager.cpp -- see CuiRadialMenuManager.h.
#include "CuiRadialMenuManager.h"

#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiMediator.h"
#include "CuiMediatorHost.h"
#include "CuiRadialMenuInternal.h"
#include "Fatal.h"
#include "GameObjectTypes.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjControllerMessages.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIEventCallback.h"
#include "UIManager.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UIRadialMenu.h"
#include "UIWidget.h"
#include "Watcher.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <list>
#include <map>

namespace
{
    using Cui::MenuInfoTypes::Type;
    typedef CuiRadialMenuManager::ObjectMenuRequestDataVector DataVector;
    typedef CuiRadialMenuManager::CacheData CacheData;
    typedef CuiRadialMenuManager::PendingResponse PendingResponse;

    const char *const RADIAL_STYLE = "/styles.radialmenu.default.style";
    const char *const RADIAL_CENTER_PROTO = "/sample.pageRadial.center";

    // 'RCCT' -- SharedResourceContainerObjectTemplate tag
    const uint32_t TAG_RCCT = 0x52434354;

    // TangibleObject::Conditions bits the decision tree tests
    const uint32_t C_VENDOR = 0x2;
    const uint32_t C_CONVERSABLE = 0x8;
    const uint32_t C_CONVERSE_WITH_BIT6 = 0x40;
    const uint32_t C_MOUNT = 0x1000;

    class Listener;

    struct State
    {
        State()
            : frameAccum(0.0f), sequenceGlobal(0), sequenceActive(0), inHandler(false), installed(false), radialComplete(false), inDefaultLookup(false),
              listener(nullptr)
        {
        }
        std::map<NetworkId, CacheData> cache;
        std::list<PendingResponse> pending;
        float frameAccum;
        std::map<std::pair<NetworkId, uint8_t>, uint8_t> pendingNotify;
        std::vector<CuiRadialMenuManager::CanBeManipulatedFunction> canBeManipulatedFunctions;
        CuiMenuInfoHelper helper;
        Watcher<Object> target;
        UIPoint radialPosition;
        UIPoint originalPosition;
        uint8_t sequenceGlobal;
        uint8_t sequenceActive;
        bool inHandler;
        bool installed;
        bool radialComplete;
        bool inDefaultLookup;
        Listener *listener;
    };

    State &state()
    {
        static State s_state;
        return s_state;
    }

    using CuiRadialMenuInternal::add;
    using CuiRadialMenuInternal::describe;
    using CuiRadialMenuInternal::host;
    using CuiRadialMenuInternal::player;
    using CuiRadialMenuInternal::playerFacts;
    using CuiRadialMenuInternal::singlePlayer;

    float elapsedTime()
    {
        if (host().getElapsedTime)
            return host().getElapsedTime();
        CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager: Game::getElapsedTime is not installed");
        return 0.0f;
    }

    uint8_t nextSequence()                       // the sequence counter: incremented, never 0
    {
        State &s = state();
        ++s.sequenceGlobal;
        if (s.sequenceGlobal == 0)
            s.sequenceGlobal = 1;
        return s.sequenceGlobal;
    }

    bool sameClientData(const DataVector &a, const DataVector &b)       // element wise compare
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (!a[i].equalsClientData(b[i]))
                return false;
        return true;
    }

    void playSound(const std::function<void()> &playSoundFunction, const char *what)
    {
        if (playSoundFunction)
            playSoundFunction();
        else
            CuiMediatorHost::reportUnimplemented(what);
    }

    void reportOutOfRange(const Object &target, const ObjectMenuRequestData &item, int gameObjectType)
    {
        // the label the user would have seen: the item's own, else its StringId, else the client label of the type
        UIString label = item.m_label;
        if (label.empty())
        {
            if (item.m_labelId.isValid())
            {
                const Unicode::String localized = item.m_labelId.localize();
                label.assign(localized.begin(), localized.end());
            }
            // tests the label for empty again after the StringId lookup: a StringId that localizes to nothing also falls back to the type label
            if (label.empty() && host().getLocalizedLabel)
                label = host().getLocalizedLabel(item.m_menuItemType, gameObjectType);
        }
        if (host().reportOutOfRange)
            host().reportOutOfRange(target, label);
        else
            CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager: CuiStringVariablesManager::process / CuiSystemMessageManager::sendFakeSystemMessage are not installed");
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // the listener the manager registers on its radial / popup menu (RTTI .?AVListener@CuiRadialMenuManager@@, vtable)
    class Listener : public UIEventCallback
    {
    public:
        virtual void OnHide(UIWidget *context)
        {
            if (context->IsA(TUIRadialMenu))
                CuiRadialMenuManager::onHideRadialMenu(context);
            else if (context->IsA(TUIPopupMenu))
                CuiRadialMenuManager::onHidePopupMenu(context);
        }
        virtual void OnPopupMenuSelection(UIWidget *context)
        {
            CuiRadialMenuManager::OnPopupMenuSelection(context);
        }
    };
}

UIRadialMenu *CuiRadialMenuManager::ms_radial = nullptr;
UIPopupMenu *CuiRadialMenuManager::ms_popup = nullptr;

const float CuiRadialMenuManager::CacheExpireSeconds = 30.0f;
const float CuiRadialMenuManager::ResponseTimeoutSeconds = 5.0f;
const float CuiRadialMenuManager::DoubleClickDebounceSeconds = 0.5f;

CuiRadialMenuManager::Host &CuiRadialMenuManager::host()
{
    static Host s_host;
    return s_host;
}

void CuiRadialMenuManager::resetHost()
{
    host() = Host();
}

const CuiMenuInfoHelper &CuiRadialMenuManager::getHelper() { return state().helper; }
Object *CuiRadialMenuManager::getTarget() { return state().target.getPointer(); }
bool CuiRadialMenuManager::getRadialComplete() { return state().radialComplete; }
uint8_t CuiRadialMenuManager::getSequenceGlobal() { return state().sequenceGlobal; }
uint8_t CuiRadialMenuManager::getSequenceActive() { return state().sequenceActive; }
bool CuiRadialMenuManager::isInstalled() { return state().installed; }

const CuiRadialMenuManager::CacheData *CuiRadialMenuManager::findCache(const NetworkId &id)
{
    const std::map<NetworkId, CacheData>::const_iterator it = state().cache.find(id);
    return it == state().cache.end() ? nullptr : &it->second;
}

const std::vector<CuiRadialMenuManager::PendingResponse> CuiRadialMenuManager::pendingResponses()
{
    return std::vector<PendingResponse>(state().pending.begin(), state().pending.end());
}

const std::vector<std::pair<std::pair<NetworkId, uint8_t>, uint8_t> > CuiRadialMenuManager::getPendingServerNotifications()
{
    return std::vector<std::pair<std::pair<NetworkId, uint8_t>, uint8_t> >(state().pendingNotify.begin(), state().pendingNotify.end());
}

void CuiRadialMenuManager::resetForTests()
{
    State &s = state();
    setRadial(nullptr);
    setPopup(nullptr);
    s.cache.clear();
    s.pending.clear();
    s.pendingNotify.clear();
    s.canBeManipulatedFunctions.clear();
    s.helper.clear();
    s.target = static_cast<Object *>(nullptr);
    s.frameAccum = 0.0f;
    s.sequenceGlobal = 0;
    s.sequenceActive = 0;
    s.inHandler = false;
    s.radialComplete = false;
    s.inDefaultLookup = false;
    if (s.listener)
    {
        delete s.listener;
        s.listener = nullptr;
    }
    s.installed = false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiRadialMenuManager::registerCanBeManipulated(CanBeManipulatedFunction function)
{
    state().canBeManipulatedFunctions.push_back(function);
}

bool CuiRadialMenuManager::canBeManipulated(const Object *object)
{
    const std::vector<CanBeManipulatedFunction> &functions = state().canBeManipulatedFunctions;
    for (size_t i = 0; i < functions.size(); ++i)
        if (functions[i] && !functions[i](object))
            return false;
    return true;
}

// the object types that cannot be picked up
bool CuiRadialMenuManager::canPickUp(unsigned int gameObjectType)
{
    if (gameObjectType == GameObjectTypes::GOT_building || gameObjectType == GameObjectTypes::GOT_building_municipal || gameObjectType == GameObjectTypes::GOT_building_player ||
        gameObjectType == GameObjectTypes::GOT_lair || gameObjectType == 6 ||                 // 6 has no name in the client's type name table
        gameObjectType == GameObjectTypes::GOT_misc_furniture || gameObjectType == GameObjectTypes::GOT_misc_crafting_station ||
        gameObjectType == GameObjectTypes::GOT_installation_factory || gameObjectType == GameObjectTypes::GOT_installation_generator ||
        gameObjectType == GameObjectTypes::GOT_installation_harvester || gameObjectType == GameObjectTypes::GOT_installation_turret ||
        gameObjectType == GameObjectTypes::GOT_terminal || gameObjectType == GameObjectTypes::GOT_vehicle || gameObjectType == GameObjectTypes::GOT_corpse ||
        GameObjectTypes::isTypeOf(gameObjectType, GameObjectTypes::GOT_terminal) || gameObjectType == GameObjectTypes::GOT_terminal_bazaar ||
        gameObjectType == GameObjectTypes::GOT_terminal_cloning || gameObjectType == GameObjectTypes::GOT_terminal_insurance || gameObjectType == GameObjectTypes::GOT_terminal_mission ||
        gameObjectType == GameObjectTypes::GOT_terminal_player_structure || gameObjectType == GameObjectTypes::GOT_terminal_shipping ||
        gameObjectType == GameObjectTypes::GOT_terminal_travel || gameObjectType == GameObjectTypes::GOT_terminal_permissions || gameObjectType == GameObjectTypes::GOT_terminal_manage)
        return false;
    return true;
}

bool CuiRadialMenuManager::isInUsableRange(const Object *a, const Object *b, float range)
{
    if (!a || !b)
        return false;
    // x87 arithmetic (53 bit precision control) in the original's order: radius(a) is rounded to float, radius(b) + that float is rounded to float;
    // dx = a.x - b.x is rounded to float while dy / dz keep their precision; the squares are summed (dz*dz + dy*dy) + dx*dx; the root minus the radius
    // sum is compared with `range` without being rounded to float
    const float radiusA = a->getAppearanceSphereRadius();
    const float radiusB = b->getAppearanceSphereRadius();
    const Vector pa = a->getTransform_o2w().getPosition_p();
    const Vector pb = b->getTransform_o2w().getPosition_p();
    const double dx = static_cast<double>(static_cast<float>(static_cast<double>(pa.x) - static_cast<double>(pb.x)));
    const double dy = static_cast<double>(pa.y) - static_cast<double>(pb.y);
    const double dz = static_cast<double>(pa.z) - static_cast<double>(pb.z);
    const double distance = std::sqrt((dz * dz + dy * dy) + dx * dx);
    const float sum = static_cast<float>(static_cast<double>(radiusB) + static_cast<double>(radiusA));
    return distance - static_cast<double>(sum) < static_cast<double>(range);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiRadialMenuManager::updateCache(const NetworkId &id, int sequence, const ObjectMenuRequestDataVector &combinedData)
{
    State &s = state();
    const std::map<NetworkId, CacheData>::iterator it = s.cache.find(id);
    if (it == s.cache.end())
    {
        Warning("CuiRadialMenuManager updateCache failed because no cache data exists for [%s]", id.getValueString().c_str());
        return;
    }
    CacheData &cached = it->second;
    if (sequence < static_cast<int>(cached.sequence))
    {
        Warning("CuiRadialMenuManager updateCache ignoring stale response [%d] for [%s], wanted [%d]", sequence, id.getValueString().c_str(), static_cast<int>(cached.sequence));
        return;
    }

    ObjectFacts facts;
    if (Object *const obj = NetworkIdManager::getObjectById(id))
        facts = describe(*obj);
    cached.lastCounter = facts.hasTangible ? facts.count : 0;
    cached.lastCondition = facts.hasTangible ? static_cast<int>(facts.condition) : 0;
    cached.timestamp = elapsedTime();
    cached.ok = true;
    cached.responsePending = false;

    // a script may replace a default command: only the latest entry of each menu item type is kept
    cached.combinedData.clear();
    cached.combinedData.reserve(combinedData.size());
    for (ObjectMenuRequestDataVector::const_iterator src = combinedData.begin(); src != combinedData.end(); ++src)
    {
        bool alreadyExists = false;
        for (ObjectMenuRequestDataVector::iterator dst = cached.combinedData.begin(); dst != cached.combinedData.end(); ++dst)
        {
            if (src->m_menuItemType == dst->m_menuItemType)
            {
                alreadyExists = true;
                *dst = *src;
            }
        }
        if (!alreadyExists)
            cached.combinedData.push_back(*src);
    }
}

bool CuiRadialMenuManager::findOrRequestCache(const NetworkId &id, const ObjectMenuRequestDataVector &clientData, float expireSeconds,
                                              ObjectMenuRequestDataVector &combinedData, uint8_t &sequence)
{
    State &s = state();
    sequence = s.sequenceGlobal;
    bool retval = false;

    if (!id.isValid() || (host().isWaypointId && host().isWaypointId(id)))
    {
        if (&combinedData != &clientData)
            combinedData = clientData;
        return true;
    }

    ObjectFacts facts;
    Object *const obj = NetworkIdManager::getObjectById(id);
    if (obj)
    {
        facts = describe(*obj);
        if (facts.hasTangible && !canBeManipulated(obj))
            return true;
    }

    const float currentTime = elapsedTime();
    const std::map<NetworkId, CacheData>::iterator it = s.cache.find(id);
    bool request = true;
    if (it != s.cache.end())
    {
        CacheData &cached = it->second;
        if (sameClientData(clientData, cached.clientData))
        {
            if (!cached.ok)
            {
                if (cached.responsePending)
                {
                    sequence = cached.sequence;
                    return false;
                }
            }
            // expire + timestamp is compared with now: the sum is not rounded to float
            else if (static_cast<double>(currentTime) < static_cast<double>(expireSeconds) + static_cast<double>(cached.timestamp))
            {
                const int counter = facts.hasTangible ? facts.count : 0;
                const int condition = facts.hasTangible ? static_cast<int>(facts.condition) : 0;
                if (((counter != 0 && cached.lastCounter != 0) || counter == cached.lastCounter) && condition == cached.lastCondition)
                {
                    combinedData = cached.combinedData;
                    sequence = cached.sequence;
                    if (cached.responsePending)
                        return true;
                    if (static_cast<double>(currentTime) <= static_cast<double>(cached.timestamp) + 2.0)  // the sum with the constant 2.0f is not rounded to float
                        return true;
                    // more than 2 seconds old: refresh in the background but use the cached menu now
                    retval = true;
                    cached.sequence = s.sequenceGlobal;
                    cached.responsePending = true;
                    request = true;
                    goto sendRequest;
                }
                cached.lastCounter = counter;
                cached.lastCondition = condition;
            }
        }
        else
            cached.clientData = clientData;

        cached.ok = false;
        cached.sequence = s.sequenceGlobal;
        cached.responsePending = true;
    }
    else
    {
        CacheData cached;
        cached.sequence = s.sequenceGlobal;
        cached.clientData = clientData;
        cached.timestamp = 0.0f;
        cached.ok = false;
        cached.responsePending = true;
        cached.lastCounter = facts.hasTangible ? facts.count : 0;
        cached.lastCondition = facts.hasTangible ? static_cast<int>(facts.condition) : 0;
        s.cache[id] = cached;
    }

sendRequest:
    (void)request;
    {
        PendingResponse info;
        info.networkId = id;
        info.sequence = s.sequenceGlobal;
        info.timestamp = currentTime;
        s.pending.push_back(info);
    }

    if (singlePlayer())
    {
        ObjectMenuRequestDataVector myData = clientData;
        myData.push_back(ObjectMenuRequestData(250, 0, 68, UIUnicode::narrowToWide("server test"), true, true));
        updateCache(id, s.sequenceGlobal, myData);
    }
    else if (host().isFakeNetworkId && host().isFakeNetworkId(id))
        updateCache(id, s.sequenceGlobal, clientData);
    else
    {
        Object *const playerObject = player();
        if (playerObject && host().sendObjectMenuRequest)
            host().sendObjectMenuRequest(id, playerObject->getNetworkId(), clientData, s.sequenceGlobal);
        else if (playerObject)
            CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager: the ObjectMenuRequest (0x146) sender is not installed");
    }
    return retval;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiRadialMenuManager::install()
{
    State &s = state();
    s.listener = new Listener;
    s.installed = true;
    s.target = static_cast<Object *>(nullptr);

    UIBaseObject *const proto = UIManager::gUIManager().GetObjectFromPath(RADIAL_CENTER_PROTO, TUIWidget);
    if (!proto)
        Warning("No such RADIAL_CENTER_PROTO [%s]", RADIAL_CENTER_PROTO);
}

void CuiRadialMenuManager::remove()
{
    State &s = state();
    setRadial(nullptr);
    delete s.listener;
    s.listener = nullptr;
    s.pendingNotify.clear();
    s.installed = false;
}

void CuiRadialMenuManager::update()
{
    State &s = state();
    s.frameAccum += host().getFrameTime ? host().getFrameTime() : 0.0f;
    if (s.pending.empty())
        return;

    Object *const playerObject = player();
    if (!playerObject)
    {
        s.pending.clear();
        return;
    }

    PendingResponse &entry = s.pending.front();
    const float now = elapsedTime();
    // now - timestamp is compared with 5.0 (the difference is not rounded to float)
    if (static_cast<double>(now) - static_cast<double>(entry.timestamp) >= static_cast<double>(ResponseTimeoutSeconds))
    {
        if (!singlePlayer())
        {
            const std::map<NetworkId, CacheData>::iterator cit = s.cache.find(entry.networkId);
            if (cit != s.cache.end() && cit->second.responsePending && cit->second.sequence == entry.sequence && NetworkIdManager::getObjectById(entry.networkId))
            {
                Warning("CuiRadialMenuManager timing out and resending request with no response for [%s]", entry.networkId.getValueString().c_str());
                if (host().sendObjectMenuRequest && host().sendObjectMenuRequest(entry.networkId, playerObject->getNetworkId(), cit->second.clientData, entry.sequence))
                {
                    entry.timestamp = now;
                    return;
                }
            }
        }
        s.pending.pop_front();
    }
}

void CuiRadialMenuManager::setRadial(UIRadialMenu *menu)
{
    State &s = state();
    if (menu)
    {
        menu->Attach(nullptr);
        setPopup(nullptr);
    }
    if (ms_radial)
    {
        if (s.listener)
            ms_radial->RemoveCallback(s.listener);
        ms_radial->Detach(nullptr);
    }
    ms_radial = menu;
    if (menu && s.listener)
        menu->AddCallback(s.listener);
}

void CuiRadialMenuManager::setPopup(UIPopupMenu *menu)
{
    State &s = state();
    if (menu)
    {
        menu->Attach(nullptr);
        setRadial(nullptr);
        CuiMediator::incrementKeyboardInputActiveCount(1);
    }
    if (ms_popup)
    {
        if (s.listener)
            ms_popup->RemoveCallback(s.listener);
        ms_popup->Detach(nullptr);
        ms_popup = nullptr;
        CuiMediator::incrementKeyboardInputActiveCount(-1);
    }
    ms_popup = menu;
    if (menu && s.listener)
        menu->AddCallback(s.listener);
}

void CuiRadialMenuManager::clear()
{
    State &s = state();
    if (s.inHandler)
        return;
    if (ms_radial)
    {
        if (host().popContextWidgets)
            host().popContextWidgets(ms_radial);
        setRadial(nullptr);
    }
    if (ms_popup)
    {
        if (host().popContextWidgets)
            host().popContextWidgets(ms_radial);        // the radial pointer was just cleared, so this pops every context widget
        setPopup(nullptr);
    }
}

void CuiRadialMenuManager::onHideRadialMenu(UIWidget *menu)
{
    if (menu != ms_radial)
        return;
    if (CuiIoWin *const ioWin = CuiManager::getIoWin())
        ioWin->setRadialMenuActiveHack(false);
    CuiManager::requestPointer(false);
    setRadial(nullptr);
    if (host().getUiManagerCursorWarpFlag && host().getUiManagerCursorWarpFlag())
    {
        const UIPoint originalPosition = state().originalPosition;
        if (host().warpCursor)
            host().warpCursor(originalPosition.x, originalPosition.y);
        else
            CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager::onHideRadialMenu: CuiIoWin::warpCursor is not installed");
    }
}

void CuiRadialMenuManager::onHidePopupMenu(UIWidget *menu)
{
    if (menu == ms_popup)
        setPopup(nullptr);
}

void CuiRadialMenuManager::waitForServerNotifyState(uint16_t selection, const NetworkId &id, uint8_t sequence)
{
    state().pendingNotify[std::make_pair(id, sequence)] = static_cast<uint8_t>(selection);
}

void CuiRadialMenuManager::handleObjectMenuRequestMessage(const ObjectMenuData &msg)
{
    State &s = state();
    const NetworkId id(msg.target);
    ObjectMenuRequestDataVector data;
    data.reserve(msg.entries.size());
    for (size_t i = 0; i < msg.entries.size(); ++i)
    {
        const RadialMenuEntry &entry = msg.entries[i];
        ObjectMenuRequestData item;
        item.m_id = entry.id;
        item.m_parent = entry.parent;
        item.m_menuItemType = entry.radialType;
        item.m_flags = entry.flags;
        item.m_label = entry.label;
        data.push_back(item);
    }

    updateCache(id, msg.sequence, data);

    const std::map<std::pair<NetworkId, uint8_t>, uint8_t>::iterator it = s.pendingNotify.find(std::make_pair(id, msg.sequence));
    if (it != s.pendingNotify.end())
    {
        if (host().sendObjectMenuSelect)
            host().sendObjectMenuSelect(id, it->second);
        else
            CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager: the ObjectMenuSelectMessage sender is not installed");
        s.pendingNotify.erase(it);
        return;
    }

    Object *const target = s.target.getPointer();
    if (target && target->getNetworkId() == id && s.sequenceActive == msg.sequence && !s.radialComplete)
        mergeWithServerData(data);
}

void CuiRadialMenuManager::mergeWithServerData(const ObjectMenuRequestDataVector &dataVector)
{
    State &s = state();
    Object *const target = s.target.getPointer();
    if (!target)
        return;

    const ObjectFacts facts = describe(*target);
    const int gameObjectType = facts.isClientObject ? facts.gameObjectType : 0;

    if (ms_radial && ms_radial->GetRadialCenterWidget())
        ms_radial->GetRadialCenterWidget()->SetEnabled(false);
    s.radialComplete = true;
    s.helper = CuiMenuInfoHelper(dataVector);

    if (!ms_radial)
    {
        if (ms_popup)
            s.helper.updatePopupMenu(*ms_popup, gameObjectType);
        return;
    }

    const UIScalar oldWidth = ms_radial->GetSize().x;
    s.helper.updateRadialMenu(*ms_radial, gameObjectType);
    if (!ms_radial->GetParent())
        return;

    UIPoint location = ms_radial->GetLocation();
    if (ms_radial->GetSize().x != oldWidth)
    {
        const UIScalar diff = ms_radial->GetSize().x - oldWidth;
        location.x += -(diff / 2);
        ms_radial->SetLocation(location, false);
    }
    // the clamping of the original (verified): every correction is applied to the y coordinate, x is only written back unchanged
    const UIScalar x = ms_radial->GetLocation().x;
    UIScalar y = ms_radial->GetLocation().y;
    const UIScalar right = ms_radial->GetSize().x + x;
    const UIScalar bottom = ms_radial->GetSize().y + y;
    const UIWidget *const parent = static_cast<const UIWidget *>(ms_radial->GetParent());
    const UIScalar parentW = parent->GetSize().x;
    const UIScalar parentH = parent->GetSize().y;
    if (bottom >= parentH)
        y -= bottom - parentH;
    if (y < 0)
        y = 0;
    if (right >= parentW)
        y -= right - parentW;
    if (x < 0)
        y -= x;
    ms_radial->SetLocation(UIPoint(x, y), false);
}

bool CuiRadialMenuManager::updateRanges(CuiMenuInfoHelper &helper, const Object &object)
{
    Object *const playerObject = player();
    if (!playerObject)
        return false;
    const Object *top = &object;
    if (host().getTopmostContainer)
        top = host().getTopmostContainer(object);
    else
        CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager::updateRanges: ContainerInterface::getFirstParentInWorld is not installed; the object itself is used");
    if (!top)
    {
        Warning("CuiRadialMenuManager no topmost container");
        return false;
    }
    const Vector playerPosition = playerObject->getTransform_o2w().getPosition_p();
    const Vector topPosition = top->getTransform_o2w().getPosition_p();
    // the original's order of operations: the squares are summed (dz*dz + dy*dy) + dx*dx and the root is rounded to float
    const double dx = static_cast<double>(topPosition.x) - static_cast<double>(playerPosition.x);
    const double dy = static_cast<double>(topPosition.y) - static_cast<double>(playerPosition.y);
    const double dz = static_cast<double>(topPosition.z) - static_cast<double>(playerPosition.z);
    float distance = static_cast<float>(std::sqrt((dz * dz + dy * dy) + dx * dx));
    const float topRadius = top->getAppearanceSphereRadius();
    const float playerRadius = playerObject->getAppearanceSphereRadius();
    distance = static_cast<float>(static_cast<double>(distance) - (static_cast<double>(playerRadius) + static_cast<double>(topRadius)));
    return helper.updateRanges(distance, object);
}

bool CuiRadialMenuManager::updateRanges()
{
    State &s = state();
    if (!ms_radial && !ms_popup)
        return false;
    Object *const target = s.target.getPointer();
    if (!target)
    {
        clear();
        return false;
    }
    const ObjectFacts facts = describe(*target);
    const int gameObjectType = facts.isClientObject ? facts.gameObjectType : 0;
    if (!updateRanges(s.helper, *target))
        return false;

    if (!ms_radial)
    {
        if (!ms_popup)
            return false;
        s.helper.updatePopupMenu(*ms_popup, gameObjectType);
        return true;
    }
    const UIPoint before = ms_radial->GetLocation();
    const UISize beforeSize = ms_radial->GetSize();
    s.helper.updateRadialMenu(*ms_radial, gameObjectType);
    const UIPoint after = ms_radial->GetLocation();
    const UISize afterSize = ms_radial->GetSize();
    if (after.x != before.x || after.y != before.y || after.x + afterSize.x != before.x + beforeSize.x || after.y + afterSize.y != before.y + beforeSize.y)
    {
        ms_radial->SetLocation(s.radialPosition, false);
        if (host().pushContextWidget)
            host().pushContextWidget(*ms_radial, 8, true);
    }
    return true;
}

void CuiRadialMenuManager::touchCache(const NetworkId &id)
{
    Object *const obj = NetworkIdManager::getObjectById(id);
    if (!obj)
        return;
    CuiMenuInfoHelper helper;
    if (populateMenu(helper, *obj, false))
    {
        updateRanges(helper, *obj);
        helper.purgeLabels();
        nextSequence();
        ObjectMenuRequestDataVector combined;
        uint8_t sequence = 0;
        findOrRequestCache(id, helper.getDataVector(), CacheExpireSeconds, combined, sequence);
    }
}

void CuiRadialMenuManager::setObjectMenuDirty(const NetworkId &id)
{
    State &s = state();
    const std::map<NetworkId, CacheData>::iterator it = s.cache.find(id);
    if (it == s.cache.end())
        return;
    s.cache.erase(it);
    ObjectMenuRequestDataVector clientData;
    ObjectMenuRequestDataVector combined;
    uint8_t sequence = 0;
    findOrRequestCache(id, clientData, 0.0f, combined, sequence);
}

int CuiRadialMenuManager::findDefaultAction(Object &object)
{
    State &s = state();
    s.inDefaultLookup = true;
    int result = 0;
    Object *const playerObject = player();
    if (&object != playerObject)
    {
        CuiMenuInfoHelper helper;
        if (populateMenu(helper, object, false))
        {
            if (const ObjectMenuRequestData *const item = helper.getDefault())
                result = item->m_menuItemType;
        }
    }
    s.inDefaultLookup = false;
    return result;
}

void CuiRadialMenuManager::performDefaultAction(Object &object, bool allowOpenOnly, int typeToUse)
{
    State &s = state();
    if (&object == player())
        return;
    if (s.target.getPointer() != &object)
        s.target = &object;

    CuiMenuInfoHelper helper;
    if (!populateMenu(helper, object, false))
        return;
    updateRanges(helper, object);
    helper.purgeLabels();
    nextSequence();

    ObjectMenuRequestDataVector combined;
    uint8_t sequence = 0;
    const bool complete = findOrRequestCache(object.getNetworkId(), helper.getDataVector(), CacheExpireSeconds, combined, sequence);
    if (complete)
        helper = CuiMenuInfoHelper(combined);

    const ObjectMenuRequestData *const item = typeToUse == 0 ? helper.getDefault() : helper.findDataByType(typeToUse);
    if (!item)
        return;

    const ObjectFacts facts = describe(object);
    const int gameObjectType = facts.isClientObject ? facts.gameObjectType : 0;
    if (!item->isOutOfRange())
    {
        if (!item->isEnabled())
            playSound(host().playNegativeSound, "CuiRadialMenuManager: CuiSoundManager::play is not installed");
        else if (!allowOpenOnly || item->m_menuItemType == Cui::MenuInfoTypes::ITEM_OPEN || item->m_menuItemType == Cui::MenuInfoTypes::ITEM_OPEN_NEW_WINDOW ||
                 item->m_menuItemType == Cui::MenuInfoTypes::EXTRACT_OBJECT)
            performMenuAction(item->m_menuItemType, -1, item->isServerNotify(), sequence, complete);
    }
    else
    {
        if (facts.isClientObject)
            reportOutOfRange(object, *item, gameObjectType);
        playSound(host().playNegativeSound, "CuiRadialMenuManager: CuiSoundManager::play is not installed");
    }
}

bool CuiRadialMenuManager::createMenu(Object &object, const UIPoint &pt, bool usePopup)
{
    State &s = state();
    if (&object == player())
        return false;

    s.helper.clear();
    const ObjectFacts facts = describe(object);
    const int gameObjectType = facts.isClientObject ? facts.gameObjectType : 0;
    if (populateMenu(s.helper, object, false))
    {
        updateRanges(s.helper, object);
        s.helper.purgeLabels();
        nextSequence();

        if (!usePopup)
        {
            UIRadialMenu *const radial = new UIRadialMenu;
            setRadial(radial);
            radial->SetProperty(UIRadialMenu::PropertyName::Style, UIUnicode::narrowToWide(RADIAL_STYLE));
            UIBaseObject *const proto = UIManager::gUIManager().GetObjectFromPath(RADIAL_CENTER_PROTO, TUIWidget);
            if (!proto)
                Warning("No such RADIAL_CENTER_PROTO [%s]", RADIAL_CENTER_PROTO);
            radial->SetRadialCenterPrototype(static_cast<UIWidget *>(proto));
            if (UIWidget *const center = radial->GetRadialCenterWidget())
            {
                center->SetEnabled(false);
                center->SetEnabled(true);
            }
            s.helper.updateRadialMenu(*radial, gameObjectType);
            s.radialPosition = pt;
            radial->SetLocation(pt, false);
            if (host().getTopContextWidget && host().getTopContextWidget() && host().popContextWidgets)
                host().popContextWidgets(nullptr);
            if (host().pushContextWidget)
                host().pushContextWidget(*radial, 8, true);
            else
                CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager::createMenu: UIManager::PushContextWidget is not installed");
            if (CuiIoWin *const ioWin = CuiManager::getIoWin())
                ioWin->setRadialMenuActiveHack(true);
            CuiManager::requestPointer(true);
        }
        else
        {
            UIPage *const root = UIManager::gUIManager().GetRootPage();
            UIPopupMenu *const popup = new UIPopupMenu(root);
            setPopup(popup);
            {
                // UIWidget::FindPopupStyle: the popup style of the root page or of its nearest parent widget that has one
                UIBaseObject *popupStyle = nullptr;
                for (const UIWidget *w = root; w && !popupStyle; w = w->GetParentWidget())
                    popupStyle = w->GetPopupStyle();
                popup->SetStyle(static_cast<UIPopupMenuStyle *>(popupStyle));
            }
            s.helper.updatePopupMenu(*popup, gameObjectType);
            s.radialPosition = pt;
            popup->SetLocation(pt, false);
            if (host().getTopContextWidget && host().getTopContextWidget() && host().popContextWidgets)
                host().popContextWidgets(nullptr);
            if (host().pushContextWidget)
                host().pushContextWidget(*popup, 0, true);
            else
                CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager::createMenu: UIManager::PushContextWidget is not installed");
        }

        if (s.target.getPointer() != &object)
            s.target = &object;
        s.originalPosition = pt;

        ObjectMenuRequestDataVector combined;
        s.radialComplete = findOrRequestCache(object.getNetworkId(), s.helper.getDataVector(), CacheExpireSeconds, combined, s.sequenceActive);
        if (s.radialComplete)
            mergeWithServerData(combined);
    }
    return true;
}

void CuiRadialMenuManager::OnPopupMenuSelection(UIWidget *context)
{
    State &s = state();
    Object *const target = s.target.getPointer();
    if ((!ms_radial && !ms_popup) || !target)
    {
        WarningStrictFatal("bogus object in radial menu selection");
        return;
    }

    std::string selectedName;
    UIBaseObject *data = nullptr;
    const UILowerString *labelProperty = nullptr;
    int popupSelectedIndex = -1;
    bool haveSelection = false;

    if (!context->IsA(TUIRadialMenu))
    {
        if (context->IsA(TUIPopupMenu))
        {
            UIPopupMenu *const popup = static_cast<UIPopupMenu *>(context);
            selectedName = popup->GetSelectedName();
            if (popup->GetDataSourceContainer())
                data = popup->GetDataSourceContainer()->GetChild(selectedName.c_str());
            popupSelectedIndex = popup->GetSelectedIndex();
            labelProperty = &UIPopupMenu::DataProperties::Text;
            haveSelection = true;
        }
    }
    else
    {
        if (context != ms_radial)
            return;
        UIRadialMenu *const radial = static_cast<UIRadialMenu *>(context);
        selectedName = radial->GetSelectedName();
        if (radial->GetDataSource())
            data = radial->GetDataSource()->GetChild(selectedName.c_str());
        labelProperty = &CuiMenuInfoHelper::DataProperties::ActualLabel;
        haveSelection = true;
    }

    bool serverNotify = false;
    bool outOfRange = false;
    UIString label;
    if (haveSelection && data)
    {
        data->GetPropertyBoolean(CuiMenuInfoHelper::PROP_SERVER_NOTIFY, serverNotify);
        float opacity = 0.0f;
        if (data->GetPropertyFloat(UIWidget::PropertyName::Opacity, opacity))
            outOfRange = opacity < 1.0f;
        data->GetProperty(*labelProperty, label);
    }

    if (selectedName.empty())
        return;

    // first whitespace separated token of the selected name is the menu item type
    std::string token;
    {
        size_t tokenBegin = selectedName.find_first_not_of(" \n\r\t");
        if (tokenBegin != std::string::npos)
        {
            size_t tokenEnd = selectedName.find_first_of(" \n\r\t", tokenBegin);
            token = selectedName.substr(tokenBegin, tokenEnd == std::string::npos ? std::string::npos : tokenEnd - tokenBegin);
        }
    }
    if (token.empty())
        return;

    s.inHandler = true;
    const int type = std::atoi(token.c_str());
    if (outOfRange)
    {
        const ObjectFacts facts = describe(*target);
        if (facts.isClientObject)
        {
            if (label.empty() && host().getLocalizedLabel)
                label = host().getLocalizedLabel(type, facts.gameObjectType);
            if (host().reportOutOfRange)
                host().reportOutOfRange(*target, label);
            else
                CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager: CuiStringVariablesManager::process / CuiSystemMessageManager::sendFakeSystemMessage are not installed");
        }
        playSound(host().playNegativeSound, "CuiRadialMenuManager: CuiSoundManager::play is not installed");
    }
    else
        performMenuAction(type, popupSelectedIndex, serverNotify, s.sequenceGlobal, s.radialComplete);

    nextSequence();
    s.inHandler = false;
}

void CuiRadialMenuManager::performMenuAction(int menuItemType, int index, bool serverNotify, uint8_t sequence, bool radialComplete)
{
    State &s = state();
    if (menuItemType < 0 || menuItemType > 254)
        Warning("we selected an invalid menu type: %d\n", menuItemType);   // Report::setFlags(3); Report::printf

    Object *const target = s.target.getPointer();
    if (!target)
        return;
    const PlayerFacts playerState = playerFacts();
    if (!playerState.exists)
        return;
    const ObjectFacts facts = describe(*target);
    const NetworkId targetId = target->getNetworkId();
    Actions &actions = host().actions;

    if (!serverNotify)
    {
        if (!radialComplete)
            waitForServerNotifyState(static_cast<uint16_t>(static_cast<uint8_t>(menuItemType)), targetId, sequence);
    }
    else if (host().sendObjectMenuSelect)
        host().sendObjectMenuSelect(targetId, static_cast<uint8_t>(menuItemType));
    else
        CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager: the ObjectMenuSelectMessage sender is not installed");

    const bool executed = actions.executeMenuCommand ? actions.executeMenuCommand(menuItemType, targetId, facts.isClientObject ? facts.clientObjectField280 : 0) : false;
    if (executed)
        return;

    if (index > -1 && menuItemType == Cui::MenuInfoTypes::CONVERSE_RESPONSE)
    {
        if (actions.conversationRespond)
            actions.conversationRespond(targetId, index);
        return;
    }

    switch (menuItemType)
    {
    case Cui::MenuInfoTypes::CRAFT_START:                                 // 0x1e
        if (facts.isClientObject && actions.startCrafting)
            actions.startCrafting(targetId);
        break;
    case Cui::MenuInfoTypes::CRAFT_HOPPER_INPUT:                          // 0x1f
        if (facts.isClientObject && actions.craftHopperInput)
            actions.craftHopperInput(targetId);
        break;
    case Cui::MenuInfoTypes::TERMINAL_MISSION_LIST:                       // 0x21
        if (facts.isClientObject)
        {
            if (actions.missionSetTerminal)
                actions.missionSetTerminal(targetId);
            if (actions.performAction)
                actions.performAction("missionBrowser", UIString());
        }
        break;
    case Cui::MenuInfoTypes::ITEM_USE:                                    // 0x14
        if (facts.isClientObject && facts.gameObjectType == GameObjectTypes::GOT_terminal_space && actions.performAction)
            actions.performAction("shipChoose", UIString());
        break;
    case Cui::MenuInfoTypes::MISSION_DETAILS:                             // 0x22
        if (facts.isMission)
        {
            if (facts.missionIsSpaceMission)
            {
                if (actions.performAction)
                    actions.performAction("questJournal", UIUnicode::narrowToWide("activate"));
            }
            else
            {
                if (actions.missionSetDetails)
                    actions.missionSetDetails(targetId);
                if (actions.performAction)
                    actions.performAction("missionDetails", UIString());
            }
        }
        break;
    case Cui::MenuInfoTypes::MISSION_ABORT:                               // 0x3e
    case Cui::MenuInfoTypes::MISSION_END_DUTY:                            // 0x3f
        if (facts.isMission && actions.missionRemove)
            actions.missionRemove(targetId);
        break;
    case Cui::MenuInfoTypes::SET_NAME:                                    // 0x32
        if (facts.isClientObject && facts.isWaypoint && actions.performAction)
        {
            UIString params = UIUnicode::narrowToWide(targetId.getValueString());
            params.push_back(u' ');
            if (actions.localizeWaypointName)
                params += actions.localizeWaypointName();
            actions.performAction("setName", params);
        }
        break;
    case Cui::MenuInfoTypes::SHIP_MANAGE_COMPONENTS:                      // 0x40
        if (facts.isClientObject && facts.gameObjectType == GameObjectTypes::GOT_data_ship_control_device)
        {
            NetworkId ship;
            const bool godInSpace = host().isSpace && host().isSpace() && host().isAdmin && host().isAdmin();
            if (godInSpace)
            {
                if (host().getPlayerPilotedShipId)
                    ship = host().getPlayerPilotedShipId();
                if (host().sendFakeSystemMessage)
                    host().sendFakeSystemMessage(UIUnicode::narrowToWide("Allowing ship management in space due to GOD mode."));
            }
            else
                ship = facts.shipInControlDevice;
            if (ship.isValid() && actions.performAction)
                actions.performAction("manageShipComponents", UIUnicode::narrowToWide(ship.getValueString()));
        }
        break;
    case Cui::MenuInfoTypes::PROGRAM_DROID:                               // 0x42
        if (facts.isClientObject && facts.gameObjectType == GameObjectTypes::GOT_data_droid_control_device)
        {
            if (host().getPlayerPilotedShipId && host().getPlayerPilotedShipId().isValid())
                return;
            if (actions.performAction)
                actions.performAction("droidCommand", UIUnicode::narrowToWide(targetId.getValueString()));
        }
        break;
    default:
        break;
    }
}

bool CuiRadialMenuManager::performDefaultDoubleClickAction(Object &object)
{
    State &s = state();
    if (s.frameAccum < DoubleClickDebounceSeconds)
        return true;

    const ObjectFacts facts = describe(object);
    if (!facts.isClientObject)
    {
        if (!(host().getAllowTargetAnything && host().getAllowTargetAnything()))
            return false;
    }
    const PlayerFacts playerState = playerFacts();
    if (!playerState.exists || playerState.incapacitated || playerState.dead)
        return false;

    const bool isOnPlayer = facts.hasTangible && (facts.nestedInventory || facts.nestedEquipped);
    const bool isMount = facts.hasCreature && (facts.condition & C_MOUNT) != 0;
    const bool riding = playerState.mountedOrRiding;
    bool inRange = true;
    Object *const playerObject = player();
    if (facts.isClientObject)
        inRange = isInUsableRange(&object, playerObject, 7.0f);
    const bool incapacitated = facts.hasCreature && facts.incapacitated;
    const bool enemy = facts.hasCreature && facts.isEnemy;
    (void)isOnPlayer;        // the original evaluates canPickUp(gameObjectType) here and discards the result
    const bool playerFlagged = facts.hasCreature && facts.playerOrAttackerFlagged;
    const bool isInWorld = !facts.hasContainedBy || facts.containedByHasCell;
    const bool isOwner = facts.hasCreature && facts.creatureMasterIsPlayer;

    bool result = false;
    if (inRange)
    {
        const NetworkId id = object.getNetworkId();
        if (!enemy || !incapacitated || !playerFlagged)
        {
            if (!isMount || !isInWorld || !isOwner)
            {
                if (facts.gameObjectType != GameObjectTypes::GOT_misc_crafting_station)
                    return false;
                if (!(host().isCrafting && host().isCrafting()) && host().enqueueCommand)
                    host().enqueueCommand("requestCraftingSession", id);
                result = true;
            }
            else if (!riding)
            {
                if (host().enqueueCommand)
                    host().enqueueCommand("mount", id);
                result = true;
            }
            else
            {
                if (!facts.creatureRiderIsPlayer)
                    return false;
                if (host().enqueueCommand)
                    host().enqueueCommand("dismount", id);
                result = true;
            }
        }
        else
        {
            result = host().actions.executeMenuCommand ? host().actions.executeMenuCommand(Cui::MenuInfoTypes::COMBAT_DEATH_BLOW, id, facts.clientObjectField280) : false;
            if (!result)
                return false;
        }
        playSound(host().playActionSound, "CuiRadialMenuManager: CuiSoundManager::play is not installed");
        s.frameAccum = 0.0f;
    }
    return result;
}
