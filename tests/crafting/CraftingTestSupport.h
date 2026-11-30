// CraftingTestSupport.h -- TEST-ONLY helpers of the crafting tests: a page loader that knows the widgets the crafting pages use (the 3D list viewer and the tree view are
// stand-ins), a scripted CraftingHost, the string tables, and a real ManufactureSchematicObject with a synchronized ui.
#ifndef SWG_TESTS_CRAFTING_SUPPORT_H
#define SWG_TESTS_CRAFTING_SUPPORT_H

#include "../inventory/InventoryTestSupport.h"

#include "ClientManufactureSchematicObjectTemplate.h"
#include "ClientManufactureSchematicSynchronizedUi.h"
#include "CraftMessages.h"
#include "CraftingHost.h"
#include "CraftingSetup.h"
#include "ManufactureSchematicObject.h"
#include "UICheckbox.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIList.h"
#include "UITabbedPane.h"

namespace CraftingTest
{
    using namespace InventoryTest;

    // ------------------------------------------------------------------------------------------------------------------------------------ widgets
    // the 3D list viewer: a recording viewer with the inventory face and the crafting face
    class CraftViewer : public InvViewer, public CraftObjectViewer
    {
    public:
        CraftViewer() : activatedCalls(0) {}
        virtual UIBaseObject *Clone() const { return new CraftViewer; }
        virtual void setObject(Object *o) { object = o; calls.push_back(std::string("setObject:") + (o ? "obj" : "null")); }
        virtual void removeObject(Object &o) { if (object == &o) object = nullptr; calls.push_back("removeObject"); }
        virtual void recomputeZoom() { calls.push_back("recomputeZoom"); }
        virtual void setUseOverrideShader(const std::string &name, bool use) { calls.push_back("shader:" + name + (use ? ":1" : ":0")); }
        virtual void setCameraZoomInWhileTurn(bool b) { calls.push_back(std::string("zoomInWhileTurn:") + (b ? "1" : "0")); }
        int activatedCalls;

        bool called(const std::string &c) const
        {
            for (size_t i = 0; i < calls.size(); ++i)
                if (calls[i] == c)
                    return true;
            return false;
        }

    protected:
        virtual ~CraftViewer() {}
    };

    // the tree view: rows are the descendants of the data source container in depth first order (everything is expanded)
    class TestTree : public UIPage, public CraftTreeView
    {
    public:
        TestTree() : container(nullptr), selected(-1), expanded(false), scrolls(0), sets(0) {}
        virtual bool IsA(const UITypeID t) const { return t == TUITreeView || UIPage::IsA(t); }
        virtual const char *GetTypeName() const { return "TreeView"; }
        virtual UIBaseObject *Clone() const { return new TestTree; }

        virtual UIDataSourceContainer *getDataSourceContainer() { return container; }
        virtual void setDataSourceContainer(UIDataSourceContainer *c, bool) { container = c; ++sets; selected = -1; }
        virtual void setAllRowsExpanded(bool e) { expanded = e; }
        virtual bool findDataNodeByDataSource(const UIDataSourceContainer &dsc, int &row)
        {
            std::vector<const UIDataSourceContainer *> rows;
            flatten(container, rows);
            for (size_t i = 0; i < rows.size(); ++i)
                if (rows[i] == &dsc)
                {
                    row = static_cast<int>(i);
                    return true;
                }
            return false;
        }
        virtual void selectRow(int row) { selected = row; }
        virtual int getLastSelectedRow() { return selected; }
        virtual void scrollToRow(int row) { ++scrolls; scrolledTo = row; }
        virtual const UIDataSourceContainer *getDataSourceContainerAtRow(int row)
        {
            std::vector<const UIDataSourceContainer *> rows;
            flatten(container, rows);
            return row >= 0 && row < static_cast<int>(rows.size()) ? rows[static_cast<size_t>(row)] : nullptr;
        }
        virtual bool getRowFromPoint(const UIPoint &point, int &row, bool &selectable)
        {
            row = static_cast<int>(point.y);
            const UIDataSourceContainer *dsc = getDataSourceContainerAtRow(row);
            if (!dsc)
                return false;
            bool sel = true;
            dsc->GetPropertyBoolean(UILowerString("Selectable"), sel);
            selectable = sel;
            return true;
        }

        static void flatten(const UIDataSourceContainer *c, std::vector<const UIDataSourceContainer *> &rows)
        {
            if (!c)
                return;
            const UIDataSourceContainer::DataSourceBaseList &list = c->GetDataSourceBaseList();
            for (UIDataSourceContainer::DataSourceBaseList::const_iterator it = list.begin(); it != list.end(); ++it)
            {
                const UIDataSourceContainer *child = dynamic_cast<const UIDataSourceContainer *>(*it);
                if (child)
                {
                    rows.push_back(child);
                    flatten(child, rows);
                }
            }
        }

        UIDataSourceContainer *container;
        int selected;
        bool expanded;
        int scrolls, scrolledTo = -1, sets;

    protected:
        virtual ~TestTree() {}
    };

    class CraftLoader : public TestLoader
    {
    public:
        CraftLoader()
        {
            AddToken("CuiWidget3dObjectListViewer", &m_craftViewer);
            AddToken("TabbedPane", &m_tabs);
            AddToken("Checkbox", &m_checkbox);
            AddToken("List", &m_list);
            AddToken("TreeView", &m_tree);
        }

    private:
        UIStandardLoader<CraftViewer> m_craftViewer;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIList> m_list;
        UIStandardLoader<TestTree> m_tree;
    };

    inline UIPage *loadCraftPage(const std::string &doc, const char *pageName)
    {
        CraftLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // ------------------------------------------------------------------------------------------------------------------------------------ string tables
    inline void installCraftLocalization()
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        struct Table { const char *file; std::vector<std::pair<const char *, const char *>> entries; };
        const Table tables[] =
        {
            { "ui", { { "tooltip_viewer_3d_controls", "3D controls" }, { "container_none", "Nothing" } } },
            { "ui_craft", { { "draft_input_item_unusable", "This item cannot be used." }, { "draft_input_item_usable", "This item can be used in:" },
                            { "err_ingredient_not_for_slot", "That ingredient does not fit the slot." }, { "err_no_option_selected", "Select an option." },
                            { "err_no_draft_schematic_selected", "Select a draft schematic." }, { "tab_hop", "Hopper" }, { "tab_inv", "Inventory" } } },
            { "craft_types", { { "weapon", "Weapon" }, { "armor", "Armor" }, { "food", "Food" }, { "unknown", "Unknown" }, { "generic_item", "Generic" } } },
            { "craft_weapon_ingredients", { { "slot_a", "Slot A" }, { "slot_b", "Slot B" }, { "slot_c", "Slot C" }, { "option_x", "Option X" }, { "option_y", "Option Y" } } },
        };
        for (size_t t = 0; t < sizeof(tables) / sizeof(tables[0]); ++t)
        {
            std::vector<StfEntry> entries;
            unsigned int id = 1;
            for (size_t i = 0; i < tables[t].entries.size(); ++i)
            {
                StfEntry e;
                e.id = id++;
                e.name = tables[t].entries[i].first;
                e.text = tables[t].entries[i].second;
                entries.push_back(e);
            }
            f->add(std::string("string/en/") + tables[t].file + ".stf", makeStf(entries));
        }
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------ the manufacture schematic
    inline Unicode::String wide(const char *s) { return Unicode::narrowToWide(s); }

    struct Writer
    {
        std::vector<uint8_t> b;
        void u8(uint32_t v) { b.push_back(static_cast<uint8_t>(v)); }
        void u16(uint32_t v) { u8(v & 0xff); u8((v >> 8) & 0xff); }
        void u32(uint32_t v) { u16(v & 0xffff); u16(v >> 16); }
        void i32(int32_t v) { u32(static_cast<uint32_t>(v)); }
        void u64(uint64_t v) { u32(static_cast<uint32_t>(v)); u32(static_cast<uint32_t>(v >> 32)); }
        void f32(float f) { uint32_t v; std::memcpy(&v, &f, 4); u32(v); }
        void ascii(const std::string &s) { u16(static_cast<uint32_t>(s.size())); for (size_t i = 0; i < s.size(); ++i) u8(static_cast<uint8_t>(s[i])); }
        void stringId(const std::string &file, const std::string &name) { ascii(file); u32(0); ascii(name); }
        void vecHeader(size_t count) { u32(static_cast<uint32_t>(count)); u32(0); }
        Archive::ByteStream stream() const { return Archive::ByteStream(b.empty() ? 0 : &b[0], b.size()); }
    };

    // the filled state of one slot of the schematic
    struct SlotFill
    {
        const char *name;                         // the slot name in the table craft_weapon_ingredients
        int type;                                 // Crafting::IngredientType
        std::vector<std::pair<uint64_t, int> > ingredients;   // (id, count)
        float complexity;
        int option;                               // draft slot option (-1: none)
        int index;                                // draft slot index
    };

    // MSCO 7 (the synchronized ui) as ManufactureSchematicImplementation::sendTo writes it, with the given slots and no experiments / customization
    inline Writer makeMsco7(const std::vector<SlotFill> &slots)
    {
        Writer w;
        w.u16(21);
        w.vecHeader(slots.size());
        for (size_t i = 0; i < slots.size(); ++i) w.stringId("craft_weapon_ingredients", slots[i].name);
        w.vecHeader(slots.size());
        for (size_t i = 0; i < slots.size(); ++i) w.i32(slots[i].type);
        w.vecHeader(slots.size());
        for (size_t i = 0; i < slots.size(); ++i)
        {
            w.u32(static_cast<uint32_t>(slots[i].ingredients.size()));
            for (size_t k = 0; k < slots[i].ingredients.size(); ++k) w.u64(slots[i].ingredients[k].first);
        }
        w.vecHeader(slots.size());
        for (size_t i = 0; i < slots.size(); ++i)
        {
            w.u32(static_cast<uint32_t>(slots[i].ingredients.size()));
            for (size_t k = 0; k < slots[i].ingredients.size(); ++k) w.i32(slots[i].ingredients[k].second);
        }
        w.vecHeader(slots.size());
        for (size_t i = 0; i < slots.size(); ++i) w.f32(slots[i].complexity);
        w.vecHeader(slots.size());
        for (size_t i = 0; i < slots.size(); ++i) w.i32(slots[i].option);
        w.vecHeader(slots.size());
        for (size_t i = 0; i < slots.size(); ++i) w.i32(slots[i].index);
        w.u8(0);                                      // slot ingredients changed
        w.vecHeader(0); w.vecHeader(0); w.vecHeader(0); w.vecHeader(0); w.vecHeader(0);   // attributes (names, values, min, max, resource max)
        w.vecHeader(0); w.vecHeader(0); w.vecHeader(0); w.vecHeader(0);                    // customization (names, index, min, max)
        w.u8(0);                                      // customization changed
        w.f32(1.0f);                                  // experiment mod
        w.vecHeader(0);                               // appearances
        w.u8(0);                                      // ready
        return w;
    }

    inline Writer makeMsco6(bool crafting)
    {
        Writer w;
        w.u16(6);
        w.u32(0x76);
        w.ascii("");
        w.ascii("");
        w.u32(0);
        w.u8(crafting ? 1 : 0);
        w.u8(0);
        return w;
    }

    inline ClientManufactureSchematicObjectTemplate *manufactureTemplate()
    {
        static ClientManufactureSchematicObjectTemplate *t = new ClientManufactureSchematicObjectTemplate("object/manufacture_schematic/shared_unit.iff");
        return t;
    }

    // a manufacture schematic in a crafting session (it has its synchronized ui) holding `slots`
    inline ManufactureSchematicObject *makeSchematic(const std::vector<SlotFill> &slots, int64_t id = 9000)
    {
        ClientObjectExternals::hooks().enqueueCommand = [](uint32_t, const NetworkId &, const Unicode::String &) {};
        ManufactureSchematicObject *o = new ManufactureSchematicObject(manufactureTemplate());
        o->setNetworkId(NetworkId(id));
        o->beginBaselines();
        Archive::ByteStream p6 = makeMsco6(true).stream();
        Archive::ReadIterator r6 = p6.begin();
        o->applyBaselines(ClientObject::PI_sharedNp, r6);
        o->endBaselines();
        ClientManufactureSchematicSynchronizedUi *ui = static_cast<ClientManufactureSchematicSynchronizedUi *>(o->getClientSynchronizedUi());
        if (ui)
        {
            Archive::ByteStream p7 = makeMsco7(slots).stream();
            Archive::ReadIterator r7 = p7.begin();
            ui->applyBaselines(r7);
        }
        return o;
    }

    // ------------------------------------------------------------------------------------------------------------------------------------ the scripted host
    class ScriptedCraftHost : public CraftingHost
    {
    public:
        ScriptedCraftHost()
        : singlePlayer(false), stage(2), tool(nullptr), hopperInput(nullptr), manf(nullptr), prototype(nullptr), currentCrc(0, 0), match(0.5f), formatOk(false),
          infoCreates(0)
        {
        }

        bool singlePlayer;
        int stage;
        ClientObject *tool, *hopperInput;
        ManufactureSchematicObject *manf;
        ClientObject *prototype;
        std::vector<DraftSlot> slots;
        std::pair<uint32_t, uint32_t> currentCrc;
        std::vector<CraftDraftEntry> schematics;
        std::map<int, int> transferStatus;
        float match;
        bool formatOk;
        Unicode::String formatHeader, formatDesc, formatAttribs;
        std::vector<std::string> log;
        std::map<std::string, std::string> optionDescriptions;
        std::map<int, Unicode::String> typeNames;
        std::map<std::string, NetworkId> typeIds;
        std::vector<CuiMediator *> infos;
        std::vector<std::pair<ClientObject *, bool> > infoObjects;
        int infoCreates;
        std::vector<Unicode::String> messageBoxes;
        ClientObject *dummy = nullptr;

        virtual bool isSinglePlayer() { return singlePlayer; }
        virtual int findCurrentStage() { return stage; }
        virtual ClientObject *getCraftingTool() { return tool; }
        virtual ClientObject *getCraftingStationHopperInput() { return hopperInput; }
        virtual ManufactureSchematicObject *getManufactureSchematic() { return manf; }
        virtual ClientObject *getSchematicPrototype() { return prototype; }
        virtual const std::vector<DraftSlot> &getSlots() { return slots; }
        virtual const std::pair<uint32_t, uint32_t> &getCurrentDraftSchematicCrc() { return currentCrc; }
        virtual const std::vector<CraftDraftEntry> &getSchematics() { return schematics; }
        virtual int getSlotTransferStatus(int slot) { std::map<int, int>::const_iterator it = transferStatus.find(slot); return it == transferStatus.end() ? 0 : it->second; }
        virtual void startCrafting(const NetworkId &t) { log.push_back("start:" + std::to_string(t.getValue())); }
        virtual void stopCrafting(bool confirmed, bool emit) { log.push_back(std::string("stop:") + (confirmed ? "1" : "0") + (emit ? "1" : "0")); }
        virtual void requestDraftSlots(int index) { log.push_back("requestSlots:" + std::to_string(index)); }
        virtual void transferToSlot(const NetworkId &id, int slot, int option) { log.push_back("transfer:" + std::to_string(id.getValue()) + ":" + std::to_string(slot) + ":" + std::to_string(option)); }
        virtual void removeFromSlot(int slot, const NetworkId &target) { log.push_back("remove:" + std::to_string(slot) + ":" + std::to_string(target.getValue())); }
        virtual void assemble(bool confirmed) { log.push_back(std::string("assemble:") + (confirmed ? "1" : "0")); }
        virtual void createMessageBox(const Unicode::String &text) { messageBoxes.push_back(text); log.push_back("messageBox"); }
        virtual CuiMediator *createInfoMediator(UIPage &page, bool flag)
        {
            ++infoCreates;
            log.push_back(std::string("createInfo:") + (flag ? "1" : "0"));
            CuiMediator *m = new Fake(page);
            infos.push_back(m);
            return m;
        }
        virtual void infoSetObject(CuiMediator &, ClientObject *o, bool flag) { infoObjects.push_back(std::make_pair(o, flag)); }
        virtual void infoConnectSelection(CuiMediator &, CuiContainerSelectionChanged::TransceiverType &) { log.push_back("infoConnect"); }
        virtual void infoDisconnectSelection(CuiMediator &, CuiContainerSelectionChanged::TransceiverType &) { log.push_back("infoDisconnect"); }
        virtual float calculateResourceMatch(const DraftSchematicInfo &, const NetworkId &id) { log.push_back("match:" + std::to_string(id.getValue())); return match; }
        virtual bool formatDraftDescription(const ClientObject &, Unicode::String &h, Unicode::String &d, Unicode::String &a, ClientObject *) { h = formatHeader; d = formatDesc; a = formatAttribs; return formatOk; }
        virtual NetworkId findResourceTypeByName(const Unicode::String &name) { std::map<std::string, NetworkId>::const_iterator it = typeIds.find(Unicode::wideToNarrow(name)); return it == typeIds.end() ? NetworkId::cms_invalid : it->second; }
        virtual void createSlotDescription(const DraftSlot &, const ManufactureSchematicObject &, Unicode::String &one, Unicode::String &two, Unicode::String &three)
        {
            one = wide("d1");
            two = wide("d2");
            three = wide("d3");
        }
        virtual bool createOptionDescription(const DraftSlot &, const ManufactureSchematicObject *, int optionIndex, Unicode::String &desc)
        {
            std::map<std::string, std::string>::const_iterator it = optionDescriptions.find(std::to_string(optionIndex));
            if (it == optionDescriptions.end())
                return false;
            desc = wide(it->second.c_str());
            return true;
        }
        virtual Unicode::String getGameObjectTypeLocalizedName(int type) { return typeNames[type]; }
        virtual Object *createObject(const char *templateName) { log.push_back(std::string("createObject:") + templateName); return dummy; }

        class Fake : public CuiMediator
        {
        public:
            explicit Fake(UIPage &page) : CuiMediator("FakeInfo", page) {}

        protected:
            virtual ~Fake() {}
        };
    };

    // ------------------------------------------------------------------------------------------------------------------------------------ the draft slots
    inline DraftSlotOption makeOption(const char *nameText, Crafting::IngredientType type, const char *ingredient, int amount)
    {
        DraftSlotOption o;
        o.name = StringId("craft_weapon_ingredients", nameText);
        o.type = type;
        o.ingredient = wide(ingredient);
        o.amountNeeded = amount;
        return o;
    }

    inline DraftSlot makeSlot(const char *name, bool optional)
    {
        DraftSlot s;
        s.name = StringId("craft_weapon_ingredients", name);
        s.optional = optional;
        return s;
    }

    inline int count(const std::vector<std::string> &log, const std::string &entry)
    {
        int n = 0;
        for (size_t i = 0; i < log.size(); ++i)
            if (log[i] == entry)
                ++n;
        return n;
    }
}

#endif
