// w12_03_ui_effectors_test -- the UI effector classes (UIEffector, UIOpacityEffector, UILocationEffector, UIScrollLocationEffector, UISizeEffector,
// UIColorEffector, UIRotationEffector), their loaders, and UIManager's effector list (execute / cancel / step), with hand-derived expectations.
// This test pins the documented semantics and the binding to the widgets (OnShowEffector ... properties).
//
// Hand derivation notes (constants of the original: 1/60 = 0.016666668f, colour step = (unsigned char)(speed * 4.25f), heartbeat = one
// UI clock notification = one UIManager::Update() that reaches a tick):
//   opacity: step = speed / 60 per notification; from 1.0 to 0.0 at speed 1.0 the effector needs 60 steps (the last one lands on the target exactly)
//   colour:  speed 1.0 -> step 4 (4.25 truncated); white -> black: 255 - 4 * 63 = 3, the 64th step overshoots and stores the target
//   location / size: pixels per second -> seconds per pixel = 1 / speed; each heartbeat adds 1/60 s, the pixels are floor(time / secondsPerPixel)
//   rotation: step = 1 / (period * 60) turns per notification
#include "TestHarness.h"

#include "UIClock.h"
#include "UIColorEffector.h"
#include "UIEffector.h"
#include "UILoader.h"
#include "UILocationEffector.h"
#include "UILowerString.h"
#include "UIManager.h"
#include "UIOpacityEffector.h"
#include "UIOutputStream.h"
#include "UIPage.h"
#include "UIRotationEffector.h"
#include "UIScrollLocationEffector.h"
#include "UISizeEffector.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <type_traits>
#include <vector>

namespace
{
    UIString W(const char *s) { return UIUnicode::narrowToWide(s); }
    std::string N(const UIString &s) { return UIUnicode::wideToNarrow(s); }

    bool has(const UIBaseObject::UIPropertyNameVector &names, const char *name)
    {
        for (size_t i = 0; i < names.size(); ++i)
            if (names[i] == UILowerString(name))
                return true;
        return false;
    }

    std::string get(const UIBaseObject &o, const char *name)
    {
        UIString v;
        return o.GetProperty(UILowerString(name), v) ? N(v) : std::string("<none>");
    }

    class MemoryLoader : public UILoader
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool LoadStringFromResource(const UINarrowString &name, UINarrowString &out)
        {
            std::map<std::string, std::string>::const_iterator it = files.find(name);
            if (it == files.end())
                return false;
            out = it->second;
            return true;
        }
    };

    // a UI root with a fake millisecond clock: every update() is one UI clock notification (17 ms is always at least one 1/60 s tick)
    struct Rig
    {
        unsigned long now;
        UIPage *root;
        Rig() : now(1000), root(nullptr)
        {
            UIManager::SetTimeSource([this]() { return now; });
            root = new UIPage;
            root->SetName("root");
            UIManager::gUIManager().SetRootPage(root);   // takes the time base
        }
        ~Rig()
        {
            UIManager::gUIManager().SetRootPage(nullptr);
            UIManager::SetTimeSource([]() { return 0ul; });
        }
        void update(int n = 1)
        {
            for (int i = 0; i < n; ++i)
            {
                now += 17;
                UIManager::gUIManager().Update();
            }
        }
    };

    template <class T> T *makeIn(UIPage *parent, const char *name)
    {
        T *o = new T;
        o->SetName(name);
        parent->AddChild(o);
        return o;
    }
    template <class T, class... A> T *makeIn2(UIPage *parent, const char *name, A... args)
    {
        T *o = new T(args...);
        o->SetName(name);
        parent->AddChild(o);
        return o;
    }

    // ------------------------------------------------------------------------------------------------------------------------ type system / properties
    void testTypesAndProperties()
    {
        std::printf("types and properties\n");
        UIOpacityEffector *op = new UIOpacityEffector;
        UILocationEffector *loc = new UILocationEffector;
        UIScrollLocationEffector *scroll = new UIScrollLocationEffector;
        UISizeEffector *size = new UISizeEffector;
        UIColorEffector *col = new UIColorEffector;
        UIRotationEffector *rot = new UIRotationEffector;
        UIEffector *all[6] = { op, loc, scroll, size, col, rot };
        const char *names[6] = { "OpacityEffector", "LocationEffector", "ScrollLocationEffector", "SizeEffector", "ColorEffector", "RotationEffector" };
        const UITypeID ids[6] = { TUIOpacityEffector, TUILocationEffector, TUIScrollLocationEffector, TUISizeEffector, TUIColorEffector, TUIRotationEffector };
        for (int i = 0; i < 6; ++i)
        {
            CHECK_STR(all[i]->GetTypeName(), names[i]);
            CHECK(all[i]->IsA(ids[i]) && all[i]->IsA(TUIEffector) && all[i]->IsA(TUIObject));
            CHECK(!all[i]->IsA(TUIWidget));
            for (int j = 0; j < 6; ++j)
                if (j != i)
                    CHECK(!all[i]->IsA(ids[j]));
            UIBaseObject *c = all[i]->Clone();
            CHECK_STR(c->GetTypeName(), names[i]);
            c->Attach(nullptr);
            c->Detach(nullptr);
            // the sound properties of the base class
            CHECK(all[i]->SetProperty(UILowerString("SoundOnActivate"), W("snd_a")));
            CHECK(all[i]->SetProperty(UILowerString("SoundOnDeactivate"), W("snd_d")));
            CHECK(all[i]->SetProperty(UILowerString("SoundOnDelayActivate"), W("snd_x")));
            CHECK_EQ(get(*all[i], "SoundOnActivate"), std::string("snd_a"));
            CHECK_EQ(get(*all[i], "SoundOnDeactivate"), std::string("snd_d"));
            CHECK_EQ(get(*all[i], "SoundOnDelayActivate"), std::string("snd_x"));
            UIBaseObject::UIPropertyNameVector pn;
            all[i]->GetPropertyNames(pn, false);
            CHECK(has(pn, "SoundOnActivate") && has(pn, "SoundOnDeactivate") && has(pn, "SoundOnDelayActivate"));
        }

        // opacity: defaults 0 / 0 / 0 / false / false ("%0.2f" formatting), step = speed / 60
        CHECK_EQ(get(*op, "Speed"), std::string("0.00"));
        CHECK(op->SetProperty(UILowerString("Speed"), W("1.5")));
        CHECK(std::fabs(op->GetOpacityStep() - 0.025f) < 1e-7f);
        CHECK(op->SetProperty(UILowerString("TargetOpacity"), W("0.25")) && op->SetProperty(UILowerString("TargetOpacity2"), W("0.75")));
        CHECK(op->SetProperty(UILowerString("Background"), W("true")) && op->SetProperty(UILowerString("Cycling"), W("true")));
        CHECK_EQ(get(*op, "TargetOpacity"), std::string("0.25"));
        CHECK_EQ(get(*op, "TargetOpacity2"), std::string("0.75"));
        CHECK_EQ(get(*op, "Background"), std::string("true"));
        CHECK_EQ(get(*op, "Cycling"), std::string("true"));
        CHECK(!op->SetProperty(UILowerString("Speed"), W("fast")));
        UIBaseObject::UIPropertyNameVector pn;
        op->GetPropertyNames(pn, false);
        CHECK(has(pn, "Speed") && has(pn, "TargetOpacity") && has(pn, "TargetOpacity2") && has(pn, "Background") && has(pn, "Cycling"));

        // location / scroll location / size: "x,y" points
        CHECK(loc->SetProperty(UILowerString("TargetLocation"), W("10,20")) && loc->SetProperty(UILowerString("Speed"), W("30,40")));
        CHECK_EQ(get(*loc, "TargetLocation"), std::string("10,20"));
        CHECK_EQ(get(*loc, "Speed"), std::string("30,40"));
        CHECK(scroll->SetProperty(UILowerString("TargetScrollLocation"), W("1,2")));
        CHECK_EQ(get(*scroll, "TargetScrollLocation"), std::string("1,2"));
        CHECK(size->SetProperty(UILowerString("TargetSize"), W("64,32")) && size->SetProperty(UILowerString("Speed"), W("5,6")));
        CHECK_EQ(get(*size, "TargetSize"), std::string("64,32"));
        CHECK_EQ(get(*size, "Speed"), std::string("5,6"));

        // colour: defaults white / black, "#RRGGBB"; Background and BackgroundTint exclude each other, Icon excludes both
        CHECK_EQ(get(*col, "TargetColor"), std::string("#FFFFFF"));
        CHECK_EQ(get(*col, "TargetColor2"), std::string("#000000"));
        CHECK(col->SetProperty(UILowerString("TargetColor"), W("#102030")));
        CHECK_EQ(get(*col, "TargetColor"), std::string("#102030"));
        CHECK(col->SetProperty(UILowerString("Background"), W("true")));
        CHECK(col->SetProperty(UILowerString("BackgroundTint"), W("true")));
        CHECK(!col->GetBackground() && col->GetBackgroundTint());
        CHECK(col->SetProperty(UILowerString("Background"), W("true")));
        CHECK(col->GetBackground() && !col->GetBackgroundTint());
        CHECK(col->SetProperty(UILowerString("Icon"), W("true")));
        CHECK(!col->GetBackground() && !col->GetBackgroundTint() && col->GetIcon());
        CHECK(col->SetProperty(UILowerString("RestoreColor"), W("true")) && col->GetRestoreColor());
        CHECK(col->SetProperty(UILowerString("Speed"), W("1.0")));
        CHECK_EQ(static_cast<int>(col->GetStep()), 4);        // (unsigned char)(1.0 * 4.25)
        CHECK(col->SetProperty(UILowerString("Speed"), W("2.0")));
        CHECK_EQ(static_cast<int>(col->GetStep()), 8);
        CHECK(col->SetProperty(UILowerString("Speed"), W("0.2")));
        CHECK_EQ(static_cast<int>(col->GetStep()), 0);        // 0.85 truncates to 0: the effector never moves
        UIBaseObject::UIPropertyNameVector cpn;
        col->GetPropertyNames(cpn, false);
        CHECK(has(cpn, "PalTarget") && has(cpn, "PalTarget2") && has(cpn, "RestoreColor") && has(cpn, "TargetColor2") && has(cpn, "Speed"));

        // rotation: period 1 (step 1/60), cycling on, target 0 by default
        CHECK_EQ(get(*rot, "Period"), std::string("1.00"));
        CHECK_EQ(get(*rot, "Cycling"), std::string("true"));
        CHECK_EQ(get(*rot, "Target"), std::string("0.00"));
        CHECK(std::fabs(rot->GetStep() - 1.0f / 60.0f) < 1e-7f);
        CHECK(rot->SetProperty(UILowerString("Period"), W("2")));
        CHECK(std::fabs(rot->GetStep() - 1.0f / 120.0f) < 1e-7f);
        CHECK(rot->SetProperty(UILowerString("Period"), W("0")));
        CHECK_EQ(rot->GetStep(), 0.0f);

        for (int i = 0; i < 6; ++i)
        {
            all[i]->Attach(nullptr);
            all[i]->Detach(nullptr);
        }
    }

    // ------------------------------------------------------------------------------------------------------------------------ loader
    void testLoader()
    {
        std::printf("loader\n");
        std::string log;
        UIOutputStream::setSink([&log](const std::string &s) { log += s; });
        MemoryLoader loader;
        UILoader::UIObjectList tops;
        const char *doc =
            "<Page Name=\"effectors\">"
            "<OpacityEffector Name=\"fade\" TargetOpacity=\"0\" Speed=\"2\"/>"
            "<ColorEffector Name=\"tint\" TargetColor=\"#FF0000\" Speed=\"1\" BackgroundTint=\"true\"/>"
            "<LocationEffector Name=\"move\" TargetLocation=\"5,6\" Speed=\"10,10\"/>"
            "<ScrollLocationEffector Name=\"scroll\" TargetScrollLocation=\"0,9\" Speed=\"1,1\"/>"
            "<SizeEffector Name=\"grow\" TargetSize=\"7,8\" Speed=\"2,2\"/>"
            "<RotationEffector Name=\"spin\" Period=\"4\" Cycling=\"false\" Target=\"0.5\"/>"
            "</Page>";
        CHECK(loader.LoadFromString(doc, tops));
        CHECK_EQ(tops.size(), static_cast<size_t>(1));
        UIBaseObject *ns = tops.front();
        const char *kids[6] = { "fade", "tint", "move", "scroll", "grow", "spin" };
        const char *types[6] = { "OpacityEffector", "ColorEffector", "LocationEffector", "ScrollLocationEffector", "SizeEffector", "RotationEffector" };
        for (int i = 0; i < 6; ++i)
        {
            UIBaseObject *c = ns->GetChild(kids[i]);
            CHECK(c != nullptr);
            if (c)
            {
                CHECK_STR(c->GetTypeName(), types[i]);
                CHECK(c->IsA(TUIEffector));
            }
        }
        CHECK(log.empty());
        if (UIBaseObject *c = ns->GetChild("fade"))
        {
            CHECK_EQ(get(*c, "Speed"), std::string("2.00"));
            CHECK(std::fabs(static_cast<UIOpacityEffector *>(c)->GetOpacityStep() - 2.0f / 60.0f) < 1e-7f);
        }
        if (UIBaseObject *c = ns->GetChild("tint"))
        {
            CHECK_EQ(get(*c, "TargetColor"), std::string("#FF0000"));
            CHECK(static_cast<UIColorEffector *>(c)->GetBackgroundTint());
        }
        if (UIBaseObject *c = ns->GetChild("move"))
            CHECK_EQ(get(*c, "TargetLocation"), std::string("5,6"));
        if (UIBaseObject *c = ns->GetChild("scroll"))
            CHECK_EQ(get(*c, "TargetScrollLocation"), std::string("0,9"));
        if (UIBaseObject *c = ns->GetChild("grow"))
            CHECK_EQ(get(*c, "TargetSize"), std::string("7,8"));
        if (UIBaseObject *c = ns->GetChild("spin"))
        {
            CHECK_EQ(get(*c, "Cycling"), std::string("false"));
            CHECK_EQ(get(*c, "Target"), std::string("0.50"));
            CHECK(std::fabs(static_cast<UIRotationEffector *>(c)->GetStep() - 1.0f / 240.0f) < 1e-7f);
        }
        // the typed path lookup finds them (UIWidget::SendCallback does exactly this with the OnShowEffector value)
        UIPage *root = new UIPage;
        root->AddChild(ns);
        CHECK(root->GetObjectFromPath("/effectors.fade", TUIEffector) != nullptr);
        CHECK(root->GetObjectFromPath("/effectors.fade", TUIOpacityEffector) != nullptr);
        CHECK(root->GetObjectFromPath("/effectors.fade", TUIColorEffector) == nullptr);
        CHECK(root->GetObjectFromPath("/effectors.tint", TUIColorEffector) != nullptr);
        root->Attach(nullptr);
        root->Detach(nullptr);
        UIOutputStream::setSink(nullptr);
    }

    // ------------------------------------------------------------------------------------------------------------------------ Effect() arithmetic
    void testOpacityEffect()
    {
        std::printf("opacity effect\n");
        UIPage *page = new UIPage;
        page->Attach(nullptr);
        UIOpacityEffector *e = new UIOpacityEffector(0.0f, 1.0f, 1.0f, false);   // target 0, second target 1, speed 1.0, not cycling
        e->Attach(nullptr);
        CHECK(std::fabs(e->GetOpacityStep() - 1.0f / 60.0f) < 1e-9f);
        page->SetOpacity(1.0f);
        int calls = 0;
        UIEffector::EffectResult r = UIEffector::Continue;
        while (r == UIEffector::Continue && calls < 200)
        {
            r = e->Effect(page);
            ++calls;
            if (r == UIEffector::Continue)
                CHECK(std::fabs(page->GetOpacity() - (1.0f - static_cast<float>(calls) / 60.0f)) < 2e-5f);
        }
        CHECK(calls == 60 || calls == 61);         // 60 steps of 1/60 reach 0 (single precision may leave a residue that needs one more)
        CHECK_EQ(static_cast<int>(r), static_cast<int>(UIEffector::Stop));
        CHECK_EQ(page->GetOpacity(), 0.0f);        // the last step stores the target exactly
        // at the target already: one more step still stores the target and stops
        CHECK_EQ(static_cast<int>(e->Effect(page)), static_cast<int>(UIEffector::Stop));
        CHECK_EQ(page->GetOpacity(), 0.0f);
        // upwards
        e->SetTargetOpacity(1.0f);
        calls = 0;
        r = UIEffector::Continue;
        while (r == UIEffector::Continue && calls < 200)
        {
            r = e->Effect(page);
            ++calls;
        }
        CHECK(calls == 60 || calls == 61);
        CHECK_EQ(page->GetOpacity(), 1.0f);
        // a non-widget is not an error, it just stops
        UIOpacityEffector *other = new UIOpacityEffector;
        other->Attach(nullptr);
        CHECK_EQ(static_cast<int>(e->Effect(other)), static_cast<int>(UIEffector::Stop));
        other->Detach(nullptr);

        // cycling: 0 -> 1 -> 0 ..., never stops, the half of the cycle is remembered in the widget property UIColorEffectorCycle
        UIOpacityEffector *cyc = new UIOpacityEffector(0.5f, 1.0f, 60.0f, true);   // step 1.0: one step reaches the target
        cyc->Attach(nullptr);
        page->SetOpacity(1.0f);
        CHECK_EQ(static_cast<int>(cyc->Effect(page)), static_cast<int>(UIEffector::Continue));
        CHECK_EQ(page->GetOpacity(), 0.5f);          // arrived at TargetOpacity: the cycle flag is set
        CHECK(get(*page, "UIColorEffectorCycle") == "1");
        CHECK_EQ(static_cast<int>(cyc->Effect(page)), static_cast<int>(UIEffector::Continue));
        CHECK_EQ(page->GetOpacity(), 1.0f);          // towards TargetOpacity2
        CHECK(get(*page, "UIColorEffectorCycle") == "<none>");   // arrived: the flag is gone
        CHECK_EQ(static_cast<int>(cyc->Effect(page)), static_cast<int>(UIEffector::Continue));
        CHECK_EQ(page->GetOpacity(), 0.5f);

        // background opacity: the alpha of the background colour (alpha 255 * (1/255) steps)
        UIOpacityEffector *bg = new UIOpacityEffector(0.0f, 0.0f, 60.0f, false);   // step 1.0
        bg->SetProperty(UILowerString("Background"), W("true"));
        bg->Attach(nullptr);
        page->SetBackgroundOpacity(0.5f);
        CHECK_EQ(static_cast<int>(bg->Effect(page)), static_cast<int>(UIEffector::Stop));
        CHECK(std::fabs(page->GetBackgroundOpacity()) < 1e-6f);

        bg->Detach(nullptr);
        cyc->Detach(nullptr);
        e->Detach(nullptr);
        page->Detach(nullptr);
    }

    void testColorEffect()
    {
        std::printf("colour effect\n");
        UIPage *page = new UIPage;
        page->Attach(nullptr);
        page->SetColor(UIColor(255, 255, 255, 200), false);
        UIColorEffector *e = new UIColorEffector(UIColor(0, 0, 0), 1.0f, false, false, false);   // white -> black, step 4
        e->Attach(nullptr);
        CHECK_EQ(static_cast<int>(e->GetStep()), 4);
        int calls = 0;
        UIEffector::EffectResult r = UIEffector::Continue;
        while (r == UIEffector::Continue && calls < 200)
        {
            r = e->Effect(page);
            ++calls;
            if (r == UIEffector::Continue)
            {
                CHECK_EQ(static_cast<int>(page->GetColor().r), 255 - 4 * calls);
                CHECK_EQ(static_cast<int>(page->GetColor().g), 255 - 4 * calls);
                CHECK_EQ(static_cast<int>(page->GetColor().b), 255 - 4 * calls);
            }
        }
        CHECK_EQ(calls, 64);                                   // 255 - 4 * 63 = 3: the 64th step overshoots and stores 0
        CHECK_EQ(static_cast<int>(page->GetColor().r), 0);
        CHECK_EQ(static_cast<int>(page->GetColor().a), 200);   // the alpha is not touched
        // channels arrive independently
        page->SetColor(UIColor(10, 100, 250), false);
        e->SetTargetColor(UIColor(20, 100, 240));
        CHECK_EQ(static_cast<int>(e->Effect(page)), static_cast<int>(UIEffector::Continue));
        CHECK(page->GetColor().r == 14 && page->GetColor().g == 100 && page->GetColor().b == 246);
        // a zero step (speed below 0.24) never runs
        UIColorEffector *still = new UIColorEffector(UIColor(1, 2, 3), 0.1f, false, false, false);
        still->Attach(nullptr);
        CHECK_EQ(static_cast<int>(still->Effect(page)), static_cast<int>(UIEffector::Stop));
        CHECK(page->GetColor().r == 14);

        // background colour / tint targets and RestoreColor
        UIColorEffector *bg = new UIColorEffector(UIColor(255, 0, 0), 60.0f, true, false, false);   // step (uchar)255: reaches any target at once
        bg->SetProperty(UILowerString("RestoreColor"), W("true"));
        bg->Attach(nullptr);
        page->SetBackgroundColor(UIColor(1, 2, 3));
        bg->OnCreate(page);                                     // remembers the background colour
        CHECK_EQ(static_cast<int>(bg->Effect(page)), static_cast<int>(UIEffector::Stop));
        CHECK(page->GetBackgroundColor().r == 255 && page->GetBackgroundColor().g == 0 && page->GetBackgroundColor().b == 0);
        bg->OnDestroy(page);                                    // ... and gives it back
        CHECK(page->GetBackgroundColor().r == 1 && page->GetBackgroundColor().g == 2 && page->GetBackgroundColor().b == 3);
        UIColorEffector *tint = new UIColorEffector(UIColor(9, 8, 7), 60.0f, false, true, false);
        tint->Attach(nullptr);
        tint->Effect(page);
        CHECK(page->GetBackgroundTint().r == 9 && page->GetBackgroundTint().g == 8 && page->GetBackgroundTint().b == 7);

        // cycling between the two targets
        UIColorEffector *cyc = new UIColorEffector(UIColor(200, 200, 200), 60.0f, false, false, false);
        cyc->SetProperty(UILowerString("Cycling"), W("true"));
        cyc->SetTargetColor2(UIColor(50, 50, 50));
        cyc->Attach(nullptr);
        CHECK_EQ(static_cast<int>(cyc->Effect(page)), static_cast<int>(UIEffector::Continue));
        CHECK(page->GetColor().r == 200);
        CHECK(get(*page, "UIColorEffectorCycle") == "1");
        CHECK_EQ(static_cast<int>(cyc->Effect(page)), static_cast<int>(UIEffector::Continue));
        CHECK(page->GetColor().r == 50);
        CHECK(get(*page, "UIColorEffectorCycle") == "<none>");

        cyc->Detach(nullptr);
        tint->Detach(nullptr);
        bg->Detach(nullptr);
        still->Detach(nullptr);
        e->Detach(nullptr);
        page->Detach(nullptr);
    }

    void testRotationEffect()
    {
        std::printf("rotation effect\n");
        UIPage *page = new UIPage;
        page->Attach(nullptr);
        UIRotationEffector *e = new UIRotationEffector;   // period 1: 1/60 turn per step, cycling
        e->Attach(nullptr);
        page->SetRotation(0.0f);
        CHECK_EQ(static_cast<int>(e->Effect(page)), static_cast<int>(UIEffector::Continue));
        CHECK(std::fabs(page->GetRotation() - 1.0f / 60.0f) < 1e-7f);
        // wraps: the whole turns are dropped
        page->SetRotation(5.99f);
        e->SetProperty(UILowerString("Period"), W("0.1"));         // step 1/6
        CHECK_EQ(static_cast<int>(e->Effect(page)), static_cast<int>(UIEffector::Continue));
        CHECK(std::fabs(page->GetRotation() - (0.99f + 1.0f / 6.0f - 1.0f)) < 1e-5f);

        // not cycling: stops on the target, forward
        UIRotationEffector *fwd = new UIRotationEffector;
        fwd->SetProperty(UILowerString("Cycling"), W("false"));
        fwd->SetProperty(UILowerString("Target"), W("0.5"));
        fwd->SetProperty(UILowerString("Period"), W("1"));
        fwd->Attach(nullptr);
        page->SetRotation(0.0f);
        int calls = 0;
        UIEffector::EffectResult r = UIEffector::Continue;
        while (r == UIEffector::Continue && calls < 200)
        {
            r = fwd->Effect(page);
            ++calls;
        }
        CHECK(calls >= 30 && calls <= 31);                          // 30 steps of 1/60 reach 0.5 (accumulated in single precision)
        CHECK_EQ(page->GetRotation(), 0.5f);
        // already on the target: stops at once
        CHECK_EQ(static_cast<int>(fwd->Effect(page)), static_cast<int>(UIEffector::Stop));

        // backward (negative period gives a negative step)
        UIRotationEffector *back = new UIRotationEffector;
        back->SetProperty(UILowerString("Cycling"), W("false"));
        back->SetProperty(UILowerString("Target"), W("0.25"));
        back->SetProperty(UILowerString("Period"), W("-1"));
        back->Attach(nullptr);
        CHECK(back->GetStep() < 0.0f);
        page->SetRotation(0.5f);
        calls = 0;
        r = UIEffector::Continue;
        while (r == UIEffector::Continue && calls < 200)
        {
            r = back->Effect(page);
            ++calls;
        }
        CHECK(calls >= 15 && calls <= 16);
        CHECK_EQ(page->GetRotation(), 0.25f);

        back->Detach(nullptr);
        fwd->Detach(nullptr);
        e->Detach(nullptr);
        page->Detach(nullptr);
    }

    // the clock listener part of location / scroll location / size: pixels per heartbeat from the speed, then Effect moves the widget
    template <class E> void pointEffectorCase(const char *what, const char *targetProperty, const UIPoint &speed, const UIPoint &target, const UIPoint &start, int heartbeats,
                                              const UIPoint &expect, void (*setup)(UIPage &, const UIPoint &), UIPoint (*read)(const UIPage &))
    {
        std::printf("%s\n", what);
        Rig rig;
        UIPage *page = makeIn<UIPage>(rig.root, "w");
        setup(*page, start);
        E *e = new E;
        e->SetSpeed(speed);
        e->SetProperty(UILowerString(targetProperty), W((std::to_string(target.x) + "," + std::to_string(target.y)).c_str()));
        e->Attach(nullptr);
        for (int i = 0; i < heartbeats; ++i)
        {
            rig.update();                 // the clock notifies the effector first or the manager first (pointer order): both orders are fine below
            e->Effect(page);
        }
        const UIPoint got = read(*page);
        CHECK_EQ(got.x, expect.x);
        CHECK_EQ(got.y, expect.y);
        e->Detach(nullptr);
    }

    void setLoc(UIPage &p, const UIPoint &v) { p.SetLocation(v, false); }
    UIPoint readLoc(const UIPage &p) { return p.GetLocation(); }
    void setSize(UIPage &p, const UIPoint &v) { p.SetSize(v); }
    UIPoint readSize(const UIPage &p) { return p.GetSize(); }
    void setScroll(UIPage &p, const UIPoint &v) { p.SetScrollLocation(v); }
    UIPoint readScroll(const UIPage &p) { return p.GetScrollLocation(); }

    void testPointEffectors()
    {
        // 60 pixels per second = 1 pixel per heartbeat; the heartbeat list below calls Effect once per notification, so N heartbeats move N pixels
        // (the very first notification may come after the first Effect depending on the pointer order of the listeners, hence the exact count is checked
        // through the stepper below and this case uses a target that is reached either way)
        pointEffectorCase<UILocationEffector>("location effect", "TargetLocation", UIPoint(60, 120), UIPoint(10, 20), UIPoint(0, 0), 50, UIPoint(10, 20), setLoc, readLoc);
        pointEffectorCase<UISizeEffector>("size effect", "TargetSize", UIPoint(60, 60), UIPoint(8, 4), UIPoint(2, 2), 50, UIPoint(8, 4), setSize, readSize);
        pointEffectorCase<UIScrollLocationEffector>("scroll location effect", "TargetScrollLocation", UIPoint(60, 60), UIPoint(0, 9), UIPoint(5, 0), 50, UIPoint(0, 9), setScroll, readScroll);
        // moving downwards (target smaller than the start)
        pointEffectorCase<UILocationEffector>("location effect, negative", "TargetLocation", UIPoint(60, 60), UIPoint(-3, 2), UIPoint(0, 5), 50, UIPoint(-3, 2), setLoc, readLoc);
    }

    void testStepper()
    {
        std::printf("pixel stepper\n");
        // hand derivation: 1/60 s per heartbeat; speed 30 px/s -> 1/30 s per pixel -> 1 pixel every second heartbeat; speed 120 px/s -> 2 pixels per heartbeat;
        // speed 0 (or negative) never moves (seconds per pixel = FLT_MAX)
        UIEffectorStepper s;
        s.calculate(UIPoint(30, 120));
        s.notify();
        CHECK_EQ(s.change.x, 0);
        CHECK_EQ(s.change.y, 2);
        s.notify();
        CHECK_EQ(s.change.x, 1);
        CHECK_EQ(s.change.y, 2);
        s.notify();
        CHECK_EQ(s.change.x, 0);
        s.notify();
        CHECK_EQ(s.change.x, 1);
        UIEffectorStepper z;
        z.calculate(UIPoint(0, -5));
        for (int i = 0; i < 100; ++i)
            z.notify();
        CHECK_EQ(z.change.x, 0);
        CHECK_EQ(z.change.y, 0);

        // stepAxis: towards the target, clamped; equal values count as "not there" with a zero amount (the original's else branch)
        UIScalar v = 0;
        CHECK(UIEffectorStepper::stepAxis(v, 5, 2));
        CHECK_EQ(v, 2);
        CHECK(UIEffectorStepper::stepAxis(v, 5, 2));
        CHECK(!UIEffectorStepper::stepAxis(v, 5, 2));
        CHECK_EQ(v, 5);
        v = 7;
        CHECK(UIEffectorStepper::stepAxis(v, 7, 0));    // already there, amount 0: Continue
        CHECK(!UIEffectorStepper::stepAxis(v, 7, 1));   // amount 1: 6 < 7 overshoots, stores 7, done
        CHECK_EQ(v, 7);

        // a widget-level check of the whole path: 30 px/s moves 1 pixel per two heartbeats
        UILocationEffector *e = new UILocationEffector(UIPoint(10, 0), UIPoint(30, 30));
        e->Attach(nullptr);
        UIPage *page = new UIPage;
        page->Attach(nullptr);
        for (int i = 0; i < 8; ++i)
        {
            e->Notify(nullptr, nullptr, UINotification::ObjectChanged);
            e->Effect(page);
        }
        CHECK_EQ(page->GetLocation().x, 4);   // heartbeats 2, 4, 6, 8 move a pixel
        page->Detach(nullptr);
        e->Detach(nullptr);
    }

    // ------------------------------------------------------------------------------------------------------------------------ the manager
    void testManagerList()
    {
        std::printf("manager list\n");
        Rig rig;
        UIManager &m = UIManager::gUIManager();
        UIPage *page = makeIn<UIPage>(rig.root, "w");
        UIPage *other = makeIn<UIPage>(rig.root, "o");
        UIOpacityEffector *fade = makeIn2<UIOpacityEffector>(rig.root, "fade", 0.0f, 1.0f, 60.0f, false);   // step 1.0: gone after one step
        page->SetOpacity(1.0f);
        const unsigned short pageRefs = page->GetRefCount();
        const unsigned short fadeRefs = fade->GetRefCount();

        m.ExecuteEffector(fade, page);
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(1));
        CHECK(m.HasEffector(fade, page) && !m.HasEffector(fade, other) && m.HasEffector(fade, nullptr));
        CHECK_EQ(page->GetRefCount(), static_cast<unsigned short>(pageRefs + 1));     // the manager holds both
        CHECK_EQ(fade->GetRefCount(), static_cast<unsigned short>(fadeRefs + 1));
        m.ExecuteEffector(fade, page);                                                // already running: ignored
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(1));
        m.ExecuteEffector(fade, page, true);                                          // duplicates allowed (the widget's ExecuteEffector does this)
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(2));
        m.ExecuteEffector(fade, other);
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(3));

        m.CancelEffector(fade, page);                                                 // every entry of this effector on `page`
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(1));
        CHECK(!m.HasEffector(fade, page) && m.HasEffector(fade, other));
        CHECK_EQ(page->GetRefCount(), pageRefs);
        m.CancelEffector(fade, nullptr);                                              // a null context: on every object
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(0));
        CHECK_EQ(fade->GetRefCount(), fadeRefs);

        // stepping: the effector runs once per clock notification and ends itself; the references are given back
        m.ExecuteEffector(fade, page);
        CHECK_EQ(page->GetOpacity(), 1.0f);
        rig.update();
        CHECK_EQ(page->GetOpacity(), 0.0f);                      // step 1.0 lands exactly on the target: that step still answers Continue ...
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(1));
        rig.update();                                             // ... the next one finds it there, stores it again and stops
        CHECK_EQ(page->GetOpacity(), 0.0f);
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(0));
        // live2 fixes 3: the update also holds the widget under the pointer for the tooltip delay (UIManager +0x44)
        CHECK_EQ(page->GetRefCount(), static_cast<unsigned short>(pageRefs + (m.GetTooltipWidget() == page ? 1 : 0)));
        CHECK_EQ(fade->GetRefCount(), fadeRefs);

        // CancelEffectorsFor: by object and type
        UIColorEffector *tint = makeIn2<UIColorEffector>(rig.root, "tint", UIColor(0, 0, 0), 0.5f, false, false, false);   // step 2: stays a while
        page->SetOpacity(1.0f);
        UIOpacityEffector *slow = makeIn2<UIOpacityEffector>(rig.root, "slow", 0.0f, 1.0f, 0.5f, false);
        m.ExecuteEffector(slow, page);
        m.ExecuteEffector(tint, page);
        m.ExecuteEffector(tint, other);
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(3));
        m.CancelEffectorsFor(page, false, TUIColorEffector);
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(2));
        CHECK(!m.HasEffector(tint, page) && m.HasEffector(slow, page) && m.HasEffector(tint, other));
        m.CancelEffectorsFor(page);                                                   // default: every effector
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(1));
        // child objects
        UIPage *child = makeIn<UIPage>(other, "child");
        m.ExecuteEffector(slow, child);
        m.CancelEffectorsFor(other, false);
        CHECK(m.HasEffector(slow, child) && !m.HasEffector(tint, other));
        m.CancelEffectorsFor(other, true);
        CHECK(!m.HasEffector(slow, child) && !m.HasEffector(tint, other));
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(0));

        // destroying the object (or the effector) cancels its entries: nothing dangles
        UIPage *doomed = makeIn<UIPage>(rig.root, "doomed");
        m.ExecuteEffector(slow, doomed);
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(1));
        rig.root->RemoveChild(doomed);       // the page loses its parent reference; the manager still holds one
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(1));
        rig.update();                         // reference count 1: the pair is released, the page is destroyed
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(0));
        rig.root->RemoveChild(slow);
        rig.update();
    }

    // ------------------------------------------------------------------------------------------------------------------------ widget hooks
    void testWidgetHooks()
    {
        std::printf("widget hooks\n");
        Rig rig;
        UIManager &m = UIManager::gUIManager();
        UIPage *ns = makeIn<UIPage>(rig.root, "effectors");
        UIOpacityEffector *show = makeIn2<UIOpacityEffector>(ns, "fadeIn", 1.0f, 0.0f, 3.0f, false);     // step 0.05: 20 steps
        UIOpacityEffector *hide = makeIn2<UIOpacityEffector>(ns, "fadeOut", 0.0f, 0.0f, 3.0f, false);
        UIPage *w = makeIn<UIPage>(rig.root, "w");
        w->SetVisible(false);
        w->SetOpacity(0.0f);
        w->SetProperty(UILowerString("OnShowEffector"), W("/effectors.fadeIn"));
        w->SetProperty(UILowerString("OnHideEffector"), W("/effectors.fadeOut"));
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(0));
        w->SetVisible(true);                                  // OnShow: the effector named by OnShowEffector starts
        CHECK_EQ(m.GetEffectorCount(), static_cast<size_t>(1));
        CHECK(m.HasEffector(show, w));
        rig.update(5);
        CHECK(std::fabs(w->GetOpacity() - 0.25f) < 1e-5f);     // 5 steps of 0.05
        w->SetVisible(false);                                  // OnHide cancels the OnShow effector (and starts OnHideEffector: fadeOut, target 0)
        CHECK(!m.HasEffector(show, w));
        CHECK(m.HasEffector(hide, w));
        rig.update();
        CHECK(std::fabs(w->GetOpacity() - 0.20f) < 1e-5f);     // fadeOut (target 0, the same step 0.05) took over
        w->SetVisible(true);                                   // OnShow cancels the OnHide effector and starts the OnShow one again
        CHECK(m.HasEffector(show, w) && !m.HasEffector(hide, w));
        // the method properties
        w->SetProperty(UILowerString("EffectorCancel"), W("/effectors.fadeIn"));
        CHECK(!m.HasEffector(show, w));
        CHECK(w->SetProperty(UILowerString("EffectorExecute"), W("/effectors.fadeIn")));
        CHECK(m.HasEffector(show, w));
        CHECK(!w->SetProperty(UILowerString("EffectorExecute"), W("/effectors.nothing")));
        m.CancelEffectorsFor(w, false);
        rig.root->RemoveChild(w);
        rig.root->RemoveChild(ns);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testTypesAndProperties();
    testLoader();
    testOpacityEffect();
    testColorEffect();
    testRotationEffect();
    testStepper();
    testPointEffectors();
    testManagerList();
    testWidgetHooks();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
