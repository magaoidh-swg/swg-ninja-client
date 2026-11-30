// inventory_unit_test -- behaviour of the inventory screens (SwgCuiInventory, SwgCuiInventoryContainer, its Icons and Details views, the details table model and
// SwgCuiAttachmentList) with expectations derived by hand from the behaviour of the original client.  No client
// install needed: the pages are small documents, the 3D list viewer and UIVolumePage are test stand-ins, the neighbours are scripted
// through InventoryHost.
#include "TestHarness.h"
#include "InventoryTestSupport.h"

#include "AttachmentData.h"
#include "CuiDragInfo.h"
#include "CuiMediatorFactory.h"
#include "CuiMenuInfoTypes.h"
#include "InventorySetup.h"
#include "LocalMachineOptionManager.h"
#include "PerThreadData.h"
#include "ObjectSocialExternals.h"
#include "SwgCuiAttachmentList.h"
#include "SwgCuiContainerProviderDefault.h"
#include "SwgCuiInventory.h"
#include "SwgCuiInventoryContainer.h"
#include "SwgCuiInventoryContainerDetails.h"
#include "SwgCuiInventoryContainerDetailsTableModel.h"
#include "SwgCuiInventoryContainerFilter.h"
#include "SwgCuiInventoryContainerIcons.h"
#include "Transceiver.h"
#include "UIMessage.h"
#include "UICursor.h"
#include "Vector.h"
#include "ClientWaypointObject.h"
#include "Waypoint.h"
#include "WaypointData.h"

#include <cmath>
#include <cstring>

using namespace InventoryTest;

namespace
{
    typedef SwgCuiInventoryContainerDetailsTableModel Model;
    typedef SwgCuiInventoryContainer Container;

    // a widget that carries a game object for a drop (the 3D viewer in the game)
    class DragSource : public UIPage, public CuiDragObjectSource
    {
    public:
        DragSource() : object(nullptr) {}
        virtual UIBaseObject *Clone() const { return new DragSource; }
        virtual Object *getDragSourceObject() const { return object; }
        Object *object;

    protected:
        virtual ~DragSource() {}
    };

    DragSource *makeDragSource(Object *object)
    {
        DragSource *w = new DragSource;
        w->Attach(nullptr);
        w->object = object;
        w->SetPropertyNarrow(UIWidget::PropertyName::DragType, "GameObject");
        return w;
    }

    // receivers of the container's transceivers
    struct Listener
    {
        Listener() : resets(0), selections(0), lastIndex(-9), lastObject(nullptr) {}
        void onReset(const bool &) { ++resets; }
        void onSelection(const std::pair<int, ClientObject *> &p) { ++selections; lastIndex = p.first; lastObject = p.second; }
        int resets, selections, lastIndex;
        ClientObject *lastObject;
    };

    UIMessage message(UIMessage::MessageType type)
    {
        UIMessage m;
        m.Type = type;
        return m;
    }

    const char *const kContainerDoc =
        "<Page Name='top' Size='800,600'><Page Name='inv' Size='400,300'>"
        "<Data Name='CodeData' capacityBar='cap.bar' capacityContainedLimitBar='cap.limit' capacityText='capText'/>"
        "<Text Name='label'/><Text Name='capText'/><Button Name='buttonUp'/><Button Name='buttonView'/>"
        "<Page Name='cap' Size='100,10'><Page Name='bar' Location='3,0' Size='10,5'/><Page Name='limit' Location='0,2' Size='10,5'/></Page>"
        "<Page Name='icons' Size='200,100'><Data Name='CodeData'/><VolumePage Name='volume' Size='200,100'/></Page>"
        "<Page Name='details' Size='200,100'><Data Name='CodeData'/><Table Name='table' Size='200,160'/></Page>"
        "</Page></Page>";

    // ------------------------------------------------------------------------------------------------------------------------------- the column tables
    void testTableModelStatics()
    {
        std::printf("-- details table model: column tables\n");
        // the column tables of the original client: {1,2,3,4}, {1,2,6}, {1,2,6}, {1,2,3}, {1,2,3}
        const int expected[6][4] = { { 1, 2, 3, 4 }, { 1, 2, 3, 4 }, { 1, 2, 3, 0 }, { 1, 2, 3, 0 }, { 1, 2, 6, 0 }, { 1, 2, 6, 0 } };
        const int counts[6] = { 4, 4, 3, 3, 3, 3 };
        for (int type = 0; type < 6; ++type)
        {
            CHECK_EQ(Model::columnCountForType(type), counts[type]);
            for (int col = 0; col < counts[type]; ++col)
                CHECK_EQ(Model::findColumnId(type, col), expected[type][col]);
            const int *ids = Model::columnIdsForType(type);
            CHECK(ids != nullptr);
            if (ids)
                CHECK_EQ(Model::findNameColumn(ids, counts[type]), 1);
        }
        CHECK_EQ(Model::columnCountForType(6), 0);
        CHECK_EQ(Model::columnCountForType(-1), 0);
        CHECK_EQ(Model::findColumnId(9, 0), 0);
        CHECK(Model::columnIdsForType(9) == nullptr);
        const int noName[3] = { Model::I_icon, Model::I_type, Model::I_volume };
        CHECK_EQ(Model::findNameColumn(noName, 3), 0);

        std::printf("  env\n");
        Env env;
        std::printf("  model\n");
        Model *model = new Model;
        std::printf("  model created\n");
        model->Attach(nullptr);
        CHECK(model->GetName() == "SwgCuiInventoryContainerDetailsTableModel");
        CHECK_EQ(model->getType(), 0);
        CHECK_EQ(model->getDefaultSortColumn(), 1);
        model->setType(1);
        CHECK_EQ(model->GetColumnCount(), 4);
        CHECK_EQ(static_cast<int>(model->GetColumnCellType(0)), static_cast<int>(UITableTypes::CT_widget));
        CHECK_EQ(static_cast<int>(model->GetColumnCellType(1)), static_cast<int>(UITableTypes::CT_text));
        CHECK_EQ(static_cast<int>(model->GetColumnCellType(2)), static_cast<int>(UITableTypes::CT_text));
        CHECK_EQ(static_cast<int>(model->GetColumnCellType(3)), static_cast<int>(UITableTypes::CT_integer));
        UIString name;
        CHECK(model->GetLocalizedColumnName(3, name));
        CHECK(!model->GetLocalizedColumnName(4, name));
        CHECK(!model->GetLocalizedColumnName(-1, name));
        model->setType(4);
        CHECK_EQ(model->GetColumnCount(), 3);
        CHECK_EQ(static_cast<int>(model->GetColumnCellType(2)), static_cast<int>(UITableTypes::CT_text));   // the planet column
        CHECK(!model->GetLocalizedColumnName(3, name));
        model->setType(7);
        CHECK_EQ(model->GetColumnCount(), 0);
        CHECK_EQ(model->getDefaultSortColumn(), 0);
        // no container: every value read fails, no rows
        bool b = false;
        int i = 0;
        UIWidget *w = nullptr;
        model->setType(0);
        CHECK(!model->GetValueAtText(0, 1, name) && !model->GetValueAtBool(0, 0, b) && !model->GetValueAtInteger(0, 3, i) && !model->GetValueAtWidget(0, 0, w));
        CHECK_EQ(model->GetRowCount(), 0);
        CHECK(model->GetDragWidgetAt(0, 0) == nullptr);
        CHECK(model->Clone() == nullptr);
        model->Detach(nullptr);
    }

    // ------------------------------------------------------------------------------------------------------------------------------- the attachment list
    void testAttachmentList()
    {
        std::printf("-- SwgCuiAttachmentList\n");
        CHECK_EQ(SwgCuiAttachmentList::getInstanceCount(), 0);
        CHECK(SwgCuiAttachmentList::getDefaultIconCallback() == nullptr);
        SwgCuiAttachmentList *list = new SwgCuiAttachmentList;
        CHECK_EQ(SwgCuiAttachmentList::getInstanceCount(), 1);
        CHECK(SwgCuiAttachmentList::getDefaultIconCallback() != nullptr);
        SwgCuiAttachmentList *second = new SwgCuiAttachmentList;
        CuiIconManagerCallback *callback = SwgCuiAttachmentList::getDefaultIconCallback();
        CHECK_EQ(SwgCuiAttachmentList::getInstanceCount(), 2);
        CHECK(list->empty() && list->size() == 0);
        CHECK(list->get(0) == nullptr && list->get(-1) == nullptr);

        // the default callback: no tooltip override, the cursor is cleared, a double click is not taken over
        Env env;
        ClientObject *dummy = makeObject("dummy");
        UICursor *cursor = reinterpret_cast<UICursor *>(&callback);
        callback->overrideCursor(*dummy, cursor);
        CHECK(cursor == nullptr);
        UIPage *widget = new UIPage;
        widget->Attach(nullptr);
        CHECK(!callback->overrideDoubleClick(*widget));
        widget->Detach(nullptr);

        // a none attachment keeps no object
        AttachmentData none;
        SwgCuiAttachmentList::Renderable *r = list->push_back(none);
        CHECK(r != nullptr && r->object == nullptr && r->attachmentData != nullptr);
        CHECK_EQ(list->size(), 1);
        CHECK(list->get(0) == r && list->get(1) == nullptr);
        CHECK(r->fetchIcon() == nullptr);                      // no object, no icon
        Unicode::String oob;
        list->constructOob(oob);
        CHECK(oob.empty());                                    // a none attachment packs nothing

        // a waypoint attachment creates its object through createClientWaypoint
        ObjectSocialExternals::resetHooks();
        static int created = 0;
        ObjectSocialExternals::hooks().createClientWaypoint = [](const Waypoint &) -> ClientWaypointObject * { ++created; return nullptr; };
        AttachmentData waypoint;
        std::vector<AttachmentData *> source;
        source.push_back(&none);
        source.push_back(&waypoint);
        list->set(source);
        CHECK_EQ(list->size(), 2);
        CHECK_EQ(created, 0);                                  // a default AttachmentData has no waypoint type
        list->erase(0);
        CHECK_EQ(list->size(), 1);
        list->erase(5);
        list->erase(-1);
        CHECK_EQ(list->size(), 1);
        list->clear();
        CHECK(list->empty());

        delete list;
        CHECK_EQ(SwgCuiAttachmentList::getInstanceCount(), 1);
        CHECK(SwgCuiAttachmentList::getDefaultIconCallback() == callback);   // still used by the other list
        delete second;
        CHECK_EQ(SwgCuiAttachmentList::getInstanceCount(), 0);
        CHECK(SwgCuiAttachmentList::getDefaultIconCallback() == nullptr);
        ObjectSocialExternals::resetHooks();
    }

    // ------------------------------------------------------------------------------------------------------------------------------- the container
    void testContainer()
    {
        std::printf("-- SwgCuiInventoryContainer\n");
        Env env;
        UIPage *page = loadPage(kContainerDoc, "inv");
        CHECK(page != nullptr);
        if (!page)
            return;
        Container *c = new Container(*page);
        c->fetch();

        CHECK(c->getLabel() && (c->getLabel()->GetFlags() & UIText::F_PreLocalized) != 0 && c->getLabel()->GetLocalText().empty());
        CHECK(c->getButtonUp() != nullptr && c->getButtonView() != nullptr);
        CHECK(c->getCapacityBar() && c->getCapacityContainedLimitBar() && c->getCapacityText());
        CHECK_EQ(static_cast<int>(c->getCapacityBar()->GetSize().x), 0);
        CHECK(!c->getCapacityContainedLimitBar()->IsVisible());
        CHECK((c->getCapacityText()->GetFlags() & UIText::F_PreLocalized) != 0);
        CHECK(c->getIcons() != nullptr && c->getDetails() != nullptr);
        CHECK(c->getIcons()->wasVisible() && !c->getDetails()->wasVisible());      // the icons view is the one that was visible
        CHECK_EQ(c->getDetails()->getType(), 0);
        CHECK(c->getObjectDragType() == "GameObject");
        CHECK(!c->getDisableRadial() && !c->getDisabledRadialAllowsOpen());
        CHECK_EQ(static_cast<int>(c->getViewType()), static_cast<int>(Container::VT_icon));
        CHECK_EQ(static_cast<int>(c->getType()), static_cast<int>(Container::T_inventorySelf));
        CHECK(c->getMoney() == nullptr && !c->isOwnedByUI());
        CHECK(c->getContainerProvider() == nullptr && c->getContainerObject() == nullptr);
        CHECK(c->getContainerSlotName().empty() && c->getContainerLocalizedName().empty());
        CHECK(c->getVolumePage() != nullptr);
        CHECK(c->getLastSelection() == nullptr);
        CHECK(c->getPage().GetObjectFromPath("/styles.cursors.equip") == nullptr);   // no cursor in the test tree

        // no provider: everything is neutral (and the warnings are logged)
        CHECK(c->getObjects().empty() && c->getObjectAtPosition(0) == nullptr && c->getWidgetAtPosition(0) == nullptr);
        c->setContainerObject(nullptr, std::string());
        CHECK(InventoryHost::wasWarned("SwgCuiInventoryContainer attempt to set container object with no container provider"));
        bool dummyOk = true;
        CHECK(!c->preHandleDragOver(CuiDragInfo(), dummyOk) && !c->preHandleDrop(CuiDragInfo()) && !c->preHandleDragStart(CuiDragInfo()));
        c->update(0.1f);

        // ---- the provider and the contents
        ScriptedProvider provider;
        c->setContainerProvider(&provider);
        provider.setContentDirty(false);
        c->setContainerProvider(&provider);       // unchanged: the dirty flag is not touched
        CHECK(!provider.isContentDirty());
        c->setContainerProvider(nullptr);
        c->setContainerProvider(&provider);
        CHECK(provider.isContentDirty());

        ClientObject *bag = makeObject("the bag");
        ClientObject *alpha = makeObject("alpha");
        ClientObject *beta = makeObject("beta");
        ClientObject *gamma = makeObject("gamma");
        provider.container = bag;
        std::vector<ClientObject *> three;
        three.push_back(alpha);
        three.push_back(beta);
        three.push_back(gamma);
        provider.setObjects(three);

        Listener listener;
        MessageDispatch::Callback callback;
        callback.connect(c->getTransceiverListReset(), listener, &Listener::onReset);
        callback.connect(c->getTransceiverSelection(), listener, &Listener::onSelection);

        CHECK_EQ(static_cast<int>(c->getObjects().size()), 3);                       // a dirty provider is refreshed
        CHECK_EQ(listener.resets, 1);                                                 // changed
        CHECK_EQ(listener.selections, 1);
        CHECK_EQ(listener.lastIndex, -1);                                             // (size - 1, last selection)
        CHECK(listener.lastObject == nullptr);
        c->updateContents();
        CHECK_EQ(listener.resets, 1);                                                 // unchanged: no reset message
        CHECK_EQ(listener.selections, 2);                                             // the selection is re-sent every time
        CHECK(c->getObjectAtPosition(1) == beta && c->getObjectAtPosition(3) == nullptr && c->getObjectAtPosition(-1) == nullptr);
        CHECK(c->getContainerObject() == bag && static_cast<const Container *>(c)->getContainerObject() == bag);
        provider.slot = "inventory";
        CHECK(c->getContainerSlotName() == "inventory");

        // ---- the selection
        Container::ObjectWatcherVector selection;
        selection.push_back(Container::ObjectWatcher(beta));
        c->setSelection(selection);
        CHECK(c->getLastSelection() == beta && listener.lastIndex == 0 && listener.lastObject == beta);
        selection.push_back(Container::ObjectWatcher(gamma));
        c->setSelection(selection);
        CHECK(c->getLastSelection() == gamma && listener.lastIndex == 1);
        CHECK_EQ(static_cast<int>(c->getSelection().size()), 2);

        // the viewers: one per object, cached
        CHECK(c->getViewerForObject(*alpha, false) == nullptr);
        CuiIconViewer *viewerAlpha = c->getWidgetAtPosition(0);
        CHECK(viewerAlpha != nullptr);
        CHECK_EQ(static_cast<int>(env.iconHost.viewers.size()), 1);
        CHECK(c->getViewerForObject(*alpha, true) == viewerAlpha && c->getViewerForObject(*alpha, false) == viewerAlpha);
        CHECK_EQ(static_cast<int>(env.iconHost.viewers.size()), 1);
        CHECK_EQ(static_cast<int>(CuiIconManager::getRegisteredIconCount()), 1);
        CHECK(viewerAlpha->widget().GetName() == "IV_alpha");
        {
            InvViewer *v = env.iconHost.viewers[0];
            CHECK(!v->calls.empty() && v->calls.back() == "drawName:1");               // the view type is icons
            UIString dragType;
            CHECK(v->GetProperty(UILowerString("DragType"), dragType) && UN(dragType) == "GameObject");
        }
        CHECK_EQ(static_cast<int>(c->getViewers().size()), 1);
        c->removeViewer(CachedNetworkId(alpha->getNetworkId()), viewerAlpha);
        CHECK(c->getViewers().empty());
        CHECK_EQ(static_cast<int>(CuiIconManager::getRegisteredIconCount()), 0);
        CuiIconViewer *again = c->getWidgetAtPosition(0);
        CHECK(again != nullptr && again != viewerAlpha);
        CHECK_EQ(static_cast<int>(env.iconHost.viewers.size()), 2);
        c->clearViewers();
        CHECK(c->getViewers().empty() && CuiIconManager::getRegisteredIconCount() == 0);
        env.iconHost.enabled = false;
        CHECK(c->getWidgetAtPosition(1) == nullptr);                                  // no 3D widget package: no viewer (logged once)
        env.iconHost.enabled = true;
        CHECK(InventoryHost::wasReported("SwgCuiInventoryContainer::getViewerForObject: no object icon (CuiWidget3dObjectListViewer not installed)"));

        // the capacity bar and text: single precision arithmetic
        provider.setContentDirty(false);
        provider.setProviderDirty(false);
        provider.total = 20;
        provider.current = 5;
        provider.limited = -1;
        c->update(0.0f);
        CHECK(UN(c->getCapacityText()->GetLocalText()) == " 25% (5/20)");
        CHECK_EQ(static_cast<int>(c->getCapacityBar()->GetSize().x), 23);            // (100 - 2 * 3) * 0.25 = 23.5
        CHECK(!c->getCapacityContainedLimitBar()->IsVisible());
        provider.limited = 10;
        c->update(0.0f);
        CHECK(UN(c->getCapacityText()->GetLocalText()) == " 25% \\#pcontrast1 [50%]\\#. (5/20 \\#pcontrast2 [10]\\#.)");
        CHECK(c->getCapacityContainedLimitBar()->IsVisible());
        CHECK_EQ(static_cast<int>(c->getCapacityContainedLimitBar()->GetSize().x), 47);   // 94 * 0.5
        CHECK_EQ(static_cast<int>(c->getCapacityContainedLimitBar()->GetLocation().x), 100 - 47 - 3);
        CHECK_EQ(static_cast<int>(c->getCapacityContainedLimitBar()->GetLocation().y), 2);
        provider.limited = 20;                                                        // equal to the total: the plain format, no limit bar
        c->update(0.0f);
        CHECK(UN(c->getCapacityText()->GetLocalText()) == " 25% (5/20)");
        CHECK(!c->getCapacityContainedLimitBar()->IsVisible());
        provider.limited = 0;                                                         // a zero limit: format with a 0 % and no division
        c->update(0.0f);
        CHECK(UN(c->getCapacityText()->GetLocalText()) == " 25% \\#pcontrast1 [0%]\\#. (5/20 \\#pcontrast2 [0]\\#.)");
        provider.total = 0;
        provider.current = 0;
        provider.limited = -1;
        c->update(0.0f);
        CHECK(UN(c->getCapacityText()->GetLocalText()) == "  0% (0/0)");
        CHECK_EQ(static_cast<int>(c->getCapacityBar()->GetSize().x), 0);
        provider.total = -1;
        c->update(0.0f);
        CHECK(InventoryHost::wasWarned("Total or current volume < 0 (-1 total,0 current)"));
        // 5 / 6 of a 6 wide bar: the float ratio 0.8333333 times 6 rounds to 5.0 in single precision (24 bit x87), the exact product is 4.9999999
        c->getCapacityBar()->GetParentWidget()->SetSize(UISize(12, 10));
        provider.total = 6;
        provider.current = 5;
        c->update(0.0f);
        CHECK_EQ(static_cast<int>(c->getCapacityBar()->GetSize().x), 5);
        CHECK(UN(c->getCapacityText()->GetLocalText()) == " 83% (5/6)");

        // dirty flags are served by update
        provider.setContentDirty(true);
        provider.setProviderDirty(true);
        provider.setObjects(std::vector<ClientObject *>(1, alpha));
        c->update(0.0f);
        CHECK(!provider.isProviderDirty() && !provider.isContentDirty());
        CHECK_EQ(static_cast<int>(c->getObjects().size()), 1);
        provider.setObjects(three);
        c->updateContents();

        // the provider delegation
        bool ok = false;
        provider.handleOver = true;
        provider.overOk = true;
        CHECK(c->preHandleDragOver(CuiDragInfo(), ok) && ok);
        provider.handleDropResult = true;
        provider.handleStart = true;
        CHECK(c->preHandleDrop(CuiDragInfo()) && c->preHandleDragStart(CuiDragInfo()));
        provider.setContentDirty(true);
        Container::IntVector order(3, 0);
        order[0] = 2;
        c->setObjectSorting(order);
        CHECK(InventoryHost::wasWarned("cant' set object sorting into a dirty container provider.") && provider.sorting.empty());
        provider.setContentDirty(false);
        c->setObjectSorting(order);
        CHECK(provider.sorting == order);

        // drops: the drag manager first, then the container itself
        {
            DragSource *source = makeDragSource(alpha);
            CuiDragInfo info(*source);
            CHECK(info.type == CuiDragInfoTypes::CDIT_object && info.objectId.getNetworkId() == alpha->getNetworkId());
            env.host.log.clear();
            env.host.dropResult = true;
            c->handleDrop(info, *beta, "slotB");
            CHECK(env.host.log.size() == 1 && env.host.log[0] == "drop:" + std::to_string(beta->getNetworkId().getValue()) + ":slotB");
            env.host.log.clear();
            env.host.dropResult = false;
            c->handleDrop(info, *beta, "slotB");
            CHECK(env.host.log.size() == 2 && env.host.log[1] == "drop:" + std::to_string(bag->getNetworkId().getValue()) + ":");   // the container, empty slot
            env.host.log.clear();
            c->handleDrop(info, *bag, "x");
            CHECK(env.host.log.size() == 1);                                         // dropping onto the container itself is not repeated
            source->Detach(nullptr);
        }

        // the messages
        {
            UIMessage wheel = message(UIMessage::MouseWheel);
            wheel.Data = 3;
            CHECK(c->OnMessage(&c->getPage(), wheel));                               // no control key: untouched
            CHECK(env.host.iconSize == 1.0f);
            wheel.Modifiers.LeftControl = true;
            CHECK(!c->OnMessage(&c->getPage(), wheel));
            CHECK(env.host.lastIconSize == 1.0f - 3.0f * 0.1f);                      // single precision
            wheel.Modifiers.LeftControl = false;
            wheel.Modifiers.RightControl = true;
            wheel.Data = -2;
            CHECK(!c->OnMessage(&c->getPage(), wheel));
            CHECK(env.host.lastIconSize == (1.0f - 3.0f * 0.1f) - (-2.0f) * 0.1f);
            CHECK(c->OnMessage(nullptr, wheel));                                      // no context

            struct Override : SwgCuiInventoryContainerFilter
            {
                Override() : seen(0) {}
                virtual bool overrideMessage(const UIWidget *, const UIMessage &) const { ++seen; return true; }
                mutable int seen;
            } filter;
            c->setFilter(&filter);
            CHECK(!c->OnMessage(&c->getPage(), wheel) && filter.seen == 1);          // the filter swallows it
            c->setFilter(nullptr);

            // a drop on the "up" button goes to the parent container through the drag manager
            env.host.log.clear();
            DragSource *source = makeDragSource(gamma);
            UIMessage drop = message(UIMessage::DragEnd);
            drop.DragObject = source;
            drop.DragTarget = c->getButtonUp();
            CHECK(c->OnMessage(c->getButtonUp(), drop));                              // always passed on
            CHECK(env.host.log.empty());                                              // no parent container: nothing dropped
            source->Detach(nullptr);
        }

        // the parent container: the container's container, a creature's inventory aside
        {
            CHECK(c->findParentContainer() == nullptr);                               // not contained (also: CuiInventoryManager::isPlayerInventory)
            provider.slot = "slot";
            CHECK(c->findParentContainer() == nullptr);                               // only for a whole container, not for a slot
            provider.slot.clear();
        }

        // the view type switch: only an active container switches the views
        c->setViewType(Container::VT_detail);
        CHECK_EQ(static_cast<int>(c->getViewType()), static_cast<int>(Container::VT_detail));
        CHECK(!c->getDetails()->isActive());
        c->setViewType(Container::VT_icon);
        CHECK_EQ(static_cast<int>(c->getViewType()), static_cast<int>(Container::VT_icon));
        c->setType(Container::T_waypointsSelf);
        CHECK_EQ(c->getDetails()->getType(), 4);
        CHECK_EQ(static_cast<int>(c->getType()), static_cast<int>(Container::T_waypointsSelf));
        c->setType(Container::T_inventorySelf);
        CHECK(c->getDefaultSortColumn() == 1);

        callback.disconnect(c->getTransceiverListReset(), listener, &Listener::onReset);
        callback.disconnect(c->getTransceiverSelection(), listener, &Listener::onSelection);
        c->setContainerProvider(nullptr);
        c->release();
        settle();
    }

    // ------------------------------------------------------------------------------------------------------------------------------- activation: the views
    // the most recently created viewer of an object (the container creates a new one whenever it dropped the old one)
    InvViewer *viewerNamed(Env &env, const char *name)
    {
        for (size_t i = env.iconHost.viewers.size(); i > 0; --i)
            if (env.iconHost.viewers[i - 1]->GetName() == name)
                return env.iconHost.viewers[i - 1];
        return nullptr;
    }

    bool logContains(const std::vector<std::string> &log, const std::string &prefix)
    {
        for (size_t i = 0; i < log.size(); ++i)
            if (log[i].compare(0, prefix.size(), prefix) == 0)
                return true;
        return false;
    }

    struct DoubleClickCallback : CuiIconManagerCallback
    {
        DoubleClickCallback() : doubleClicks(0), result(true) {}
        virtual void overrideTooltip(const ClientObject &, Unicode::String &) const {}
        virtual bool overrideDoubleClick(const UIWidget &w) const { ++doubleClicks; lastName = w.GetName(); return result; }
        mutable int doubleClicks;
        mutable std::string lastName;
        bool result;
    };

    void testViews()
    {
        std::printf("-- SwgCuiInventoryContainerDetails / Icons\n");
        Env env;
        UIPage *page = loadPage(kContainerDoc, "inv");
        CHECK(page != nullptr);
        if (!page)
            return;
        Container *c = new Container(*page);
        c->fetch();
        ScriptedProvider provider;
        c->setContainerProvider(&provider);
        ClientObject *bag = makeObject("the bag");
        ClientObject *alpha = makeObject("alpha");
        ClientObject *beta = makeObject("beta");
        ClientObject *gamma = makeObject("gamma");
        std::vector<ClientObject *> three;
        three.push_back(alpha);
        three.push_back(beta);
        three.push_back(gamma);
        provider.container = bag;
        provider.setObjects(three);
        env.host.iconSize = 1.5f;
        env.host.rotate = true;

        SwgCuiInventoryContainerDetails *details = c->getDetails();
        SwgCuiInventoryContainerIcons *icons = c->getIcons();
        TestVolumePage *volume = dynamic_cast<TestVolumePage *>(icons->getVolumePage());
        CHECK(volume != nullptr);
        if (!volume)
            return;
        CHECK_EQ(details->getOriginalRowHeight(), 16L);                               // UITable default cell height
        CHECK_EQ(icons->getOriginalIconSize(), 48L);                                  // the stand-in volume page's cell size
        CHECK(details->getTable()->GetTableModel() == details->getTableModel());

        // ---- activation of the container activates the icons view (it was visible), which fills the volume page
        c->activate();
        CHECK(c->isActive() && icons->isActive() && !details->isActive());
        CHECK(icons->getContainerMediator() == c && details->getContainerMediator() == c);
        CHECK_EQ(provider.opens, 1);
        CHECK_EQ(details->getTable()->GetCellHeight(), 24L);                          // (long)(1.5f * 16)
        CHECK(volume->getCellSize() == UISize(72, 72));                               // (long)(1.5f * 48)
        CHECK_EQ(static_cast<int>(volume->GetChildrenRef().size()), 3);
        CHECK_EQ(static_cast<int>(c->getViewers().size()), 3);
        CHECK(c->getLabel()->GetLocalText() == Unicode::narrowToWide("the bag"));      // updateContainerInfo: the container name
        CHECK(!provider.isProviderDirty());
        InvViewer *viewerA = viewerNamed(env, "IV_alpha");
        InvViewer *viewerB = viewerNamed(env, "IV_beta");
        InvViewer *viewerC = viewerNamed(env, "IV_gamma");
        CHECK(viewerA && viewerB && viewerC);
        if (!(viewerA && viewerB && viewerC))
            return;
        CHECK(viewerA->GetParent() == volume && viewerB->GetParent() == volume && viewerC->GetParent() == volume);
        CHECK(viewerA->rotateSpeed == 1.0f);                                          // the rotate inventory objects preference
        CHECK(viewerA->calls.back() == "rotate" && viewerA->calls[viewerA->calls.size() - 2] == "drawName:0");   // show icon names is off

        // ---- the selection: the icons view reads it when it is activated / when the list is reset (its selection callback is empty in this build)
        Container::ObjectWatcherVector selection;
        selection.push_back(Container::ObjectWatcher(beta));
        c->setSelection(selection);
        CHECK(!logContains(volume->log, "select:"));   // nothing selected on the page yet
        icons->deactivate();
        CHECK_EQ(static_cast<int>(volume->GetChildrenRef().size()), 0);                // deactivating clears the volume page and the container's viewers
        CHECK_EQ(static_cast<int>(c->getViewers().size()), 0);
        volume->log.clear();
        icons->activate();
        viewerB = viewerNamed(env, "IV_beta");
        viewerA = viewerNamed(env, "IV_alpha");
        viewerC = viewerNamed(env, "IV_gamma");
        CHECK(logContains(volume->log, "select:IV_beta:clear"));
        CHECK(volume->lastSelected == viewerB);
        CHECK(!viewerB->fades.empty() && viewerB->fades.back() == "2:in");             // the selected icon shows its name
        CHECK(!viewerA->fades.empty() && viewerA->fades.back() == "2:out");            // the others hide it (show names is off)
        icons->deactivate();
        c->setSelection(Container::ObjectWatcherVector());
        volume->log.clear();
        icons->activate();
        CHECK(logContains(volume->log, "index:-1"));               // no selection
        viewerA = viewerNamed(env, "IV_alpha");
        viewerB = viewerNamed(env, "IV_beta");
        viewerC = viewerNamed(env, "IV_gamma");

        // the selection: volume page -> container
        volume->lastSelected = viewerC;
        icons->OnVolumePageSelectionChanged(volume);
        CHECK(c->getSelection().size() == 1 && c->getLastSelection() == gamma);
        volume->lastSelected = viewerA;
        icons->OnVolumePageSelectionChanged(volume);                                   // single selection: replaced
        CHECK(c->getSelection().size() == 1 && c->getLastSelection() == alpha);
        volume->multi = true;                                                          // multi selection allowed but not asked for: replaced
        volume->lastSelected = viewerB;
        icons->OnVolumePageSelectionChanged(volume);
        CHECK(c->getSelection().size() == 1 && c->getLastSelection() == beta);
        volume->doMulti = true;                                                        // asked for: added
        volume->lastSelected = viewerC;
        icons->OnVolumePageSelectionChanged(volume);
        CHECK(c->getSelection().size() == 2 && c->getLastSelection() == gamma);
        icons->OnVolumePageSelectionChanged(volume);                                   // the same one again: removed
        CHECK(c->getSelection().size() == 1 && c->getLastSelection() == beta);
        volume->multi = volume->doMulti = false;
        icons->OnVolumePageSelectionChanged(&c->getPage());                           // not the volume page: ignored
        CHECK(c->getSelection().size() == 1);

        // hover
        viewerA->fades.clear();
        icons->OnHoverIn(viewerA);
        CHECK(viewerA->fades.size() == 1 && viewerA->fades[0] == "2:in" && viewerA->calls.back() == "drawName:1");
        volume->lastSelected = viewerA;
        icons->OnHoverOut(viewerA);                                                    // the selected one keeps its name
        CHECK(viewerA->fades.size() == 1);
        icons->OnHoverOut(viewerB);
        CHECK(viewerB->fades.back() == "2:out");
        viewerC->fades.clear();
        env.host.showNames = true;
        icons->OnHoverOut(viewerC);                                                    // names are shown anyway
        CHECK(viewerC->fades.empty());
        env.host.showNames = false;
        icons->OnHoverIn(nullptr);                                                     // no viewer: nothing happens
        icons->OnHoverOut(volume);

        // the contents change: orphans leave the volume page
        provider.setObjects(std::vector<ClientObject *>(1, alpha));
        c->updateContents();
        CHECK_EQ(static_cast<int>(volume->GetChildrenRef().size()), 1);
        CHECK(viewerB->GetParent() == nullptr && viewerC->GetParent() == nullptr && viewerA->GetParent() == volume);
        CHECK_EQ(static_cast<int>(c->getViewers().size()), 1);
        provider.setObjects(three);
        c->updateContents();
        CHECK_EQ(static_cast<int>(volume->GetChildrenRef().size()), 3);
        viewerA = viewerNamed(env, "IV_alpha");
        viewerB = viewerNamed(env, "IV_beta");
        viewerC = viewerNamed(env, "IV_gamma");

        // the messages of the icons view
        {
            DoubleClickCallback iconCallback;
            SwgCuiInventoryContainerFilter filter(&iconCallback);
            c->setFilter(&filter);
            UIMessage doubleClick = message(UIMessage::LeftMouseDoubleClick);
            CHECK(!icons->OnMessage(viewerA, doubleClick) && iconCallback.doubleClicks == 1);   // handled by the filter's callback
            c->setFilter(nullptr);
            CHECK(icons->OnMessage(volume, doubleClick));                              // not an icon of the volume page
            CHECK(icons->OnMessage(&c->getPage(), message(UIMessage::MouseMove)));

            // drag start on the volume page: the provider may take it over
            DragSource *source = makeDragSource(alpha);
            UIMessage start = message(UIMessage::DragStart);
            start.DragObject = source;
            CHECK(icons->OnMessage(volume, start));
            provider.handleStart = true;
            CHECK(!icons->OnMessage(volume, start));
            CHECK(icons->OnMessage(viewerA, start));                                   // another widget
            provider.handleStart = false;

            // drop on an icon: the object of the icon is the destination, with an empty slot name
            env.host.log.clear();
            UIMessage drop = message(UIMessage::DragEnd);
            drop.DragObject = source;
            drop.DragTarget = viewerB;
            CHECK(icons->OnMessage(viewerA, drop));                                    // the target is another widget: passed on
            CHECK(env.host.log.empty());
            CHECK(!icons->OnMessage(viewerB, drop));
            CHECK(env.host.log.size() >= 1 && env.host.log[0] == "drop:" + std::to_string(beta->getNetworkId().getValue()) + ":");
            // drop on the volume page itself: the container, with the slot name of the provider
            env.host.log.clear();
            provider.slot = "inventory";
            drop.DragTarget = volume;
            CHECK(!icons->OnMessage(volume, drop));
            CHECK(env.host.log.size() >= 1 && env.host.log[0] == "drop:" + std::to_string(bag->getNetworkId().getValue()) + ":inventory");
            provider.slot.clear();
            // the provider takes the drop
            env.host.log.clear();
            provider.log.clear();
            provider.handleDropResult = true;
            CHECK(!icons->OnMessage(volume, drop));
            CHECK(env.host.log.empty() && provider.log.size() == 1 && provider.log[0] == "provider:drop");
            provider.handleDropResult = false;

            // drag over: the drag manager decides unless the provider does
            UIMessage over = message(UIMessage::DragOver);
            over.DragObject = source;
            volume->SetDropFlagOk(true);
            env.host.dropOk = false;
            CHECK(!icons->OnMessage(volume, over));
            CHECK(!volume->IsDropFlagOk());
            env.host.dropOk = true;
            CHECK(!icons->OnMessage(volume, over));
            CHECK(volume->IsDropFlagOk());
            volume->SetDropFlagOk(false);
            provider.handleOver = true;                                                // the provider decides: ok = false
            provider.overOk = false;
            CHECK(!icons->OnMessage(volume, over) && !volume->IsDropFlagOk());
            provider.overOk = true;
            CHECK(!icons->OnMessage(volume, over) && volume->IsDropFlagOk());
            provider.handleOver = false;
            // dragging an object over itself is never ok
            DragSource *self = makeDragSource(beta);
            over.DragObject = self;
            viewerB->SetDropFlagOk(false);
            env.host.log.clear();
            CHECK(!icons->OnMessage(viewerB, over) && !viewerB->IsDropFlagOk());
            CHECK(env.host.log.empty());                                               // the drag manager is not asked
            self->Detach(nullptr);
            source->Detach(nullptr);
        }

        // the icon size preference changed
        env.host.iconSize = 2.0f;
        env.host.rotate = false;
        icons->onIconCallback();
        CHECK(volume->getCellSize() == UISize(96, 96));
        CHECK(viewerA->rotateSpeed == 0.0f && viewerA->GetRotation() == 0.0f);
        details->onIconCallback();
        CHECK_EQ(details->getTable()->GetCellHeight(), 32L);

        // ---- the details view
        c->setViewType(Container::VT_detail);
        CHECK(details->isActive() && !icons->isActive());
        CHECK_EQ(static_cast<int>(volume->GetChildrenRef().size()), 0);                // deactivating the icons view clears the volume page and the viewers
        CHECK_EQ(static_cast<int>(c->getViewers().size()), 0);
        Model *model = details->getTableModel();
        UITable *table = details->getTable();
        CHECK_EQ(model->GetRowCount(), 3);
        UIString text;
        CHECK(model->GetValueAtText(0, 1, text) && UN(text) == "alpha");
        CHECK(model->GetValueAtText(2, 1, text) && UN(text) == "gamma");
        env.host.objectTypeName = Unicode::narrowToWide("Tool");
        CHECK(model->GetValueAtText(1, 2, text) && UN(text) == "Tool");                // the game object type of a test object is 0: its own type name
        CHECK(!model->GetValueAtText(0, 0, text) && !model->GetValueAtText(0, 3, text) && !model->GetValueAtText(5, 1, text));
        int volumeValue = 0;
        CHECK(model->GetValueAtInteger(0, 3, volumeValue) && volumeValue >= 1);
        CHECK(!model->GetValueAtInteger(0, 1, volumeValue));
        bool equipped = false;
        CHECK(!model->GetValueAtBool(0, 3, equipped));
        UIWidget *widget = nullptr;
        CHECK(model->GetValueAtWidget(1, 0, widget) && widget != nullptr && widget->GetName() == "IV_beta");
        CHECK(!model->GetValueAtWidget(1, 1, widget));
        CHECK_EQ(static_cast<int>(c->getViewers().size()), 1);                         // the icon widgets are created on demand
        // GetDragWidgetAt: slot 54 of the viewer (which reaches UIWidget::GetCustomDragWidget) returns the viewer itself when it has no
        // custom drag widget (+0xe0 is null), never NULL for an existing row
        CHECK(model->GetDragWidgetAt(1, 0) == widget);
        CHECK(model->GetDragWidgetAt(7, 0) == nullptr);                                // no object in that row: no viewer
        model->setType(4);                                                             // a waypoint list: the planet column of a non waypoint object is left alone
        CHECK(model->GetValueAtText(0, 2, text));
        model->setType(0);

        // selection: table -> container
        table->SelectRow(1);
        details->OnGenericSelectionChanged(table);
        CHECK(c->getSelection().size() == 1 && c->getLastSelection() == beta);
        details->OnGenericSelectionChanged(&c->getPage());                             // another widget: ignored
        // selection: container -> table (read when the view is activated)
        details->deactivate();
        selection.clear();
        selection.push_back(Container::ObjectWatcher(gamma));
        c->setSelection(selection);
        details->activate();
        CHECK(table->GetSelectedRows().size() == 1 && table->GetSelectedRows()[0] == 2);
        CHECK(!details->isUpdatingSelection());

        // sorting: the model's order is written to the provider on deactivate
        provider.sorting.clear();
        details->setSortOnColumnState(1, UITableModel::SD_down);
        int sortColumn = -1;
        UITableModel::SortDirection sortDirection = UITableModel::SD_up;
        CHECK(details->getSortOnColumnState(sortColumn, sortDirection) && sortColumn == 1 && sortDirection == UITableModel::SD_down);
        CHECK_EQ(model->GetLogicalDataRowIndex(0), 2);                                 // gamma, beta, alpha
        details->deactivate();
        CHECK(provider.sorting.size() == 3 && provider.sorting[0] == 2 && provider.sorting[1] == 1 && provider.sorting[2] == 0);
        CHECK_EQ(details->getDefaultSortColumn(), 1);
        details->activate();

        // the row -> object mapping follows the sort (with visual = true)
        table->SelectRow(0);
        details->OnGenericSelectionChanged(table);
        CHECK(c->getLastSelection() == gamma);

        // the messages of the table: the row under the mouse (cell height 32 after the size preference of 2.0) maps through the sort to an object
        {
            DoubleClickCallback iconCallback;
            SwgCuiInventoryContainerFilter filter(&iconCallback);
            c->setFilter(&filter);
            UIMessage click = message(UIMessage::LeftMouseDoubleClick);
            click.MouseCoords = UIPoint(20, 40);                                       // visual row 1: logical row 1 (beta) after the sort gamma, beta, alpha
            CHECK(!details->OnMessage(table, click));
            CHECK_EQ(iconCallback.doubleClicks, 1);
            CHECK(iconCallback.lastName == "IV_beta");
            click.MouseCoords = UIPoint(20, 5);                                         // visual row 0: gamma
            CHECK(!details->OnMessage(table, click));
            CHECK(iconCallback.lastName == "IV_gamma");
            click.MouseCoords = UIPoint(20, 5000);                                      // below the last row: no cell, the message is passed on
            CHECK(details->OnMessage(table, click));
            CHECK_EQ(iconCallback.doubleClicks, 2);
            CHECK(details->OnMessage(&c->getPage(), click));                            // another widget
            c->setFilter(nullptr);

            DragSource *source = makeDragSource(alpha);
            UIMessage drop = message(UIMessage::DragEnd);
            drop.DragObject = source;
            drop.DragTarget = table;
            drop.MouseCoords = UIPoint(20, 40);
            env.host.log.clear();
            provider.slot = "inventory";
            CHECK(!details->OnMessage(table, drop));                                    // the destination is the container (the object under the mouse is no container)
            CHECK(env.host.log.size() >= 1 && env.host.log[0] == "drop:" + std::to_string(bag->getNetworkId().getValue()) + ":inventory");
            drop.DragTarget = &c->getPage();
            env.host.log.clear();
            CHECK(details->OnMessage(table, drop));                                     // dropped on something else: passed on
            CHECK(env.host.log.empty());

            UIMessage over = message(UIMessage::DragOver);
            over.DragObject = source;
            over.MouseCoords = UIPoint(20, 40);
            table->SetDropFlagOk(true);
            env.host.dropOk = false;
            CHECK(!details->OnMessage(table, over) && !table->IsDropFlagOk());
            env.host.dropOk = true;
            CHECK(!details->OnMessage(table, over) && table->IsDropFlagOk());
            DragSource *onSelf = makeDragSource(bag);
            over.DragObject = onSelf;                                                   // dragging the container over its own list: never ok
            CHECK(!details->OnMessage(table, over) && !table->IsDropFlagOk());
            onSelf->Detach(nullptr);
            source->Detach(nullptr);
            provider.slot.clear();
        }

        c->deactivate();
        CHECK(!c->isActive() && !details->isActive() && !icons->isActive());
        CHECK_EQ(provider.closes, 1);
        CHECK(details->getContainerMediator() == nullptr && icons->getContainerMediator() == nullptr);

        c->setContainerProvider(nullptr);
        c->release();
        settle();
    }

    // ------------------------------------------------------------------------------------------------------------------------------- the inventory window
    const char *const kInventoryDoc =
        "<Page Name='top' Size='800,600'><Page Name='inv' Size='400,300'>"
        "<Data Name='CodeData'/>"
        "<Button Name='TogglePaperdollButton'/><Button Name='ToggleExamineButton'/>"
        "<Page Name='EqPage' Size='100,100'><Data Name='CodeData'/></Page>"
        "<Page Name='info' Size='100,100'><Data Name='CodeData'/></Page>"
        "<Page Name='ContainerPage' Size='300,200'>"
        "<Data Name='CodeData' capacityBar='cap.bar' capacityContainedLimitBar='cap.limit' capacityText='capText'/>"
        "<Text Name='label'/><Text Name='capText'/><Button Name='buttonUp'/><Button Name='buttonView'/>"
        "<Page Name='cap' Size='100,10'><Page Name='bar' Location='3,0' Size='10,5'/><Page Name='limit' Location='0,2' Size='10,5'/></Page>"
        "<Page Name='icons' Size='200,100'><Data Name='CodeData'/><VolumePage Name='volume' Size='200,100'/></Page>"
        "<Page Name='details' Size='200,100'><Data Name='CodeData'/><Table Name='table' Size='200,160'/></Page>"
        "</Page></Page></Page>";

    void testInventory()
    {
        std::printf("-- SwgCuiInventory\n");
        Env env;
        SwgCuiInventory::resetRangeForTest();
        env.host.menuRange = 10.0f;

        UIPage *page = loadPage(kInventoryDoc, "inv");
        CHECK(page != nullptr);
        if (!page)
            return;

        // ---- the player's inventory window: paperdoll, no container yet
        SwgCuiInventory *inventory = new SwgCuiInventory(*page);
        inventory->fetch();
        CHECK(inventory->getMediatorDebugName() == "SwgCuiInventory");
        CHECK(SwgCuiInventory::getContainerRange() == 10.0f * 1.2f);                   // checkRange: the item open range times 1.2 (single precision)
        CHECK(env.host.log.size() >= 1 && env.host.log[0] == "range:16");
        CHECK(inventory->getContainerMediator() != nullptr && inventory->getContainerProvider() != nullptr);
        CHECK(inventory->getEquipmentMediator() != nullptr && inventory->getInfoMediator() != nullptr);
        CHECK(inventory->getDontClose());                                              // the paperdoll window can not be closed, only hidden
        CHECK(!inventory->getPaperdollVisible() && !inventory->getExamineVisible());   // 2005: the examine view starts hidden
        CHECK(!inventory->getEquipmentMediator()->isActive() && !inventory->getInfoMediator()->isActive());
        CHECK(inventory->isCloseable() && inventory->isUpdating());
        CHECK(inventory->hasState(CuiMediator::MS_settingsAutoSize) && inventory->hasState(CuiMediator::MS_settingsAutoLoc));
        CHECK(inventory->getContainerMediator()->getContainerProvider() == inventory->getContainerProvider());
        CHECK(!inventory->getTogglePaperdollButton()->HasProperty(UIButton::PropertyName::OnPress));
        CHECK(SwgCuiInventory::getInventoryList().size() == 1 && SwgCuiInventory::getInventoryList().front() == inventory);
        CHECK(inventory->getContainerObject() == nullptr);
        CHECK(!page->GetChild("ContainerPage") || !static_cast<UIWidget *>(page->GetChild("ContainerPage"))->IsVisible());

        // close: a dontClose window is deactivated
        inventory->activate();
        CHECK(inventory->isActive() && inventory->getContainerMediator()->isActive());
        CHECK(inventory->close() && !inventory->isActive());
        CHECK(!inventory->getContainerMediator()->isActive());

        // toggles
        inventory->OnButtonPressed(inventory->getTogglePaperdollButton());
        CHECK(inventory->getEquipmentMediator()->isActive() && inventory->getPaperdollVisible());
        inventory->OnButtonPressed(inventory->getTogglePaperdollButton());
        CHECK(!inventory->getEquipmentMediator()->isActive() && !inventory->getPaperdollVisible());
        inventory->OnButtonPressed(inventory->getToggleExamineButton());
        CHECK(inventory->getInfoMediator()->isActive() && inventory->getExamineVisible());
        CHECK(env.host.infoObjects.size() >= 1 && env.host.infoObjects.back().second);
        inventory->OnButtonPressed(inventory->getToggleExamineButton());
        CHECK(!inventory->getInfoMediator()->isActive() && !inventory->getExamineVisible());
        inventory->OnButtonPressed(nullptr);

        // the selection reaches the info view
        ClientObject *item = makeObject("an item");
        env.host.infoObjects.clear();
        inventory->onSelectionChanged(std::make_pair(0, item));
        CHECK(env.host.infoObjects.size() == 1 && env.host.infoObjects[0].first == item && env.host.infoObjects[0].second);

        // settings
        env.host.bools.clear();
        env.host.ints.clear();
        env.host.log.clear();
        inventory->saveSettings();
        CHECK(env.host.bools.count("SwgCuiInventory/ShowPaperDoll") == 1 && !env.host.bools["SwgCuiInventory/ShowPaperDoll"]);
        CHECK(env.host.bools.count("SwgCuiInventory/ShowExamineWindow") == 1 && !env.host.bools["SwgCuiInventory/ShowExamineWindow"]);
        CHECK(env.host.ints.count("SwgCuiInventory/inventoryContainerSortColumn") == 1 && env.host.ints["SwgCuiInventory/inventoryContainerSortColumn"] == 1);   // the default (name) column
        CHECK(env.host.ints["SwgCuiInventory/inventoryContainerSortSelection"] == 1);   // no sort yet: the model answers (column 0, down) and the container uses the default column
        env.host.bools["SwgCuiInventory/ShowPaperDoll"] = true;
        env.host.bools["SwgCuiInventory/ShowExamineWindow"] = true;
        env.host.ints["SwgCuiInventory/inventoryContainerSortColumn"] = 2;
        env.host.ints["SwgCuiInventory/inventoryContainerSortSelection"] = 1;
        env.host.autoSort = false;
        inventory->loadSettings();
        CHECK(inventory->getInfoMediator()->isActive() && inventory->getExamineVisible());
        CHECK(inventory->getEquipmentMediator()->isActive());
        int column = -1;
        UITableModel::SortDirection direction = UITableModel::SD_up;
        inventory->getContainerMediator()->getCurrentSortOnColumnState(column, direction);
        CHECK_EQ(column, 1);                                                            // no auto sort: the stored sort is not applied
        env.host.autoSort = true;
        inventory->loadSettings();
        inventory->getContainerMediator()->getCurrentSortOnColumnState(column, direction);
        CHECK(column == 2 && direction == UITableModel::SD_down);
        inventory->getEquipmentMediator()->deactivate();
        inventory->getInfoMediator()->deactivate();

        // ---- an opened container (not the player's inventory): no paperdoll, closable, its own settings owner
        ClientObject *bag = makeObject("a bag");
        makeContainer(*bag);
        UIPage *page2 = loadPage(kInventoryDoc, "inv");
        SwgCuiInventory *opened = new SwgCuiInventory(*page2, bag, "slotname", false, true);
        opened->fetch();
        CHECK(opened->getMediatorDebugName() == "SwgCuiInventory_" + std::to_string(bag->getNetworkId().getValue()) + "_slotname");
        CHECK(opened->getEquipmentMediator() == nullptr && !opened->getDontClose());
        CHECK(!opened->hasState(CuiMediator::MS_popupHelpOk));                          // usePaperDoll == false drops the popup help state
        CHECK(!opened->getTogglePaperdollButton()->IsVisible());
        CHECK(opened->getContainerMediator()->getContainerObject() == bag);
        CHECK(opened->getContainerMediator()->getContainerSlotName() == "slotname");
        CHECK(!opened->close());                                                        // a normal window closes through its workspace
        CHECK_EQ(static_cast<int>(SwgCuiInventory::getInventoryList().size()), 2);

        std::vector<SwgCuiInventory *> found;
        SwgCuiInventory::findInventoryPagesByContainer(bag->getNetworkId(), "slotname", found);
        CHECK(found.size() == 1 && found[0] == opened);
        CHECK(SwgCuiInventory::findInventoryPageByContainer(bag->getNetworkId(), "slotname") == opened);
        CHECK(SwgCuiInventory::findInventoryPageByContainer(bag->getNetworkId(), "other") == nullptr);
        CHECK(SwgCuiInventory::findInventoryPageByContainer(NetworkId(77), "slotname") == nullptr);
        found.clear();
        SwgCuiInventory::findInventoryPagesByContainer(bag->getNetworkId(), "other", found);
        CHECK(found.empty());

        // the selected window
        CHECK(SwgCuiInventory::findSelectedInventoryPage() == nullptr);
        opened->activate();
        opened->getPage().SetSelected(true);
        CHECK(SwgCuiInventory::findSelectedInventoryPage() == opened);
        inventory->activate();
        inventory->getPage().SetSelected(true);
        CHECK(SwgCuiInventory::findSelectedInventoryPage() != nullptr);
        CHECK(InventoryHost::wasWarned("d"));                                           // two selected windows
        inventory->deactivate();
        opened->deactivate();

        // the range check: the container leaves the range, the window closes
        UIPage *page3 = loadPage(kInventoryDoc, "inv");
        ClientObject *far = makeObject("far bag");
        makeContainer(*far);
        ClientObject *terminal = makeObject("terminal");
        ClientObject *player = makeObject("player");
        terminal->setPosition_p(Vector(30.0f, 0.0f, 0.0f));
        player->setPosition_p(Vector(0.0f, 0.0f, 0.0f));
        env.host.player = player;
        env.host.parent = terminal;
        SwgCuiInventory *ranged = new SwgCuiInventory(*page3, far, "", false, false);
        ranged->fetch();
        ranged->update(2.0f);
        CHECK(ranged->getTimeSinceLastRangeCheck() == 2.0f && !ranged->isCloseNextFrame());
        ranged->update(1.0f);                                                           // 3.0 < 3.3
        CHECK(ranged->getTimeSinceLastRangeCheck() == 3.0f);
        env.host.rangeCheckDisabled = true;
        ranged->update(1.0f);                                                           // 4.0 > 3.3 but the config flag skips the test; the timer keeps counting
        CHECK(ranged->getTimeSinceLastRangeCheck() == 4.0f && !ranged->isCloseNextFrame());
        env.host.rangeCheckDisabled = false;
        terminal->setPosition_p(Vector(11.0f, 0.0f, 0.0f));                             // 11 <= 10 * 1.2
        ranged->update(0.5f);
        CHECK(ranged->getTimeSinceLastRangeCheck() == 0.0f && !ranged->isCloseNextFrame());   // checked and reset, still in range
        CHECK(ranged->getContainerMediator()->getContainerObject() == far);
        terminal->setPosition_p(Vector(12.5f, 0.0f, 0.0f));
        ranged->update(4.0f);                                                           // 12.5 - radius 0 > 12
        CHECK(ranged->isCloseNextFrame() && ranged->getAlreadyNotifiedUnsetContainer());
        CHECK(ranged->getContainerMediator()->getContainerObject() == nullptr);
        ranged->release();

        // ---- the container is gone
        ClientObject *gone = makeObject("gone bag");
        makeContainer(*gone);
        UIPage *page4 = loadPage(kInventoryDoc, "inv");
        SwgCuiInventory *vanished = new SwgCuiInventory(*page4, gone, "", false, false);
        vanished->fetch();
        vanished->getContainerMediator()->setContainerObject(nullptr, std::string());
        vanished->update(0.1f);
        CHECK(vanished->getAlreadyNotifiedUnsetContainer() && vanished->isCloseNextFrame());
        vanished->release();

        // the single player hack
        env.host.singlePlayer = false;
        SwgCuiInventory::setupPlayerInventory(item);
        CHECK_EQ(env.host.singleCreated, 0);
        env.host.singlePlayer = true;
        SwgCuiInventory::setupPlayerInventory(nullptr);
        CHECK_EQ(env.host.singleCreated, 0);
        SwgCuiInventory::setupPlayerInventory(item);
        CHECK_EQ(env.host.singleCreated, 1);
        CHECK(env.host.singleTemplates.size() == 11);
        CHECK(env.host.singleTemplates[0] == "object/tangible/inventory/shared_character_inventory.iff");
        CHECK(env.host.singleTemplates[1] == "object/weapon/ranged/pistol/shared_pistol_scout_blaster.iff");
        CHECK(env.host.singleTemplates[9] == "object/tangible/wearables/armor/tantel/shared_armor_tantel_skreej_chest_plate.iff");
        CHECK(env.host.singleTemplates[10] == "object zero");

        inventory->release();
        opened->release();
        settle();
        CHECK(SwgCuiInventory::getInventoryList().empty());
    }

    // ------------------------------------------------------------------------------------------------------------------------------- registration
    void testRegistration()
    {
        std::printf("-- factory registration\n");
        CuiMediatorFactory::install();
        InventorySetup::registerMediators();
        CuiMediatorFactory::ConstructorBase *c = CuiMediatorFactory::findConstructor("Inventory");
        CHECK(c != nullptr);
        if (c)
        {
            CHECK(!c->isDuplicateOnly());
            CHECK(c->getTypeId() == typeid(SwgCuiInventory));
        }
        InventorySetup::registerMediators();
        CuiMediatorFactory::remove();
    }
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();   // the foundation services the libraries use
    PerThreadData::threadInstall();
    CurrentUserOptionManager::install();   // CuiIconManager::install registers its eleven options
    // an optional argument selects one scenario (statics, attachments, container, views, inventory, registration)
    const char *only = argc > 1 ? argv[1] : nullptr;
    if (!only || !std::strcmp(only, "statics")) testTableModelStatics();
    if (!only || !std::strcmp(only, "attachments")) testAttachmentList();
    if (!only || !std::strcmp(only, "container")) testContainer();
    if (!only || !std::strcmp(only, "views")) testViews();
    if (!only || !std::strcmp(only, "inventory")) testInventory();
    if (!only || !std::strcmp(only, "registration")) testRegistration();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
