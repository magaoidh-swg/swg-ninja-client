// w8_16_craft_unit_test -- behaviour tests of the crafting result pages (SwgCuiCraftExperiment + Attrib, SwgCuiCraftOption,
// SwgCuiCraftSummary, SwgCuiCraftCustomize, CraftingResultSetup).  The expectations are worked out by hand, never taken from the code under test:
//   * Attrib: the percent range of an attribute (relative max / current / resource max times 100, __ftol), the bar widths (parent width times the relative value,
//     __ftol), the exp box window (cur / 10 .. ceil(resource max / 10), at most ten) and the exp boxes' enable / toggle states;
//   * Attrib: the clicks on the exp boxes and the points that move through the experiment window;
//   * Experiment: the risk is the worst `((exp * 5 - 0x32) * 2) / 2 - mod + 100` plus five for every further changed attribute; the runner delay (100 - risk) * 4;
//   * Option / Customize / Summary: which CuiCraftManager call each button makes, which window opens next.
// Everything that talks to another module goes through CraftResultHost (here a recording fake).
#include "TestHarness.h"
#include "../common/SwgTestPrecision.h"   // swgTestControlfp (_controlfp_s on x86; the x64 software control word)

#include "CraftTestSupport.h"

#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientTangibleObjectTemplate.h"
#include "CraftResultMessages.h"
#include "CraftingResultSetup.h"
#include "CuiStringIdsCraft.h"
#include "CuiDialogsHost.h"
#include "Emitter.h"
#include "Fatal.h"
#include "SwgCuiCraftCustomize.h"
#include "SwgCuiCraftExperiment.h"
#include "SwgCuiCraftExperimentAttrib.h"
#include "SwgCuiCraftOption.h"
#include "SwgCuiCraftSummary.h"
#include "SwgCuiInventoryInfo.h"
#include "Transceiver.h"
#include "UIDataSourceContainer.h"
#include "UILowerString.h"
#include "UIMessage.h"
#include "UIRunner.h"
#include "UITableModelDefault.h"

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>

using namespace CraftTest;

namespace
{
    class LocalPreviewVariable : public CuiPaletteVariable
    {
    public:
        explicit LocalPreviewVariable(int &value) : value(value) {}
        int getValue() const override { return value; }
        void setValue(int v) override { value = v; }
        void getRange(int &lo, int &hi) const override { lo = 0; hi = 8; }
        int getPaletteEntryCount() const override { return 8; }
        UIColor getPaletteEntry(int) const override { return UIColor(); }
        int &value;
    };
    class LocalPreviewDialogsHost : public CuiDialogsHost
    {
    public:
        Object *object = nullptr;
        int value = 1;
        int selected = 0;
        CuiPaletteVariable *findPaletteVariable(const Object &candidate, const std::string &name) override
        {
            return &candidate == object && name == "/private/color" ? new LocalPreviewVariable(value) : nullptr;
        }
        int volumePageGetSelectedIndex(UIWidget &) override { return selected; }
        void volumePageSetSelectedIndex(UIWidget &, int index) override { selected = index; }
    };
    // ---------------------------------------------------------------------------------------------------------------------------------- the scripted host
    class RecHost : public CraftResultHost::Host
    {
    public:
        struct Attr
        {
            StringId id;
            float minValue, maxValue, resourceMax, current;
        };
        struct Cust
        {
            std::string name;
            int minIndex, index, maxIndex;
            bool palette;
        };

        RecHost()
        : stage(0), craftingLevel(0), curPoints(0), finalState(0), schematic(false), singlePlayer(false), manufacture(false), expMod(0.0f), proto(nullptr), datapad(nullptr),
          customizationData(true), randomValue(0)
        {
        }

        std::vector<std::string> log;
        int stage, craftingLevel, curPoints, finalState;
        bool schematic, singlePlayer, manufacture;
        float expMod;
        std::vector<Attr> attribs;
        ClientObject *proto;
        ClientObject *datapad;
        std::pair<uint32_t, uint32_t> crc;
        UStr assemblyResult;
        std::vector<Cust> customizations;
        std::vector<std::string> appearanceNames;
        std::map<std::string, ClientObject *> templatesByName;
        ClientObject *templateOfProto;
        bool customizationData;
        int randomValue;
        std::function<void(bool)> yesNo;
        UStr yesNoText;
        std::vector<UStr> infoBoxes;
        std::vector<FakeColorPicker *> pickers;
        std::vector<std::string> pickerLog;

        std::string joined() const
        {
            std::string s;
            for (size_t i = 0; i < log.size(); ++i)
                s += (i ? "," : "") + log[i];
            return s;
        }

        virtual int findCurrentStage() { return stage; }
        virtual int getFinalState() { return finalState; }
        virtual void setFinalState(int state) { finalState = state; log.push_back("finalState:" + std::to_string(state)); }
        virtual int findCraftingLevel() { return craftingLevel; }
        virtual int findPlayerCurrentExperimentPoints(bool) { return curPoints; }
        virtual ManufactureSchematicObject *getManufactureSchematic() { return nullptr; }
        virtual bool hasManufactureSchematic() { return schematic; }
        virtual ClientObject *getSchematicPrototype() { return proto; }
        virtual bool canManufacture() { return manufacture; }
        virtual const std::pair<uint32_t, uint32_t> &getCurrentDraftSchematicCrc() { return crc; }
        virtual const Unicode::String &getLocalizedAssemblyResult() { return assemblyResult; }
        virtual void customize() { log.push_back("customize"); }
        virtual void experiment(const std::vector<std::pair<int, int> > &v)
        {
            std::string s = "experiment";
            for (size_t i = 0; i < v.size(); ++i)
                s += ":" + std::to_string(v[i].first) + "=" + std::to_string(v[i].second);
            log.push_back(s);
        }
        virtual void complete(bool confirmed, bool practice) { log.push_back(std::string("complete:") + (confirmed ? "1" : "0") + (practice ? "1" : "0")); }
        virtual void stopCrafting(bool confirmed, bool emit) { log.push_back(std::string("stop:") + (confirmed ? "1" : "0") + (emit ? "1" : "0")); }
        virtual bool getSinglePlayer() { return singlePlayer; }
        virtual int randomDraw() { return randomValue; }

        virtual int getExperimentAttribCount() { return static_cast<int>(attribs.size()); }
        virtual float getExperimentMod() { return expMod; }
        virtual bool getExperimentAttribData(int index, StringId &name, float &minValue, float &maxValue, float &resourceMaxValue, float &currentValue)
        {
            if (index < 0 || index >= static_cast<int>(attribs.size()))
                return false;
            const Attr &a = attribs[static_cast<size_t>(index)];
            name = a.id;
            minValue = a.minValue;
            maxValue = a.maxValue;
            resourceMaxValue = a.resourceMax;
            currentValue = a.current;
            return true;
        }
        virtual int getCustomizationCount() { return static_cast<int>(customizations.size()); }
        virtual bool getCustomizationInfo(int n, std::string &name, int &minIndex, int &index, int &maxIndex)
        {
            if (n < 0 || n >= static_cast<int>(customizations.size()))
                return false;
            const Cust &c = customizations[static_cast<size_t>(n)];
            name = c.name;
            minIndex = c.minIndex;
            index = c.index;
            maxIndex = c.maxIndex;
            return true;
        }
        virtual int getCustomAppearanceCount() { return static_cast<int>(appearanceNames.size()); }
        virtual bool getCustomAppearanceName(int n, std::string &name)
        {
            if (n < 0 || n >= static_cast<int>(appearanceNames.size()))
                return false;
            name = appearanceNames[static_cast<size_t>(n)];
            return true;
        }
        virtual void setObjectName(const Unicode::String &name) { log.push_back("name:" + N(name)); }
        virtual void setCount(int count) { log.push_back("count:" + std::to_string(count)); }
        virtual void setCustomizationInfo(const std::string &variable, int value) { log.push_back("custInfo:" + variable + "=" + std::to_string(value)); }
        virtual void setCustomizationAppearance(int n) { log.push_back("appearance:" + std::to_string(n)); }

        virtual ClientObject *getPlayerDatapad() { return datapad; }
        virtual ClientObject *createObjectFromTemplateName(const std::string &name)
        {
            std::map<std::string, ClientObject *>::const_iterator i = templatesByName.find(name);
            return i == templatesByName.end() ? nullptr : i->second;
        }
        virtual ClientObject *createObjectFromTemplateOf(ClientObject &) { log.push_back("templateOfProto"); return templateOfProto; }
        virtual bool hasCustomizationData(ClientObject &) { return customizationData; }
        virtual bool setPaletteVariableValue(ClientObject &, const std::string &variable, int value)
        {
            log.push_back("palette:" + variable + "=" + std::to_string(value));
            for (size_t i = 0; i < customizations.size(); ++i)
                if (customizations[i].name == variable)
                    return customizations[i].palette;
            return false;
        }

        virtual void createYesNoBox(const UIString &text, std::function<void(bool)> onClosed)
        {
            yesNoText = text;
            yesNo = onClosed;
            log.push_back("yesNoBox");
        }
        virtual void createInfoBox(const UIString &text) { infoBoxes.push_back(text); log.push_back("infoBox"); }

        virtual UIBaseObject *createColorEffector(const UIColor &, float) { log.push_back("effectorCreate"); return nullptr; }
        virtual void setEffectorTargetColor(UIBaseObject *, const UIColor &c)
        {
            char t[48];
            std::snprintf(t, sizeof(t), "effectorColor:%d,%d,%d,%d", c.r, c.g, c.b, c.a);
            log.push_back(t);
        }
        virtual void restartEffector(UIBaseObject *, UIWidget &) { log.push_back("effectorRestart"); }
        virtual void runnerToggleAll(UIWidget &, bool on) { log.push_back(std::string("runnerToggleAll:") + (on ? "1" : "0")); }
        virtual void runnerSetRunDelayAdvance(UIWidget &, int advance) { log.push_back("runnerAdvance:" + std::to_string(advance)); }
        virtual void runnerSetPaused(UIWidget &, bool paused) { log.push_back(std::string("runnerPaused:") + (paused ? "1" : "0")); }
        virtual CraftResultHost::ColorPicker *createColorPicker(UIPage &)
        {
            FakeColorPicker *const p = new FakeColorPicker(static_cast<int>(pickers.size()), pickerLog);
            pickers.push_back(p);
            return p;
        }
    };

    // ---------------------------------------------------------------------------------------------------------------------------------- the workspace and the stub mediators
    class StubMediator : public CuiMediator
    {
    public:
        explicit StubMediator(UIPage &page) : CuiMediator("StubMediator", page) {}
    };

    std::vector<std::string> g_created;

    class RecordingConstructor : public CuiMediatorFactory::ConstructorBase
    {
    public:
        explicit RecordingConstructor(const std::string &name) : ConstructorBase(true, std::string()), m_name(name) {}
        virtual CuiMediator *get(bool) { return nullptr; }
        virtual CuiMediator *create(UIPage &page) const { return new StubMediator(page); }
        virtual CuiMediator *createInto(UIPage &parent) const
        {
            g_created.push_back(m_name);
            UIPage *const page = new UIPage;
            page->SetName(m_name);
            parent.AddChild(page);
            return new StubMediator(*page);
        }
        virtual const std::type_info &getTypeId() const { return typeid(StubMediator); }
        virtual void detachMediator() {}

    private:
        std::string m_name;
    };

    class FakeWorkspace : public CuiWorkspaceHost
    {
    public:
        FakeWorkspace() : page(new UIPage) { page->Attach(nullptr); }
        virtual bool getEnabled() const { return true; }
        virtual void updateGlow() {}
        virtual bool hasMediator(const CuiMediator &) const { return false; }
        virtual void addMediator(CuiMediator &) {}
        virtual void focusMediator(CuiMediator &, bool) {}
        virtual void close(CuiMediator &) {}
        virtual void iconify(CuiMediator &) {}
        virtual void maximize(CuiMediator &) {}
        virtual void restore(CuiMediator &) {}
        virtual UIPage &getPage() { return *page; }
        virtual CuiMediator *findMediatorByType(const std::type_info &) { return nullptr; }
        virtual void autoPositionMovingRect(UIWidget &, const UIRect &, bool) {}
        UIPage *page;
    };

    FakeWorkspace *g_workspace = nullptr;

    // ---------------------------------------------------------------------------------------------------------------------------------- tables
    void installTables()
    {
        std::map<std::string, std::map<std::string, std::string> > t;
        std::map<std::string, std::string> &craft = t["ui_craft"];
        craft["confirm_exp_done_prose"] = "Spend the remaining %DI points?";
        craft["err_cust_bad_limit"] = "Enter a limit from 1 to 1000";
        craft["err_datapad_full_prose"] = "Your datapad is full";
        std::map<std::string, std::string> &ui = t["ui"];
        ui["tooltip_viewer_3d_controls"] = "viewer tooltip";
        std::map<std::string, std::string> &attr = t["test_attr"];
        attr["alpha"] = "Alpha Quality";
        attr["beta"] = "Beta Quality";
        attr["gamma_x"] = "Gamma";
        installLocalization(t);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- helpers
    int g_ids = 0;
    UIMessage mouseDown()
    {
        UIMessage m;
        m.Type = UIMessage::LeftMouseDown;
        return m;
    }

    void flush()
    {
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    RecHost::Attr attr(const char *text, float mn, float mx, float res, float cur)
    {
        RecHost::Attr a;
        a.id = StringId("test_attr", text);
        a.minValue = mn;
        a.maxValue = mx;
        a.resourceMax = res;
        a.current = cur;
        return a;
    }

    const UStr &textOf(UIText *t) { return t->GetLocalText(); }

    // ---------------------------------------------------------------------------------------------------------------------------------- setup (CraftingResultSetup)
    void testSetup()
    {
        std::printf("-- CraftingResultSetup (registrations)\n");
        CuiMediatorFactory::install();
        CHECK(CuiMediatorFactory::findConstructor("WS_CraftExperiment") == nullptr);
        CraftingResultSetup::registerMediators();
        const char *const names[4] = { "WS_CraftCustomize", "WS_CraftExperiment", "WS_CraftOption", "WS_CraftSummary" };
        for (int i = 0; i < 4; ++i)
        {
            CuiMediatorFactory::ConstructorBase *const c = CuiMediatorFactory::findConstructor(names[i]);
            CHECK(c != nullptr);
            if (c)
                CHECK(c->isDuplicateOnly());          // all four are `duplicateOnly` registrations
        }
        CHECK(CuiMediatorFactory::findConstructor("WS_CraftExperiment")->getTypeId() == typeid(SwgCuiCraftExperiment));
        CHECK(CuiMediatorFactory::findConstructor("WS_CraftSummary")->getTypeId() == typeid(SwgCuiCraftSummary));
        CHECK(CuiMediatorFactory::findConstructor("WS_CraftOption")->getTypeId() == typeid(SwgCuiCraftOption));
        CHECK(CuiMediatorFactory::findConstructor("WS_CraftCustomize")->getTypeId() == typeid(SwgCuiCraftCustomize));
        CuiMediatorFactory::ConstructorBase *const before = CuiMediatorFactory::findConstructor("WS_CraftOption");
        CraftingResultSetup::registerMediators();                                   // a name that is already registered is left alone
        CHECK(CuiMediatorFactory::findConstructor("WS_CraftOption") == before);
        CHECK_STR(SwgCuiCraftExperiment::MediatorName, "WS_CraftExperiment");
        CHECK_STR(SwgCuiCraftExperiment::PagePath, "/Craft.Experiment");
        CHECK_STR(SwgCuiCraftCustomize::PagePath, "/Craft.Customize");
        CHECK_STR(SwgCuiCraftOption::PagePath, "/Craft.Option");
        CHECK_STR(SwgCuiCraftSummary::PagePath, "/Craft.Summary");
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the experiment window
    void testExperiment()
    {
        std::printf("-- SwgCuiCraftExperiment / Attrib\n");
        RecHost host;
        CraftResultHost::setHost(&host);
        host.stage = 3;
        host.curPoints = 10;
        host.schematic = true;
        host.expMod = 5.0f;
        // a0: 25% of the range now, resource maximum 75%;  a1: 50% now, resource maximum 100%
        host.attribs.push_back(attr("Alpha", 0.0f, 1.0f, 0.75f, 0.25f));
        host.attribs.push_back(attr("beta", 0.0f, 1.0f, 1.0f, 0.5f));

        UIPage *page = loadPage(experimentDoc(), "experiment");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiCraftExperiment *exp = new SwgCuiCraftExperiment(*page);
        exp->fetch();
        CHECK(exp->getButtonNext() && exp->getButtonExperiment() && exp->getCompositeAttribs() && exp->getCompositePoints() && exp->getRunnerRisk() && exp->getMediatorInfo());
        CHECK(exp->isCloseable());
        CHECK((exp->getTextPointsCur()->GetFlags() & UIText::F_PreLocalized) != 0 && (exp->getTextRiskPercent()->GetFlags() & UIText::F_PreLocalized) != 0 &&
              (exp->getTextComplexityCur()->GetFlags() & UIText::F_PreLocalized) != 0);
        CHECK(exp->getPageComplexityCur() != nullptr);

        // activation
        exp->activate();
        CHECK(exp->isActive() && exp->isUpdating());
        CHECK_EQ(exp->getRemainingPoints(), 10);
        CHECK_EQ(exp->getAttribs().size(), static_cast<size_t>(2));
        CHECK_EQ(exp->getCompositeAttribs()->GetChildrenRef().size(), static_cast<size_t>(2));
        if (exp->getAttribs().size() != 2)
            return;
        SwgCuiCraftExperiment::Attrib *a0 = exp->getAttribs()[0];
        SwgCuiCraftExperiment::Attrib *a1 = exp->getAttribs()[1];
        CHECK_EQ(a0->getIndex(), 0);
        CHECK_EQ(a1->getIndex(), 1);
        CHECK_EQ(N(textOf(a0->getTextLabel())), std::string("Alpha Quality"));    // the localized lower case name "alpha"
        CHECK_EQ(N(textOf(a1->getTextLabel())), std::string("Beta Quality"));
        CHECK_EQ(N(textOf(a0->getTextValue())), std::string("25%"));              // ftol(0.25 * 100) then '%'
        CHECK_EQ(N(textOf(a1->getTextValue())), std::string("50%"));
        // the percent window: cur / 10 .. ceil(resourceMax / 10): a0 25% -> 2, 75% -> 7.5 -> 8; a1 50% -> 5, 100% -> 10
        CHECK_EQ(a0->getExpBegin(), 2);
        CHECK_EQ(a0->getExpEnd(), 8);
        CHECK_EQ(a1->getExpBegin(), 5);
        CHECK_EQ(a1->getExpEnd(), 10);
        // the bars: the parent page is 200 wide, a bar is `ftol(200 * relative value)`
        CHECK_EQ(a0->getPageMax()->GetWidth(), 200L);
        CHECK_EQ(a0->getPageCur()->GetWidth(), 50L);
        CHECK_EQ(a0->getPageResourceMax()->GetWidth(), 150L);
        CHECK_EQ(a1->getPageCur()->GetWidth(), 100L);
        CHECK_EQ(a1->getPageResourceMax()->GetWidth(), 200L);
        // the exp boxes: boxes below the window are shown disabled, inside it enabled (toggled while below begin + exp), above it hidden; the page enable follows begin + curMax
        for (int i = 0; i < 10; ++i)
        {
            UIButton *const b = a0->getPercentButton(i);
            UIPage *const p = a0->getPercentPage(i);
            CHECK(p->IsVisible());
            if (i < 2)
                CHECK(b->IsVisible() && !b->IsEnabled() && !b->IsActivated());
            else if (i < 8)
                CHECK(b->IsVisible() && b->IsEnabled() && !b->IsActivated());
            else
                CHECK(!b->IsVisible() && !b->IsEnabled());
            CHECK_EQ(p->IsEnabled(), i < 2 + std::min(6, 10));           // begin + min(end - begin, available + exp) = 2 + min(6, 10)
        }
        // the points widgets: one per available point, the first `remaining` enabled
        CHECK_EQ(exp->getCompositePoints()->GetChildrenRef().size(), static_cast<size_t>(10));
        CHECK_EQ(N(textOf(exp->getTextPointsCur())), std::string("10"));
        CHECK(exp->getButtonExperiment()->IsEnabled() == (10 < 10));         // remaining < current points
        CHECK(!exp->getButtonExperiment()->IsEnabled());
        CHECK_EQ(N(textOf(exp->getTextRiskPercent())), std::string("0%"));
        CHECK(host.joined().find("runnerToggleAll:0") != std::string::npos);

        // clicks on the exp boxes: box 4 of a0 -> exp = 4 - begin + 1 = 3
        UIMessage md = mouseDown();
        CHECK(!a0->OnMessage(a0->getPercentPage(4), md));               // handled (returns false)
        CHECK_EQ(a0->getExp(), 3);
        CHECK_EQ(exp->getRemainingPoints(), 7);                         // fetchPoints(3)
        CHECK(exp->getUpdatePoints());                                  // asks for a refresh on the next update
        // box 7 of a1 -> exp = 7 - 5 + 1 = 3
        CHECK(!a1->OnMessage(a1->getPercentPage(7), md));
        CHECK_EQ(a1->getExp(), 3);
        CHECK_EQ(exp->getRemainingPoints(), 4);
        // clicking the same box again does not spend anything
        CHECK(!a1->OnMessage(a1->getPercentPage(7), md));
        CHECK_EQ(exp->getRemainingPoints(), 4);
        // more than is available is cut: box 9 of a1 is exp 5 (needs 2 more, 4 left): fine; box 9 of a0 would be 8 but only end - begin = 6 are allowed (3 -> 6: 3 more)
        CHECK(!a0->OnMessage(a0->getPercentPage(7), md));               // exp = 7 - 2 + 1 = 6
        CHECK_EQ(a0->getExp(), 6);
        CHECK_EQ(exp->getRemainingPoints(), 1);
        CHECK(!a1->OnMessage(a1->getPercentPage(9), md));               // exp 5 wanted, 3 more needed, only 1 left -> exp 4
        CHECK_EQ(a1->getExp(), 4);
        CHECK_EQ(exp->getRemainingPoints(), 0);
        // a box that is not a child of pageExp or pageInner: the message is passed on
        CHECK(a0->OnMessage(a0->getTextLabel(), md));
        // lowering: box 2 of a0 -> exp = 2 - 2 + 1 = 1 gives 5 points back
        CHECK(!a0->OnMessage(a0->getPercentPage(2), md));
        CHECK_EQ(a0->getExp(), 1);
        CHECK_EQ(exp->getRemainingPoints(), 5);

        // the refresh on the next frame: the risk
        //   exp a0 = 1, a1 = 4, modifier 5: risk(exp) = ((exp * 5 - 50) * 2) / 2 - 5 + 100 = 5 exp + 45 -> 50 and 65; the worst is 65, plus 5 for the second changed attribute = 70
        host.log.clear();
        exp->update(0.0f);
        CHECK(!exp->getUpdatePoints());
        CHECK_EQ(N(textOf(exp->getTextRiskPercent())), std::string("70%"));
        CHECK(host.joined().find("runnerAdvance:120") != std::string::npos);     // (100 - 70) * 4
        CHECK(host.joined().find("runnerPaused:0") != std::string::npos);
        CHECK(exp->getRunnerRisk()->IsEnabled());
        CHECK_EQ(N(textOf(exp->getTextPointsCur())), std::string("5"));
        CHECK(exp->getButtonExperiment()->IsEnabled());                         // 5 < 10
        CHECK_EQ(a0->getExpPointsAvailable(), 5);                               // every attribute is told the remaining points
        // one exp at 0: no risk
        a0->setExp(0);
        a1->setExp(0);
        CHECK_EQ(exp->getRemainingPoints(), 10);
        host.log.clear();
        exp->update(0.0f);
        CHECK_EQ(N(textOf(exp->getTextRiskPercent())), std::string("0%"));
        CHECK(!exp->getRunnerRisk()->IsEnabled());
        // a single changed attribute with exp 1 and no modifier: 5 + 45 - 0 ... (host.expMod = 5 -> 50)
        a1->setExp(1);
        exp->update(0.0f);
        CHECK_EQ(N(textOf(exp->getTextRiskPercent())), std::string("50%"));
        host.log.clear();
        exp->update(0.0f);
        // the experiment button: index / points pairs of every attribute in list order
        a0->setExp(2);
        host.log.clear();
        exp->OnButtonPressed(exp->getButtonExperiment());
        CHECK_EQ(host.joined(), std::string("experiment:0=2:1=1"));

        // ---- the next button: with points left a confirmation, otherwise the customization stage
        host.log.clear();
        exp->OnButtonPressed(exp->getButtonNext());
        CHECK_EQ(host.joined(), std::string("yesNoBox"));
        CHECK_EQ(N(host.yesNoText), std::string("Spend the remaining 7 points?"));   // 10 - 2 - 1 left, through CuiStringVariablesManager ("%DI")
        CHECK(!exp->getButtonNext()->IsEnabled());
        host.yesNo(false);
        CHECK(exp->getButtonNext()->IsEnabled());
        host.log.clear();
        host.yesNo(true);
        CHECK_EQ(host.joined(), std::string("customize"));
        // without points left the button goes straight on
        a0->setExp(6);                                    // 6 of 6 allowed
        a1->setExp(4);                                    // the remaining points: 10 - 6 - 4 = 0 (a1 may take 5)
        CHECK_EQ(exp->getRemainingPoints(), 0);
        host.log.clear();
        exp->getButtonNext()->SetEnabled(true);
        exp->OnButtonPressed(exp->getButtonNext());
        CHECK_EQ(host.joined(), std::string("customize"));
        CHECK(!exp->getButtonNext()->IsEnabled());

        // clicking the points bar gives everything back
        UIWidget *const pointsParent = exp->getCompositePoints()->GetParentWidget();
        CHECK(!exp->OnMessage(pointsParent, md));
        CHECK_EQ(a0->getExp(), 0);
        CHECK_EQ(a1->getExp(), 0);
        CHECK_EQ(exp->getRemainingPoints(), 10);
        CHECK(exp->OnMessage(exp->getButtonNext(), md));                         // other widgets: passed on
        UIMessage mu;
        mu.Type = UIMessage::LeftMouseUp;
        CHECK(exp->OnMessage(pointsParent, mu));                                  // only the mouse down

        // points can only be released up to what the player has and only fetched up to what is left
        CHECK_EQ(exp->releasePoints(5), 0);                  // already 10 of 10
        CHECK_EQ(exp->fetchPoints(4), 4);
        CHECK_EQ(exp->fetchPoints(100), 6);
        CHECK_EQ(exp->getRemainingPoints(), 0);
        CHECK_EQ(exp->fetchPoints(1), 0);
        CHECK_EQ(exp->releasePoints(3), 3);
        CHECK_EQ(exp->releasePoints(100), 7);
        CHECK_EQ(exp->getRemainingPoints(), 10);

        // the messages through the transceivers
        host.log.clear();
        CraftMessages::emitExperiment(0);                                         // the answer of an experimentation round: refresh the attributes
        CHECK_EQ(exp->getAttribs().size(), static_cast<size_t>(2));
        host.attribs[0].current = 0.5f;                                           // the server moved the current value
        CraftMessages::emitExperiment(0);
        CHECK_EQ(N(textOf(a0->getTextValue())), std::string("50%"));
        CHECK_EQ(a0->getExp(), 0);                                                // setAttrib resets the spent exp
        // the customize message makes the window leave on the next update: without the schematic option the customization window opens
        g_created.clear();
        CuiMediatorFactory::clearActivatedThisFrame();
        CraftMessages::emitCustomize(4);
        CHECK(exp->getTransition());
        host.manufacture = false;
        exp->update(0.0f);
        CHECK(!exp->isActive());                                                  // deactivate
        CHECK_EQ(host.finalState, 1);                                             // setFinalState(1): prototype
        CHECK_EQ(g_created.size(), static_cast<size_t>(1));
        CHECK(!g_created.empty() && g_created[0] == "WS_CraftCustomize");
        // with the manufacture option the choice window opens
        exp->activate();
        g_created.clear();
        CuiMediatorFactory::clearActivatedThisFrame();
        host.manufacture = true;
        host.finalState = 0;
        CraftMessages::emitCustomize(4);
        exp->update(0.0f);
        CHECK(!g_created.empty() && g_created[0] == "WS_CraftOption");
        CHECK_EQ(host.finalState, 0);

        // the session ends: close next frame, and closing makes the manager stop the session with that flag
        exp->activate();
        host.log.clear();
        CraftMessages::emitSessionEnded(true);
        CHECK(exp->getSessionEnded());
        CHECK(exp->isCloseNextFrame());
        CHECK(exp->close());
        CHECK_EQ(host.joined(), std::string("stop:10"));
        // the messages are disconnected after deactivation
        exp->deactivate();
        CHECK(exp->getAttribs().empty());
        const bool wasEnded = exp->getSessionEnded();
        CraftMessages::emitSessionEnded(false);
        CHECK_EQ(exp->getSessionEnded(), wasEnded);
        // an activation without a session ends it at once
        host.stage = 0;
        exp->activate();
        CHECK(exp->getSessionEnded());
        exp->deactivate();
        exp->release();
        flush();
        CraftResultHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the option window
    void testOption()
    {
        std::printf("-- SwgCuiCraftOption\n");
        RecHost host;
        CraftResultHost::setHost(&host);
        UIPage *page = loadPage(optionDoc(), "option");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiCraftOption *opt = new SwgCuiCraftOption(*page);
        opt->fetch();
        CHECK(opt->getButtonSchematic() && opt->getButtonPrototype() && opt->getButtonExperiment());
        CHECK(opt->isCloseable());

        // a session at the experimentation stage with a schematic option and experimentation attributes: all three buttons
        host.stage = 3;
        host.manufacture = true;
        host.schematic = true;
        host.attribs.push_back(attr("alpha", 0, 1, 1, 0.5f));
        opt->activate();
        CHECK(opt->isActive() && opt->isUpdating());
        CHECK(opt->getButtonSchematic()->IsEnabled() && opt->getButtonSchematic()->IsVisible());
        CHECK(opt->getButtonPrototype()->IsEnabled());
        CHECK(opt->getButtonExperiment()->IsVisible());
        opt->deactivate();
        // another stage / without the schematic option: no experiment button, no schematic button (canExperiment needs stage 3)
        host.stage = 2;
        host.manufacture = false;
        opt->activate();
        CHECK(!opt->getButtonSchematic()->IsEnabled() && !opt->getButtonSchematic()->IsVisible());
        CHECK(!opt->getButtonExperiment()->IsVisible());
        opt->deactivate();
        // stage 3 but the schematic has no experimentation attributes
        host.stage = 3;
        host.attribs.clear();
        opt->activate();
        CHECK(!opt->getButtonExperiment()->IsVisible());

        // buttons
        host.log.clear();
        opt->OnButtonPressed(opt->getButtonPrototype());
        CHECK_EQ(host.joined(), std::string("finalState:1,customize"));
        CHECK(!opt->getButtonPrototype()->IsEnabled());
        host.log.clear();
        opt->OnButtonPressed(opt->getButtonSchematic());                      // no datapad known: the room check passes
        CHECK_EQ(host.joined(), std::string("finalState:2,customize"));
        CHECK(!opt->getButtonSchematic()->IsEnabled());
        // the experiment button only works at the experimentation stage; otherwise "You can't do that." and nothing else happens
        host.stage = 4;
        host.log.clear();
        opt->OnButtonPressed(opt->getButtonExperiment());
        CHECK(host.log.empty());
        CHECK(opt->isActive());
        host.stage = 3;
        g_created.clear();
        CuiMediatorFactory::clearActivatedThisFrame();
        opt->OnButtonPressed(opt->getButtonExperiment());
        CHECK_EQ(host.finalState, 0);
        CHECK(!opt->isActive());
        CHECK(!g_created.empty() && g_created[0] == "WS_CraftExperiment");

        // the customize message, then update: the window moves on to the customization window at stage 4
        opt->activate();
        g_created.clear();
        CuiMediatorFactory::clearActivatedThisFrame();
        CraftMessages::emitCustomize(4);
        CHECK(opt->getTransition());
        host.stage = 4;
        opt->update(0.0f);
        CHECK(!opt->isActive());
        CHECK(!g_created.empty() && g_created[0] == "WS_CraftCustomize");
        // any other stage: a warning, and the window is deactivated anyway
        host.stage = 3;
        opt->activate();
        g_created.clear();
        CuiMediatorFactory::clearActivatedThisFrame();
        CraftMessages::emitCustomize(4);
        opt->update(0.0f);
        CHECK(g_created.empty());

        // ---- the session ends
        opt->activate();
        host.log.clear();
        CraftMessages::emitSessionEnded(true);
        CHECK(opt->getSessionEnded() && opt->isCloseNextFrame());
        CHECK(opt->close());
        CHECK_EQ(host.joined(), std::string("stop:10"));
        opt->deactivate();
        host.stage = 0;
        opt->activate();
        CHECK(opt->getSessionEnded());
        opt->deactivate();
        opt->release();
        flush();
        CraftResultHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the summary window
    UITableModelDefault *makeModel()
    {
        UIDataSourceContainer *container = new UIDataSourceContainer;
        container->Attach(nullptr);
        for (int c = 0; c < 3; ++c)
        {
            UIDataSource *ds = new UIDataSource;
            ds->Attach(nullptr);
            ds->SetName(std::string("col") + std::to_string(c));
            ds->SetProperty(UILowerString("Type"), W(c == 2 ? "widget" : "text"));
            container->AddChild(ds);
        }
        UITableModelDefault *model = new UITableModelDefault;
        model->Attach(nullptr);
        model->SetDataSourceContainer(container);
        return model;
    }

    void testSummary()
    {
        std::printf("-- SwgCuiCraftSummary\n");
        RecHost host;
        CraftResultHost::setHost(&host);
        UIPage *page = loadPage(summaryDoc(), "summary");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiCraftSummary *sum = new SwgCuiCraftSummary(*page);
        sum->fetch();
        CHECK(sum->getButtonNext() && sum->getTable() && sum->getPageSampleBar() && sum->getTextSuccess() && sum->getMediatorInfo());
        CHECK(sum->isCloseable());
        CHECK(!sum->getPageSampleBar()->IsVisible());
        CHECK((sum->getTextSuccess()->GetFlags() & UIText::F_PreLocalized) != 0);
        CHECK(textOf(sum->getTextSuccess()).empty());
        UITableModelDefault *const model = makeModel();
        sum->getTable()->SetTableModel(model);

        host.stage = 5;
        host.schematic = true;
        host.assemblyResult = W("Amazing success");
        // two attributes: (cur - min) * (100 / (max - min)): (50 - 10) * (100 / 100) = 40 and (0.5 - 0) * (100 / 1) = 50; the names are the localized lower case ids
        host.attribs.push_back(attr("Alpha", 10.0f, 110.0f, 90.0f, 50.0f));
        host.attribs.push_back(attr("beta", 0.0f, 1.0f, 1.0f, 0.5f));
        sum->activate();
        CHECK(sum->isActive());
        CHECK_EQ(N(textOf(sum->getTextSuccess())), std::string("Amazing success"));
        CHECK(sum->getTable()->IsVisible());
        CHECK_EQ(model->GetRowCount(), 2);
        UIString a, b, c;
        model->GetValueAtText(0, 0, a);
        model->GetValueAtText(0, 1, b);
        model->GetValueAtText(1, 0, c);
        CHECK_EQ(N(a), std::string("Alpha Quality"));
        CHECK_EQ(N(b), std::string("40"));
        CHECK_EQ(N(c), std::string("Beta Quality"));
        model->GetValueAtText(1, 1, b);
        CHECK_EQ(N(b), std::string("50"));
        CHECK_EQ(sum->getBars().size(), static_cast<size_t>(2));
        // the bar widget of the value column: width 5 - ftol(percent * -0.95); the sample bar is 120 wide with the value image at x = 5: the page gets 5 * 2 + 100
        if (sum->getBars().size() == 2)
        {
            UIPage *const bar0 = sum->getBars()[0];
            UIWidget *const v0 = dynamic_cast<UIWidget *>(bar0->GetObjectFromPath("value"));
            CHECK(v0 != nullptr);
            CHECK_EQ(bar0->GetWidth(), 110L);
            if (v0)
                CHECK_EQ(v0->GetWidth(), 5L + static_cast<long>(40.0 * static_cast<double>(0.95f)));      // 5 - ftol(40 * -0.95f): the float constant is 0.949999988, the product -37.99999952 truncates to -37 at 53 bit precision (a test process; the retail 24 bit gives -38)
            CHECK_EQ(bar0->GetLocation().x, 0L);
            CHECK(bar0->GetParent() == page);
        }
        // the retail client runs the x87 at 24 bit precision (FloatingPointUnit::install): the same bar rounds the product -37.99999952 to the float -38.0 and the width is 5 + 38
        sum->deactivate();
        {
            unsigned int saved = 0;
            swgTestControlfp(&saved, 0, 0);
            unsigned int ignored = 0;
            swgTestControlfp(&ignored, _PC_24, _MCW_PC);
            host.attribs.clear();
            host.attribs.push_back(attr("Alpha", 10.0f, 110.0f, 90.0f, 50.0f));
            sum->activate();
            if (sum->getBars().size() == 1)
            {
                UIWidget *const v0 = dynamic_cast<UIWidget *>(sum->getBars()[0]->GetObjectFromPath("value"));
                CHECK(v0 != nullptr);
                if (v0)
                    CHECK_EQ(v0->GetWidth(), 5L + 38L);
            }
            else
                CHECK_EQ(sum->getBars().size(), static_cast<size_t>(1));
            sum->deactivate();
            swgTestControlfp(&ignored, saved & _MCW_PC, _MCW_PC);
        }
        // the attributes' number decides on the table visibility
        CHECK(sum->getBars().empty());
        host.attribs.clear();
        sum->activate();
        CHECK(!sum->getTable()->IsVisible());
        CHECK_EQ(model->GetRowCount(), 0);
        sum->deactivate();

        // the next button: from crafting level 2 on the option window when something can be chosen, otherwise the customization window
        struct Case { int level; bool manufacture; int stage; const char *expected; };
        const Case cases[] = {
            { 2, true, 5, "WS_CraftOption" },
            { 2, false, 5, "WS_CraftCustomize" },       // nothing to choose: prototype
            { 1, true, 5, "WS_CraftCustomize" },        // level 1: always the prototype
            { 0, true, 5, "WS_CraftCustomize" },
            { 3, false, 3, "WS_CraftOption" },          // stage 3 and experimentation attributes
        };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            host.craftingLevel = cases[i].level;
            host.manufacture = cases[i].manufacture;
            host.stage = cases[i].stage;
            host.attribs.clear();
            if (i == 4)
                host.attribs.push_back(attr("alpha", 0, 1, 1, 0.5f));
            host.finalState = 0;
            sum->activate();
            g_created.clear();
            CuiMediatorFactory::clearActivatedThisFrame();
            sum->OnButtonPressed(sum->getButtonNext());
            CHECK(!sum->isActive());
            CHECK(g_created.size() == 1 && g_created[0] == cases[i].expected);
            CHECK_EQ(host.finalState, std::string(cases[i].expected) == "WS_CraftCustomize" ? 1 : 0);
        }
        // any other button does nothing
        sum->activate();
        host.stage = 5;
        g_created.clear();
        sum->OnButtonPressed(sum->getTable());
        CHECK(sum->isActive() && g_created.empty());

        // the clock notification closes a window that waits for its transition and the session end
        sum->setTransition(true);
        sum->Notify(nullptr, nullptr, UINotification::ObjectChanged);
        CHECK(!sum->isActive() && !sum->getTransition());
        sum->activate();
        host.log.clear();
        CraftMessages::emitSessionEnded(true);
        CHECK(sum->getSessionEnded() && sum->isCloseNextFrame());
        CHECK(sum->close());
        CHECK_EQ(host.joined(), std::string("stop:10"));
        sum->deactivate();
        host.stage = 0;
        sum->activate();
        CHECK(sum->getSessionEnded());
        sum->deactivate();
        sum->release();
        flush();
        CraftResultHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the default host
    TangibleObject *makeTangible(const char *name);

    void testDefaultHost()
    {
        std::printf("-- the default CraftResultHost (real object services, UNIMPLEMENTED manager services)%s", "\n");
        CraftResultHost::clearUnimplementedReports();
        CraftResultHost::Host base;
        TangibleObject *const t = makeTangible("object/tangible/test/shared_craft_default.iff");
        // a tangible object without customization data: nothing to customize
        CHECK(!base.hasCustomizationData(*t));
        CHECK(!base.setPaletteVariableValue(*t, "/private/index_color_1", 3));
        // the final state is kept by the host itself until the manager exists
        CHECK_EQ(base.getFinalState(), 0);
        base.setFinalState(CraftResultHost::FS_schem);
        CHECK_EQ(base.getFinalState(), static_cast<int>(CraftResultHost::FS_schem));
        // the manager services report UNIMPLEMENTED once each and answer "nothing there"
        CHECK_EQ(base.findCurrentStage(), 0);
        CHECK_EQ(base.findCurrentStage(), 0);
        CHECK(!CraftResultHost::isCrafting());
        CHECK(base.getSchematicPrototype() == nullptr);
        CHECK(!base.canManufacture());
        CHECK(!base.getSinglePlayer());
        int reports = 0;
        for (size_t i = 0; i < CraftResultHost::unimplementedReports().size(); ++i)
            if (CraftResultHost::unimplementedReports()[i].find("findCurrentStage") != std::string::npos)
                ++reports;
        CHECK_EQ(reports, 1);
        // the schematic queries without a schematic
        CHECK(!base.hasManufactureSchematic());
        CHECK_EQ(base.getExperimentAttribCount(), 0);
        CHECK_EQ(base.getCustomizationCount(), 0);
        CHECK_EQ(base.getCustomAppearanceCount(), 0);
        StringId id;
        float a = 0, b = 0, c = 0, d = 0;
        CHECK(!CraftResultHost::findManufactureSchematicAttributeValues(0, id, a, b, c, d));
        CHECK(!CraftResultHost::canExperiment());
        // the colour pickers of the customization window (`new 0xdc`) are the real CuiColorPicker, which needs a UIVolumePage "volumePage":
        // on a page whose volume page is the loader's placeholder (the installed assets: no UIVolumePage class) the default host reports UNIMPLEMENTED and makes none
        {
            UIPage *const assetLikePage = loadPage("<Page Name='top' Size='200,200'><Page Name='cp' Size='100,100'><Data Name='CodeData' volumePage='volume'/>"
                                                   "<VolumePage Name='volume' Size='100,80'/></Page></Page>",
                                                   "cp");
            CHECK(assetLikePage != nullptr);
            if (assetLikePage)
            {
                CHECK(base.createColorPicker(*assetLikePage) == nullptr);
                int pickerReports = 0;
                for (size_t i = 0; i < CraftResultHost::unimplementedReports().size(); ++i)
                    if (CraftResultHost::unimplementedReports()[i].find("UIVolumePage") != std::string::npos)
                        ++pickerReports;
                CHECK_EQ(pickerReports, 1);
            }
        }
        // with a volume page: the real picker; its constructor empties the volume page, setTarget publishes TargetVariable / TargetRangeMax on the page;
        // getCurrentIndex answers -1 without a target object
        {
            UIPage *const pickerPage = loadPage("<Page Name='top' Size='200,200'><Page Name='cp' Size='100,100'><Data Name='CodeData' volumePage='volume'/>"
                                                "<TestVolumePage Name='volume' Size='100,80'><Button Name='x'/></TestVolumePage></Page></Page>",
                                                "cp");
            CHECK(pickerPage != nullptr);
            if (pickerPage)
            {
                CraftResultHost::ColorPicker *const picker = base.createColorPicker(*pickerPage);
                CHECK(picker != nullptr);
                if (picker)
                {
                    picker->fetch();
                    CHECK(pickerPage->GetObjectFromPath("volume.x") == nullptr);
                    CHECK(!picker->isActive());
                    picker->setTarget(NetworkId(), "/private/index_color_1", 2, 8);
                    CHECK_EQ(picker->getTargetVariable(), std::string("/private/index_color_1"));
                    UIString prop;
                    pickerPage->GetProperty(UILowerString("TargetVariable"), prop);
                    CHECK_EQ(N(prop), std::string("/private/index_color_1"));
                    // no variable found: the range is clipped to [max(0, 2), min(0, 8)]
                    pickerPage->GetProperty(UILowerString("TargetRangeMax"), prop);
                    CHECK_EQ(N(prop), std::string("0"));
                    CHECK_EQ(picker->getValue(), -1);
                    // Locally created alternative appearance objects have no server network id.
                    // They still participate in the original picker's watched-object list.
                    CraftResultHost::clearUnimplementedReports();
                    t->setNetworkId(NetworkId());
                    std::vector<Watcher<TangibleObject> > localObjects;
                    localObjects.push_back(Watcher<TangibleObject>(t));
                    LocalPreviewDialogsHost previewHost;
                    previewHost.object = t;
                    CuiDialogsHost::setHost(&previewHost);
                    picker->setTarget(NetworkId(), "color", 0, 8);
                    previewHost.selected = 5;
                    picker->setLinkedObjects(localObjects, true);
                    CHECK_EQ(previewHost.value, 5);
                    bool lostPreview = false;
                    for (size_t i = 0; i < CraftResultHost::unimplementedReports().size(); ++i)
                        if (CraftResultHost::unimplementedReports()[i].find("without a network id") != std::string::npos)
                            lostPreview = true;
                    CHECK(!lostPreview);
                    picker->release();
                    CuiDialogsHost::setHost(nullptr);
                }
            }
        }
        delete t;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the customization window
    TangibleObject *makeTangible(const char *name)
    {
        TangibleObject *const t = new TangibleObject(new ClientTangibleObjectTemplate(name));
        return t;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the complexity bar
    void testComplexity()
    {
        std::printf("-- SwgCuiCraftExperiment::updateComplexity and the ComplexityChange message%s", "\n");
        RecHost host;
        CraftResultHost::setHost(&host);
        host.stage = 3;
        host.curPoints = 4;
        host.schematic = true;
        TangibleObject *const proto = makeTangible("object/tangible/test/shared_craft_complexity.iff");
        host.proto = proto;
        UIPage *page = loadPage(experimentDoc(), "experiment");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiCraftExperiment *exp = new SwgCuiCraftExperiment(*page);
        exp->fetch();
        exp->activate();
        // complexity 0: a bar of height 0 at the bottom of its parent (100 high, no margin property: all zero)
        UIPage *const bar = exp->getPageComplexityCur();
        CHECK_EQ(bar->GetHeight(), 0L);
        CHECK_EQ(N(textOf(exp->getTextComplexityCur())), std::string("0"));
        // the object announces a new complexity (ClientObject::setComplexity -> ComplexityChange): the bar follows
        host.log.clear();
        proto->setComplexity(50.0f);
        CHECK_EQ(bar->GetHeight(), 50L);                                            // (100 - 0 - 0) * 50 / 100
        CHECK_EQ(bar->GetLocation().y, 50L);                                        // parent height - bar height - margin bottom
        CHECK_EQ(N(textOf(exp->getTextComplexityCur())), std::string("50"));
        // the bar colour is blended from cyan (0, 255, 255) to violet (255, 0, 255) by complexity * 0.01 = 0.5: trunc(0 + 255 * 0.5), trunc(255 - 255 * 0.5), 255, 255
        CHECK(host.joined().find("effectorColor:127,127,255,255,effectorRestart") != std::string::npos);
        // another object's complexity does not matter
        TangibleObject *const other = makeTangible("object/tangible/test/shared_craft_other.iff");
        host.log.clear();
        other->setComplexity(10.0f);
        CHECK(host.log.empty());
        CHECK_EQ(bar->GetHeight(), 50L);
        // fractional complexities truncate (__ftol)
        proto->setComplexity(99.9f);
        CHECK_EQ(bar->GetHeight(), 99L);
        CHECK_EQ(N(textOf(exp->getTextComplexityCur())), std::string("99"));
        // the margin of the parent shrinks the usable height: marginValue is read as a rect (left, top, right, bottom)
        static_cast<UIWidget *>(bar->GetParent())->SetProperty(UILowerString("marginValue"), W("0,10,0,20"));
        proto->setComplexity(50.0f);
        CHECK_EQ(bar->GetHeight(), 35L);                                            // (100 - 20 - 10) * 50 / 100
        CHECK_EQ(bar->GetLocation().y, 100L - 35L - 20L);
        exp->deactivate();
        exp->release();
        flush();
        delete other;
        delete proto;
        CraftResultHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the single player test data
    void testSinglePlayer()
    {
        std::printf("-- the single player test attributes%s", "\n");
        RecHost host;
        CraftResultHost::setHost(&host);
        host.stage = 3;
        host.curPoints = 6;
        host.singlePlayer = true;
        UIPage *page = loadPage(experimentDoc(), "experiment");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiCraftExperiment *exp = new SwgCuiCraftExperiment(*page);
        exp->fetch();
        exp->activate();
        // three attribute rows are built by the single player branch -- the rows are then refreshed from the (absent) manufacture schematic by updateAttribs,
        // exactly like the original: without a schematic every row ends up with the empty id and zero values
        CHECK_EQ(exp->getAttribs().size(), static_cast<size_t>(3));
        for (size_t i = 0; i < exp->getAttribs().size(); ++i)
        {
            SwgCuiCraftExperiment::Attrib *const a = exp->getAttribs()[i];
            CHECK_EQ(a->getIndex(), static_cast<int>(i));
            CHECK(a->getName().getTable().empty() && a->getName().getText().empty());
            CHECK(a->getMin() == 0.0f && a->getMax() == 0.0f && a->getCur() == 0.0f && a->getResourceMax() == 0.0f);
        }
        exp->deactivate();
        exp->release();
        flush();

        // the summary: five attributes "string_%d" of the table "client_test_table", the first at its minimum, the others at 10 + random * 3.7252903e-08
        {
            std::map<std::string, std::map<std::string, std::string> > t;
            t["client_test_table"]["string_0"] = "S zero";
            t["client_test_table"]["string_3"] = "S three";
            installLocalization(t);
        }
        host.stage = 5;
        host.schematic = true;                            // the single player branch lives inside `if (manufacture schematic)`
        host.randomValue = 1 << 30;                       // 0x40000000 * 3.7252903e-08 + 10 = 50.0000000...
        UIPage *sp = loadPage(summaryDoc(), "summary");
        SwgCuiCraftSummary *sum = new SwgCuiCraftSummary(*sp);
        sum->fetch();
        UITableModelDefault *const model = makeModel();
        sum->getTable()->SetTableModel(model);
        sum->activate();
        CHECK_EQ(model->GetRowCount(), 5);
        UIString v;
        model->GetValueAtText(0, 0, v);
        CHECK_EQ(N(v), std::string("S zero"));
        model->GetValueAtText(0, 1, v);
        CHECK_EQ(N(v), std::string("0"));                                       // (10 - 10) * (100 / 110)
        model->GetValueAtText(3, 0, v);
        CHECK_EQ(N(v), std::string("S three"));
        model->GetValueAtText(3, 1, v);
        CHECK_EQ(N(v), std::string("36"));                                      // (50 - 10) * (100 / 110) = 36.36
        CHECK_EQ(sum->getBars().size(), static_cast<size_t>(5));
        sum->deactivate();
        sum->release();
        flush();
        installTables();
        CraftResultHost::setHost(nullptr);
    }

    void testCustomize()
    {
        std::printf("-- SwgCuiCraftCustomize\n");
        RecHost host;
        CraftResultHost::setHost(&host);
        UIPage *page = loadPage(customizeDoc(true), "customize");
        CHECK(page != nullptr);
        if (!page)
            return;
                SwgCuiCraftCustomize *cust = new SwgCuiCraftCustomize(*page);
                cust->fetch();
        CHECK(cust->getButtonNext() && cust->getButtonPractice() && cust->getTextboxName() && cust->getTextboxLimit() && cust->getComboAppearance() && cust->getSliderLimit() &&
              cust->getCheckPractice() && cust->getPageCustom() && cust->getInfo());
        CHECK(cust->isCloseable());
        FakeObjectViewer *const viewer = dynamic_cast<FakeObjectViewer *>(cust->getViewer());
        CHECK(viewer != nullptr);
        if (!viewer)
            return;
        // the viewer set-up of the constructor, in order
        CHECK_EQ(viewer->joined(), std::string("autoZoomOutOnly:0,zoomInWhileTurn:0,forceTarget:0,lod:3,lodBiasOverride:1"));
        CHECK_EQ(host.pickers.size(), static_cast<size_t>(4));                       // four colour pickers on colorPicker0 .. 3
        CHECK(cust->getTextboxLimit()->IsNumericInteger() && cust->getTextboxLimit()->IsNumericNegative());

        // ---- activation, final state "schematic": limit visible, practice hidden
        host.stage = 4;
        host.finalState = 2;
        cust->activate();
        CHECK(cust->isActive());
        CHECK(cust->getButtonNext()->IsEnabled() && cust->getButtonPractice()->IsEnabled());
        CHECK(cust->getTextboxLimit()->IsVisible());
        CHECK(!cust->getCheckPractice()->IsVisible());
        CHECK(cust->getButtonNext()->IsVisible() && !cust->getButtonPractice()->IsVisible());
        CHECK_EQ(N(cust->getTextboxLimit()->GetLocalText()), std::string("1000"));
        CHECK_EQ(cust->getSliderLimit()->GetLowerLimit(), 0);
        CHECK_EQ(cust->getSliderLimit()->GetUpperLimit(), 1000);
        CHECK_EQ(cust->getSliderLimit()->GetValue(), 1000);
        // no schematic / prototype: the name is emptied and the custom page hidden
        CHECK(!cust->getPageCustom()->IsVisible());
        CHECK(cust->getTextboxName()->GetLocalText().empty());
        cust->deactivate();

        // ---- the final state "prototype": the practice check box is visible; its state is remembered over deactivation
        host.finalState = 1;
        cust->activate();
        CHECK(cust->getCheckPractice()->IsVisible() && !cust->getTextboxLimit()->IsVisible());
        cust->getCheckPractice()->SetChecked(true, true);
        cust->deactivate();
        CHECK(cust->getPractice());
        cust->activate();
        CHECK(cust->getCheckPractice()->IsChecked());                               // restored from the remembered state
        cust->deactivate();

        // limit text box and slider follow each other
        cust->activate();
        cust->getSliderLimit()->SetValue(250, true);
        CHECK_EQ(N(cust->getTextboxLimit()->GetLocalText()), std::string("250"));
        CHECK(!cust->getIgnoreTextboxLimit());
        cust->getTextboxLimit()->SetLocalText(W("40"));
        cust->OnTextboxChanged(cust->getTextboxLimit());
        CHECK_EQ(cust->getSliderLimit()->GetValue(), 40);
        cust->OnSliderbarChanged(cust->getButtonNext());                            // a widget that is not the slider: ignored
        CHECK_EQ(N(cust->getTextboxLimit()->GetLocalText()), std::string("40"));

        // the buttons: the limit is checked first
        host.log.clear();
        host.schematic = true;
        host.finalState = 2;
        cust->getTextboxLimit()->SetLocalText(W("0"));
        cust->OnButtonPressed(cust->getButtonNext());
        CHECK(host.log.size() == 1 && host.log[0] == "infoBox");
        CHECK_EQ(host.infoBoxes.size(), static_cast<size_t>(1));
        if (!host.infoBoxes.empty())
            CHECK_EQ(N(host.infoBoxes[0]), std::string("Enter a limit from 1 to 1000"));
        host.log.clear();
        cust->getTextboxLimit()->SetLocalText(W("1001"));
        cust->OnButtonPressed(cust->getButtonPractice());
        CHECK_EQ(host.joined(), std::string("infoBox"));
        // a valid limit stores name and count in the schematic and completes
        host.log.clear();
        cust->getTextboxName()->SetLocalText(W("My Blaster"));
        cust->getTextboxLimit()->SetLocalText(W("1000"));
        cust->OnButtonPressed(cust->getButtonNext());
        // the combo box is still visible: the appearance index relative to the default (selection - 1) is stored too
        const std::string app = "appearance:" + std::to_string(static_cast<int>(cust->getComboAppearance()->GetSelectedIndex()) - 1);
        CHECK_EQ(host.joined(), std::string("name:My Blaster,count:1000,") + app + ",complete:00");
        host.log.clear();
        cust->getTextboxLimit()->SetLocalText(W("1"));
        cust->OnButtonPressed(cust->getButtonPractice());
        CHECK_EQ(host.joined(), std::string("name:My Blaster,count:1,") + app + ",complete:01");
        // without a schematic: "error, no manf schem" and nothing is stored, but the manager is still called
        host.schematic = false;
        host.log.clear();
        cust->OnButtonPressed(cust->getButtonNext());
        CHECK_EQ(host.joined(), std::string("complete:00"));
        cust->OnButtonPressed(cust->getButtonCancel());                              // no handler for the cancel button
        CHECK_EQ(host.joined(), std::string("complete:00"));

        // the completion message ends the window on the next update, which stops the session with `confirmed` true
        host.log.clear();
        CraftMessages::emitComplete(true);
        CHECK(cust->getTransition() && cust->getWasPrototype());
        CHECK(cust->isUpdating());
        cust->update(0.0f);
        CHECK(!cust->isActive());
        CHECK_EQ(host.joined(), std::string("stop:10"));
        CHECK(!cust->getTransition());

        // ---- the session ends
        cust->activate();
        host.log.clear();
        CraftMessages::emitSessionEnded(true);
        CHECK(cust->getSessionEnded() && cust->isCloseNextFrame());
        CHECK(cust->close());
        CHECK_EQ(host.joined(), std::string("stop:10"));
        cust->deactivate();
        host.stage = 0;
        cust->activate();
        CHECK(cust->getSessionEnded());
        cust->deactivate();

        // a prototype with colours and alternative appearances
        host.stage = 4;
        host.finalState = 1;
        host.schematic = true;
        TangibleObject *const proto = makeTangible("object/tangible/test/shared_craft_proto.iff");
        proto->setNetworkId(NetworkId(static_cast<int64_t>(4242)));
        host.proto = proto;
        TangibleObject *const alt = makeTangible("object/tangible/test/shared_craft_alt.iff");
        alt->setNetworkId(NetworkId(static_cast<int64_t>(4243)));
        host.templatesByName["object/tangible/test/shared_craft_alt.iff"] = alt;
        host.templateOfProto = makeTangible("object/tangible/test/shared_craft_fallback.iff");
        host.appearanceNames.push_back("object/tangible/test/shared_craft_alt.iff");
        host.appearanceNames.push_back("object/tangible/test/shared_craft_missing.iff");
        RecHost::Cust c1 = { "/private/index_color_1", 0, 7, 31, true };
        RecHost::Cust c2 = { "/private/index_color_2", 2, 5, 15, false };       // not a palette variable: skipped
        RecHost::Cust c3 = { "/private/index_color_3", 1, 3, 9, true };
        host.customizations.push_back(c1);
        host.customizations.push_back(c2);
        host.customizations.push_back(c3);
        host.pickerLog.clear();
        viewer->calls.clear();
        host.log.clear();
        cust->activate();
        // the viewer shows the prototype first, then the alternatives are created: an alternative that exists, and a missing one that falls back to the prototype's template
        CHECK(cust->getComboAppearance()->IsVisible());
        CHECK_EQ(cust->getObjects().size(), static_cast<size_t>(2));
        CHECK(cust->getObjects().size() == 2 && cust->getObjects()[0].getPointer() == alt);
        CHECK(cust->getObjects().size() == 2 && cust->getObjects()[1].getPointer() == host.templateOfProto);
        CHECK(viewer->objects.size() == 1 && viewer->objects[0] == proto);
        CHECK(host.joined().find("templateOfProto") != std::string::npos);
        CHECK_EQ(cust->getComboAppearance()->GetSelectedIndex(), 0L);
        // the palette variables: two accepted ones activate the first two pickers (in order), the third picker stays inactive
        CHECK(host.joined().find("palette:/private/index_color_1=7,palette:/private/index_color_2=5,palette:/private/index_color_3=3") != std::string::npos);
        CHECK(host.pickers[0]->active && host.pickers[1]->active && !host.pickers[2]->active && !host.pickers[3]->active);
        CHECK_EQ(host.pickers[0]->targetVariable, std::string("/private/index_color_1"));
        CHECK_EQ(host.pickers[1]->targetVariable, std::string("/private/index_color_3"));
        CHECK(host.pickers[0]->targetObject == proto->getNetworkId());
        CHECK(cust->getPageCustom()->IsVisible());                                  // colours / appearances to choose from
        // the name of the prototype is the default name
        CHECK_EQ(cust->getTextboxName()->GetLocalText(), proto->getLocalizedName());

        // a different appearance is selected: the viewer shows that object
        viewer->calls.clear();
        viewer->objects.clear();
        cust->getComboAppearance()->SetSelectedIndex(1, true);
        cust->OnGenericSelectionChanged(cust->getComboAppearance());
        CHECK(viewer->objects.size() == 1 && viewer->objects[0] == alt);
        CHECK(viewer->joined().find("clearObjects") != std::string::npos && viewer->joined().find("recomputeZoom") != std::string::npos);
        // index 0 shows the prototype again
        viewer->objects.clear();
        cust->getComboAppearance()->SetSelectedIndex(0, true);
        cust->OnGenericSelectionChanged(cust->getComboAppearance());
        CHECK(viewer->objects.size() == 1 && viewer->objects[0] == proto);
        // an index above the number of objects: "bad index" and nothing is added
        viewer->objects.clear();
        cust->OnGenericSelectionChanged(cust->getButtonNext());                     // not the combo: ignored
        CHECK(viewer->objects.empty());

        // ---- the buttons store what the pickers hold, the appearance relative to the default (selection - 1)
        host.pickers[0]->value = 21;
        host.pickers[1]->value = 4;
        cust->getComboAppearance()->SetSelectedIndex(2, true);
        host.log.clear();
        cust->getTextboxName()->SetLocalText(W("Fancy"));
        cust->getTextboxLimit()->SetLocalText(W("10"));
        cust->OnButtonPressed(cust->getButtonNext());
        CHECK_EQ(host.joined(), std::string("name:Fancy,count:10,custInfo:/private/index_color_1=21,custInfo:/private/index_color_3=4,appearance:1,complete:00"));
        // practice
        host.log.clear();
        cust->OnButtonPressed(cust->getButtonPractice());
        CHECK(host.joined().find("complete:01") != std::string::npos);

        // deactivation deletes the alternative objects and clears the viewer
        cust->deactivate();
        CHECK(cust->getObjects().empty());
        CHECK(viewer->joined().find("paused:1") != std::string::npos);

        delete proto;
        cust->release();
        flush();
        CraftResultHost::setHost(nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink([](int flags, const char *text) { std::printf("[report %x] %s", flags, text); });
    ClientObjectExternals::resetHooks();
    {
        UIRunner *runner = new UIRunner;
        runner->Attach(nullptr);
        CraftResultHost::Host host;
        host.runnerSetRunDelayAdvance(*runner, 100);
        UIString value;
        CHECK(runner->GetProperty(UIRunner::PropertyName::RunDelayAdvance, value));
        CHECK(value == UIUnicode::narrowToWide("100"));
        host.runnerSetPaused(*runner, false);
        CHECK(runner->GetProperty(UIRunner::PropertyName::RunPaused, value));
        CHECK(value == UIUnicode::narrowToWide("false"));
        host.runnerToggleAll(*runner, false);
        host.runnerSetPaused(*runner, true);
        runner->Detach(nullptr);
    }
    installTables();

    g_workspace = new FakeWorkspace;
    CuiMediatorHost::services().getGameWorkspace = []() -> CuiWorkspaceHost * { return g_workspace; };

    testSetup();
    // the stub constructors replace the real ones for the window switches (the real ones need the installed UI tree)
    CuiMediatorFactory::remove();
    CuiMediatorFactory::install();
    CuiMediatorFactory::addConstructor("WS_CraftOption", new RecordingConstructor("WS_CraftOption"));
    CuiMediatorFactory::addConstructor("WS_CraftCustomize", new RecordingConstructor("WS_CraftCustomize"));
    CuiMediatorFactory::addConstructor("WS_CraftExperiment", new RecordingConstructor("WS_CraftExperiment"));
    testExperiment();
    testOption();
    testSummary();
    testComplexity();
    testSinglePlayer();
    testDefaultHost();
    testCustomize();
    CuiMediatorHost::services().getGameWorkspace = nullptr;
    std::printf("w8_16_craft_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
