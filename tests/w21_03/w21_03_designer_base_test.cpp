// w21_03_designer_base_test -- SwgCuiImageDesignerDesigner on the REAL SwgCuiAvatarCustomizationBase with real customization tables.
//
// The unit test of tests/imageDesigner runs the designer window on
// the real base without customization tables (no groups); this test installs the species tables (datatables/customization/*.iff, synthetic DTII files for "human_male") and the
// real CustomizationManager, so the base builds the groups, the group tabs and the morph pages from them:
//   1. activation: the base class's setGroup("") of its performActivate, then setObject builds the groups of the doll's species and presses the first tab, and the
//      designer visits the hair group (the hair viewers' colour) and returns to the group it came from: body -> hair -> body,
//   2. the morph sliders of a group: an overlay stays over a slider whose customization needs more of the designer's skill mod than he has (nose: face 5, designer 3) and
//      is lifted for one he can change (eyes: face 2; height: body 3 with body 5),
//   3. a slider change stores the value under the parameter's name and sets the design type from the table's modification type (eyes: physical),
//   4. revert: the base class's resetDefaults puts every parameter back to its default, the session loses its changes.
// The creatures are real CreatureObjects, the session manager is the real SharedImageDesignerManager.  No client install is needed.
#include "TestHarness.h"
#include "ImageDesignerTestSupport.h"

#include "BasicRangedIntCustomizationVariable.h"
#include "ClientImageDesignerManager.h"
#include "CustomizationData.h"
#include "CustomizationManager.h"
#include "CustomizationMorphParameter.h"
#include "DataTableManager.h"
#include "IffSource.h"
#include "NetworkIdManager.h"
#include "PaletteArgb.h"
#include "PaletteArgbList.h"
#include "PaletteColorCustomizationVariable.h"
#include "ProsePackageManagerClient.h"
#include "Random.h"
#include "SwgCuiImageDesignerDesigner.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace IdTest;

namespace
{
    const int64_t c_playerId = 1001;
    const int64_t c_otherId = 1002;

    // ---- synthetic DTII tables (types: 's' string, 'i' integer, 'f' float) ------------------------------------------------------------------------------------------------
    void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
    std::string table(const std::vector<std::string> &cols, const std::string &types, const std::vector<std::vector<std::string> > &rows)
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

    void installTables()
    {
        MemoryProvider &p = provider();
        p.files["datatables/customization/allow_bald.iff"] = table({ "SPECIES_GENDER", "ALLOW_BALD" }, "si", { { "human_male", "1" } });
        p.files["datatables/customization/customization_group_shared.iff"] =
            table({ "CUSTOMIZATION_GROUP", "IS_MARKING", "IS_HAIR" }, "sii", { { "body", "0", "0" }, { "face", "0", "0" }, { "hair", "0", "1" } });
        p.files["datatables/customization/customization_group_instance.iff"] =
            table({ "SPECIES_GENDER", "CUSTOMIZATION_GROUP", "IS_COLOR_LINKED_TO_HAIR", "IS_COLOR_LINKED_TO_BODY", "LOOK_AT_BONE", "ZOOM_FACTOR" }, "ssiisf",
                  { { "human_male", "body", "0", "0", "root", "1" }, { "human_male", "face", "0", "0", "head", "2.5" }, { "human_male", "hair", "1", "0", "head", "3" } });
        // body: height (physical, needs body 3); face: nose (cosmetic, needs face 5), eyes (physical, needs face 2); hair: hairlength (cosmetic, needs hair 1)
        p.files["datatables/customization/customization_data.iff"] = table(
            { "SPECIES_GENDER", "CUSTOMIZATION_GROUP", "CUSTOMIZATION_NAME", "TYPE", "VARIABLES", "IS_SCALE", "REVERSE", "COLOR_LINKED", "COLOR_LINKED_TO_SELF_0", "COLOR_LINKED_TO_SELF_1",
              "CAMERA_YAW", "DISCRETE", "RAMDOMIZABLE", "RANDOMIZABLE_GROUP", "IS_VAR_HAIR_COLOR", "IMAGEDESIGN_SKILLMOD", "SKILLMOD_VALUE", "MODIFICATION_TYPE" },
            "sssssiisssfiiiisis",
            { { "human_male", "body", "height", "h", "height", "1", "0", "", "", "", "0", "0", "0", "0", "0", "body", "3", "physical" },
              { "human_male", "face", "nose", "h", "nose", "0", "0", "", "", "", "0.5", "1", "0", "0", "0", "face", "5", "cosmetic" },
              { "human_male", "face", "eyes", "h", "eyes", "0", "0", "", "", "", "0", "0", "0", "0", "0", "face", "2", "physical" },
              { "human_male", "hair", "hairlength", "h", "hairlength", "0", "0", "", "", "", "0", "0", "0", "0", "0", "hair", "1", "cosmetic" } });
        p.files["datatables/customization/palette_columns.iff"] =
            table({ "PALETTE", "CREATION_COLUMNS", "CREATION_INDEXES", "ID_NOVICE_COLUMNS", "ID_NOVICE_INDEXES", "ID_LEVEL1_COLUMNS", "ID_LEVEL1_INDEXES", "ID_LEVEL2_COLUMNS", "ID_LEVEL2_INDEXES",
                    "ID_LEVEL3_COLUMNS", "ID_LEVEL3_INDEXES", "ID_LEVEL4_COLUMNS", "ID_LEVEL4_INDEXES", "ID_MASTER_COLUMNS", "ID_MASTER_INDEXES" },
                  "siiiiiiiiiiiiii", { { "pn_skin", "4", "6", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0" } });
        p.files["datatables/customization/holoemotes.iff"] = table({ "HOLOEMOTE", "REQUIRED_HAIR_SKILLMOD" }, "si", { { "holo", "5" } });
        IffSource::setProvider(&p);
    }

    // the groups of the species, built from the rows of the table the way SwgCuiAvatarCustomizationBase::setupCustomizationGroups asks for them: the horizontal sliders
    // are the "h" rows, the discrete ones have a range of 4, the rest 100
    bool createGroup(void *, CustomizationData &, const std::string &speciesGender, const std::string &groupName, const CustomizationManager::CustomizationVector &data, void *out)
    {
        SwgCuiAvatarCustomizationBase::CustomizationGroup &g = *static_cast<SwgCuiAvatarCustomizationBase::CustomizationGroup *>(out);
        g = SwgCuiAvatarCustomizationBase::CustomizationGroup();
        g.name = Unicode::narrowToWide(groupName);
        const CustomizationManager::CustomizationGroupSharedData &shared = CustomizationManager::getCustomizationGroupSharedData(groupName);
        const CustomizationManager::CustomizationGroupInstanceData &instance = CustomizationManager::getCustomizationGroupInstanceData(speciesGender, groupName);
        g.isHair = shared.isHair;
        g.isMarking = shared.isMarking;
        g.cameraLookAtBone = instance.lookAtBone;
        g.cameraZoomFactor = instance.zoomFactor;
        for (size_t i = 0; i < data.size(); ++i)
        {
            CustomizationMorphParameter m;
            m.name = Unicode::narrowToWide(data[i].name);
            m.isScale = data[i].isScale;
            m.isDiscrete = data[i].discrete;
            m.discreteRange = data[i].discrete ? 4 : 100;
            m.current = 0.5f;
            m.target = 0.5f;
            m.theDefault = 0.25f;
            (data[i].type == "h" ? g.horizontal : g.vertical).push_back(m);
        }
        return true;
    }

    // the window with a log of the groups the base class (and the designer) selected
    class RecordingDesigner : public SwgCuiImageDesignerDesigner
    {
    public:
        explicit RecordingDesigner(UIPage &page) : SwgCuiImageDesignerDesigner(page) {}
        virtual void setGroup(const std::string &groupName)
        {
            groups.push_back(groupName);
            SwgCuiImageDesignerDesigner::setGroup(groupName);
        }
        std::vector<std::string> groups;

    protected:
        virtual ~RecordingDesigner() {}
    };

    void closeWindow(CuiMediator *m)
    {
        m->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    struct Fixture
    {
        TestHost host;
        CreatureObject *player, *other, *doll;
        UIPage *page;
        RecordingDesigner *d;

        Fixture() : page(nullptr), d(nullptr)
        {
            SharedImageDesignerManager::endSession(NetworkId(c_playerId));
            std::map<std::string, int> mods;
            mods["body"] = 5;
            mods["face"] = 3;
            mods["markings"] = 0;
            mods["hair"] = 2;
            player = makeCreature(c_playerId, mods);
            other = makeCreature(c_otherId);
            doll = makeCreature(3001);
            host.player = player;
            host.dolls.push_back(doll);
            host.now = 5000;
            SwgCuiImageDesignerHost::setHost(&host);
            installBaseHooks();
            SwgCuiCustomizationHost::services().createCustomizationGroup = &createGroup;
            page = loadPage(designerDocument(), "des");
            CHECK(page != nullptr);
            if (page)
            {
                d = new RecordingDesigner(*page);
                d->fetch();
            }
        }
        ~Fixture()
        {
            if (d)
                closeWindow(d);
            resetBaseHooks();
            SwgCuiImageDesignerHost::setHost(nullptr);
            SharedImageDesignerManager::endSession(NetworkId(c_playerId));
            destroyCreature(player);
            destroyCreature(other);
            destroyCreature(doll);
        }
        SharedImageDesignerManager::Session session()
        {
            SharedImageDesignerManager::Session s;
            SharedImageDesignerManager::getSession(NetworkId(c_playerId), s);
            return s;
        }
        UIWidget *widget(const char *path) { return dynamic_cast<UIWidget *>(page->GetObjectFromPath(path)); }
    };

    bool nearly(float a, float b, float eps = 1e-5f) { return std::fabs(a - b) <= eps; }

    // =========================================================================================================================================================== 1
    void testActivation()
    {
        std::printf("-- activation: the groups of the species, the first tab, the hair group visit\n");
        Fixture f;
        if (!f.d)
            return;
        RecordingDesigner &d = *f.d;
        d.setRecipient(NetworkId(c_otherId));
        CHECK(d.getPaperDoll() == f.doll);
        d.groups.clear();
        d.activate();
        CHECK_EQ(d.getCustomizationGroups().size(), static_cast<size_t>(3));
        CHECK(d.getCustomizationGroups().size() == 3 && Unicode::wideToNarrow(d.getCustomizationGroups()[0].name) == "body" && Unicode::wideToNarrow(d.getCustomizationGroups()[1].name) == "face" &&
              Unicode::wideToNarrow(d.getCustomizationGroups()[2].name) == "hair" && d.getCustomizationGroups()[2].isHair);
        CHECK_EQ(d.getGroupButtons().size(), static_cast<size_t>(3));
        // the base class's performActivate selects no group, the first tab (setObject) the first group, the designer the hair group and back
        CHECK(d.groups.size() == 4);
        if (d.groups.size() == 4)
            CHECK(d.groups[0].empty() && d.groups[1] == "body" && d.groups[2] == "hair" && d.groups[3] == "body");
        CHECK_EQ(d.peekGroup(), std::string("body"));
        // the viewer shows the doll, and the doll's own customization data is the base class's data
        FakeViewer *const viewer = dynamic_cast<FakeViewer *>(d.getObjectViewer());
        CHECK(viewer != nullptr && viewer->object == static_cast<Object *>(f.doll) && d.getCustomizationData() != nullptr);
        // the hair page is blacked out in the body group and open in the hair group
        CHECK(d.getHairPageOverlay()->IsVisible());
        d.setGroup("hair");
        CHECK(!d.getHairPageOverlay()->IsVisible());
        d.setGroup("body");
        CHECK(d.getHairPageOverlay()->IsVisible());
        d.deactivate();
        CHECK(viewer && viewer->object == nullptr);
    }

    // =========================================================================================================================================================== 2
    void testOverlays()
    {
        std::printf("-- the sliders of a group are blacked out unless the designer has the skill mod the customization needs\n");
        Fixture f;
        if (!f.d)
            return;
        RecordingDesigner &d = *f.d;
        d.setRecipient(NetworkId(c_otherId));
        d.activate();
        // body: height needs body 3, the designer has 5
        UIWidget *const heightOverlay = f.widget("pageMorph.h.height.Overlay");
        CHECK(heightOverlay != nullptr && !heightOverlay->IsVisible());
        d.setGroup("face");                                              // nose needs face 5 (he has 3), eyes need face 2
        UIWidget *const noseOverlay = f.widget("pageMorph.h.nose.Overlay");
        UIWidget *const eyesOverlay = f.widget("pageMorph.h.eyes.Overlay");
        CHECK(noseOverlay != nullptr && noseOverlay->IsVisible());
        CHECK(eyesOverlay != nullptr && !eyesOverlay->IsVisible());
        UIWidget *const spare = f.widget("pageMorph.h.m2.Overlay");      // the page beyond the group's two parameters keeps its black out
        CHECK(spare != nullptr && spare->IsVisible());
        d.deactivate();
    }

    // =========================================================================================================================================================== 3
    void testSliderChange()
    {
        std::printf("-- a slider change: the value under the parameter's name, the design type from the table\n");
        Fixture f;
        if (!f.d)
            return;
        RecordingDesigner &d = *f.d;
        d.setRecipient(NetworkId(c_otherId));
        d.activate();
        d.setGroup("face");
        f.host.sent.clear();
        UISliderbar *const eyes = dynamic_cast<UISliderbar *>(f.widget("pageMorph.h.eyes.slider"));
        UISliderbar *const nose = dynamic_cast<UISliderbar *>(f.widget("pageMorph.h.nose.slider"));
        CHECK(eyes != nullptr && nose != nullptr);
        if (!eyes || !nose)
            return;
        CHECK_EQ(f.session().designType, static_cast<int>(SharedImageDesignerManagerSession::DT_COSMETIC));
        nose->SetUpperLimit(4, false);                                   // the nose is a discrete parameter: four steps
        nose->SetValue(2, false);
        d.OnSliderbarChanged(nose);
        CHECK(f.session().morphChanges.size() == 1 && nearly(f.session().morphChanges["nose"], 0.5f));
        CHECK_EQ(f.session().designType, static_cast<int>(SharedImageDesignerManagerSession::DT_COSMETIC));          // the nose is a cosmetic change
        eyes->SetUpperLimit(100, false);
        eyes->SetValue(75, false);
        d.OnSliderbarChanged(eyes);
        CHECK(f.session().morphChanges.size() == 2 && nearly(f.session().morphChanges["eyes"], 0.75f));
        CHECK_EQ(f.session().designType, static_cast<int>(SharedImageDesignerManagerSession::DT_PHYSICAL));          // the eyes are a physical change
        CHECK(d.isForceUpdate());
        d.update(0.0f);                                                                                                // sends the change
        CHECK(!f.host.sent.empty() && f.host.sent.back().messageId == 0x238 && f.host.sent.back().fields.morphParameterChanges.size() == 2 &&
              f.host.sent.back().fields.designType == static_cast<int>(SharedImageDesignerManagerSession::DT_PHYSICAL));

        // revert: every parameter of every group goes back to its default, the session loses the changes
        CHECK(nearly(d.getCustomizationGroups()[1].horizontal[1].current, 0.5f));
        d.OnButtonPressed(d.getButtonRevert());
        CHECK(nearly(d.getCustomizationGroups()[1].horizontal[0].current, 0.25f) && nearly(d.getCustomizationGroups()[1].horizontal[1].current, 0.25f));
        CHECK(f.session().morphChanges.empty() && f.session().designType == static_cast<int>(SharedImageDesignerManagerSession::DT_COSMETIC));
        CHECK_EQ(d.peekGroup(), std::string("face"));                                                                  // the group stays
        d.deactivate();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpEnvironment();
    DataTableManager::install(true);
    PaletteArgb::install();
    PaletteArgbList::install();
    BasicRangedIntCustomizationVariable::install();
    PaletteColorCustomizationVariable::install();
    CustomizationData::install();
    Random::install(4711);
    SharedImageDesignerManager::install();
    ClientImageDesignerManager::install();
    installTables();
    CustomizationManager::install();
    {
        ConfigFile cfg;
        cfg.loadString("[SharedGame]\nmaxCreatureSkillModBonus=25\n", "", "test");
        ConfigSharedGame::install(cfg);
    }
    testActivation();
    testOverlays();
    testSliderChange();
    std::printf("w21_03_designer_base_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
