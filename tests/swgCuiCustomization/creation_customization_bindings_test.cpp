// Offline integration test of the real customization bindings; no window, input or device.
#include "TestHarness.h"
#include "CustomizationTestSupport.h"
#include "CreationCustomizationBindings.h"
#include "CuiCharacterHairManager.h"
#include "CuiColorPicker.h"
#include "CuiDialogsHost.h"
#include "clientGraphics/GraphicsOptionTags.h"
#include "RangedIntCustomizationVariable.h"
#include "SharedImageDesignerManager.h"
#include "SwgCuiAvatarCustomize2.h"
#include <cmath>

using namespace CustTest;
namespace
{
    struct NamedPalette : CuiPaletteVariable
    {
        int getValue() const override { return 1; }
        void setValue(int) override {}
        void getRange(int &minimum, int &maximum) const override { minimum = 0; maximum = 8; }
        int getPaletteEntryCount() const override { return 8; }
        UIColor getPaletteEntry(int) const override { return UIColor(0,0,0,255); }
        std::string getPaletteName() const override { return "palette/pn_skin.pal"; }
    };
    struct NamedPaletteHost : CuiDialogsHost
    {
        UISize cellSize;
        CuiPaletteVariable *findPaletteVariable(const NetworkId &, const std::string &name) override { return name == "skin" ? new NamedPalette : nullptr; }
        void volumePageSetSelectedIndex(UIWidget &, int) override {}
        void volumePageSetCellSize(UIWidget &, const UISize &size) override { cellSize = size; }
        void volumePageSetCellPadding(UIWidget &, const UISize &) override {}
        void volumePageUpdateLayout(UIWidget &) override {}
        void volumePageGetItems(UIWidget &, std::vector<UIWidget *> &out) override { out.clear(); }
    };
    struct CustomizeProbe : SwgCuiAvatarCustomize2
    {
        explicit CustomizeProbe(UIPage &page) : SwgCuiAvatarCustomize2(page) {}
        using SwgCuiAvatarCustomize2::updateSelectedHairColorState;
    };
}
int main()
{
    std::setvbuf(stdout,nullptr,_IONBF,0);
    CWorld world;
    installLibraries(world);
    installCustomizationTables(world);
    CustomizationManager::install();
    Object object;
    CustomizationData *data = new CustomizationData(object);
    data->fetch();
    data->addVariableTakeOwnership("/private/size", new BasicRangedIntCustomizationVariable(0, 20, 101));
    data->addVariableTakeOwnership("/private/left", new BasicRangedIntCustomizationVariable(0, 0, 101));
    data->addVariableTakeOwnership("/private/right", new BasicRangedIntCustomizationVariable(0, 0, 101));
    CustomizationManager::Customization first;
    first.name = "size"; first.type = "hslider"; first.variables = "size"; first.discrete = true; first.cameraYaw = 90.0f;
    first.randomizable = true;
    CustomizationManager::Customization second = first;
    second.name = "paired"; second.type = "vslider"; second.variables = " left , right "; second.discrete = false; second.reverse = true;
    CustomizationManager::Customization color;
    color.type = "color"; color.name = "skin"; color.variables = "index_color_skin"; color.isVarHairColor = true;
    color.randomizableGroup = true;
    SwgCuiAvatarCustomizationBase::CustomizationGroup group;
    CHECK(CreationCustomizationBindings::createGroup(&object, *data, "human_male", "body", {first,second,color}, group));
    CHECK_EQ(Unicode::wideToNarrow(group.name), std::string("body"));
    CHECK_EQ(group.horizontal.size(), size_t(2)); // original appends both slider orientations here
    CHECK(group.vertical.empty());
    CHECK_EQ(group.cameraLookAtBone, std::string("root"));
    CHECK_EQ(group.cameraZoomFactor, 1.0f);
    CHECK_EQ(group.horizontal[0].discreteRange, 100);
    CHECK(group.horizontal[0].varStart != nullptr);
    CHECK(group.horizontal[1].varStart != nullptr && group.horizontal[1].varEnd != nullptr);
    CHECK_EQ(group.varColors[0], std::string("index_color_skin"));
    CHECK_EQ(group.varColorLinkedToHair[0], group.varColors[0]);
    CHECK(group.isColorRandomizableGroup[0]);
    CHECK(group.isColorRandomizable[1]); // original initializes both entries when there is a color
    const float piHalf = 1.5707964f;
    CHECK(std::fabs(group.horizontal[0].cameraYaw - piHalf) < 0.000001f);
    auto age = first;
    age.name = "@ui_cust:age";
    Group ageGroup;
    GraphicsOptionTags::set(TAG_STR("DOT3"),false);
    CHECK(CreationCustomizationBindings::createGroup(&object,*data,"human_male","body",{age},ageGroup));
    CHECK(ageGroup.horizontal.empty());
    GraphicsOptionTags::set(TAG_STR("DOT3"),true);
    CHECK(CreationCustomizationBindings::createGroup(&object,*data,"human_male","body",{age},ageGroup));
    CHECK_EQ(ageGroup.horizontal.size(),size_t(1));

    CreationCustomizationBindings::install();
    auto &hooks = SwgCuiCustomizationHost::services();
    hooks.morphUpdate(&group.horizontal[0], &object, 0.75f);
    CHECK_EQ(group.horizontal[0].varStart->getValue(), 75);
    CHECK_EQ(group.horizontal[0].current, 0.75f);
    hooks.morphUpdate(&group.horizontal[1], &object, 0.25f);
    CHECK_EQ(group.horizontal[1].varStart->getValue(), 0);
    CHECK_EQ(group.horizontal[1].varEnd->getValue(), 50);
    group.horizontal[0].target = 0.1f;
    group.horizontal[1].target = 0.5f;
    CHECK_EQ(hooks.groupIncrementTarget(&group, &object, 0.1f), 2);
    CHECK_EQ(group.horizontal[0].current, 0.1f); // discrete moves directly
    CHECK(std::fabs(group.horizontal[1].current - 0.35f) < 0.000001f);

    // The original reads the actual PaletteArgb name, not the ordinal picker number.
    NamedPaletteHost paletteHost;
    CuiDialogsHost::setHost(&paletteHost);
    UIPage *pickerPage = loadPage("<Page Name='top'><Page Name='picker' Size='100,100'><Data Name='CodeData' volumePage='volume'/><VolumePage Name='volume' Size='100,100'/></Page></Page>","picker");
    CHECK(pickerPage != nullptr);
    if (pickerPage)
    {
        CuiColorPicker *picker = new CuiColorPicker(*pickerPage);
        picker->fetch();
        SwgCuiCustomizationHost::PaletteValues values;
        CHECK(!hooks.pickerPaletteValuesForPicker(*picker,values)); // original caller skips a null palette
        const auto nullDefaults = SharedImageDesignerManager::getPaletteValuesForPaletteAndLevel(nullptr,SharedImageDesignerManager::IDPL_NOT_A_DESIGNER);
        CHECK_EQ(nullDefaults.columns,0); CHECK_EQ(nullDefaults.maxIndex,10000); // separate helper retains its contract
        picker->setTarget(NetworkId(1),"skin",0,8);
        CHECK(picker->hasPalette());
        CHECK_EQ(picker->getPaletteName(),std::string("palette/pn_skin.pal"));
        CHECK(hooks.pickerPaletteValuesForPicker(*picker,values));
        CHECK_EQ(values.columns,4); CHECK_EQ(values.maxIndex,6);
        picker->setTarget(NetworkId(1),"absent",0,8);
        CHECK(!picker->hasPalette()); CHECK(picker->getPaletteName().empty());
        picker->release();
    }

    // Exercise the actual caller through its protected refresh path without activating the screen.
    UIPage *customizePage = loadPage(customizeDoc(),"cust");
    CHECK(customizePage != nullptr);
    if (customizePage)
    {
        CustomizeProbe *screen = new CustomizeProbe(*customizePage);
        screen->fetch();
        for (int i=0;i<2;++i)
        {
            CuiColorPicker *picker = screen->getColorPicker(i);
            CHECK(!picker->hasPalette());
            picker->setAutoColumns(false);
            picker->setColumns(3);
            picker->setMaximumPaletteIndex(37+i);
            UIPage *volume = dynamic_cast<UIPage *>(picker->getVolumePage());
            CHECK(volume != nullptr);
            if (volume) volume->AddChild(new UIButton);
        }
        screen->updateSelectedHairColorState();
        for (int i=0;i<2;++i)
        {
            CuiColorPicker *picker = screen->getColorPicker(i);
            CHECK_EQ(picker->getRangeMax(),37+i);
            CHECK_EQ(picker->getVolumePage()->GetChildCount(),1UL); // no layoutSwatches/clear
        }
        // Reveal the retained column count by laying out a later palette: 10 entries in three columns.
        CuiColorPicker *picker = screen->getColorPicker(0);
        picker->setPalette(std::make_shared<const CuiColorPicker::Palette>(10,UIColor(0,0,0,255)));
        CHECK_EQ(paletteHost.cellSize.x,picker->getVolumePage()->GetSize().x/3);
        picker->setTarget(NetworkId(1),"skin",0,8);
        screen->updateSelectedHairColorState();
        CHECK_EQ(picker->getRangeMax(),6); // a real palette still receives creation limits
        CHECK_EQ(screen->getColorPicker(1)->getRangeMax(),38);
        CHECK_EQ(screen->getColorPicker(1)->getVolumePage()->GetChildCount(),1UL);
        screen->release();
    }
    CuiDialogsHost::setHost(nullptr);
    CreationCustomizationBindings::remove();
    CHECK(!hooks.morphUpdate);

    world.provider.files["datatables/customization/hair_assets_skill_mods.iff"] = table(
        {"HAIR","PLAYER","SKILL","CREATION"}, "ssii", {
        {"hairA","player", "0","1"}, {"hairB","player","20","1"}, {"hairC","player","30","0"}, {"other","other","0","1"}});
    world.provider.files["creation/default_pc_hairstyles.iff"] = form("HAIR",form("0000",
        form("PTMP",chunk("NAME", std::string("other\0",6)) + chunk("DEFA",std::string("other\0",6))) +
        form("PTMP",chunk("NAME",std::string("player\0",7)) + chunk("DEFA",std::string("hairB\0",6)) + chunk("ITMS",std::string("ignored\0",8)))));
    std::vector<std::string> styles;
    std::string defaultHair;
    CHECK(CuiCharacterHairManager::loadHairStyles("player",styles,defaultHair,0));
    CHECK_EQ(styles.size(),size_t(2)); CHECK_EQ(styles[0],std::string("hairA")); CHECK_EQ(styles[1],std::string("hairB"));
    CHECK_EQ(defaultHair,std::string("hairB")); // DEFA wins, not first available datatable row
    styles.clear();
    CHECK(CuiCharacterHairManager::loadHairStyles("player",styles,defaultHair,25));
    CHECK_EQ(styles.size(),size_t(2));
    styles.clear();
    CHECK(CuiCharacterHairManager::loadHairStyles("player",styles,defaultHair,-1));
    CHECK(styles.empty());
    defaultHair = "unchanged";
    CHECK(CuiCharacterHairManager::loadHairStyles("absent",styles,defaultHair,0));
    CHECK_EQ(defaultHair,std::string("unchanged"));
    CHECK(!CuiCharacterHairManager::loadHairStyles("",styles,defaultHair,0));
    world.provider.files["creation/default_pc_hairstyles.iff"] = form("WRNG","");
    CHECK(!CuiCharacterHairManager::loadHairStyles("player",styles,defaultHair,0));
    world.provider.files["creation/default_pc_hairstyles.iff"] = form("HAIR",form("0001",""));
    CHECK(!CuiCharacterHairManager::loadHairStyles("player",styles,defaultHair,0));
    data->release();
    CustomizationManager::remove();
    IffSource::setProvider(nullptr);
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
