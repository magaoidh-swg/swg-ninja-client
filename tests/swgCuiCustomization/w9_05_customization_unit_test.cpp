// w9_05_customization_unit_test -- behaviour of the species / appearance screens with hand-derived expectations.
// The screens run on pages built from text with the real widgets (the 3D viewers are stand-ins), the real CustomizationManager on synthetic data tables, real
// CustomizationData with palette variables, the real colour pickers and the creation helper, behind a scripted world (SwgCuiCustomizationHost).
// No client install needed.  Credentials are never used here.
#include "TestHarness.h"
#include "CustomizationTestSupport.h"

#include "Crc.h"
#include "DataTableManager.h"
#include "CuiColorPicker.h"
#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "PaletteArgb.h"
#include "PaletteArgbList.h"
#include "PerThreadData.h"
#include "Transform.h"
#include "Random.h"
#include "RandomGenerator.h"
#include "SwgCuiAvatarCreation.h"
#include "SwgCuiAvatarCreationHelper.h"
#include "SwgCuiAvatarCustomize2.h"
#include "SwgCuiCreationSetup.h"
#include "SwgCuiCreditsData.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIList.h"
#include "UIText.h"
#include "UIVolumePage.h"
#include "PaletteColorCustomizationVariable.h"
#include "BasicRangedIntCustomizationVariable.h"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace CustTest;

namespace
{
    typedef SwgCuiAvatarCreationHelper Helper;

    bool contains(const std::string &hay, const std::string &needle) { return hay.find(needle) != std::string::npos; }
    int countOf(const std::string &hay, const std::string &needle)
    {
        int n = 0;
        for (size_t p = hay.find(needle); p != std::string::npos; p = hay.find(needle, p + needle.size()))
            ++n;
        return n;
    }

    UIDataSource *makeSpecies(UIList *list)
    {
        UIDataSource *ds = new UIDataSource;
        list->SetDataSource(ds);
        struct Row { const char *name; const char *text; const char *skill; };
        static const Row rows[] = { { "human", "Human", "species_human" }, { "bothan", "Bothan", "species_bogus" }, { "wookiee", "Wookiee", "species_wookiee" } };
        for (size_t i = 0; i < 3; ++i)
        {
            UIData *d = new UIData;
            d->SetName(rows[i].name);
            d->SetProperty(UILowerString("LocalText"), W(rows[i].text));
            d->SetProperty(UILowerString("appearanceMale"), W((std::string("object/creature/player/shared_") + rows[i].name + "_male.iff").c_str()));
            d->SetProperty(UILowerString("appearanceFemale"), W((std::string("object/creature/player/shared_") + rows[i].name + "_female.iff").c_str()));
            d->SetProperty(UILowerString("Description"), W((std::string("About ") + rows[i].text).c_str()));
            d->SetProperty(UILowerString("skill"), W(rows[i].skill));
            ds->AddChild(d);
        }
        return ds;
    }

    // =================================================================================================================================================
    void testCreation()
    {
        std::printf("-- SwgCuiAvatarCreation..\n");
        CWorld w;
        installLibraries(w);
        installHooks(w);
        SwgCuiLoginHost::services().getSinglePlayer = []() { return false; };
        Helper::install();

        UIPage *page = loadPage(creationDoc("false"), "cre");
        CHECK(page != nullptr);
        UIList *list = dynamic_cast<UIList *>(page->GetObjectFromPath("listSpecies"));
        makeSpecies(list);
        const uint32_t wookieeCrc = Crc::calculate("object/creature/player/wookiee_male.iff");
        SwgCuiCustomizationHost::services().canCreateCharacter = [wookieeCrc](uint32_t bits, uint32_t crc) {
            note("canCreate:" + std::to_string(bits));
            return crc != wookieeCrc;
        };
        SwgCuiAvatarCreation *m = new SwgCuiAvatarCreation(*page);
        m->fetch();

        // the constructor: ismale=false presses the toggle once and the screen starts as male; the restricted species is gone (the male template decides)
        CHECK_EQ(m->getGender(), SwgCuiAvatarCreation::G_Male);
        CHECK_EQ(list->GetDataSource()->GetChildCount(), 2UL);
        CHECK_EQ(countOf(logJoined(), "canCreate:5"), 3);
        CHECK(!m->isLoading());

        // activation: the models of every species and gender (male first), then the first species
        cw()->log.clear();
        events().clear();
        m->activate();
        const std::string maleModel = "object/creature/player/shared_human_male.iff", femaleModel = "object/creature/player/shared_human_female.iff";
        const std::string log = logJoined();
        CHECK(contains(log, "createCreature:" + maleModel + ",scale:1,controller:" + maleModel + ",baselines:" + maleModel + ",preload:" + maleModel + ",createCreature:" + femaleModel));
        CHECK_EQ(countOf(log, "createCreature:"), 4);
        CHECK_EQ(m->getAvatarMap().size(), static_cast<size_t>(4));
        CHECK_EQ(list->GetLastSelectedRow(), 0L);
        CHECK(m->isLoading());
        CHECK_EQ(N(m->getAvatarNameText()->GetLocalText()), std::string("Human"));
        CHECK(m->getAvatar() == m->getAvatarMap().find(maleModel)->second);
        const std::string pedestalTop = f2s(static_cast<float>(2.0 + static_cast<double>(Helper::getPedestalOffsetFromTop())));
        CHECK(contains(log, "resetRT:" + maleModel + ",resetRT:,add:,move:" + maleModel + ":0," + pedestalTop + ",0,add:" + maleModel + ",dirty,force,zoom,unforce,dirty"));
        CHECK(contains(log, "pitch:0.25") && contains(log, "yaw:1.5s") && contains(log, "unpaused"));
        // the description: the text, a blank line, the skill and its modifiers
        const std::string expectedInfo = "About Human\n\nSkillName species_human\n\\>024\\#pcontrast1 Mod strength\\#.: \\>240+5\\>000\n\\>024\\#pcontrast1 Mod agility\\#.: \\>240-2\\>000\n";
        CHECK_EQ(N(m->getInfoText()->GetLocalText()), expectedInfo);

        // the transition screen is told when every detail level is there
        O(m->getAvatar())->detailsAvailable = false;
        m->update(0.1f);
        CHECK(m->isLoading());
        CHECK(!contains(joined(), "ready:AvatarCreation"));
        O(m->getAvatar())->detailsAvailable = true;
        m->update(0.1f);
        CHECK(!m->isLoading());
        CHECK(contains(joined(), "ready:AvatarCreation"));

        // the second species has a bogus skill: the description alone
        list->SelectRow(1);
        m->OnGenericSelectionChanged(list);
        CHECK_EQ(N(m->getAvatarNameText()->GetLocalText()), std::string("Bothan"));
        CHECK_EQ(N(m->getInfoText()->GetLocalText()), std::string("About Bothan\n"));
        CHECK(m->getAvatar() == m->getAvatarMap().find("object/creature/player/shared_bothan_male.iff")->second);

        // the gender toggle shows the other model of the species
        list->SelectRow(0);
        m->OnGenericSelectionChanged(list);
        m->OnButtonPressed(m->getButtonGender());
        CHECK_EQ(m->getGender(), SwgCuiAvatarCreation::G_Female);
        CHECK(m->getAvatar() == m->getAvatarMap().find(femaleModel)->second);
        CHECK_EQ(cw()->viewerObjects[m->getObjectViewer()].size(), static_cast<size_t>(2));         // pedestal + avatar

        // Next: the shown avatar leaves the map and becomes the creature of the creation helper; the appearance screen follows
        events().clear();
        void *chosen = m->getAvatar();
        m->OnButtonPressed(m->getButtonNext());
        CHECK(Helper::getCreature() == chosen);
        CHECK(!O(chosen)->destroyed);
        CHECK(!Helper::getCreatureCustomized());
        CHECK(m->getAvatarMap().find(femaleModel) == m->getAvatarMap().end());
        CHECK_EQ(m->getAvatarMap().size(), static_cast<size_t>(3));
        CHECK(contains(joined(), "send:ClientRandomNameRequest"));
        CHECK(contains(joined(), "transition:AvatarCreation>AvatarCustomize"));

        // Back: the avatar selection, or the scene selection in single player
        events().clear();
        m->OnButtonPressed(m->getButtonPrev());
        CHECK(contains(joined(), "transition:AvatarCreation>AvatarSelection"));
        CHECK(O(chosen)->destroyed);                                          // the pool (with the avatar of the abandoned creation) is purged
        SwgCuiLoginHost::services().getSinglePlayer = []() { return true; };
        events().clear();
        m->OnButtonPressed(m->getButtonPrev());
        CHECK(contains(joined(), "transition:AvatarCreation>SceneSelection"));
        SwgCuiLoginHost::services().getSinglePlayer = []() { return false; };

        // deactivation destroys the models that are still in the map (in the order of the map), the chosen one lives on
        cw()->log.clear();
        m->deactivate();
        const std::string log2 = logJoined();
        CHECK(contains(log2, "destroy:object/creature/player/shared_bothan_female.iff,destroy:object/creature/player/shared_bothan_male.iff,destroy:" + maleModel));
        CHECK_EQ(countOf(log2, "destroy:"), 3);
        CHECK(m->getAvatarMap().empty());
        CHECK(contains(log2, "paused") && contains(log2, "clear"));

        // Next without a species selected does not leave the screen
        list->SelectRow(-1);
        events().clear();
        m->OnButtonPressed(m->getButtonNext());
        CHECK(!contains(joined(), "transition:"));

        m->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        Helper::purgePool(true);
        Helper::remove();
    }

    // an ismale=true page leaves the gender alone and a template that cannot be created is reported
    void testCreationMisc()
    {
        std::printf("-- SwgCuiAvatarCreation constructor / failures\n");
        CWorld w;
        installLibraries(w);
        installHooks(w);
        Helper::install();
        UIPage *page = loadPage(creationDoc("true"), "cre");
        UIList *list = dynamic_cast<UIList *>(page->GetObjectFromPath("listSpecies"));
        makeSpecies(list);
        SwgCuiAvatarCreation *m = new SwgCuiAvatarCreation(*page);
        m->fetch();
        CHECK_EQ(m->getGender(), SwgCuiAvatarCreation::G_Male);
        CHECK_EQ(list->GetDataSource()->GetChildCount(), 3UL);        // no restriction hook answer: canCreateCharacter allows all (crc != 0)

        // a creature that cannot be created: the selection is dropped
        SwgCuiCreationHost::services().createCreature = [](const std::string &) -> void * { return nullptr; };
        m->activate();
        CHECK(m->getAvatar() == nullptr);
        CHECK_EQ(list->GetLastSelectedRow(), -1L);
        CHECK_EQ(m->getAvatarMap().size(), static_cast<size_t>(6));    // the failed loads leave null entries
        m->deactivate();
        m->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        Helper::purgePool(true);
        Helper::remove();
    }

    // =================================================================================================================================================
    // the protected members of the base, made reachable
    class Probe : public SwgCuiAvatarCustomize2
    {
    public:
        explicit Probe(UIPage &page) : SwgCuiAvatarCustomize2(page) {}
        using SwgCuiAvatarCustomizationBase::resetDefaults;
        using SwgCuiAvatarCustomizationBase::setCustomizationGroupNameVisible;
        using SwgCuiAvatarCustomizationBase::SetDisableSubPagesWhenNotSelected;
        using SwgCuiAvatarCustomizationBase::setIsCreation;
        using SwgCuiAvatarCustomizationBase::getGroup;

    protected:
        virtual ~Probe() {}
    };

    struct Screen
    {
        CWorld world;
        Probe *p;
        SwgCuiAvatarCustomize2 *m;
        Obj *player;
        UIPage *page;
        Screen() : p(nullptr), m(nullptr), player(nullptr), page(nullptr) {}
    };

    void setupScreen(Screen &s, bool customized)
    {
        installLibraries(s.world);
        installHooks(s.world);
        installCustomizationTables(s.world);
        if (!CustomizationManager::isInstalled())
            CustomizationManager::install();
        s.world.hairStyles = { "object/tangible/hair/human/hair_human_male_s01.iff", "object/tangible/hair/human/hair_human_male_s02.iff" };
        Helper::install();
        s.player = makeObj("object/creature/player/shared_human_male.iff");
        Helper::setCreature(s.player);
        Helper::setCreatureCustomized(customized);
        s.page = loadPage(customizeDoc(), "cust");
        s.p = new Probe(*s.page);
        s.m = s.p;
        s.m->fetch();
    }

    void teardownScreen(Screen &s)
    {
        s.m->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        Helper::purgePool(true);
        Helper::remove();
    }

    UISliderbar *slider(SwgCuiAvatarCustomize2 *m, bool horizontal, size_t i) { return (horizontal ? m->getMorphSlidersH() : m->getMorphSlidersV())[i]; }

    void testCustomizeBuild()
    {
        std::printf("-- SwgCuiAvatarCustomizationBase constructor / setObject / setGroup..\n");
        Screen s;
        setupScreen(s, true);
        SwgCuiAvatarCustomize2 *m = s.m;

        // the constructor: two colour pickers on the pages of the composite, the morph pages and sliders of the page, a data folder with the trailing '.'
        CHECK(m->getColorPicker(0) != nullptr && m->getColorPicker(1) != nullptr);
        CHECK_EQ(m->getMorphSliderPagesH().size(), static_cast<size_t>(3));
        CHECK_EQ(m->getMorphSlidersV().size(), static_cast<size_t>(3));
        CHECK_EQ(UN(m->getDataFolder()), std::string("ui_cust."));
        CHECK(contains(logJoined(), "zoomInTurn,autoZoomOut,paletteColumns:1,clear"));
        CHECK_EQ(m->getObjectViewer()->GetName(), std::string("viewer"));
        CHECK(!m->isActive());

        // setObject: the customization groups of the species, sorted by name, one tab each; the first tab is pressed
        cw()->log.clear();
        m->setObject(s.player, 3);
        const std::string log = logJoined();
        CHECK(contains(log, "clear,moodUi:" + s.player->templateName + ",resetRT:" + s.player->templateName + ",resetRT:,add:,move:" + s.player->templateName));
        CHECK(contains(log, "toObj,add:" + s.player->templateName + ",bone:root,compensate,dirty,force,zoom,unforce"));
        CHECK(contains(log, "loadHair:" + s.player->templateName + ":3"));
        CHECK_EQ(m->getCustomizationGroups().size(), static_cast<size_t>(3));
        CHECK_EQ(UN(m->getCustomizationGroups()[0].name), std::string("body"));
        CHECK_EQ(UN(m->getCustomizationGroups()[1].name), std::string("face"));
        CHECK_EQ(UN(m->getCustomizationGroups()[2].name), std::string("hair"));
        CHECK(m->getAllowBald());
        CHECK_EQ(m->getGroupButtons().size(), static_cast<size_t>(3));
        CHECK_EQ(m->getGroupButtons()[1]->GetName(), std::string("face"));
        CHECK(m->getGroupButtons()[0]->GetTextCapital() && !m->getGroupButtons()[1]->GetTextCapital());
        CHECK_EQ(m->peekGroup(), std::string("body"));
        CHECK(m->getCustomizationData() != nullptr);

        // group "body": the vertical morph "height" (scale, continuous: [0,100], value 10 * 0.5), the skin colour on the first picker, no hair page
        CHECK(m->getPageMorph()->IsVisible() && !m->getPageHair()->IsVisible() && m->getCompositeColorPicker()->IsVisible());
        CHECK(m->getMorphSliderPagesV()[0]->IsVisible() && !m->getMorphSliderPagesV()[1]->IsVisible());
        CHECK_EQ(m->getMorphSliderPagesV()[0]->GetName(), std::string("height"));
        CHECK_EQ(slider(m, false, 0)->GetUpperLimit(), 100L);
        CHECK_EQ(slider(m, false, 0)->GetValue(), 5L);
        CHECK(m->getColorPicker(0)->getPage().IsVisible() && !m->getColorPicker(1)->getPage().IsVisible());
        CHECK_EQ(m->getColorPicker(0)->getVariableName(), std::string("index_color_skin"));
        CHECK(contains(log, "bone:root,fit:1,compensate,yawTarget:1.5s,noAutoZoomOut,zoom,autoZoomOut"));

        // group "face": two horizontal morphs ("nose" is discrete with 4 steps: step 2 of [0,4]; "eyes" is continuous), no colours
        events().clear();
        cw()->log.clear();
        m->OnButtonPressed(m->getGroupButtons()[1]);
        CHECK_EQ(m->peekGroup(), std::string("face"));
        CHECK(m->getGroupButtons()[1]->GetTextCapital() && !m->getGroupButtons()[0]->GetTextCapital());
        CHECK(m->getMorphSliderPagesH()[0]->IsVisible() && m->getMorphSliderPagesH()[1]->IsVisible() && !m->getMorphSliderPagesH()[2]->IsVisible());
        CHECK_EQ(m->getMorphSliderPagesH()[0]->GetName(), std::string("nose"));
        CHECK_EQ(slider(m, true, 0)->GetUpperLimit(), 4L);
        CHECK_EQ(slider(m, true, 0)->GetValue(), 2L);
        CHECK_EQ(slider(m, true, 1)->GetUpperLimit(), 100L);
        CHECK_EQ(slider(m, true, 1)->GetValue(), 5L);
        CHECK(!m->getCompositeColorPicker()->IsVisible());
        CHECK(contains(logJoined(), "bone:head,fit:2.5,noCompensate,yawTarget:1.5s"));

        // group "hair": the hair page is shown and enabled, the hair colour is the linked one (var colour hair)
        m->OnButtonPressed(m->getGroupButtons()[2]);
        CHECK_EQ(m->peekGroup(), std::string("hair"));
        CHECK(m->getPageHair()->IsVisible() && !m->getPageMorph()->IsVisible());
        CHECK(m->getCompositeColorPicker()->IsVisible());

        // an unknown group: the pages are hidden (and the current group is the name that was asked for)
        m->OnButtonPressed(m->getGroupButtons()[0]);
        FoundationDebug::setThrowOnFatal(true);
        UIButton *bogus = new UIButton;
        bogus->SetName("bogus");
        m->getCompositeGroups()->AddChild(bogus);
        m->OnButtonPressed(bogus);
        CHECK_EQ(m->peekGroup(), std::string("bogus"));
        CHECK(!m->getPageHair()->IsVisible() && !m->getPageMorph()->IsVisible() && !m->getCompositeColorPicker()->IsVisible());

        teardownScreen(s);
    }

    void testNameMatching()
    {
        std::printf("-- group name matching\n");
        typedef SwgCuiAvatarCustomizationBase B;
        CHECK(B::nameMatches(Unicode::narrowToWide("Body"), "bODY"));
        CHECK(!B::nameMatches(Unicode::narrowToWide("Body"), "bod"));
        CHECK(!B::nameMatches(Unicode::narrowToWide(""), ""));              // an empty name never matches
        CHECK(!B::nameMatches(Unicode::narrowToWide("a"), ""));
        B::MorphParameterVector v(2);
        v[0].name = Unicode::narrowToWide("nose");
        v[1].name = Unicode::narrowToWide("Eyes");
        CHECK(B::findMorphParam("EYES", v) == &v[1]);
        CHECK(B::findMorphParam("mouth", v) == nullptr);
        CHECK_EQ(B::dataValueToFloat(3, 4.0f), 0.75f);
        CHECK_EQ(B::dataValueToFloat(1, 3.0f), static_cast<float>(1.0 / 3.0));
    }

    void testSliderAndMorph()
    {
        std::printf("-- sliders, hover and the morph update\n");
        Screen s;
        setupScreen(s, true);
        SwgCuiAvatarCustomize2 *m = s.m;
        CHECK(m->getHairVolumePage()->GetCellSize() == UISize(48, 32));    // the page's CellSize='48,32'
        m->activate();
        CHECK_EQ(m->peekGroup(), std::string("body"));
        // performActivate: the hair cells become square, as high as they are wide
        CHECK(m->getHairVolumePage()->GetCellSize() == UISize(48, 48));
        m->OnButtonPressed(m->getGroupButtons()[1]);                         // face

        // moving the discrete "nose" slider to step 3 of [0,4] asks for the value 3/4; the update applies it, takes it as the target and clears the request
        cw()->log.clear();
        slider(m, true, 0)->SetValue(3, true);
        CHECK_EQ(m->getMorphParameterModificationMap().size(), static_cast<size_t>(1));
        m->update(0.5f);
        CHECK(contains(logJoined(), "morph:nose=0.75"));
        CHECK(m->getMorphParameterModificationMap().empty());
        CHECK_EQ(m->getCustomizationGroups()[1].horizontal[0].target, 0.75f);
        CHECK(contains(joined(), "ready:AvatarCustomize"));
        CHECK(m->isTransitionFinished());

        // a continuous slider divides by the parameter's range even though its own range is 100: 50 / 10 = 5
        slider(m, true, 1)->SetValue(50, true);
        m->update(0.5f);
        CHECK(contains(logJoined(), "morph:eyes=5"));

        // hover: a morph page selects the parameter, leaving it clears; hovering something else keeps it
        m->OnHoverIn(m->getMorphSliderPagesH()[0]);
        CHECK(m->getCurMorphParameter() == &m->getCustomizationGroupsForTest()[1].horizontal[0]);
        m->OnHoverOut(m->getMorphSliderPagesH()[0]);
        CHECK(m->getCurMorphParameter() == nullptr);
        m->OnHoverIn(m->getMorphSliderPagesH()[2]);                          // a hidden page without a parameter: the search fails
        CHECK(m->getCurMorphParameter() == nullptr);

        // the camera follows the parameter when it is the last one modified: its own yaw if it has one and the option is on
        m->setYawOnCustomizationSelection(true);
        m->OnHoverIn(m->getMorphSliderPagesH()[0]);
        cw()->log.clear();
        slider(m, true, 0)->SetValue(1, true);
        m->update(0.5f);
        CHECK(contains(logJoined(), "morph:nose=0.25,yawTarget:0.5s"));

        // a scale parameter ("height" of the body group, 100 / 10 = 10) makes the view dirty: the camera is re-fitted unless it looks at the root
        m->OnButtonPressed(m->getGroupButtons()[0]);
        slider(m, false, 0)->SetValue(100, true);
        cw()->log.clear();
        m->update(0.5f);
        CHECK(contains(logJoined(), "morph:height=10,dirty,boneDirty,noAutoZoomOut,force,zoomInTurn,zoom,unforce,autoZoomOut"));

        m->deactivate();
        teardownScreen(s);
    }

    void testMorphInProgress()
    {
        std::printf("-- morphing\n");
        Screen s;
        setupScreen(s, true);
        SwgCuiAvatarCustomize2 *m = s.m;
        m->activate();
        m->update(0.1f);                                                     // the transition
        m->setMorphInProgress(true);
        s.world.incrementTargetResult = 2;
        cw()->log.clear();
        m->update(0.1f);
        CHECK_EQ(countOf(logJoined(), "increment:"), 3);                    // every group, in order
        CHECK(contains(logJoined(), "increment:body,increment:face,increment:hair"));
        CHECK(m->isMorphInProgress());
        s.world.incrementTargetResult = 0;
        m->update(0.1f);
        CHECK(!m->isMorphInProgress());
        // the sliders are refreshed from the current group's parameters while morphing
        m->deactivate();
        teardownScreen(s);
    }

    void testHair()
    {
        std::printf("-- hair styles\n");
        Screen s;
        setupScreen(s, true);
        SwgCuiAvatarCustomize2 *m = s.m;
        cw()->log.clear();
        m->activate();
        UIVolumePage *hv = m->getHairVolumePage();
        // the bald style and the two hairs the species offers; the bald one is selected, the hairs belong to the screen
        CHECK_EQ(hv->GetChildCount(), 3UL);
        CHECK_EQ(m->getHairStyleVector().size(), static_cast<size_t>(2));
        CHECK_EQ(m->getOwnedHairSet().size(), static_cast<size_t>(2));
        CHECK(contains(logJoined(), "createObject:object/tangible/hair/human/hair_human_male_s01.iff,netId:object/tangible/hair/human/hair_human_male_s01.iff,baselines:object/tangible/hair/human/hair_human_male_s01.iff"));
        CHECK(contains(logJoined(), "center"));
        CHECK(hv->GetLastSelectedChild() == hv->FindCell(0));
        CHECK(s.player->slots.find("hair") == s.player->slots.end());

        // choosing the first hair puts it on the avatar and takes it out of the owned set.  (The bald widget has no object, so findViewer(page, null) answers it: the
        // original inserts the null "old hair" into the owned set, which is why a null entry stays in the set)
        Obj *hairA = nullptr;
        for (std::set<void *>::const_iterator i = m->getOwnedHairSet().begin(); i != m->getOwnedHairSet().end(); ++i)
            if (O(*i)->templateName.find("s01") != std::string::npos)
                hairA = O(*i);
        CHECK(hairA != nullptr);
        cw()->log.clear();
        hv->SetSelectionIndex(1);
        CHECK(s.player->slots["hair"] == hairA);
        CHECK(contains(logJoined(), "slotAdd:" + hairA->templateName + ":3"));
        CHECK_EQ(m->getOwnedHairSet().size(), static_cast<size_t>(2));          // the other hair and the null entry
        CHECK(m->getOwnedHairSet().count(nullptr) == 1 && m->getOwnedHairSet().count(hairA) == 0);

        // choosing the second takes the first off again (it is on a hair widget, so the screen keeps it) and the customization is linked
        cw()->log.clear();
        hv->SetSelectionIndex(2);
        CHECK(s.player->slots["hair"] != hairA);
        const std::string log = logJoined();
        CHECK(contains(log, "slotRemove:" + hairA->templateName));
        CHECK(contains(log, "alter:" + hairA->templateName + ":1,conclude:" + hairA->templateName));
        CHECK(contains(log, "alter:" + s.player->templateName + ":0,conclude:" + s.player->templateName));
        CHECK_EQ(m->getOwnedHairSet().size(), static_cast<size_t>(2));          // the null entry and the first hair
        CHECK(m->getOwnedHairSet().count(hairA) == 1);
        CHECK(!hairA->destroyed);
        CHECK(countOf(log, "destroy:") == 0);

        // the hair colour of the hair group follows the hair that is worn: the second picker stays hidden
        m->OnButtonPressed(m->getGroupButtons()[2]);
        CHECK(m->getColorPicker(0)->getPage().IsVisible());

        // bald again: the worn hair is not destroyed because its widget keeps it
        cw()->log.clear();
        hv->SetSelectionIndex(0);
        CHECK(s.player->slots.find("hair") == s.player->slots.end());
        CHECK_EQ(m->getOwnedHairSet().size(), static_cast<size_t>(2));

        // deactivation destroys the hair the screen owns
        cw()->log.clear();
        m->deactivate();
        CHECK_EQ(countOf(logJoined(), "destroy:"), 2);
        CHECK(m->getOwnedHairSet().empty());
        teardownScreen(s);
    }

    void testRandomize()
    {
        std::printf("-- randomize\n");
        Screen s;
        setupScreen(s, false);
        SwgCuiAvatarCustomize2 *m = s.m;
        Random::setSeed(99);
        RandomGenerator shadow(99);
        cw()->log.clear();
        m->activate();                                                       // not customized yet: randomize(all), then the hair selection callback
        CHECK(Helper::getCreatureCustomized());
        CHECK(contains(logJoined(), "sound:button_random"));
        CHECK_EQ(s.world.groupHooks.size(), static_cast<size_t>(3));
        CHECK(s.world.groupHooks[0] == std::make_pair(std::string("body"), std::string("all")));
        CHECK(s.world.groupHooks[2].first == "hair");
        CHECK(m->isMorphInProgress());

        // the draws in the order of the original: group body (colour index of the skin variable), group hair (hair style)
        // body: skin is randomizable -> random() % 6 (the palette has 8 entries, the palette_columns row of "pn_skin" allows 6 indexes)
        const int skin = shadow.random() % 6;
        PaletteColorCustomizationVariable *skinVar = dynamic_cast<PaletteColorCustomizationVariable *>(s.player->cd->findVariable("/private/index_color_skin"));
        CHECK(skinVar != nullptr);
        CHECK_EQ(skinVar->getValue(), skin);
        // hair: the style index is random() % (children + 1); the colour of the hair group is the hair's (isVarColorHair), randomized onto the hair objects
        const int style = shadow.random() % (3 + 1);
        CHECK(m->getHairVolumePage()->GetChildCount() == 3);
        if (style < 3)
            CHECK_EQ(m->getHairVolumePage()->GetLastSelectedIndex(), style);
        // the hair group's colour is linked to "index_color_1": after the groups the hair colours are randomized once (a private variable is set on every hair object)
        const int hairColor = shadow.random() % 6;
        int checkedHairs = 0;
        for (size_t i = 0; i < s.world.objs.size(); ++i)
            if (s.world.objs[i]->templateName.find("hair_human_male") != std::string::npos)
            {
                PaletteColorCustomizationVariable *v = dynamic_cast<PaletteColorCustomizationVariable *>(s.world.objs[i]->cd->findVariable("/private/index_color_1"));
                CHECK(v != nullptr);
                if (v)
                    CHECK_EQ(v->getValue(), hairColor);
                ++checkedHairs;
            }
        CHECK_EQ(checkedHairs, 2);

        // "randomize current group" (all = false) only touches the group that is shown and asks the group to randomize as a group
        s.world.groupHooks.clear();
        m->OnButtonPressed(m->getGroupButtons()[1]);                         // face
        m->OnButtonPressed(m->getButtonRandom());
        CHECK_EQ(s.world.groupHooks.size(), static_cast<size_t>(1));
        CHECK(s.world.groupHooks[0] == std::make_pair(std::string("face"), std::string("group")));
        m->OnButtonPressed(m->getButtonRandomAll());
        CHECK_EQ(s.world.groupHooks.size(), static_cast<size_t>(4));

        m->deactivate();
        teardownScreen(s);
    }

    void testCustomize2Flow()
    {
        std::printf("-- SwgCuiAvatarCustomize2..\n");
        Screen s;
        setupScreen(s, true);
        SwgCuiAvatarCustomize2 *m = s.m;
        CHECK(m->getButtonNext() && m->getButtonPrev() && m->getButtonRandom() && m->getButtonRandomAll());
        events().clear();
        m->activate();
        // activation: the helper's creature on the viewer, the colour pickers sized to the palette values of the hook (4 columns, indexes up to 5)
        CHECK(m->getObject() == s.player);
        CHECK(!SwgCuiAvatarCustomize2::purgePoolOnDeactivate() && !SwgCuiAvatarCustomize2::purgeExtraPoolMembersOnDeactivate());
        CHECK_EQ(m->getColorPicker(0)->getRangeMax(), 5);
        CHECK(m->getPointerInputActive() && m->getKeyboardInputActive() && !m->getInputToggleActive());

        // Next: the profession screen
        events().clear();
        m->OnButtonPressed(m->getButtonNext());
        CHECK(contains(joined(), "transition:AvatarCustomize>AvatarSetupProf"));

        // Back asks first (no message box page here, so nothing is shown); the answer yes purges the pool on deactivation and goes back to the species screen
        events().clear();
        m->OnButtonPressed(m->getButtonPrev());
        CHECK(!contains(joined(), "transition:"));
        SwgCuiAvatarCustomize2::applyConfirmCancelAnswer(false);
        CHECK(!SwgCuiAvatarCustomize2::purgePoolOnDeactivate());
        SwgCuiAvatarCustomize2::applyConfirmCancelAnswer(true);
        CHECK(SwgCuiAvatarCustomize2::purgePoolOnDeactivate());
        CHECK(contains(joined(), "transition:AvatarCustomize>AvatarCreation"));

        cw()->log.clear();
        m->deactivate();
        CHECK(!SwgCuiAvatarCustomize2::purgePoolOnDeactivate());
        CHECK(Helper::getPoolSize() == 0);
        CHECK(!m->getPointerInputActive());
        CHECK(!m->getKeyboardInputActive());
        CHECK(!m->getInputToggleActive());                                    // performDeactivate sets it, CuiMediator::deactivate clears it at its end
        teardownScreen(s);
    }

    void testResetAndSetters()
    {
        std::printf("-- resetDefaults and the setters\n");
        Screen s;
        setupScreen(s, true);
        Probe *p = s.p;
        p->activate();
        p->OnButtonPressed(p->getGroupButtons()[1]);                          // face: "nose" (discrete, 4 steps) and "eyes", both at 0.5
        CHECK_EQ(slider(p, true, 0)->GetValue(), 2L);
        CHECK_EQ(slider(p, true, 1)->GetValue(), 5L);

        // reset: every parameter of every group goes back to its default (0.25), then the group is shown again
        p->resetDefaults();
        for (size_t g = 0; g < p->getCustomizationGroups().size(); ++g)
        {
            const Group &group = p->getCustomizationGroups()[g];
            for (size_t i = 0; i < group.horizontal.size(); ++i)
                CHECK_EQ(group.horizontal[i].current, 0.25f);
            for (size_t i = 0; i < group.vertical.size(); ++i)
                CHECK_EQ(group.vertical[i].current, 0.25f);
        }
        CHECK_EQ(p->getGroup(), std::string("face"));
        CHECK_EQ(slider(p, true, 0)->GetValue(), 1L);                         // (int)(0.25 * 5)
        CHECK_EQ(slider(p, true, 1)->GetValue(), 2L);                         // (int)(10 * 0.25)

        // the name of the group can be shown above the pages
        CHECK(!p->getCustomizationGroupNameVisible());
        p->setCustomizationGroupNameVisible(true);
        p->OnButtonPressed(p->getGroupButtons()[0]);
        CHECK(p->getTextCurrentGroup()->IsVisible());
        CHECK_EQ(N(p->getTextCurrentGroup()->GetLocalText()), std::string("body"));

        // sub pages that are not selected can be disabled instead of hidden
        p->SetDisableSubPagesWhenNotSelected(true);
        CHECK(p->getDisableSubPagesWhenNotSelected());
        p->OnButtonPressed(p->getGroupButtons()[2]);                          // hair
        CHECK(p->getPageHair()->IsVisible() && p->getPageHair()->HasAttribute(UIWidget::BF_Enabled));
        p->OnButtonPressed(p->getGroupButtons()[0]);                          // body: the hair page stays but is disabled
        CHECK(p->getPageHair()->IsVisible() && !p->getPageHair()->HasAttribute(UIWidget::BF_Enabled));
        p->OnButtonPressed(p->getGroupButtons()[1]);                          // face: no colours, the (kept) colour composite is not hidden either
        CHECK(p->getCompositeColorPicker() != nullptr);

        p->setIsCreation(false);
        CHECK(!p->getCreation());
        p->deactivate();
        teardownScreen(s);
    }

    void testSetup()
    {
        std::printf("-- mediator registrations\n");
        CuiMediatorFactory::install();
        SwgCuiCreationSetup::installMediators();
        CuiMediatorFactory::ConstructorBase *c = CuiMediatorFactory::findConstructor("AvatarCreation");
        CHECK(c != nullptr && c->getPath() == "/AvCre" && !c->isDuplicateOnly());
        CHECK(c && std::string(c->getTypeId().name()).find("SwgCuiAvatarCreation") != std::string::npos);
        c = CuiMediatorFactory::findConstructor("AvatarCustomize");
        CHECK(c != nullptr && c->getPath() == "/AvCust" && !c->isDuplicateOnly());
        CHECK(c && std::string(c->getTypeId().name()).find("SwgCuiAvatarCustomize2") != std::string::npos);
        CuiMediatorFactory::remove();
    }
}

namespace
{
    void reportSink(int flags, const char *text)
    {
        if (flags == FoundationDebug::RF_fatal)
            std::printf("   [FATAL] %s", text);
    }

    template <class F> void run(const char *name, F test)
    {
        try
        {
            test();
        }
        catch (const FatalException &e)
        {
            ++TestHarness::failures();
            std::printf("FAIL %s: Fatal: %s\n", name, e.what());
        }
        catch (const std::exception &e)
        {
            ++TestHarness::failures();
            std::printf("FAIL %s: exception: %s\n", name, e.what());
        }
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(reportSink);
    FoundationDebug::setThrowOnFatal(true);
    run("creation", testCreation);
    run("creationMisc", testCreationMisc);
    run("customizeBuild", testCustomizeBuild);
    run("nameMatching", testNameMatching);
    run("sliderAndMorph", testSliderAndMorph);
    run("morphInProgress", testMorphInProgress);
    run("hair", testHair);
    run("randomize", testRandomize);
    run("customize2Flow", testCustomize2Flow);
    run("resetAndSetters", testResetAndSetters);
    run("setup", testSetup);
    SwgCuiCreationHost::reset();
    SwgCuiLoginHost::reset();
    SwgCuiCustomizationHost::reset();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
