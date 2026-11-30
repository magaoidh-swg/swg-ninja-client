// w21_02_ui_effect_test -- CuiManager::playUiEffect with expectations derived by hand from the behaviour of the original:
//   * the text is split at " ," with "=:+" as tokens of their own (Unicode::tokenize); no token is a warning
//     ("playUiEffect - empty effect string.");
//   * a value is found like this: the FIRST token that starts with the key (wcsncmp over the key's length), a token starting with "=" after it, the value is the token behind;
//   * "page=<mediator>" (key 4 of UIManager's word table, without creating) selects the mediator's page, the UI root page otherwise; an unknown mediator is a
//     warning ("playUiEffect - Mediator (%s) not found.") and the root page stays the target;
//   * "active=<v>" shows (v starts with "true", case sensitive) or hides the page (vtable +0xb4); "reset=true" cancels every effector below the page (recursive,
//     type 0x42) and stops; "effect=<name>" looks the effector up in the page's CodeData (a property naming a path, else a child of that name), runs it on the page
//     (UIManager::ExecuteEffector with duplicates allowed) after "<property>=<value>" tokens set its properties, or cancels it ("cancel=true").
#include "CuiCoreTestSupport.h"
#include "CuiManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "TestHarness.h"
#include "UIData.h"
#include "UIManager.h"
#include "UIOpacityEffector.h"
#include "UIPage.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace
{
    unsigned long s_now = 1000;

    struct Rig
    {
        UIPage *root;
        Rig() : root(nullptr)
        {
            UIManager::SetTimeSource([]() { return s_now; });
            root = new UIPage;
            root->SetName("root");
            UIManager::gUIManager().SetRootPage(root);
        }
        ~Rig()
        {
            UIManager::gUIManager().SetRootPage(nullptr);
            UIManager::SetTimeSource([]() { return 0ul; });
        }
    };

    template <class T> T *makeIn(UIBaseObject *parent, const char *name)
    {
        T *const o = new T;
        o->SetName(name);
        parent->AddChild(o);
        return o;
    }

    float propertyFloat(const UIBaseObject &object, const char *name)
    {
        UIString value;
        if (!object.GetProperty(UILowerString(name), value))
            return -1000.0f;
        return static_cast<float>(std::atof(UIUnicode::wideToNarrow(value).c_str()));
    }

    void testPlayUiEffect()
    {
        std::printf("-- CuiManager::playUiEffect\n");
        Rig rig;
        UIManager &manager = UIManager::gUIManager();

        // the page of the mediator "Fx": a CodeData that names one effector by a property (a path from the root) and holds another one as a plain child
        UIPage *const page = makeIn<UIPage>(rig.root, "w");
        UIData *const data = makeIn<UIData>(page, "CodeData");
        UIOpacityEffector *const fade = makeIn<UIOpacityEffector>(page, "fade");                    // found as a child of the page
        UIOpacityEffector *const named = makeIn<UIOpacityEffector>(rig.root, "namedFx");           // found through the CodeData property "pulse"
        data->SetPropertyNarrow(UILowerString("pulse"), "/namedFx");
        UIPage *const inner = makeIn<UIPage>(page, "inner");
        rig.root->Link();                                                                           // UIPage::Link finds the CodeData child
        CHECK(page->GetCodeData() == data);

        CuiMediatorFactory::install();
        CuiMediatorFactory::addConstructor("Fx", new CuiMediatorFactory::Constructor<CuiTest::TestMediator>("w"));
        CuiMediator *const mediator = CuiMediatorFactory::get("Fx");
        CHECK(mediator != nullptr);
        CHECK(mediator && &mediator->getPage() == page);

        // no token: a warning
        FoundationDebug::resetWarningCount();
        CuiManager::playUiEffect("");
        CuiManager::playUiEffect(" , ,, ");
        CHECK_EQ(FoundationDebug::getWarningCount(), 2);
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 0);

        // a child effector of the page runs on the page; duplicates are allowed (the widget's ExecuteEffector passes true)
        CuiManager::playUiEffect("page=Fx effect=fade");
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 1);
        CHECK(manager.HasEffector(fade, page));
        CuiManager::playUiEffect("page=Fx effect=fade");
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 2);
        // cancel=true cancels every entry of the effector on that page
        CuiManager::playUiEffect("page=Fx effect=fade cancel=true");
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 0);
        // the effect named by a CodeData property is looked up through its path
        CuiManager::playUiEffect("page=Fx effect=pulse");
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 1);
        CHECK(manager.HasEffector(named, page));
        // reset=true cancels everything below the page (the child pages too) and runs nothing else
        manager.ExecuteEffector(fade, inner);
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 2);
        CuiManager::playUiEffect("page=Fx reset=true effect=fade");
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 0);
        // "reset" with any other value does not reset
        CuiManager::playUiEffect("page=Fx reset=yes effect=fade");
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 1);
        CuiManager::playUiEffect("page=Fx reset=true");
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 0);

        // properties named in the text are set on the effector before it runs
        fade->SetOpacitySpeed(60.0f);
        CuiManager::playUiEffect("page=Fx effect=fade Speed=30 TargetOpacity=0.25 Cycling=true");
        CHECK_EQ(propertyFloat(*fade, "Speed"), 30.0f);
        CHECK_EQ(fade->GetTargetOpacity(), 0.25f);
        CHECK(fade->GetCycling());
        CuiManager::playUiEffect("page=Fx effect=fade cancel=true");
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 0);
        // a key matches the first token that STARTS with it: "TargetOpacity2" answers both "TargetOpacity" and "TargetOpacity2"
        CuiManager::playUiEffect("page=Fx effect=fade TargetOpacity2=0.75");
        CHECK_EQ(fade->GetTargetOpacity(), 0.75f);
        CHECK_EQ(fade->GetTargetOpacity2(), 0.75f);
        CuiManager::playUiEffect("page=Fx effect=fade cancel=true");
        // the value needs the "=" right behind the key: ':' and '+' are tokens too, a bare "key value" gives nothing
        CuiManager::playUiEffect("page:Fx effect=fade");                            // the page key is not followed by "=": the root page is the target
        CHECK(manager.HasEffector(fade, rig.root) == false);                        // the root page has no CodeData: nothing runs
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 0);
        CuiManager::playUiEffect("page Fx active=true");

        // active: the page is shown / hidden; the value is true when it starts with "true" (case sensitive)
        page->SetVisible(false);
        CuiManager::playUiEffect("page=Fx active=true");
        CHECK(page->IsVisible());
        CuiManager::playUiEffect("page=Fx active=false");
        CHECK(!page->IsVisible());
        CuiManager::playUiEffect("page=Fx active=trueish");
        CHECK(page->IsVisible());
        CuiManager::playUiEffect("page=Fx active=TRUE");
        CHECK(!page->IsVisible());
        CuiManager::playUiEffect("page=Fx,active=true");                            // ',' separates tokens like ' '
        CHECK(page->IsVisible());

        // an unknown mediator: a warning, the root page is the target
        FoundationDebug::resetWarningCount();
        rig.root->SetVisible(true);
        CuiManager::playUiEffect("page=Nobody active=false");
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);
        CHECK(!rig.root->IsVisible());
        rig.root->SetVisible(true);
        // without "page" the root page too
        CuiManager::playUiEffect("active=false");
        CHECK(!rig.root->IsVisible());
        CuiManager::playUiEffect("active=true");
        CHECK(rig.root->IsVisible());
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);

        // an effect the CodeData does not know runs nothing (the library logs "UIPage [..] Missing CodeData.")
        CuiManager::playUiEffect("page=Fx effect=nothing");
        CHECK_EQ(static_cast<int>(manager.GetEffectorCount()), 0);

        CuiMediatorFactory::remove();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testPlayUiEffect();
    std::printf("w21_02_ui_effect_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
