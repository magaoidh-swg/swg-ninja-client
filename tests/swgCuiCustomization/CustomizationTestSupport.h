// CustomizationTestSupport.h -- TEST-ONLY helpers of the customization tests: the scripted world behind SwgCuiCustomizationHost / SwgCuiCreationHost (creatures with real
// CustomizationData, viewers as stand-in widgets, a recording event log), synthetic customization data tables behind the real CustomizationManager, and the pages the
// species / appearance screens are built on.
#ifndef SWG_TESTS_SWGCUICUSTOMIZATION_SUPPORT_H
#define SWG_TESTS_SWGCUICUSTOMIZATION_SUPPORT_H

#include "../swgCuiCreation/CreationTestSupport.h"

#include "CrcStrings.h"
#include "CustomizationData.h"
#include "DataTableManager.h"
#include "MemoryBlockManager.h"
#include "PaletteArgbList.h"
#include "PerThreadData.h"
#include "Random.h"
#include "Transform.h"
#include "BasicRangedIntCustomizationVariable.h"
#include "CustomizationManager.h"
#include "IffSource.h"
#include "NetworkId.h"
#include "Object.h"
#include "PaletteArgb.h"
#include "Colors.h"
#include "PaletteColorCustomizationVariable.h"
#include "SwgCuiAvatarCustomizationBase.h"
#include "SwgCuiCustomizationHost.h"
#include "UISliderbar.h"

#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace CustTest
{
    using namespace CreationTest;

    typedef SwgCuiAvatarCustomizationBase::CustomizationGroup Group;
    typedef SwgCuiAvatarCustomizationBase::MorphParameter Morph;

    // ---- synthetic DTII tables ----------------------------------------------------------------------------------------------------------------------------
    inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
    inline void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
    inline std::string chunk(const char *tag, const std::string &payload)
    {
        std::string s(tag, 4);
        be32(s, static_cast<uint32_t>(payload.size()));
        return s + payload;
    }
    inline std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    // types: 's' string, 'i' integer, 'f' float
    inline std::string table(const std::vector<std::string> &cols, const std::string &types, const std::vector<std::vector<std::string> > &rows)
    {
        std::string colsP, typeP, rowsP;
        le32(colsP, static_cast<uint32_t>(cols.size()));
        for (size_t i = 0; i < cols.size(); ++i)
            colsP += cols[i] + '\0';
        for (size_t i = 0; i < types.size(); ++i)
            typeP += std::string(1, types[i]) + '\0';
        le32(rowsP, static_cast<uint32_t>(rows.size()));
        for (size_t r = 0; r < rows.size(); ++r)
            for (size_t c = 0; c < cols.size(); ++c)
            {
                const std::string v = c < rows[r].size() ? rows[r][c] : std::string();
                if (types[c] == 's')
                    rowsP += v + '\0';
                else if (types[c] == 'f')
                {
                    const float f = static_cast<float>(std::atof(v.c_str()));
                    uint32_t bits;
                    std::memcpy(&bits, &f, 4);
                    le32(rowsP, bits);
                }
                else
                    le32(rowsP, static_cast<uint32_t>(std::atoi(v.c_str())));
            }
        return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
    }

    class MapProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        bool exists(const std::string &p) const override { return files.count(p) != 0; }
        bool read(const std::string &p, std::vector<uint8_t> &out) const override
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };

    // ---- the objects ----------------------------------------------------------------------------------------------------------------------------------------
    struct Obj : public FakeCreature
    {
        Object owner;
        CustomizationData *cd;
        std::map<std::string, Obj *> slots;
        bool creature;
        Obj() : cd(nullptr), creature(true) {}
    };

    struct CWorld
    {
        World base;
        std::vector<std::string> log;
        std::map<const void *, std::vector<void *> > viewerObjects;       // per viewer widget
        std::vector<Obj *> objs;
        std::vector<std::string> hairStyles;                              // loadHairStyles result for human_male
        std::vector<std::pair<std::string, std::string> > groupHooks;     // randomizeGroup(name, isGroup)
        int incrementTargetResult;
        float lastFrameTime;
        Obj pedestalObj;
        MapProvider provider;
        PaletteArgb *palette8;
        CWorld() : incrementTargetResult(0), lastFrameTime(0.0f), palette8(nullptr) {}
    };

    inline CWorld *&cw()
    {
        static CWorld *w = nullptr;
        return w;
    }
    inline Obj *O(const void *p) { return const_cast<Obj *>(static_cast<const Obj *>(p)); }
    inline void note(const std::string &s) { cw()->log.push_back(s); }
    inline std::string logJoined()
    {
        std::string s;
        for (size_t i = 0; i < cw()->log.size(); ++i)
            s += (i ? "," : "") + cw()->log[i];
        return s;
    }

    inline std::string f2s(float f)
    {
        char b[32];
        std::snprintf(b, sizeof(b), "%g", static_cast<double>(f));
        return b;
    }

    // an Obj with the customization variables of a human: skin colour, hair colour (palettes of 8 entries)
    inline Obj *makeObj(const std::string &templateName, bool withHairColor = true)
    {
        Obj *o = new Obj;
        o->templateName = templateName;
        o->id = static_cast<int>(cw()->objs.size()) + 100;
        o->cd = new CustomizationData(o->owner);
        o->cd->fetch();
        o->cd->addVariableTakeOwnership("/private/index_color_skin", new PaletteColorCustomizationVariable(cw()->palette8, 0));
        if (withHairColor)
            o->cd->addVariableTakeOwnership("/private/index_color_1", new PaletteColorCustomizationVariable(cw()->palette8, 0));
        cw()->objs.push_back(o);
        return o;
    }

    // the four tables of the species "human_male"
    inline void installCustomizationTables(CWorld &w)
    {
        w.provider.files["datatables/customization/allow_bald.iff"] = table({ "SPECIES_GENDER", "ALLOW_BALD" }, "si", { { "human_male", "1" }, { "bothan_male", "0" } });
        w.provider.files["datatables/customization/customization_group_shared.iff"] =
            table({ "CUSTOMIZATION_GROUP", "IS_MARKING", "IS_HAIR" }, "sii", { { "body", "0", "0" }, { "face", "0", "0" }, { "hair", "0", "1" } });
        w.provider.files["datatables/customization/customization_group_instance.iff"] =
            table({ "SPECIES_GENDER", "CUSTOMIZATION_GROUP", "IS_COLOR_LINKED_TO_HAIR", "IS_COLOR_LINKED_TO_BODY", "LOOK_AT_BONE", "ZOOM_FACTOR" }, "ssiisf",
                  { { "human_male", "body", "0", "0", "root", "1" }, { "human_male", "face", "0", "0", "head", "2.5" }, { "human_male", "hair", "1", "0", "head", "3" } });
        w.provider.files["datatables/customization/customization_data.iff"] = table(
            { "SPECIES_GENDER", "CUSTOMIZATION_GROUP", "CUSTOMIZATION_NAME", "TYPE", "VARIABLES", "IS_SCALE", "REVERSE", "COLOR_LINKED", "COLOR_LINKED_TO_SELF_0", "COLOR_LINKED_TO_SELF_1",
              "CAMERA_YAW", "DISCRETE", "RAMDOMIZABLE", "RANDOMIZABLE_GROUP", "IS_VAR_HAIR_COLOR", "IMAGEDESIGN_SKILLMOD", "SKILLMOD_VALUE", "MODIFICATION_TYPE" },
            "sssssiisssfiiiisis",
            { { "human_male", "body", "skin", "color", "index_color_skin", "0", "0", "", "", "", "0", "0", "1", "0", "0", "", "0", "" },
              { "human_male", "body", "height", "v", "height", "1", "0", "", "", "", "0", "0", "0", "0", "0", "", "0", "" },
              { "human_male", "face", "nose", "h", "nose", "0", "0", "", "", "", "0.5", "1", "0", "0", "0", "", "0", "" },
              { "human_male", "face", "eyes", "h", "eyes", "0", "0", "", "", "", "0", "0", "0", "0", "0", "", "0", "" },
              { "human_male", "hair", "haircolor", "color", "index_color_1", "0", "0", "index_color_1", "", "", "0", "0", "0", "0", "1", "", "0", "" } });
        w.provider.files["datatables/customization/palette_columns.iff"] =
            table({ "PALETTE", "CREATION_COLUMNS", "CREATION_INDEXES", "ID_NOVICE_COLUMNS", "ID_NOVICE_INDEXES", "ID_LEVEL1_COLUMNS", "ID_LEVEL1_INDEXES", "ID_LEVEL2_COLUMNS", "ID_LEVEL2_INDEXES",
                    "ID_LEVEL3_COLUMNS", "ID_LEVEL3_INDEXES", "ID_LEVEL4_COLUMNS", "ID_LEVEL4_INDEXES", "ID_MASTER_COLUMNS", "ID_MASTER_INDEXES" },
                  "siiiiiiiiiiiiii", { { "pn_skin", "4", "6", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0" } });
        w.provider.files["datatables/customization/holoemotes.iff"] = table({ "HOLOEMOTE", "REQUIRED_HAIR_SKILLMOD" }, "si", { { "holo", "5" } });
        IffSource::setProvider(&w.provider);
    }

    // ---- the pages --------------------------------------------------------------------------------------------------------------------------------------------
    inline std::string morphPages()
    {
        return "<Page Name='m0' Size='100,20'><Text Name='text'/><Sliderbar Name='slider' Size='100,10'/></Page>"
               "<Page Name='m1' Size='100,20'><Text Name='text'/><Sliderbar Name='slider' Size='100,10'/></Page>"
               "<Page Name='m2' Size='100,20'><Text Name='text'/><Sliderbar Name='slider' Size='100,10'/></Page>";
    }

    inline std::string customizeDoc()
    {
        return std::string("<Page Name='top' Size='800,600'><Page Name='cust' Size='800,600'>"
                           "<Data Name='CodeData' parameterDataFolder='ui_cust' compositeGroups='compositeGroups' sampleGroupButton='sampleGroupButton' hairVolumePage='hairVolumePage'"
                           " pageMorph='pageMorph' pageHair='pageHair' compositeColorPicker='compositeColorPicker' textCurrentGroup='textCurrentGroup' sampleHairBox='sampleHairBox' viewer='viewer'"
                           " buttonNext='buttonNext' buttonPrev='buttonPrev' buttonRandom='buttonRandom' buttonRandomAll='buttonRandomAll'/>"
                           "<Composite Name='compositeGroups' Size='200,300'/><Button Name='sampleGroupButton' Size='100,20'/><VolumePage Name='hairVolumePage' Size='300,100' CellSize='48,32'/>"
                           "<Page Name='pageMorph' Size='300,200'><Page Name='h' Size='300,100'>") + morphPages() + "</Page><Page Name='v' Size='300,100'>" + morphPages() +
               "</Page></Page><Page Name='pageHair' Size='300,100'/>"
               "<Composite Name='compositeColorPicker' Size='300,100'>"
               "<Page Name='picker0' Size='100,50'><Data Name='CodeData' volumePage='volumePage'/><VolumePage Name='volumePage' Size='100,40'/></Page>"
               "<Page Name='picker1' Size='100,50'><Data Name='CodeData' volumePage='volumePage'/><VolumePage Name='volumePage' Size='100,40'/></Page></Composite>"
               "<Text Name='textCurrentGroup'/><Viewer Name='sampleHairBox'/><Viewer Name='viewer'/>"
               "<Button Name='buttonNext'/><Button Name='buttonPrev'/><Button Name='buttonRandom'/><Button Name='buttonRandomAll'/></Page></Page>";
    }

    inline std::string creationDoc(const char *ismale)
    {
        return std::string("<Page Name='top' Size='800,600'><Page Name='cre' Size='800,600'>"
                           "<Data Name='CodeData' ViewerWidget='ViewerWidget' textInfo='textInfo' textName='textName' buttonNext='buttonNext' buttonPrev='buttonPrev' listSpecies='listSpecies'"
                           " buttonGender='buttonGender'/><Viewer Name='ViewerWidget'/><Text Name='textInfo' Size='100,100'/><Text Name='textName' Size='100,20'/><Button Name='buttonNext'/>"
                           "<Button Name='buttonPrev'/><List Name='listSpecies' Size='100,100'/><Button Name='buttonGender' ismale='") + ismale + "'/></Page></Page>";
    }

    // the one-time setup of the shared libraries the screens use
    inline void installLibraries(CWorld &w)
    {
        static bool done = false;
        if (!done)
        {
            done = true;
            PerThreadData::install();
            Transform::install();
            MemoryBlockManager::install(false);
            Object::install(false);
            DataTableManager::install(true);
            PaletteArgb::install();
            PaletteArgbList::install();
            BasicRangedIntCustomizationVariable::install();
            PaletteColorCustomizationVariable::install();
            CustomizationData::install();
            Random::install(4711);
        }
        std::vector<PackedArgb> colors;
        for (int i = 0; i < 8; ++i)
            colors.push_back(PackedArgb(0xff000000u | static_cast<unsigned>(i * 0x101010)));
        // a palette named like a real one ("palette/pn_skin.pal", 8 entries) so that SharedImageDesignerManager finds its row in palette_columns (6 usable indexes)
        static std::vector<uint8_t> palFile;
        if (palFile.empty())
        {
            PaletteArgb image(colors);
            palFile.resize(1024);
            int written = 0;
            image.writeToBuffer(palFile.data(), static_cast<int>(palFile.size()), written);
            palFile.resize(static_cast<size_t>(written));
        }
        PaletteArgb::FileSource source;
        source.exists = [](const std::string &name) { return name == "palette/pn_skin.pal"; };
        source.open = [](const std::string &name, std::vector<uint8_t> &out) {
            if (name != "palette/pn_skin.pal")
                return false;
            out = palFile;
            return true;
        };
        PaletteArgb::setFileSource(source);
        w.palette8 = PaletteArgbList::fetch(TemporaryCrcString("palette/pn_skin.pal", true));
    }

    // the host hooks of the scripted world (the SwgCuiCreationHost ones come from CreationTest::installWorld)
    inline void installHooks(CWorld &w)
    {
        cw() = &w;
        installWorld(w.base);
        SwgCuiCreationHost::Services &h = SwgCuiCreationHost::services();
        SwgCuiCustomizationHost::reset();
        SwgCuiCustomizationHost::Services &c = SwgCuiCustomizationHost::services();

        // objects: the creation host's creatures are our Obj
        h.createCreature = [](const std::string &t) -> void * {
            Obj *o = makeObj(t);
            note("createCreature:" + t);
            return o;
        };
        h.setScaleFactor = [](void *o, float s) { O(o)->scale = s; note("scale:" + f2s(s)); };
        h.createPedestal = [](const std::string &) -> void * { return &cw()->pedestalObj; };
        h.destroyCreature = [](void *o) { O(o)->destroyed = true; note("destroy:" + O(o)->templateName); };
        h.resetRotateTranslate = [](void *o) { note("resetRT:" + O(o)->templateName); };
        h.alterCreature = [](void *o, float t) { note("alter:" + O(o)->templateName + ":" + f2s(t)); return true; };
        h.concludeCreature = [](void *o) { note("conclude:" + O(o)->templateName); };
        h.areAllDetailLevelsAvailable = [](void *o) { return O(o)->detailsAvailable; };
        h.getObjectTemplateName = [](const void *o) { return O(o)->templateName; };
        h.localizeSkillName = [](const std::string &n) { return U(("SkillName " + n).c_str()); };

        // the viewers: one object list per viewer widget
        h.viewerAddObject = [](void *v, void *o) { cw()->viewerObjects[v].push_back(o); note("add:" + O(o)->templateName); };
        h.viewerRemoveObject = [](void *v, void *o) {
            std::vector<void *> &l = cw()->viewerObjects[v];
            for (size_t i = 0; i < l.size(); ++i)
                if (l[i] == o)
                {
                    l.erase(l.begin() + static_cast<long>(i));
                    break;
                }
        };
        h.viewerClearObjects = [](void *v) { cw()->viewerObjects[v].clear(); note("clear"); };
        h.viewerSetPaused = [](void *, bool p) { note(p ? "paused" : "unpaused"); };
        h.viewerSetViewDirty = [](void *, bool b) { note(b ? "dirty" : "clean"); };
        h.viewerSetCameraForceTarget = [](void *, bool b) { note(b ? "force" : "unforce"); };
        h.viewerRecomputeZoom = [](void *) { note("zoom"); };
        h.viewerSetCameraPitch = [](void *, float f) { note("pitch:" + f2s(f)); };
        h.viewerSetCameraLodBias = [](void *, float f) { note("lodBias:" + f2s(f)); };
        h.viewerSetCameraLodBiasOverride = [](void *, bool b) { note(b ? "lodOverride" : "lodNoOverride"); };

        c.isViewerWidget = [](const UIBaseObject *w) { return dynamic_cast<const TestViewer *>(w) != nullptr; };
        c.viewerGetLastObject = [](const void *v) -> void * {
            std::map<const void *, std::vector<void *> >::const_iterator i = cw()->viewerObjects.find(v);
            return i == cw()->viewerObjects.end() || i->second.empty() ? nullptr : i->second.back();
        };
        c.viewerGetCameraPitch = [](const void *) { return 0.25f; };
        c.viewerGetCameraYaw = [](const void *) { return 1.5f; };
        c.viewerSetCameraYaw = [](void *, float f, bool s) { note("yaw:" + f2s(f) + (s ? "s" : "")); };
        c.viewerSetCameraYawTarget = [](void *, float f, bool s) { note("yawTarget:" + f2s(f) + (s ? "s" : "")); };
        c.viewerSetAutoZoomOutOnly = [](void *, bool b) { note(b ? "autoZoomOut" : "noAutoZoomOut"); };
        c.viewerSetCameraZoomInWhileTurn = [](void *, bool b) { note(b ? "zoomInTurn" : "noZoomInTurn"); };
        c.viewerSetCameraTransformToObj = [](void *, bool b) { note(b ? "toObj" : "noToObj"); };
        c.viewerSetCameraCompensateScale = [](void *, bool b) { note(b ? "compensate" : "noCompensate"); };
        c.viewerSetCameraLookAtBoneDirty = [](void *, bool b) { note(b ? "boneDirty" : "boneClean"); };
        c.viewerSetAlterObjects = [](void *, bool b) { note(b ? "alterObjects" : "noAlterObjects"); };
        c.viewerSetCameraLookAtBone = [](void *, const std::string &s) { note("bone:" + s); };
        c.viewerGetCameraLookAtBone = [](const void *) { return std::string("head"); };
        c.viewerSetFitDistanceFactor = [](void *, float f) { note("fit:" + f2s(f)); };
        c.createViewer = []() -> UIWidget * { return new TestViewer; };
        c.createObjectIcon = [](void *o) -> UIWidget * {
            TestViewer *v = new TestViewer;
            cw()->viewerObjects[v].push_back(o);
            return v;
        };
        c.volumePageCenterChild = [](UIWidget *, UIWidget *) { note("center"); };

        c.fetchCustomizationData = [](void *o) -> CustomizationData * {
            Obj *obj = O(o);
            if (obj->cd)
                obj->cd->fetch();
            return obj->cd;
        };
        c.isCreature = [](void *o) { return O(o)->creature; };
        c.setMoodUi = [](void *o) { note("moodUi:" + O(o)->templateName); };
        c.getPedestalBoxTop = [](const void *) { return 2.0f; };
        c.moveInObjectSpace = [](void *o, float x, float y, float z) { note("move:" + O(o)->templateName + ":" + f2s(x) + "," + f2s(y) + "," + f2s(z)); };
        c.getNetworkId = [](const void *o) { return NetworkId(static_cast<int64_t>(O(o)->id)); };
        c.getLocalizedName = [](const void *o) { return U(("Name " + O(o)->templateName).c_str()); };
        c.getAppearanceTemplateName = [](const void *) { return std::string("appearance/x.apt"); };
        c.hasAppearance = [](const void *) { return true; };
        c.createObject = [](const std::string &t) -> void * {
            Obj *o = makeObj(t);
            note("createObject:" + t);
            return o;
        };
        c.assignClientNetworkId = [](void *o) { note("netId:" + O(o)->templateName); };
        c.endBaselines = [](void *o) { note("baselines:" + O(o)->templateName); };
        c.preloadDetailLevels = [](void *o, bool hi) { note(std::string("preload:") + O(o)->templateName + (hi ? ":hi" : "")); };
        c.getObjectInSlot = [](void *p, const std::string &slot) -> void * {
            Obj *o = O(p);
            std::map<std::string, Obj *>::const_iterator i = o->slots.find(slot);
            return i == o->slots.end() ? nullptr : i->second;
        };
        c.getSlottedContainer = [](void *p) -> void * { return p; };
        c.slottedRemove = [](void *c2, void *item) {
            Obj *o = O(c2);
            for (std::map<std::string, Obj *>::iterator i = o->slots.begin(); i != o->slots.end(); ++i)
                if (i->second == item)
                {
                    o->slots.erase(i);
                    note("slotRemove:" + O(item)->templateName);
                    return true;
                }
            return false;
        };
        c.slottedGetFirstUnoccupiedArrangement = [](void *, void *, int &arr) { arr = 3; return true; };
        c.slottedAdd = [](void *c2, void *item, int arr) {
            O(c2)->slots["hair"] = O(item);
            note("slotAdd:" + O(item)->templateName + ":" + std::to_string(arr));
        };
        c.getScaleRange = [](const void *, float &mn, float &mx) { mn = 0.8f; mx = 1.2f; return true; };
        c.attachCreatureController = [](void *o) { note("controller:" + O(o)->templateName); };
        c.loadHairStyles = [](const std::string &t, std::vector<std::string> &styles, std::string &, int skill) {
            note("loadHair:" + t + ":" + std::to_string(skill));
            if (t.find("human_male") == std::string::npos)
                return false;
            styles = cw()->hairStyles;
            return true;
        };
        c.setupDefaultHair = [](void *o) { note("defaultHair:" + O(o)->templateName); };
        c.setupLoadout = [](void *o) { note("loadout:" + O(o)->templateName); };
        c.getCharacterCreationLoadoutsEnabled = []() { return false; };

        c.createCustomizationGroup = [](void *, CustomizationData &, const std::string &speciesGender, const std::string &groupName,
                                        const CustomizationManager::CustomizationVector &data, void *out) {
            Group &g = *static_cast<Group *>(out);
            g = Group();
            g.name = Unicode::narrowToWide(groupName);
            const CustomizationManager::CustomizationGroupSharedData &shared = CustomizationManager::getCustomizationGroupSharedData(groupName);
            const CustomizationManager::CustomizationGroupInstanceData &inst = CustomizationManager::getCustomizationGroupInstanceData(speciesGender, groupName);
            g.isHair = shared.isHair;
            g.isMarking = shared.isMarking;
            g.isColorLinkedToHair = inst.isColorLinkedToHair;
            g.isColorLinkedToBody = inst.isColorLinkedToBody;
            g.cameraLookAtBone = inst.lookAtBone;
            g.cameraZoomFactor = inst.zoomFactor;
            int colors = 0;
            for (size_t i = 0; i < data.size(); ++i)
            {
                const CustomizationManager::Customization &cu = data[i];
                if (cu.type == "color")
                {
                    if (colors < 2)
                    {
                        g.varColors[colors] = cu.variables;
                        g.varColorNames[colors] = Unicode::narrowToWide(cu.name);
                        g.isVarColorHair[colors] = cu.isVarHairColor;
                        g.isColorRandomizable[colors] = cu.randomizable;
                        g.isColorRandomizableGroup[colors] = cu.randomizableGroup;
                        g.varColorLinkedToHair[colors] = cu.colorLinked;
                        ++colors;
                    }
                    continue;
                }
                Morph m;
                m.name = Unicode::narrowToWide(cu.name);
                m.isScale = cu.isScale;
                m.isDiscrete = cu.discrete;
                m.discreteRange = cu.discrete ? 4 : 10;
                m.current = 0.5f;
                m.target = 0.5f;
                m.theDefault = 0.25f;
                m.cameraYaw = cu.cameraYaw;
                m.cameraYawValid = cu.cameraYaw != 0.0f;
                (cu.type == "h" || cu.type == "hslider" ? g.horizontal : g.vertical).push_back(m);
            }
            return true;
        };
        c.randomizeGroup = [](void *g, bool isGroup) { cw()->groupHooks.push_back(std::make_pair(Unicode::wideToNarrow(static_cast<Group *>(g)->name), std::string(isGroup ? "group" : "all"))); };
        c.groupIncrementTarget = [](void *g, void *, float t) {
            cw()->lastFrameTime = t;
            note("increment:" + Unicode::wideToNarrow(static_cast<Group *>(g)->name));
            return cw()->incrementTargetResult;
        };
        c.morphUpdate = [](void *m, void *, float value) {
            Morph *mp = static_cast<Morph *>(m);
            mp->current = value;
            note("morph:" + Unicode::wideToNarrow(mp->name) + "=" + f2s(value));
        };

        c.pickerPaletteValues = [](int picker, SwgCuiCustomizationHost::PaletteValues &v) {
            if (picker == 1)
                return false;
            v = SwgCuiCustomizationHost::PaletteValues(4, 5);
            return true;
        };
        c.setupPaletteColumnData = [](const std::map<std::string, CustomizationManagerPaletteColumns> &m) { note("paletteColumns:" + std::to_string(m.size())); };
        c.playSound = [](const std::string &n) { note("sound:" + n); };
        c.getGameFeatureBits = []() { return 0x5u; };
        c.canCreateCharacter = [](uint32_t bits, uint32_t crc) {
            note("canCreate:" + std::to_string(bits));
            return crc != 0;
        };
        c.getSkillStatisticModifiers = [](const std::string &skill, std::vector<std::pair<std::string, int> > &mods) {
            if (skill == "species_bogus")
                return false;
            mods.push_back(std::make_pair(std::string("strength"), 5));
            mods.push_back(std::make_pair(std::string("agility"), -2));
            return true;
        };
        c.localizeSkillModName = [](const std::string &n) { return U(("Mod " + n).c_str()); };
    }
}

#endif
