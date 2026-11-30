// crafting_unit_test -- behaviour of the crafting pages (SwgCuiCraftDraft, SwgCuiCraftAssembly with its filters, SwgCuiCraftAssemblyDialogOption,
// SwgCuiContainerProviderDraft, CraftSlotMatch) with hand-derived expectations.  No game data is needed: the pages are small documents; the 3D
// list viewer and the tree view are test stand-ins, the neighbours (CuiCraftManager, SwgCuiInventoryInfo, the DraftSchematicInfo text builders)
// are scripted through CraftingHost.
#include "TestHarness.h"
#include "CraftingTestSupport.h"

#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "ObjectTemplateList.h"
#include "CraftSlotMatch.h"
#include "DraftSchematicManager.h"
#include "PerThreadData.h"
#include "SwgCuiContainerProviderDefault.h"
#include "SwgCuiContainerProviderDraft.h"
#include "SwgCuiCraftAssembly.h"
#include "SwgCuiCraftAssemblyDialogOption.h"
#include "SwgCuiCraftDraft.h"
#include "SwgCuiInventoryContainer.h"
#include "LocalMachineOptionManager.h"
#include "UIList.h"
#include "UIMessage.h"
#include "UIPage.h"

#include <cstdio>
#include <cstring>

using namespace CraftingTest;

namespace
{
    // Warning / Fatal text goes to stdout so that a failure shows where it came from
    void reportSink(int, const char *text) { std::printf("  [report] %s\n", text); }

    struct CraftEnv
    {
        CraftEnv()
        {
            CraftingHost::setHost(&craft);
            CraftingHost::resetUnimplementedReports();
            installCraftLocalization();
        }
        ~CraftEnv()
        {
            CraftingHost::setHost(nullptr);
            if (LocalizationManager::isInstalled())
                LocalizationManager::remove();
        }
        Env env;
        ScriptedCraftHost craft;
    };

    DraftSlot itemSlot(const char *name, bool optional, const char *a, const char *b = nullptr, const char *c = nullptr)
    {
        DraftSlot s = makeSlot(name, optional);
        if (a) s.options.push_back(makeOption("option_x", Crafting::IT_item, a, 2));
        if (b) s.options.push_back(makeOption("option_y", Crafting::IT_item, b, 3));
        if (c) s.options.push_back(makeOption("option_x", Crafting::IT_item, c, 4));
        return s;
    }

    // ------------------------------------------------------------------------------------------------------------------------------- CraftSlotMatch
    void testSlotMatch()
    {
        std::printf("-- CraftSlotMatch::getValidSlotOptions\n");
        CraftEnv e;
        e.craft.slots.push_back(itemSlot("slot_a", false, "Foo", "Bar", "Foo"));
        e.craft.slots.push_back(itemSlot("slot_b", true, "Bar"));
        e.craft.slots.push_back(makeSlot("slot_c", false));   // no options at all

        ClientObject *foo = makeObject("Foo");
        ClientObject *bar = makeObject("Bar");
        ClientObject *other = makeObject("Zzz");

        std::vector<int> v;
        CHECK(CraftSlotMatch::getValidSlotOptions(*foo, 0, v));
        CHECK(v.size() == 2 && v[0] == 0 && v[1] == 2);          // an item option matches by localized name; every matching option is listed, in order
        v.clear();
        CHECK(CraftSlotMatch::getValidSlotOptions(*bar, 0, v));
        CHECK(v.size() == 1 && v[0] == 1);
        v.clear();
        CHECK(CraftSlotMatch::getValidSlotOptions(*bar, 1, v));
        CHECK(v.size() == 1 && v[0] == 0);
        v.clear();
        CHECK(!CraftSlotMatch::getValidSlotOptions(*other, 0, v));   // nothing appended: false
        CHECK(v.empty());
        CHECK(!CraftSlotMatch::getValidSlotOptions(*foo, 2, v));      // a slot without options
        CHECK(!CraftSlotMatch::getValidSlotOptions(*foo, 3, v));      // outside the slot vector
        CHECK(!CraftSlotMatch::getValidSlotOptions(*foo, -1, v));
        v.assign(1, 7);
        CHECK(CraftSlotMatch::getValidSlotOptions(*foo, 0, v));       // appends to what is there
        CHECK(v.size() == 3 && v[0] == 7 && v[1] == 0 && v[2] == 2);

        // a resource type option needs a resource container: a plain object never fits it
        DraftSlot res = makeSlot("slot_a", false);
        res.options.push_back(makeOption("option_x", Crafting::IT_resourceType, "Foo", 1));
        res.options.push_back(makeOption("option_y", Crafting::IT_resourceClass, "Foo", 1));
        e.craft.slots.push_back(res);
        v.clear();
        CHECK(!CraftSlotMatch::getValidSlotOptions(*foo, 3, v));
        CHECK(CraftSlotMatch::cs_craftedCondition == 0x2000);
    }

    // ------------------------------------------------------------------------------------------------------------------------------- the option dialog
    const char *const kDialogDoc =
        "<Page Name='top' Size='800,600'><Page Name='dlg' Size='300,200'>"
        "<Data Name='CodeData' buttonOk='ok' buttonCancel='cancel' list='list' text='text'/>"
        "<Button Name='ok'/><Button Name='cancel'/><List Name='list' Size='100,100'/><Text Name='text'/>"
        "</Page></Page>";

    void testDialogOption()
    {
        std::printf("-- SwgCuiCraftAssemblyDialogOption\n");
        CraftEnv e;
        e.craft.slots.push_back(itemSlot("slot_a", false, "Foo", "Bar", "Foo"));
        e.craft.slots.push_back(itemSlot("slot_b", false, "Foo"));
        e.craft.optionDescriptions["0"] = "first description";
        e.craft.optionDescriptions["2"] = "third description";

        UIPage *page = loadCraftPage(kDialogDoc, "dlg");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiCraftAssemblyDialogOption *dlg = new SwgCuiCraftAssemblyDialogOption(*page);
        dlg->fetch();
        CHECK(dlg->getMediatorDebugName() == "SwgCuiCraftAssemblyDialogOption");
        CHECK(dlg->getButtonOk() != nullptr && dlg->getButtonCancel() != nullptr && dlg->getList() != nullptr && dlg->getText() != nullptr);
        CHECK(dlg->getSlotIndex() == -1);

        ClientObject *foo = makeObject("Foo");
        ClientObject *bar = makeObject("Bar");

        // exactly one valid option: the transfer happens at once (completeTransfer), the dialog does not open
        dlg->activate();
        CHECK(dlg->getSlotIndex() == -1);   // performActivate resets the object and the slot
        dlg->setSlot(*bar, 0);
        CHECK(count(e.craft.log, "transfer:" + std::to_string(bar->getNetworkId().getValue()) + ":0:1") == 1);
        CHECK(!dlg->isActive());

        // an explicit option index wins when several options fit
        e.craft.log.clear();
        dlg->activate();
        dlg->setSlot(*foo, 0, 2);
        CHECK(count(e.craft.log, "transfer:" + std::to_string(foo->getNetworkId().getValue()) + ":0:2") == 1);
        CHECK(!dlg->isActive());

        // two valid options: the dialog lists them, the text follows the selection
        e.craft.log.clear();
        dlg->activate();
        dlg->setSlot(*foo, 0);
        CHECK(e.craft.log.empty());
        CHECK(dlg->isActive() && dlg->getSlotIndex() == 0);
        CHECK(dlg->getObject().getNetworkId() == foo->getNetworkId());
        CHECK(dlg->getList()->GetLastSelectedRow() == -1);
        CHECK(dlg->getText()->GetLocalText().empty());
        dlg->getList()->SelectRow(1);
        dlg->OnGenericSelectionChanged(dlg->getList());
        CHECK(Unicode::wideToNarrow(dlg->getText()->GetLocalText()) == "third description");   // row 1 is option 2; row 0 is option 0
        dlg->getList()->SelectRow(0);
        dlg->OnGenericSelectionChanged(dlg->getList());
        CHECK(Unicode::wideToNarrow(dlg->getText()->GetLocalText()) == "first description");
        dlg->getList()->SelectRow(1);
        dlg->OnButtonPressed(dlg->getButtonOk());
        // the dialog passes the selected ROW (UIList::GetLastSelectedRow) to completeTransfer as the option index, not the option the row stands for
        CHECK(count(e.craft.log, "transfer:" + std::to_string(foo->getNetworkId().getValue()) + ":0:1") == 1);
        CHECK(!dlg->isActive());

        // cancel closes without a transfer
        e.craft.log.clear();
        dlg->activate();
        dlg->setSlot(*foo, 0);
        dlg->OnButtonPressed(dlg->getButtonCancel());
        CHECK(!dlg->isActive() && e.craft.log.empty());

        // a slot index outside the vector: the dialog closes
        dlg->activate();
        dlg->setSlot(*foo, 9);
        CHECK(!dlg->isActive() && dlg->getSlotIndex() == -1);
        CHECK(e.craft.log.empty());

        dlg->release();
        settle();
    }

    // ------------------------------------------------------------------------------------------------------------------------------- the draft page
    const char *const kDraftDoc =
        "<Page Name='top' Size='800,600'><Page Name='draft' Size='500,400'>"
        "<Data Name='CodeData' buttonBack='back' buttonNext='next' tabs='tabs' treeView='tree' checkShowAll='all' info='info'/>"
        "<Button Name='back'/><Button Name='next'/><TabbedPane Name='tabs' Size='400,30'/><TreeView Name='tree' Size='300,300'/><Checkbox Name='all'/>"
        "<Page Name='info' Size='100,100'><Data Name='CodeData'/></Page>"
        "</Page></Page>";

    int tabCount(SwgCuiCraftDraft &draft)
    {
        UIDataSource *ds = draft.getTabs()->GetDataSource();
        return ds ? static_cast<int>(ds->GetChildCount()) : -1;
    }

    void testDraft()
    {
        std::printf("-- SwgCuiCraftDraft\n");
        CraftEnv e;
        e.craft.stage = 1;
        // weapons at 0 and 2, armor at 1, food at 3; the schematics are unknown to the DraftSchematicManager, so the names are empty and the game type is 0
        e.craft.schematics.push_back(CraftDraftEntry(0x1001, 0x2001, 1));
        e.craft.schematics.push_back(CraftDraftEntry(0x1002, 0x2002, 2));
        e.craft.schematics.push_back(CraftDraftEntry(0x1003, 0x2003, 1));
        e.craft.schematics.push_back(CraftDraftEntry(0x1004, 0x2004, 4));
        e.craft.typeNames[0] = wide("Type zero");

        UIPage *page = loadCraftPage(kDraftDoc, "draft");
        CHECK(page != nullptr);
        if (!page)
            return;
        UITabbedPane *tabs = dynamic_cast<UITabbedPane *>(page->GetChild("tabs"));
        CHECK(tabs != nullptr);
        if (!tabs)
            return;
        tabs->SetDataSource(new UIDataSource);
        // the page of the game gives the tree view its data source container (UITreeView)
        TestTree *testTree = dynamic_cast<TestTree *>(page->GetChild("tree"));
        CHECK(testTree != nullptr);
        if (!testTree)
            return;
        testTree->container = new UIDataSourceContainer;
        testTree->container->Attach(nullptr);

        SwgCuiCraftDraft *draft = new SwgCuiCraftDraft(*page);
        draft->fetch();
        CHECK(draft->getMediatorDebugName() == "SwgCuiCraftDraft");
        CHECK(draft->isCloseable());
        CHECK(draft->getButtonBack() && draft->getButtonNext() && draft->getTabs() && draft->getTreeView() && draft->getCheckShowAll());
        CHECK(e.craft.infoCreates == 1 && count(e.craft.log, "createInfo:1") == 1);   // new SwgCuiInventoryInfo(page, true)
        CHECK(draft->getInfo() != nullptr);

        // activation outside a crafting session closes the page instead
        e.craft.stage = 0;
        draft->activate();
        CHECK(tabCount(*draft) == 0);
        CHECK(draft->getSchematics().empty());
        e.craft.stage = 1;
        settle();
        draft->deactivate();

        // reset: categories sorted by their localized name
        draft->activate();
        CHECK(draft->isActive());
        const SwgCuiCraftDraft::SchematicCategoryMap &m = draft->getSchematics();
        CHECK(m.size() == 3);
        CHECK(tabCount(*draft) == 3);
        std::vector<std::string> names;
        std::vector<int> cats;
        for (SwgCuiCraftDraft::SchematicCategoryMap::const_iterator it = m.begin(); it != m.end(); ++it)
        {
            names.push_back(Unicode::wideToNarrow(it->first.displayName));
            cats.push_back(it->first.category);
        }
        CHECK(names.size() == 3 && names[0] == "Armor" && names[1] == "Food" && names[2] == "Weapon");
        CHECK(cats.size() == 3 && cats[0] == 2 && cats[1] == 4 && cats[2] == 1);
        // the weapon category holds two schematics under game type 0, in session order, with their session indexes
        {
            SwgCuiCraftDraft::SchematicCategoryMap::const_iterator it = m.begin();
            ++it; ++it;
            CHECK(it->second.size() == 1);
            const SwgCuiCraftDraft::SchematicDataVector &sdv = it->second.begin()->second;
            CHECK(sdv.size() == 2 && sdv[0].index == 0 && sdv[1].index == 2);
            CHECK(sdv[0].crc.first == 0x1001 && sdv[1].crc.second == 0x2003);
            CHECK(Unicode::wideToNarrow(it->second.begin()->first.displayName) == "Type zero");
        }

        // the first tab (Armor) is active at first: the tree has one game type row and one schematic row; row 1 is selected
        CHECK(draft->getSelectedCategory() == 2);
        TestTree *tree = dynamic_cast<TestTree *>(draft->getTreeView());
        CHECK(tree != nullptr);
        if (!tree)
            return;
        CHECK(tree->expanded);
        CHECK(tree->selected == 1);
        CHECK(tree->scrolls >= 1 && tree->scrolledTo == 1);
        std::vector<const UIDataSourceContainer *> rows;
        TestTree::flatten(tree->container, rows);
        CHECK(rows.size() == 2);

        // "next" asks for the slots of the schematic in the selected row: the session index 1
        draft->OnButtonPressed(draft->getButtonNext());
        CHECK(count(e.craft.log, "requestSlots:1") == 1);

        // choose the weapon tab: two schematics under the game type; the selected row is the first one
        tabs->SetActiveTab(2);
        draft->OnTabbedPaneChanged(tabs);
        CHECK(draft->getSelectedCategory() == 1 && draft->getLastCategorySelected() == 1);
        rows.clear();
        TestTree::flatten(tree->container, rows);
        CHECK(rows.size() == 3);
        CHECK(tree->selected == 1);
        draft->OnButtonPressed(draft->getButtonNext());
        CHECK(count(e.craft.log, "requestSlots:0") == 1);

        // select the second schematic row, then update the info and ask for the slots: session index 2; the choice is remembered for the category (server crc)
        tree->selectRow(2);
        draft->OnGenericSelectionChanged(draft->getTreeView());
        draft->OnButtonPressed(draft->getButtonNext());
        CHECK(count(e.craft.log, "requestSlots:2") == 1);
        CHECK(draft->getLastSchematicSelectedCrcs().count(1) == 1 && draft->getLastSchematicSelectedCrcs().find(1)->second == 0x1003);

        // switching away and back to the weapon tab selects the remembered schematic again (row 2)
        tabs->SetActiveTab(0);
        draft->OnTabbedPaneChanged(tabs);
        tabs->SetActiveTab(2);
        draft->OnTabbedPaneChanged(tabs);
        CHECK(tree->selected == 2);

        // a double click on the game type row (not selectable) does nothing; on a schematic row it is "next"
        const size_t before = e.craft.log.size();
        UIMessage dbl;
        dbl.Type = UIMessage::LeftMouseDoubleClick;
        dbl.MouseCoords = UIPoint(0, 0);
        CHECK(draft->OnMessage(draft->getTreeView(), dbl));
        CHECK(e.craft.log.size() == before);
        dbl.MouseCoords = UIPoint(0, 2);
        CHECK(!draft->OnMessage(draft->getTreeView(), dbl));
        CHECK(count(e.craft.log, "requestSlots:2") == 2);
        CHECK(draft->OnMessage(draft->getButtonNext(), dbl));

        // the check box rebuilds the lists
        draft->OnCheckboxSet(draft->getCheckShowAll());
        CHECK(draft->getSchematics().size() == 3);
        CHECK(draft->getLastCategorySelected() == 1);   // the last category is kept: the weapon tab is active again

        // an empty session list: no tabs, no rows
        e.craft.schematics.clear();
        draft->resetForTest();
        CHECK(tabCount(*draft) == 0 && draft->getSchematics().empty());

        // back: stopCrafting(true, false) and the page closes
        e.craft.log.clear();
        draft->OnButtonPressed(draft->getButtonBack());
        CHECK(count(e.craft.log, "stop:10") == 1);
        CHECK(!draft->isActive());

        // the session ended message closes an active page next frame
        draft->activate();
        e.craft.log.clear();
        MessageDispatch::Transceiver<const bool &, CraftMessages::SessionEnded>().emitMessage(true);
        settle();
        CHECK(!draft->isActive());

        draft->release();
        settle();
    }

    // ------------------------------------------------------------------------------------------------------------------------------- the container provider
    void testProviderDraft()
    {
        std::printf("-- SwgCuiContainerProviderDraft\n");
        CraftEnv e;
        SwgCuiContainerProviderDraft *p = new SwgCuiContainerProviderDraft;
        CHECK(p->isContentDirty());
        SwgCuiContainerProvider::ObjectWatcherVector owv;
        owv.push_back(SwgCuiContainerProvider::ObjectWatcher(makeObject("stale")));
        p->getObjectVector(owv);                // no player, no schematics: the list is empty and replaces what the caller had
        CHECK(owv.empty());
        CHECK(!p->isContentDirty());
        CHECK(p->getObjects().empty());
        delete p;
    }

    // ------------------------------------------------------------------------------------------------------------------------------- the assembly page
    const char *const kContainerPage =
        "<Data Name='CodeData' capacityBar='cap.bar' capacityContainedLimitBar='cap.limit' capacityText='capText'/>"
        "<Text Name='label'/><Text Name='capText'/><Button Name='buttonUp'/><Button Name='buttonView'/>"
        "<Page Name='cap' Size='100,10'><Page Name='bar' Location='3,0' Size='10,5'/><Page Name='limit' Location='0,2' Size='10,5'/></Page>"
        "<Page Name='icons' Size='200,100'><Data Name='CodeData'/><VolumePage Name='volume' Size='200,100'/></Page>"
        "<Page Name='details' Size='200,100'><Data Name='CodeData'/><Table Name='table' Size='200,160'/></Page>";

    std::string slotPage(int i)
    {
        const std::string n = std::to_string(i);
        return "<Page Name='s" + n + "' Size='50,50'><Data Name='CodeData' text='t' viewer='v' textLoading='tl' qualityBar='q'/>"
               "<Text Name='t'/><CuiWidget3dObjectListViewer Name='v' Size='40,40'/><Text Name='tl'/><Page Name='q' Size='40,100'><Page Name='b' Size='10,100'/></Page></Page>";
    }

    std::string assemblyDoc(int slots)
    {
        std::string d =
            "<Page Name='top' Size='900,700'><Page Name='asm' Size='800,600'>"
            "<Data Name='CodeData' buttonBack='back' buttonNext='next' textDesc='desc' tabs='tabs' checkFilter='filter' textSchematic='schem' textComplexity='cplx' "
            "pageUnloadHopper='unloadH' pageUnloadInventory='unloadI' hopperInfo='hopperInfo' containerInventory='contInv' containerHopper='contHop' "
            "dialogOption='dialog' viewer='viewer' volumeSlots='slots' overrideShader='shaderOverride'/>"
            "<Button Name='back'/><Button Name='next'/><Text Name='desc'/><Text Name='schem'/><Text Name='cplx'/><TabbedPane Name='tabs' Size='100,20'/><Checkbox Name='filter'/>"
            "<Page Name='unloadH' Size='20,20'/><Page Name='unloadI' Size='20,20'/><Page Name='hopperInfo' Size='100,100'><Data Name='CodeData'/></Page>"
            "<Page Name='contInv' Size='300,200'>";
        d += kContainerPage;
        d += "</Page><Page Name='contHop' Size='300,200'>";
        d += kContainerPage;
        d += "</Page><Page Name='dialog' Size='300,200'><Data Name='CodeData' buttonOk='ok' buttonCancel='cancel' list='list' text='text'/>"
             "<Button Name='ok'/><Button Name='cancel'/><List Name='list' Size='100,100'/><Text Name='text'/></Page>"
             "<CuiWidget3dObjectListViewer Name='viewer' Size='100,100'/><VolumePage Name='slots' Size='400,100'>";
        for (int i = 0; i < slots; ++i)
            d += slotPage(i);
        d += "</VolumePage></Page></Page>";
        return d;
    }

    void testAssembly()
    {
        std::printf("-- SwgCuiCraftAssembly\n");
        CraftEnv e;
        e.craft.dummy = makeObject("dummy");
        e.craft.stage = 2;
        e.craft.slots.push_back(itemSlot("slot_a", false, "Foo", "Bar"));
        e.craft.slots.push_back(itemSlot("slot_b", true, "Bar"));
        e.craft.slots.push_back(itemSlot("slot_c", false, "Foo"));

        UIPage *page = loadCraftPage(assemblyDoc(4), "asm");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiCraftAssembly *a = new SwgCuiCraftAssembly(*page);
        a->fetch();
        CHECK(a->getMediatorDebugName() == "SwgCuiCraftAssembly");
        CHECK(a->isCloseable());
        CHECK(a->getMaxNumSlots() == 4);
        CHECK(a->getContainerHopper() != nullptr && a->getContainerInventory() != nullptr && a->getDialogOption() != nullptr && a->getHopperInfo() != nullptr);
        CHECK(a->getContainerInventory()->getContainerProvider() == a->getContainerProviderInventory());
        CHECK(a->getContainerHopper()->getContainerProvider() == a->getContainerProviderHopper());
        CHECK(a->getContainerProviderInventory() != a->getContainerProviderHopper());
        CHECK(a->getContainerFilter() != nullptr && a->getProviderFilter() != nullptr);
        CHECK(a->getContainerProviderInventory()->getFilter() == a->getProviderFilter());
        CHECK(a->getContainerProviderHopper()->getFilter() == a->getProviderFilter());
        CHECK(a->getCheckFilter()->IsChecked());                      // SetChecked(true, true) in the constructor
        CHECK(a->getOverrideShaderName() == "shaderOverride");
        CHECK(a->getDummyObject() == e.craft.dummy);
        CHECK(count(e.craft.log, "createObject:object/resource_container/shared_simple.iff") == 1);
        CHECK(count(e.craft.log, "createInfo:0") == 1);               // new SwgCuiInventoryInfo(page, 0)
        CHECK(count(e.craft.log, "infoConnect") == 2);                // both containers' selections reach the info view
        CHECK(a->getSelectedSlot() == -1 && a->getHoverSlot() == -1);
        CHECK(a->getSlotViewer(0) != nullptr && a->getSlotViewer(3) != nullptr && a->getSlotViewer(4) == nullptr);
        CHECK(a->getSlotText(2) != nullptr && a->getSlotTextLoading(2) != nullptr && a->getSlotQualityBar(2) != nullptr);
        CraftViewer *viewer = dynamic_cast<CraftViewer *>(a->getViewer());
        CHECK(viewer != nullptr);
        if (viewer)
        {
            CHECK(viewer->called("zoomInWhileTurn:0"));
            CHECK(viewer->called("shader:shaderOverride:1"));
        }

        // the inventory filter: with the box checked only objects that fit a slot are shown
        ClientObject *foo = makeObject("Foo");
        ClientObject *bar = makeObject("Bar");
        ClientObject *other = makeObject("Zzz");
        const SwgCuiContainerProviderFilter *pf = a->getProviderFilter();
        CHECK(pf->showObject(*foo) && pf->showObject(*bar) && !pf->showObject(*other));
        a->getCheckFilter()->SetChecked(false, false);
        CHECK(pf->showObject(*other));                                 // the box unchecked: everything is shown
        a->getCheckFilter()->SetChecked(true, false);
        CHECK(!pf->showObject(*other));

        // the tooltip addition: the slots that take the object
        Unicode::String tip;
        SwgCuiCraftAssembly::createObjectTooltipString(*foo, tip);
        CHECK(Unicode::wideToNarrow(tip) == "This item can be used in:\n    Slot A\n    Slot C");
        SwgCuiCraftAssembly::createObjectTooltipString(*bar, tip);
        CHECK(Unicode::wideToNarrow(tip) == "This item can be used in:\n    Slot A\n    Slot B");
        SwgCuiCraftAssembly::createObjectTooltipString(*other, tip);
        CHECK(Unicode::wideToNarrow(tip) == "This item cannot be used.");

        // objectCanGoInSlot: no manufacture schematic, no fit
        int contents = 5, maxContents = 5, option = 5;
        CHECK(!a->objectCanGoInSlotForTest(*foo, 0, contents, maxContents, option));
        CHECK(contents == 0 && maxContents == 0 && option == -1);

        // with an unfilled schematic: the object fits a slot that lists it; the option is 0 when none is chosen, the max is that option's amount
        std::vector<SlotFill> fills;
        SlotFill f0 = { "slot_a", Crafting::IT_item, std::vector<std::pair<uint64_t, int> >(), 1.0f, -1, 0 };
        SlotFill f1 = { "slot_b", Crafting::IT_item, std::vector<std::pair<uint64_t, int> >(), 1.0f, -1, 1 };
        SlotFill f2 = { "slot_c", Crafting::IT_item, std::vector<std::pair<uint64_t, int> >(), 1.0f, -1, 2 };
        fills.push_back(f0);
        fills.push_back(f1);
        fills.push_back(f2);
        e.craft.manf = makeSchematic(fills);
        CHECK(e.craft.manf != nullptr);
        if (e.craft.manf)
        {
            CHECK(a->objectCanGoInSlotForTest(*foo, 0, contents, maxContents, option));
            CHECK(contents == 0 && maxContents == 2 && option == 0);
            CHECK(!a->objectCanGoInSlotForTest(*foo, 1, contents, maxContents, option));
            CHECK(a->objectCanGoInSlotForTest(*bar, 1, contents, maxContents, option));
            CHECK(a->objectCanGoInSlotForTest(*foo, 2, contents, maxContents, option));
            CHECK(maxContents == 2);
            CHECK(!a->objectCanGoInSlotForTest(*other, 0, contents, maxContents, option));
        }

        // updateQualityBar: a resource in the slot shows the bar with the height parentHeight * match, the integer taken by __ftol from the
        // x87 product "fild height; fmul dword quality", which is not rounded to float first; thresholds 0.33f / 0.66f
        {
            std::vector<SlotFill> rfills;
            SlotFill r0 = { "slot_a", Crafting::IT_resourceType, std::vector<std::pair<uint64_t, int> >(1, std::make_pair(static_cast<uint64_t>(4242), 3)), 1.0f, 0, 0 };
            rfills.push_back(r0);
            ManufactureSchematicObject *const keepManf = e.craft.manf;
            e.craft.manf = makeSchematic(rfills, 9001);
            e.craft.currentCrc = std::make_pair(0x0C0FFEE1u, 0x0000BEEFu);
            CHECK(DraftSchematicManager::cacheDraftSchematic(e.craft.currentCrc) != nullptr);
            e.craft.match = 0.29f;   // 100 * 0.29f = 28.9999991655...: 28 from the unrounded product, 29 if it were rounded to float
            UIPage *const q0 = a->getSlotQualityBar(0);
            UIPage *const q3 = a->getSlotQualityBar(3);
            UIWidget *const bar0 = q0 && !q0->GetChildrenRef().empty() ? dynamic_cast<UIWidget *>(q0->GetChildrenRef().front()) : nullptr;
            UIWidget *const bar3 = q3 && !q3->GetChildrenRef().empty() ? dynamic_cast<UIWidget *>(q3->GetChildrenRef().front()) : nullptr;
            CHECK(bar0 != nullptr && bar3 != nullptr);
            if (bar0 && bar3 && e.craft.manf)
            {
                e.craft.log.clear();
                bar0->SetVisible(false);
                a->updateQualityBarForTest(0);
                CHECK(count(e.craft.log, "match:4242") == 1);
                CHECK(bar0->IsVisible());
                CHECK(bar0->GetHeight() == 28);
                CHECK(bar0->GetLocation().y == 100 - 28);
                CHECK(bar0->GetColor() == UIColor::red);                 // below 0.33f
                e.craft.match = 0.5f;
                a->updateQualityBarForTest(0);
                CHECK(bar0->GetHeight() == 50 && bar0->GetColor() == UIColor::yellow);
                e.craft.match = 0.66f;                                    // 0.66f is not below the float constant 0.66f
                a->updateQualityBarForTest(0);
                CHECK(bar0->GetHeight() == 66 && bar0->GetColor() == UIColor::green);

                // the bar of a slot page past the schematic's three slots is hidden (the original hides it before it reads the slot)
                bar3->SetVisible(true);
                a->updateQualityBarForTest(3);
                CHECK(!bar3->IsVisible());
            }
            e.craft.manf = keepManf;
            e.craft.currentCrc = std::make_pair(0u, 0u);
            e.craft.match = 0.5f;
        }

        // activation outside a session closes the page
        e.craft.stage = 0;
        a->activate();
        settle();
        CHECK(!a->isActive());
        e.craft.stage = 2;

        // the buttons: next assembles unconfirmed, back stops the session and restarts it with the tool
        e.craft.log.clear();
        a->OnButtonPressed(a->getButtonNext());
        CHECK(count(e.craft.log, "assemble:0") == 1);
        ClientObject *tool = makeObject("tool");
        e.craft.tool = tool;
        a->OnButtonPressed(a->getButtonBack());
        CHECK(count(e.craft.log, "stop:10") == 1);
        CHECK(count(e.craft.log, "start:" + std::to_string(tool->getNetworkId().getValue())) == 1);
        a->OnButtonPressed(nullptr);

        // close stops the session and refuses to be closed by the caller
        e.craft.log.clear();
        CHECK(!a->close());
        CHECK(count(e.craft.log, "stop:10") == 1);

        a->release();
        settle();
    }

    // ------------------------------------------------------------------------------------------------------------------------------- registration
    void testRegistration()
    {
        std::printf("-- factory registration\n");
        CuiMediatorFactory::install();
        CraftingSetup::registerMediators();
        CuiMediatorFactory::ConstructorBase *c = CuiMediatorFactory::findConstructor("WS_CraftAssembly");
        CHECK(c != nullptr);
        if (c)
        {
            CHECK(c->isDuplicateOnly());
            CHECK(c->getTypeId() == typeid(SwgCuiCraftAssembly));
        }
        c = CuiMediatorFactory::findConstructor("WS_CraftDraft");
        CHECK(c != nullptr);
        if (c)
        {
            CHECK(c->isDuplicateOnly());
            CHECK(c->getTypeId() == typeid(SwgCuiCraftDraft));
        }
        CraftingSetup::registerMediators();   // idempotent
        CuiMediatorFactory::remove();
    }
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&reportSink);
    PerThreadData::install();
    ObjectTemplateList::install(false);
    PerThreadData::threadInstall();
    CurrentUserOptionManager::install();
    const char *only = argc > 1 ? argv[1] : nullptr;
    if (!only || !std::strcmp(only, "match")) testSlotMatch();
    if (!only || !std::strcmp(only, "dialog")) testDialogOption();
    if (!only || !std::strcmp(only, "draft")) testDraft();
    if (!only || !std::strcmp(only, "provider")) testProviderDraft();
    if (!only || !std::strcmp(only, "assembly")) testAssembly();
    if (!only || !std::strcmp(only, "registration")) testRegistration();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
