// w9_15_travel_unit_test -- SwgCuiTicketPurchase (the travel terminal window), CuiPopupHelp / CuiPopupHelpData and SwgCuiTravelSetup.
// Expectations are derived BY HAND from the behaviour of the original client; no client install is needed (the pages are built from text, the travel table is
// synthetic).
#include "TestHarness.h"
#include "TravelTestSupport.h"

#include "Crc.h"
#include "CuiMediatorFactory.h"
#include "CuiPopupHelp.h"
#include "CuiPopupHelpData.h"
#include "CuiPreferences.h"
#include "Emitter.h"
#include "Fatal.h"
#include "Message.h"
#include "MessageManager.h"
#include "MiscServerClientMessages.h"
#include "SwgCuiTicketPurchase.h"
#include "SwgCuiToolbarHost.h"
#include "SwgCuiTravelSetup.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UIManager.h"
#include "UIMessage.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <set>

using namespace TravelTest;

namespace
{
    typedef SwgCuiTicketPurchase TP;

    // a mediator that only exists to be the owner of popup help balloons
    class OwnerMediator : public CuiMediator
    {
    public:
        explicit OwnerMediator(UIPage &page) : CuiMediator("OwnerMediator", page) {}
        virtual ~OwnerMediator() {}
    };

    bool reported(const char *needle)
    {
        const std::set<std::string> &all = UIManager::unimplementedReports();
        for (std::set<std::string>::const_iterator i = all.begin(); i != all.end(); ++i)
            if (i->find(needle) != std::string::npos)
                return true;
        return false;
    }

    // ================================================================================================================================ CuiPopupHelpData
    void testPopupHelpData()
    {
        std::printf("-- CuiPopupHelpData\n");
        // the four names in the order nw ne sw se, exact (case sensitive), anything else 4
        CHECK_EQ(CuiPopupHelpData::findPositionByName("nw"), CuiPopupHelpData::DP_nw);
        CHECK_EQ(CuiPopupHelpData::findPositionByName("ne"), CuiPopupHelpData::DP_ne);
        CHECK_EQ(CuiPopupHelpData::findPositionByName("sw"), CuiPopupHelpData::DP_sw);
        CHECK_EQ(CuiPopupHelpData::findPositionByName("se"), CuiPopupHelpData::DP_se);
        CHECK_EQ(static_cast<int>(CuiPopupHelpData::findPositionByName("NW")), 4);
        CHECK_EQ(static_cast<int>(CuiPopupHelpData::findPositionByName("")), 4);
        CHECK_EQ(static_cast<int>(CuiPopupHelpData::findPositionByName("nwe")), 4);
        CHECK_EQ(static_cast<int>(CuiPopupHelpData::findPositionByName("n")), 4);
        CHECK(CuiPopupHelpData::DesiredPositionNames::nw == "nw" && CuiPopupHelpData::DesiredPositionNames::se == "se");

        // empty strings, desiredPosition nw
        CuiPopupHelpData empty;
        CHECK(empty.widgetPath.empty() && empty.localText.empty() && empty.scriptPre.empty() && empty.scriptPost.empty());
        CHECK_EQ(empty.desiredPosition, CuiPopupHelpData::DP_nw);

        // Widget, LocalText (else Text), DesiredPosition, ScriptPre, ScriptPost
        UIData &data = *new UIData;                                                // (UIData's destructor is protected: the test keeps the object)
        data.SetProperty(UILowerString("Widget"), W("pageBar.button"));
        data.SetProperty(UILowerString("Text"), W("plain text"));
        data.SetProperty(UILowerString("DesiredPosition"), W("se"));
        data.SetProperty(UILowerString("ScriptPre"), W("pre"));
        data.SetProperty(UILowerString("ScriptPost"), W("post"));
        CuiPopupHelpData fromText(data);
        CHECK(fromText.widgetPath == "pageBar.button" && N(fromText.localText) == "plain text" && fromText.desiredPosition == CuiPopupHelpData::DP_se);
        CHECK(N(fromText.scriptPre) == "pre" && N(fromText.scriptPost) == "post");
        data.SetProperty(UILowerString("LocalText"), W("local text"));            // LocalText wins over Text
        CuiPopupHelpData fromLocal(data);
        CHECK(N(fromLocal.localText) == "local text");
        data.SetProperty(UILowerString("DesiredPosition"), W("up"));              // an unknown name is stored as 4 (not a corner)
        CuiPopupHelpData unknown(data);
        CHECK_EQ(static_cast<int>(unknown.desiredPosition), 4);
        UIData &bare = *new UIData;                                                 // nothing set: defaults, no complaint
        CuiPopupHelpData fromBare(bare);
        CHECK(fromBare.widgetPath.empty() && fromBare.localText.empty() && fromBare.desiredPosition == CuiPopupHelpData::DP_nw);
    }

    // ================================================================================================================================ CuiPopupHelp placement
    // the target's world rectangle is (300,250,380,290): centre (340,270), a quarter of 80 x 40 is 20 x 10 (at most 32); the balloon is 120 x 60 in a parent of 800 x 600
    void check(const char *what, const CuiPopupHelp::Placement &p, bool fits, int next, int l, int t, int r, int b)
    {
        const bool ok = p.fits == fits && p.next == next && p.rect.left == l && p.rect.top == t && p.rect.right == r && p.rect.bottom == b;
        CHECK(ok);
        if (!ok)
            std::printf("   %s: got fits=%d next=%d rect=(%d,%d,%d,%d), want fits=%d next=%d rect=(%d,%d,%d,%d)\n", what, p.fits ? 1 : 0, p.next, static_cast<int>(p.rect.left),
                        static_cast<int>(p.rect.top), static_cast<int>(p.rect.right), static_cast<int>(p.rect.bottom), fits ? 1 : 0, next, l, t, r, b);
    }

    void testPlacement()
    {
        std::printf("-- CuiPopupHelp placement rule\n");
        const UISize parent(800, 600), size(120, 60);
        const UIRect target(300, 250, 380, 290);
        // nw: (300 - 120 + 20, 250 - 60 + 10) = (200, 200); right 320 is left of the centre 340 and the bottom 260 above 270: it fits
        check("nw", CuiPopupHelp::computePlacement(0, parent, size, target), true, 0, 200, 200, 320, 260);
        // ne: (380 - 20, 200) = (360, 200)
        check("ne", CuiPopupHelp::computePlacement(1, parent, size, target), true, 1, 360, 200, 480, 260);
        // sw: (200, 250 + 40 - 10) = (200, 280): top 280 is below the centre 270
        check("sw", CuiPopupHelp::computePlacement(2, parent, size, target), true, 2, 200, 280, 320, 340);
        // se: (360, 290 - 10) = (360, 280)
        check("se", CuiPopupHelp::computePlacement(3, parent, size, target), true, 3, 360, 280, 480, 340);

        // a target in the top left corner: nw is pushed to (0,0): the balloon covers the target's centre, the neighbour tried next is se
        check("nw pushed", CuiPopupHelp::computePlacement(0, parent, size, UIRect(10, 10, 90, 50)), false, 3, 0, 0, 120, 60);
        check("se beside", CuiPopupHelp::computePlacement(3, parent, size, UIRect(10, 10, 90, 50)), true, 3, 70, 40, 190, 100);
        // a target at the right edge: ne is pushed into the parent (680 .. 800), covers the centre from above: next nw; se likewise next sw
        check("ne right edge", CuiPopupHelp::computePlacement(1, parent, size, UIRect(700, 100, 790, 140)), false, 0, 680, 50, 800, 110);
        check("se right edge", CuiPopupHelp::computePlacement(3, parent, size, UIRect(700, 100, 790, 140)), false, 2, 680, 130, 800, 190);
        // a target at the bottom: sw is pushed up into the parent (540 .. 600), above the centre: next nw
        check("sw bottom", CuiPopupHelp::computePlacement(2, parent, size, UIRect(300, 560, 380, 600)), false, 0, 200, 540, 320, 600);
        // a number that is not a corner: nothing fits, the rectangle stays at the origin
        check("corner 4", CuiPopupHelp::computePlacement(4, parent, size, target), false, 0, 0, 0, 120, 60);
        // the margin is a quarter of the target, at most 32: a 400 x 400 target uses 32 x 32 (nw: 100 - 120 + 32 = 12, 100 - 60 + 32 = 72); the centre is (300, 300)
        check("margin 32", CuiPopupHelp::computePlacement(0, parent, size, UIRect(100, 100, 500, 500)), true, 0, 12, 72, 132, 132);
    }

    // ================================================================================================================================ CuiPopupHelp window
    const char *const kHelpDoc =
        "<Page Name='top' Size='800,600'>"
        "<Page Name='owner' Size='500,400' Location='100,100'><Data Name='CodeData'/><Button Name='target' Location='200,150' Size='80,40'/></Page>"
        "<Page Name='help' Size='120,60'><Data Name='CodeData'/><Text Name='text' Size='100,30'/><Button Name='buttonNext'/>"
        "<Page Name='ptrSW'/><Page Name='ptrSE'/><Page Name='ptrNW'/><Page Name='ptrNE'/></Page>"
        "</Page>";
    const char *const kHelpNoNextDoc =
        "<Page Name='top' Size='800,600'><Page Name='help' Size='120,60'><Data Name='CodeData'/><Text Name='text' Size='100,30'/>"
        "<Page Name='ptrSW'/><Page Name='ptrSE'/><Page Name='ptrNW'/><Page Name='ptrNE'/></Page></Page>";

    void testPopupHelpWindow()
    {
        std::printf("-- CuiPopupHelp\n");
        UIManager::clearUnimplementedReports();
        const int before = CuiPopupHelp::getPopupCount();
        UIPage *top = loadPage(kHelpDoc, nullptr);
        UIPage *owner = top ? dynamic_cast<UIPage *>(top->GetObjectFromPath("owner")) : nullptr;
        UIPage *helpPage = top ? dynamic_cast<UIPage *>(top->GetObjectFromPath("help")) : nullptr;
        CHECK(owner && helpPage);
        if (!owner || !helpPage)
            return;

        CuiPopupHelp *help = new CuiPopupHelp(*helpPage);
        help->fetch();
        CHECK_EQ(CuiPopupHelp::getPopupCount(), before + 1);
        CHECK(help->getMediatorDebugName() == "CuiPopupHelp_" + std::to_string(before + 1));
        CHECK(help->getButtonNext() && help->getPointerSW() && help->getPointerSE() && help->getPointerNW() && help->getPointerNE() && help->getText());
        CHECK(help->isCloseable() && !help->getOkNext() && !help->getForceClose() && help->getTarget() == nullptr);
        CHECK_EQ(help->getDesiredPosition(), static_cast<int>(CuiPopupHelpData::DP_nw));
        CHECK(help->getText()->GetFlags() & UIText::F_PreLocalized);

        // setData
        OwnerMediator *ownerMediator = new OwnerMediator(*owner);
        ownerMediator->fetch();
        CuiPopupHelpData data;
        data.widgetPath = "target";
        data.localText = W("Press the button");
        data.desiredPosition = CuiPopupHelpData::DP_ne;
        UIManager::gUIManager().SetScriptEngineEnabled(true);
        data.scriptPre = W("pre_result=2+3");
        data.scriptPost = W("post_result=pre_result+2");
        CHECK(help->setData(*ownerMediator, data));
        CHECK(help->getParentMediator() == ownerMediator && help->getDesiredPosition() == 1);
        CHECK(help->getTarget() && help->getTarget()->GetName() == "target");
        CHECK(N(help->getText()->GetLocalText()) == "Press the button" && N(help->getScriptPost()) == "post_result=pre_result+2");
        UIString result;
        CHECK(owner->GetProperty(UILowerString("pre_result"), result) && N(result)=="5.00");

        // activation positions the balloon: the target's world rectangle is (300,250,380,290); ne fits at (360,200)-(480,260) -> the pointer SW is shown
        helpPage->SetSize(UISize(120, 60));
        help->activate();                                                          // performActivate: autoPosition, forceClose := false, updating
        CHECK(help->isActive() && help->isUpdating());
        CHECK(helpPage->GetRect().left == 360 && helpPage->GetRect().top == 200 && helpPage->GetRect().right == 480 && helpPage->GetRect().bottom == 260);
        CHECK(help->getPointerSW()->IsVisible() && !help->getPointerSE()->IsVisible() && !help->getPointerNW()->IsVisible() && !help->getPointerNE()->IsVisible());

        // the target moves into the top left corner: nw does not fit (next se), se fits -> the balloon moves to (70,40) and the pointer NW is shown
        UIWidget *targetWidget = help->getTarget();
        owner->SetLocation(UIPoint(0, 0));
        targetWidget->SetLocation(UIPoint(10, 10));
        targetWidget->SetSize(UISize(80, 40));
        CHECK(targetWidget->GetWorldRect().left == 10 && targetWidget->GetWorldRect().bottom == 50);
        help->setData(*ownerMediator, data);                                       // desired ne again: ne is tried first
        help->autoPosition();
        // ne: left = 90 - 20 = 70, top = 10 - 60 + 10 = -40 -> 0; left(70) is right of the centre 50, bottom 60 is below the centre 30: next se; se: (70,40) fits
        CHECK(helpPage->GetRect().left == 70 && helpPage->GetRect().top == 40 && helpPage->GetRect().right == 190 && helpPage->GetRect().bottom == 100);
        CHECK(help->getPointerNW()->IsVisible() && !help->getPointerSW()->IsVisible() && !help->getPointerSE()->IsVisible() && !help->getPointerNE()->IsVisible());

        // close: forceClose set -> cleared, false; active without a popup of the owner -> false; the openNextFrame bit is removed
        help->setForceClose(true);
        CHECK(help->getForceClose());
        CHECK(!help->close());
        CHECK(!help->getForceClose());
        CHECK(!help->close());                                                     // active: the owner is told (it is not showing this balloon, so nothing happens there)
        CHECK(owner->GetProperty(UILowerString("post_result"), result) && N(result)=="7.00");
        CHECK(help->isActive());

        // OnButtonPressed: "next" sets okNext and closes through the workspace
        FakeWorkspace workspace;
        workspace.page = top;
        help->setContainingWorkspace(&workspace);
        help->OnButtonPressed(help->getText());                                    // not the button
        CHECK(!help->getOkNext() && workspace.closes == 0);
        help->OnButtonPressed(help->getButtonNext());
        CHECK(help->getOkNext() && workspace.closes == 1);
        // forceNext: okNext := true, activate, close through the workspace
        help->deactivate();
        CHECK(!help->isActive());
        CHECK(!help->isUpdating());                                                // performDeactivate
        CuiPopupHelp *second = nullptr;
        {
            UIPage *top2 = loadPage(kHelpDoc, nullptr);
            second = new CuiPopupHelp(*dynamic_cast<UIPage *>(top2->GetObjectFromPath("help")));
            second->fetch();
            second->setContainingWorkspace(&workspace);
            second->forceNext();
            CHECK(second->getOkNext() && second->isActive() && workspace.closes == 2);
            second->setContainingWorkspace(nullptr);
            second->deactivate();
            second->release();
        }

        // a target path that does not exist: a warning, no target
        CuiPopupHelpData bad;
        bad.widgetPath = "nothing.here";
        bad.localText = W("x");
        bad.scriptPre = W("pre-script");
        CHECK(help->setData(*ownerMediator, bad));
        CHECK(help->getTarget() == nullptr);
        UIManager::gUIManager().SetScriptEngineEnabled(false);
        help->activate();                                                           // no target: autoPosition does nothing, no crash
        help->setContainingWorkspace(nullptr);
        help->deactivate();

        help->release();
        ownerMediator->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);

        // buttonNext is optional (passes optional = 1)
        UIPage *topNoNext = loadPage(kHelpNoNextDoc, nullptr);
        CuiPopupHelp *noNext = new CuiPopupHelp(*dynamic_cast<UIPage *>(topNoNext->GetObjectFromPath("help")));
        noNext->fetch();
        CHECK(noNext->getButtonNext() == nullptr);
        noNext->OnButtonPressed(nullptr);                                           // context == buttonNext == nullptr -> okNext := true (the original compares the pointers)
        noNext->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    // the host seams CuiMediator calls
    void testPopupHelpSeams()
    {
        std::printf("-- CuiPopupHelp host seams\n");
        CuiMediatorHost::reset();
        CuiPopupHelp::installHostSeams();
        CuiMediatorHost::Services &s = CuiMediatorHost::services();
        CHECK(s.popupHelpSetData && s.popupHelpAutoPosition && s.popupHelpSetForceClose);

        UIPage *top = loadPage(kHelpDoc, nullptr);
        UIPage *owner = dynamic_cast<UIPage *>(top->GetObjectFromPath("owner"));
        UIPage *helpPage = dynamic_cast<UIPage *>(top->GetObjectFromPath("help"));
        CuiPopupHelp *help = new CuiPopupHelp(*helpPage);
        help->fetch();
        OwnerMediator *ownerMediator = new OwnerMediator(*owner);
        ownerMediator->fetch();

        UIData &entry = *new UIData;
        entry.SetName("d0");
        entry.SetProperty(UILowerString("Widget"), W("target"));
        entry.SetProperty(UILowerString("LocalText"), W("hello"));
        entry.SetProperty(UILowerString("DesiredPosition"), W("sw"));
        s.popupHelpSetData(*help, *ownerMediator, entry);
        CHECK(help->getTarget() != nullptr && help->getDesiredPosition() == 2 && N(help->getText()->GetLocalText()) == "hello");
        s.popupHelpSetForceClose(*help, true);
        CHECK(help->getForceClose());
        s.popupHelpSetForceClose(*help, false);
        CHECK(!help->getForceClose());
        helpPage->SetSize(UISize(120, 60));
        s.popupHelpAutoPosition(*help);                                             // sw fits at (200,280)
        CHECK(helpPage->GetRect().left == 200 && helpPage->GetRect().top == 280);

        // an entry that is not a UIData and a mediator that is not a popup are ignored
        UIPage &notData = *new UIPage;
        s.popupHelpSetData(*ownerMediator, *ownerMediator, entry);                  // not a CuiPopupHelp: nothing happens
        s.popupHelpSetData(*help, *ownerMediator, notData);
        CHECK(help->getDesiredPosition() == 2);

        help->release();
        ownerMediator->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CuiMediatorHost::reset();
    }

    // ================================================================================================================================ SwgCuiTicketPurchase
    // point i sits at (x[i], 0, z[i]); without lists every point is at the origin
    PlanetTravelPointListResponse response(const std::string &planet, const std::vector<std::string> &names, const std::vector<int> &costs, const std::vector<bool> &inter,
                                           const std::vector<float> &x = std::vector<float>(), const std::vector<float> &z = std::vector<float>())
    {
        std::vector<NetworkVector> points;
        for (size_t i = 0; i < names.size(); ++i)
        {
            NetworkVector v;
            v.x = i < x.size() ? x[i] : 0.0f;
            v.y = 0.0f;
            v.z = i < z.size() ? z[i] : 0.0f;
            points.push_back(v);
        }
        return PlanetTravelPointListResponse(planet, names, points, std::vector<int32_t>(costs.begin(), costs.end()), inter);
    }
    std::vector<float> F(float a, float b = 0.0f, float c = 0.0f)
    {
        std::vector<float> v;
        v.push_back(a);
        v.push_back(b);
        v.push_back(c);
        return v;
    }

    std::vector<std::string> V(const char *a, const char *b = nullptr, const char *c = nullptr)
    {
        std::vector<std::string> v;
        v.push_back(a);
        if (b)
            v.push_back(b);
        if (c)
            v.push_back(c);
        return v;
    }
    std::vector<int> I(int a, int b = -1, int c = -1)
    {
        std::vector<int> v;
        v.push_back(a);
        if (b >= 0)
            v.push_back(b);
        if (c >= 0)
            v.push_back(c);
        return v;
    }
    std::vector<bool> B(bool a, bool b = false, bool c = false, int n = 3)
    {
        std::vector<bool> v;
        v.push_back(a);
        if (n > 1)
            v.push_back(b);
        if (n > 2)
            v.push_back(c);
        return v;
    }

    std::vector<std::string> rows(UIComboBox &combo)
    {
        std::vector<std::string> out;
        const int count = combo.GetItemCount();
        for (int i = 0; i < count; ++i)
        {
            const UIData *d = combo.GetDataAtIndex(i);
            std::string t;
            if (d)
                d->GetPropertyNarrow(UIList::DataProperties::TEXT, t);
            out.push_back(t);
        }
        return out;
    }

    void installTable()
    {
        std::vector<std::string> planets;
        planets.push_back("corellia");
        planets.push_back("naboo");
        planets.push_back("tatooine");
        std::vector<std::vector<int> > fares(3, std::vector<int>(3, 0));
        fares[0][1] = fares[1][0] = 50;           // corellia - naboo
        fares[0][2] = fares[2][0] = 70;           // corellia - tatooine
        fares[1][2] = fares[2][1] = 90;           // naboo - tatooine
        fares[2][2] = 10;                         // tatooine - tatooine (a route within the planet; the diagonal of the other rows is 0 = none)
        loadTravelTable(planets, fares);
    }

    void testTicketStatics()
    {
        std::printf("-- SwgCuiTicketPurchase helpers\n");
        CHECK(TP::spaceToUnderscore("Mos Eisley") == "Mos_Eisley");
        CHECK(TP::spaceToUnderscore("a b  c") == "a_b__c");
        CHECK(TP::spaceToUnderscore("") == "" && TP::spaceToUnderscore("none") == "none");
        CHECK(TP::intToString(0) == "0" && TP::intToString(-17) == "-17" && TP::intToString(123456) == "123456");

        installTable();
        CHECK_EQ(TravelManager::getNumberOfPlanets(), 3);
        int cost = 0;
        CHECK(TravelManager::getPlanetSingleHopCost("naboo", "corellia", cost) && cost == 50);
        CHECK(TravelManager::getPlanetSingleHopCost("tatooine", "naboo", cost) && cost == 90);
        CHECK(!TravelManager::getPlanetSingleHopCost("naboo", "naboo", cost));        // a zero fare is no route
        CHECK(TravelManager::getPlanetSingleHopCost("tatooine", "tatooine", cost) && cost == 10);

        TP::OfflineAnswer answer;
        CHECK(!TP::computeOfflineAnswer(3, 1000.0f, answer) && !TP::computeOfflineAnswer(-1, 1000.0f, answer));
        CHECK(TP::computeOfflineAnswer(1, 1000.0f, answer));
        CHECK(answer.planetName == "naboo" && answer.names.size() == 4 && answer.points.size() == 4 && answer.costs.size() == 4 && answer.interplanetary.size() == 4);
        CHECK(answer.names[0] == "naboo_point1" && answer.names[1] == "naboo_point 2" && answer.names[2] == "naboo_point3" && answer.names[3] == "naboo_point 4");
        CHECK(answer.points[0].x == 250.0f && answer.points[0].z == 250.0f && answer.points[1].x == -250.0f && answer.points[1].z == 250.0f);
        CHECK(answer.points[2].x == -250.0f && answer.points[2].z == -250.0f && answer.points[3].x == 250.0f && answer.points[3].z == -250.0f && answer.points[3].y == 0.0f);
        CHECK(answer.costs[0] == 100 && answer.costs[1] == 100 && answer.costs[2] == 200 && answer.costs[3] == 200);
        CHECK(answer.interplanetary[0] && answer.interplanetary[1] && !answer.interplanetary[2] && !answer.interplanetary[3]);
    }

    struct Fixture
    {
        Fixture() : top(nullptr), page(nullptr), window(nullptr)
        {
            top = loadPage(kTicketDoc, nullptr);
            page = top ? dynamic_cast<UIPage *>(top->GetObjectFromPath("ticket")) : nullptr;
            if (page)
            {
                equipCombos(*page);
                window = new TP(*page);
                window->fetch();
            }
        }
        ~Fixture()
        {
            if (window)
            {
                window->setContainingWorkspace(nullptr);
                if (window->isActive())
                    window->deactivate();
                window->release();
            }
            CuiMediator::updateAll(0.0f);
            CuiMediator::garbageCollect(true);
        }
        UIPage *top, *page;
        TP *window;
    };

    void testTicketConstruction()
    {
        std::printf("-- SwgCuiTicketPurchase constructor\n");
        Fixture f;
        CHECK(f.window != nullptr);
        if (!f.window)
            return;
        TP &w = *f.window;
        CHECK(w.getComboArrivePlanet() && w.getComboArriveLocation() && w.getCheckRoundTrip() && w.getCheckNameToggle() && w.getLabelNumericCost() && w.getButtonPurchase());
        CHECK(w.getButtonCancel() && w.getButtonSample() && w.getPageGalacticMap() && w.getPagePlanets() && w.getPagePlanetNames() && w.getTextSample());
        CHECK(w.getButtonShowGalaxy() && w.getButtonShowPlanet() && w.getTextLoadingStatus() && w.getPageCost() && w.getButtonRoundTrip() && w.getButtonTravel());
        CHECK(w.getDepartPlanet() == "tatooine" && w.getDepartLocation() == "point1");
        CHECK(w.getRequestsOutstanding() == 0 && w.getCurrentSequenceId() == 0 && w.getTimer() == 0.0f);
        CHECK(w.getTravelType() == TP::TT_buyTicket && !w.getTerminalId().isValid() && !w.getShipControlDeviceId().isValid());
        CHECK(!w.getButtonSample()->IsVisible() && !w.getTextSample()->IsVisible() && !w.getTextLoadingStatus()->IsVisible());
        CHECK((w.getTextSample()->GetFlags() & UIText::F_PreLocalized) && (w.getTextLoadingStatus()->GetFlags() & UIText::F_PreLocalized));
        CHECK(w.getPage().IsSelectable());
        CHECK(w.isCloseable());
        CHECK_EQ(w.getComboArrivePlanet()->GetItemCount(), 0);
        CHECK(w.getPlanets().empty() && w.getPointButtons().empty());
        CHECK(std::strcmp(TP::MediatorName, "WS_TicketPurchase") == 0 && std::strcmp(TP::PagePath, "/TicketPurchase.ticketPurchase") == 0);
    }

    void testTicketFlow()
    {
        std::printf("-- SwgCuiTicketPurchase: opening, the planet answers, selection, price, purchase\n");
        installLocalization();
        installTable();
        RecordingManagersHost mh;
        CuiManagersHost::setHost(&mh);
        RecordingTravelHost th;
        SwgCuiTravelHost::setHost(&th);
        Fixture f;
        CHECK(f.window != nullptr);
        if (!f.window)
            return;
        TP &w = *f.window;
        FakeWorkspace workspace;
        workspace.page = f.top;

        // performActivate: one request per planet, the loading text, the page grows to 9/10 of its parent
        static const UILowerString sizeSet("SwgCuiTicketPurchaseSizeSet");
        CHECK(!f.page->HasProperty(sizeSet));
        w.activate();
        CHECK(w.isActive() && w.isUpdating());
        CHECK(f.page->HasProperty(sizeSet));
        CHECK(f.page->GetHeight() == 540 && f.page->GetWidth() == 640);            // 600 * 9 / 10 = 540: +240 each way, centred in the 800 x 600 parent
        CHECK(f.page->GetLocation().x == 80 && f.page->GetLocation().y == 30);
        CHECK(w.getRequestsOutstanding() == 3 && w.getCurrentSequenceId() == 1);
        CHECK(mh.sent.size() == 3 && mh.sent[0] == "PlanetTravelPointListRequest");
        CHECK(w.getTextLoadingStatus()->IsVisible() && w.getTextLoadingStatus()->GetLocalText().empty());
        w.setContainingWorkspace(&workspace);

        // the answers: tatooine first, delivered through the message manager (connectToMessage, receiveMessage)
        MessageDispatch::Emitter emitter;
        const PlanetTravelPointListResponse tatooineAnswer =
            response("tatooine", V("Mos Eisley", "Anchorhead", "Wayfar"), I(100, 50, 60), B(true, false, false), F(0.0f, 1024.0f, 20000.0f), F(0.0f, -2048.0f, -4096.0f));
        MessageDispatch::Message<Archive::ByteStream> tatooineMessage("PlanetTravelPointListResponse", tatooineAnswer.pack());
        MessageDispatch::MessageManager::getInstance().emitMessage(emitter, tatooineMessage);
        CHECK(w.getRequestsOutstanding() == 2);
        CHECK(w.getPlanets().size() == 1 && w.getPlanets().count("tatooine") == 1);
        CHECK(w.getPlanets().find("tatooine")->second.points.size() == 3 && w.getPlanets().find("tatooine")->second.points[1].name == "Anchorhead");
        CHECK(w.getPlanets().find("tatooine")->second.points[0].cost == 100 && w.getPlanets().find("tatooine")->second.points[0].interplanetary);
        CHECK(w.getPlanets().find("tatooine")->second.button == dynamic_cast<UIButton *>(f.page->GetObjectFromPath("buttonTatooine")));      // "button" + the planet name, first letter upper case
        CHECK(rows(*w.getComboArrivePlanet()) == V("tatooine"));
        CHECK(w.getTextLoadingStatus()->IsVisible() && N(w.getTextLoadingStatus()->GetLocalText()) == "Received: [planet_n]:tatooine");

        // a planet without a route from the departure planet (or without points) is dropped but counted
        w.processMessage(response("naboo", std::vector<std::string>(), std::vector<int>(), std::vector<bool>()));
        CHECK(w.getRequestsOutstanding() == 1);
        CHECK(w.getPlanets().size() == 1);
        CHECK(N(w.getTextLoadingStatus()->GetLocalText()) == "Received: [planet_n]:tatooine");         // not updated for an empty answer

        // the last answer: everything is built
        w.processMessage(response("corellia", V("Coronet", "Tyrena"), I(200, 150), B(true, false, false, 2)));
        CHECK(w.getRequestsOutstanding() == 0);
        CHECK(!w.getTextLoadingStatus()->IsVisible());
        CHECK(rows(*w.getComboArrivePlanet()) == V("corellia", "tatooine"));       // the map is ordered by name
        // the departure planet is selected; the type 0 widgets are shown
        CHECK(w.getComboArrivePlanet()->GetSelectedIndex() == 1 && w.getSelectedArrivePlanet() == "tatooine");
        CHECK(w.getPageCost()->IsVisible() && w.getButtonRoundTrip()->IsVisible() && !w.getButtonTravel()->IsVisible() && w.getButtonPurchase()->IsVisible());
        // the arrival points of the departure planet: all three (same planet: no interplanetary filter; "point1" is not among them)
        CHECK(rows(*w.getComboArriveLocation()) == V("Mos Eisley", "Anchorhead", "Wayfar"));
        // the planet page of the departure planet is shown with one button and one label per point
        CHECK(w.getPagePlanets()->IsVisible() && !w.getPageGalacticMap()->IsVisible() && !w.getPagePlanetNames()->IsVisible());
        CHECK(w.getButtonShowGalaxy()->IsVisible() && !w.getButtonShowPlanet()->IsVisible());        // two planets in the combo box: back to the galaxy possible
        UIPage *tatooinePage = dynamic_cast<UIPage *>(w.getPagePlanets()->GetObjectFromPath("tatooine"));
        UIPage *nabooPage = dynamic_cast<UIPage *>(w.getPagePlanets()->GetObjectFromPath("naboo"));
        UIPage *corelliaPage = dynamic_cast<UIPage *>(w.getPagePlanets()->GetObjectFromPath("corellia"));
        CHECK(tatooinePage && tatooinePage->IsVisible() && nabooPage && !nabooPage->IsVisible() && corelliaPage && !corelliaPage->IsVisible());
        CHECK(w.getPointButtons().size() == 3);
        // the page is 300 x 200, the map 16384 m wide (half 8192), the sample button 20 x 10:
        //   point 0 (0, 0): x = z = 8192 / 16384 = 0.5 -> (150, 100) - (10, 5) = (140, 95)
        //   point 1 (1024, -2048): x = 9216 / 16384 = 0.5625 -> 168.75 -> 168 - 10 = 158; z = 6144 / 16384 = 0.375 -> 1 - 0.375 = 0.625 -> 125 - 5 = 120
        //   point 2 (20000, -4096): x = 28192 / 16384 > 1 -> 1 -> 300 - 10 = 290; z = 4096 / 16384 = 0.25 -> 0.75 -> 150 - 5 = 145
        CHECK(w.getPointButtons()[0]->GetName() == "Mos Eisley" && w.getPointButtons()[0]->GetLocation().x == 140 && w.getPointButtons()[0]->GetLocation().y == 95);
        CHECK(w.getPointButtons()[1]->GetLocation().x == 158 && w.getPointButtons()[1]->GetLocation().y == 120);
        CHECK(w.getPointButtons()[2]->GetLocation().x == 290 && w.getPointButtons()[2]->GetLocation().y == 145);
        CHECK(w.getPointButtons()[0]->GetParent() == tatooinePage && w.getPointButtons()[0]->IsVisible());
        // the label hangs under its button, centred on it
        UIText *label = dynamic_cast<UIText *>(tatooinePage->GetChild("textAnchorhead"));
        CHECK(label != nullptr && label->IsVisible());
        if (label)
        {
            CHECK(label->GetLocation().x == 158 + (20 / 2 - label->GetWidth() / 2) && label->GetLocation().y == 120 + 10);
            CHECK(N(label->GetLocalText()) == "Anchorhead");
        }
        CHECK(th.terrainCalls >= 1);

        // the price: (hop + departure point + arrival point) x (2 round trip); the departure point "point1" has no cost, the hop tatooine-tatooine is 10
        CHECK(N(w.getLabelNumericCost()->GetLocalText()) == "110");
        CHECK(w.getTravelPointCost("tatooine", "Anchorhead") == 50 && w.getTravelPointCost("tatooine", "nope") == 0 && w.getTravelPointCost("nowhere", "Anchorhead") == 0);
        w.getCheckRoundTrip()->SetChecked(true, true);                              // OnCheckboxSet -> update
        CHECK(N(w.getLabelNumericCost()->GetLocalText()) == "220");
        w.getCheckRoundTrip()->SetChecked(false, true);
        CHECK(N(w.getLabelNumericCost()->GetLocalText()) == "110");

        // choosing another planet (OnGenericSelectionChanged): corellia -> only interplanetary points, hop 70, arrival 200
        w.getComboArrivePlanet()->SetSelectedIndex(0, true);
        w.OnGenericSelectionChanged(w.getComboArrivePlanet());
        CHECK(w.getSelectedArrivePlanet() == "corellia");
        CHECK(rows(*w.getComboArriveLocation()) == V("Coronet"));
        CHECK(N(w.getLabelNumericCost()->GetLocalText()) == "270");                 // 70 + 200 + 0
        CHECK(corelliaPage->IsVisible() && !tatooinePage->IsVisible() && w.getPointButtons().size() == 1 && w.getPointButtons()[0]->GetName() == "Coronet");
        w.getCheckRoundTrip()->SetChecked(true, true);
        CHECK(N(w.getLabelNumericCost()->GetLocalText()) == "540");

        // a click on a planet button of the galaxy page selects that planet and shows it
        w.OnButtonPressed(w.getPlanets().find("tatooine")->second.button);
        CHECK(w.getSelectedArrivePlanet() == "tatooine" && tatooinePage->IsVisible() && !corelliaPage->IsVisible());
        CHECK(w.getPointButtons().size() == 3);
        CHECK(N(w.getLabelNumericCost()->GetLocalText()) == "220");                 // hop 10 + arrival "Mos Eisley" 100, x2
        // a click on a point button selects the arrival point of that name
        UIButton *anchorhead = w.getPointButtons()[1];
        w.OnButtonPressed(anchorhead);
        CHECK(w.getSelectedArriveLocation() == "Anchorhead");
        CHECK(N(w.getLabelNumericCost()->GetLocalText()) == "120");                 // (10 + 50) x 2

        // ---- the buttons that switch the pages
        w.OnButtonPressed(w.getButtonShowGalaxy());
        CHECK(!w.getButtonShowGalaxy()->IsVisible() && w.getButtonShowPlanet()->IsVisible() && w.getPageGalacticMap()->IsVisible() && !w.getPagePlanetNames()->IsVisible());
        w.getCheckNameToggle()->SetChecked(true, true);                             // OnCheckboxSet: the names page follows the galaxy page
        CHECK(w.getPagePlanetNames()->IsVisible());
        w.getCheckNameToggle()->SetChecked(false, true);
        CHECK(!w.getPagePlanetNames()->IsVisible());
        w.OnButtonPressed(w.getButtonShowPlanet());                                 // back to the selected planet
        CHECK(!w.getPageGalacticMap()->IsVisible() && w.getPagePlanets()->IsVisible() && tatooinePage->IsVisible());

        // purchase: "<depart planet> <depart point> <arrive planet> <arrive point with _> <1|0>" and a two second lock
        w.OnButtonPressed(w.getPointButtons()[0]);                                  // Mos Eisley
        CHECK(w.getSelectedArriveLocation() == "Mos Eisley");
        w.OnButtonPressed(w.getButtonPurchase());
        CHECK(mh.commands.size() == 1 && mh.commands[0].hash == Crc::normalizeAndCalculate("purchaseTicket") && mh.commands[0].name.empty() && mh.commands[0].target == 0);
        CHECK(mh.commands[0].params == "tatooine point1 tatooine Mos_Eisley 1");
        CHECK(w.getTimer() == 2.0f && !w.getButtonPurchase()->IsEnabled());
        w.update(0.75f);
        CHECK(w.getTimer() == 1.25f && !w.getButtonPurchase()->IsEnabled());
        w.update(1.25f);
        CHECK(w.getTimer() == 0.0f && w.getButtonPurchase()->IsEnabled());
        w.update(5.0f);
        CHECK(w.getTimer() == 0.0f);
        w.getCheckRoundTrip()->SetChecked(false, true);
        mh.offline = true;                                                           // single player: no lock
        w.OnButtonPressed(w.getButtonPurchase());
        CHECK(mh.commands.size() == 2 && mh.commands[1].params == "tatooine point1 tatooine Mos_Eisley 0" && w.getTimer() == 0.0f && w.getButtonPurchase()->IsEnabled());
        mh.offline = false;

        // ---- the simple buttons
        w.OnButtonPressed(w.getButtonCancel());
        CHECK(workspace.closes == 1);
        // the travel button without a ship control device does nothing
        w.OnButtonPressed(w.getButtonTravel());
        CHECK(mh.commands.size() == 2 && workspace.closes == 1);

        // Escape on the page deactivates the window (OnMessage); any other message is left alone
        UIMessage escape;
        escape.Type = UIMessage::KeyDown;
        escape.Keystroke = UIMessage::Escape;
        UIMessage other = escape;
        other.Keystroke = UIMessage::Enter;
        CHECK(w.OnMessage(&w.getPage(), other));
        CHECK(w.OnMessage(w.getButtonCancel(), escape));
        CHECK(w.isActive());
        CHECK(!w.OnMessage(&w.getPage(), escape));
        CHECK(!w.isActive());
        // performDeactivate: the planet map is cleared, the point buttons dropped, the receiver disconnected
        CHECK(w.getPlanets().empty() && w.getPointButtons().empty() && !w.isUpdating());
        {
            // no longer connected to the answers
            const PlanetTravelPointListResponse late = response("corellia", V("Coronet"), I(1), B(true, false, false, 1));
            MessageDispatch::Message<Archive::ByteStream> lateMessage("PlanetTravelPointListResponse", late.pack());
            const int outstanding = w.getRequestsOutstanding();
            MessageDispatch::MessageManager::getInstance().emitMessage(emitter, lateMessage);
            CHECK(w.getRequestsOutstanding() == outstanding && w.getPlanets().empty());
        }
        CuiManagersHost::setHost(nullptr);
        SwgCuiTravelHost::setHost(nullptr);
    }

    void testTicketPersonalShip()
    {
        std::printf("-- SwgCuiTicketPurchase: the personal ship variant (travel type 1)\n");
        installLocalization();
        installTable();
        RecordingManagersHost mh;
        CuiManagersHost::setHost(&mh);
        RecordingTravelHost th;
        th.members.push_back(NetworkId(11));
        th.members.push_back(NetworkId(12));
        SwgCuiTravelHost::setHost(&th);
        Fixture f;
        CHECK(f.window != nullptr);
        if (!f.window)
            return;
        TP &w = *f.window;
        FakeWorkspace workspace;
        workspace.page = f.top;
        w.setTravelType(TP::TT_personalShip);
        w.setTerminalId(NetworkId(888));
        w.setShipControlDeviceId(NetworkId(777));
        CHECK(w.getTravelType() == TP::TT_personalShip && w.getTerminalId().getValue() == 888 && w.getShipControlDeviceId().getValue() == 777);
        w.setData("naboo", "Theed");
        CHECK(w.getDepartPlanet() == "naboo" && w.getDepartLocation() == "Theed");

        w.activate();
        w.setContainingWorkspace(&workspace);
        // the personal ship needs no hop route: even an unreachable planet is accepted; only the interplanetary points are listed
        w.processMessage(response("tatooine", V("Mos Eisley", "Anchorhead", "Wayfar"), I(100, 50, 60), B(true, false, true)));
        w.processMessage(response("naboo", V("Theed", "Moenia"), I(80, 40), B(true, false, false, 2)));
        w.processMessage(response("corellia", V("Coronet", "Tyrena"), I(200, 150), B(false, true, false, 2)));
        CHECK(w.getRequestsOutstanding() == 0);
        CHECK(w.getPlanets().size() == 3);
        // the type 1 widgets: no price, no round trip, the travel button
        CHECK(!w.getPageCost()->IsVisible() && !w.getButtonRoundTrip()->IsVisible() && w.getButtonTravel()->IsVisible() && !w.getButtonPurchase()->IsVisible());
        CHECK(w.getSelectedArrivePlanet() == "naboo");
        CHECK(rows(*w.getComboArriveLocation()).empty());                           // "Theed" is the departure point (skipped as the same planet) and Moenia is not interplanetary
        // Tatooine: Mos Eisley and Wayfar are interplanetary
        w.getComboArrivePlanet()->SetSelectedIndex(2, true);
        w.OnGenericSelectionChanged(w.getComboArrivePlanet());
        CHECK(w.getSelectedArrivePlanet() == "tatooine" && rows(*w.getComboArriveLocation()) == V("Mos Eisley", "Wayfar"));
        // the other planet page only shows interplanetary points; the personal ship never shows the others
        UIPage *tatooinePage = dynamic_cast<UIPage *>(w.getPagePlanets()->GetObjectFromPath("tatooine"));
        CHECK(tatooinePage && tatooinePage->IsVisible() && w.getPointButtons().size() == 2);
        w.getComboArriveLocation()->SetSelectedIndex(1, true);
        CHECK(w.getSelectedArriveLocation() == "Wayfar");

        // OnButtonPressed(buttonTravel) -> launchIntoSpace with the terminal as target
        w.OnButtonPressed(w.getButtonTravel());
        CHECK(mh.commands.size() == 1 && mh.commands[0].name == "launchIntoSpace" && mh.commands[0].target == 888);
        CHECK(mh.commands[0].params == "777 2 11 12 tatooine Wayfar");
        CHECK(workspace.closes == 1);
        th.members.clear();
        w.getComboArriveLocation()->SetSelectedIndex(0, true);
        w.OnButtonPressed(w.getButtonTravel());
        CHECK(mh.commands.size() == 2 && mh.commands[1].params == "777 0 tatooine Mos_Eisley");
        w.deactivate();
        CuiManagersHost::setHost(nullptr);
        SwgCuiTravelHost::setHost(nullptr);
    }

    void testTicketOffline()
    {
        std::printf("-- SwgCuiTicketPurchase: the single player answers\n");
        installLocalization();
        installTable();
        RecordingManagersHost mh;
        mh.offline = true;
        CuiManagersHost::setHost(&mh);
        RecordingTravelHost th;
        th.scheduleAccepts = true;
        SwgCuiTravelHost::setHost(&th);
        Fixture f;
        CHECK(f.window != nullptr);
        if (!f.window)
            return;
        TP &w = *f.window;
        const int baseRefs = w.getRefCount();
        w.activate();
        CHECK(mh.sent.empty() && th.scheduled.size() == 3 && w.getRequestsOutstanding() == 3);
        CHECK(w.getRefCount() == baseRefs + 3);                                      // fetch() per scheduled callback
        for (size_t i = 0; i < th.scheduled.size(); ++i)
            th.scheduled[i]();                                                       // the made up answers arrive: corellia, naboo, tatooine
        CHECK(w.getRequestsOutstanding() == 0 && w.getRefCount() == baseRefs);
        CHECK(w.getPlanets().size() == 3);
        // the departure planet tatooine has the four invented points; hop corellia - tatooine 70
        CHECK(w.getPlanets().find("tatooine")->second.points.size() == 4 && w.getPlanets().find("tatooine")->second.points[1].name == "tatooine_point 2");
        CHECK(w.getSelectedArrivePlanet() == "tatooine");
        CHECK(rows(*w.getComboArrivePlanet()) == V("corellia", "naboo", "tatooine"));
        w.deactivate();

        // nothing scheduled (the default host): the work is dropped and the reference given back
        th.scheduleAccepts = false;
        th.scheduled.clear();
        w.activate();
        CHECK(th.scheduled.empty() && w.getRefCount() == baseRefs && w.getRequestsOutstanding() == 3);
        w.deactivate();
        // without a terrain object the answer is not made up
        th.scheduleAccepts = true;
        th.hasTerrain = false;
        w.activate();
        CHECK(th.scheduled.size() == 3);
        for (size_t i = 0; i < th.scheduled.size(); ++i)
            th.scheduled[i]();
        CHECK(w.getPlanets().empty() && w.getRefCount() == baseRefs);
        w.deactivate();
        CuiManagersHost::setHost(nullptr);
        SwgCuiTravelHost::setHost(nullptr);
    }

    // review additions (hand derived)
    //   * showPlanet walks every child widget of pagePlanets (no type test): a child whose name is not the planet's is hidden whatever its type;
    //   * updateArriveLocationNames rebuilds the location rows only when the selected planet row has a Text (succeeded): a row without one leaves them alone.
    void testTicketPlanetPageChildren()
    {
        std::printf("-- SwgCuiTicketPurchase: non-page children of pagePlanets, a planet row without Text\n");
        installLocalization();
        installTable();
        RecordingManagersHost mh;
        CuiManagersHost::setHost(&mh);
        RecordingTravelHost th;
        SwgCuiTravelHost::setHost(&th);
        std::string doc = kTicketDoc;
        const std::string anchor = "<Page Name='pagePlanets' Size='300,200'>";
        const size_t at = doc.find(anchor);
        CHECK(at != std::string::npos);
        if (at == std::string::npos)
            return;
        doc.insert(at + anchor.size(), "<Text Name='background' Size='300,200'/>");
        UIPage *const top = loadPage(doc, nullptr);
        UIPage *const page = top ? dynamic_cast<UIPage *>(top->GetObjectFromPath("ticket")) : nullptr;
        CHECK(page != nullptr);
        if (!page)
            return;
        equipCombos(*page);
        TP *const window = new TP(*page);
        window->fetch();
        TP &w = *window;
        UIWidget *const background = dynamic_cast<UIWidget *>(w.getPagePlanets()->GetChild("background"));
        CHECK(background != nullptr);
        if (background)
            background->SetVisible(true);

        w.activate();
        w.processMessage(response("tatooine", V("Mos Eisley", "Anchorhead"), I(100, 50), B(true, false, false, 2)));
        w.processMessage(response("naboo", V("Theed"), I(30), B(true, false, false, 1)));
        w.processMessage(response("corellia", V("Coronet"), I(200), B(true, false, false, 1)));
        CHECK(w.getRequestsOutstanding() == 0 && w.getSelectedArrivePlanet() == "tatooine");
        UIPage *const tatooinePage = dynamic_cast<UIPage *>(w.getPagePlanets()->GetObjectFromPath("tatooine"));
        CHECK(tatooinePage && tatooinePage->IsVisible() && w.getPointButtons().size() == 2);
        CHECK(background && !background->IsVisible());                                  // hidden like the other planet pages

        // a planet row without a Text property: selecting it leaves the arrival point rows as they are
        const std::vector<std::string> before = rows(*w.getComboArriveLocation());
        CHECK(before == V("Mos Eisley", "Anchorhead"));
        UIData *const bare = new UIData;
        bare->SetName("bare");
        w.getComboArrivePlanet()->GetDataSource()->AddChild(bare);
        w.getComboArrivePlanet()->SetSelectedIndex(static_cast<int>(w.getComboArrivePlanet()->GetDataSource()->GetChildCount()) - 1, true);
        CHECK(w.getSelectedArrivePlanet().empty());
        w.OnGenericSelectionChanged(w.getComboArrivePlanet());
        CHECK(rows(*w.getComboArriveLocation()) == before);

        w.deactivate();
        window->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CuiManagersHost::setHost(nullptr);
        SwgCuiTravelHost::setHost(nullptr);
    }

    void testTicketMessagePath()
    {
        std::printf("-- SwgCuiTicketPurchase::receiveMessage and the follow-up of EnterTicketPurchaseModeMessage\n");
        installLocalization();
        installTable();
        RecordingManagersHost mh;
        CuiManagersHost::setHost(&mh);
        RecordingTravelHost th;
        SwgCuiTravelHost::setHost(&th);
        Fixture f;
        CHECK(f.window != nullptr);
        if (!f.window)
            return;
        TP &w = *f.window;
        w.activate();
        MessageDispatch::Emitter emitter;
        const PlanetTravelPointListResponse r = response("tatooine", V("Mos Eisley", "Anchorhead"), I(10, 20), B(true, false, false, 2));
        MessageDispatch::Message<Archive::ByteStream> message("PlanetTravelPointListResponse", r.pack());
        w.receiveMessage(emitter, message);
        CHECK(w.getRequestsOutstanding() == 2 && w.getPlanets().count("tatooine") == 1);
        // another message type is ignored
        MessageDispatch::Message<Archive::ByteStream> other("SomethingElse", r.pack());
        w.receiveMessage(emitter, other);
        CHECK(w.getRequestsOutstanding() == 2);
        w.deactivate();

        // the follow-up: the window is found in the factory and gets travel type 0 and the terminal's planet / travel point
        SwgCuiTravelSetup::resetHudHookForTests();
        CuiMediatorHost::reset();
        CuiMediatorFactory::install();
        CuiMediatorFactory::addConstructor("WS_TicketPurchase", new CuiMediatorFactory::Constructor<TP>(TP::PagePath, true));
        SwgCuiToolbarHost::services().handleHudMessage = nullptr;
        SwgCuiTravelSetup::installHudMessageHook();
        CHECK(SwgCuiToolbarHost::services().handleHudMessage != nullptr);
        const EnterTicketPurchaseModeMessage enter("naboo", "Theed");
        MessageDispatch::Message<Archive::ByteStream> enterMessage("EnterTicketPurchaseModeMessage", enter.pack());
        // the window does not exist in the factory yet: the message is still handled (and ignored)
        CHECK(SwgCuiTravelSetup::handleEnterTicketPurchaseMode(enterMessage));
        CHECK(SwgCuiToolbarHost::services().handleHudMessage(enterMessage));
        CHECK(!SwgCuiTravelSetup::handleEnterTicketPurchaseMode(message));
        CHECK(!SwgCuiToolbarHost::services().handleHudMessage(message));            // not the ticket message and no previous hook
        bool previousSaw = false;
        SwgCuiTravelSetup::resetHudHookForTests();
        SwgCuiToolbarHost::services().handleHudMessage = [&previousSaw](const MessageDispatch::MessageBase &) { previousSaw = true; return true; };
        SwgCuiTravelSetup::installHudMessageHook();
        CHECK(SwgCuiToolbarHost::services().handleHudMessage(message) && previousSaw);   // the previous hook still gets the other messages
        previousSaw = false;
        CHECK(SwgCuiToolbarHost::services().handleHudMessage(enterMessage) && !previousSaw);
        SwgCuiToolbarHost::services().handleHudMessage = nullptr;
        SwgCuiTravelSetup::resetHudHookForTests();
        CuiMediatorFactory::remove();
        CuiManagersHost::setHost(nullptr);
        SwgCuiTravelHost::setHost(nullptr);
    }

    void testSetup()
    {
        std::printf("-- SwgCuiTravelSetup::installMediators\n");
        CuiMediatorHost::reset();
        CuiMediatorFactory::install();
        SwgCuiToolbarHost::services().handleHudMessage = nullptr;
        SwgCuiTravelSetup::resetHudHookForTests();
        SwgCuiTravelSetup::installMediators();
        CuiMediatorFactory::ConstructorBase *popup = CuiMediatorFactory::findConstructor("PopupHelp");
        CuiMediatorFactory::ConstructorBase *ticket = CuiMediatorFactory::findConstructor("WS_TicketPurchase");
        CHECK(popup && ticket);
        if (popup && ticket)
        {
            CHECK(popup->getPath() == "/craft.help" && popup->isDuplicateOnly());
            CHECK(ticket->getPath() == "/TicketPurchase.ticketPurchase" && ticket->isDuplicateOnly());
            CHECK(std::string(popup->getTypeId().name()).find("CuiPopupHelp") != std::string::npos);
            CHECK(std::string(ticket->getTypeId().name()).find("SwgCuiTicketPurchase") != std::string::npos);
        }
        CHECK(CuiMediatorHost::services().popupHelpSetData && CuiMediatorHost::services().popupHelpAutoPosition && CuiMediatorHost::services().popupHelpSetForceClose);
        CHECK(SwgCuiToolbarHost::services().handleHudMessage != nullptr);
        // the two other seams the balloons need: the "show popup help" option and the check box setter
        CHECK(CuiMediatorHost::services().getShowPopupHelp && CuiMediatorHost::services().getShowPopupHelp() == CuiPreferences::getShowPopupHelp());
        CHECK(CuiMediatorHost::services().checkboxSetChecked != nullptr);
        {
            UIPage *checkPage = loadPage("<Page Name='top'><Checkbox Name='box'/></Page>", nullptr);
            UICheckbox *box = checkPage ? dynamic_cast<UICheckbox *>(checkPage->GetObjectFromPath("box")) : nullptr;
            CHECK(box != nullptr);
            if (box)
            {
                CuiMediatorHost::services().checkboxSetChecked(*box, true, false);
                CHECK(box->IsChecked());
                CuiMediatorHost::services().checkboxSetChecked(*box, false, false);
                CHECK(!box->IsChecked());
            }
        }
        // again: the factory keeps the first constructors
        SwgCuiTravelSetup::installMediators();
        CHECK(CuiMediatorFactory::findConstructor("PopupHelp") == popup && CuiMediatorFactory::findConstructor("WS_TicketPurchase") == ticket);
        SwgCuiToolbarHost::services().handleHudMessage = nullptr;
        SwgCuiTravelSetup::resetHudHookForTests();
        CuiMediatorFactory::remove();
        CuiMediatorHost::reset();
    }
}

int run()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testPopupHelpData();
    testPlacement();
    testPopupHelpWindow();
    testPopupHelpSeams();
    testTicketStatics();
    testTicketConstruction();
    testTicketFlow();
    testTicketPersonalShip();
    testTicketOffline();
    testTicketPlanetPageChildren();
    testTicketMessagePath();
    testSetup();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *text) { if (std::getenv("W915_VERBOSE")) std::printf("[report] %s", text); });
    try
    {
        return run();
    }
    catch (const std::exception &e)
    {
        std::printf("FAIL: uncaught exception: %s\n", e.what());
        return 2;
    }
}
