// w26_02_ui_pacing_unit_test.cpp -- the UI clock's pacing at the frame rate of the original (30 frames a second, WinMain) and at
// unlimited frame rates, with the real UIManager::Update, UIClock::Advance and the notification server
// driven by a fake millisecond clock.  Expectations derived by hand from the original's arithmetic (ticks = floor(elapsed ms * 0.06f), the time base
// advances by _ftol(ticks * 16.666666f), ONE notification per update that reaches a tick, every effector steps once per notification, the opacity effector steps an opacity
// by speed / 60):
//   - 30 frames a second: every frame reaches a tick (33 / 34 ms = 1.98 / 2.04 ticks with the carry), so a listener registered like the 3D viewers (ListenPerFrame,
//     CuiWidget3dObjectListViewer::setPaused) is notified on every frame
//   - above 60 frames a second: frames that do not reach a tick notify nobody; the notifications stay near 62.5 a second (the time base advances 16 ms per tick)
//   - the viewer alters its objects with the frame time once per notification (CuiWidget3dObjectListViewer::Notify), so the preview creature's one second
//     fade-in (SkeletalAppearance2::handleFade) takes about one second at 30 frames a second and fps / 62.5 seconds above that
//   - an opacity effector of speed 1 (60 steps from 0 to 1) takes about 2 s at 30 frames a second (the original's pacing) and about 1 s above 60
//   - UISystemDependancies' timer period object ran in this process: UIManager.cpp's linker directive pulls UISystemDependancies.cpp in
#include "TestHarness.h"

#include "UIClock.h"
#include "UIManager.h"
#include "UINotification.h"
#include "UIOpacityEffector.h"
#include "UIPage.h"
#include "UISystemDependancies.h"

#include <cstdio>

namespace
{
    struct Rig
    {
        unsigned long now;
        UIPage *root;
        Rig() : now(100000), root(nullptr)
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
    };

    class FrameListener : public UINotification
    {
    public:
        int notifications = 0;
        void Notify(UINotificationServer *, UIBaseObject *, Code) override { ++notifications; }
    };

    struct PacingResult
    {
        int frames = 0;                // frames drawn in the measured second
        int notifiedFrames = 0;        // of those, the frames whose update notified the listener
        double fadeSeconds = 0.0;      // the one second fade, altered once per notification with the frame time
        int fadeFrames = 0;
        double effectorSeconds = 0.0;  // the opacity effector from 0 to 1 at speed 1
        int effectorNotifications = 0;
    };

    // `rate` frames a second of whole milliseconds (frame k at floor(k * 1000 / rate) ms)
    PacingResult run(int rate)
    {
        PacingResult r;
        Rig rig;
        UIManager &manager = UIManager::gUIManager();
        FrameListener listener;
        UIClock::gUIClock().ListenPerFrame(&listener);

        UIPage *const page = new UIPage;
        page->SetName("faded");
        rig.root->AddChild(page);
        page->SetOpacity(0.0f);
        UIOpacityEffector *const effector = new UIOpacityEffector(1.0f, 1.0f, 1.0f, false);   // target 1, speed 1 (step 1/60), not cycling
        effector->SetName("fadeIn");
        rig.root->AddChild(effector);

        const unsigned long start = rig.now;
        manager.ExecuteEffector(effector, page);
        float fade = 0.0f;
        bool fadeDone = false, effectorDone = false;
        unsigned long previous = start;
        for (int k = 1; k <= rate * 30 && !(fadeDone && effectorDone); ++k)
        {
            rig.now = start + static_cast<unsigned long>(static_cast<long long>(k) * 1000 / rate);
            const int before = listener.notifications;
            manager.Update();
            const bool notified = listener.notifications != before;
            const float frameTime = static_cast<float>(rig.now - previous) / 1000.0f;
            previous = rig.now;
            if (rig.now - start <= 1000)
            {
                ++r.frames;
                if (notified)
                    ++r.notifiedFrames;
            }
            if (!fadeDone && notified)
            {
                const double sum = static_cast<double>(frameTime) + static_cast<double>(fade);   // the arithmetic of handleFade
                fade = static_cast<float>(sum);
                if (!(sum < 1.0))
                {
                    fadeDone = true;
                    r.fadeSeconds = static_cast<double>(rig.now - start) / 1000.0;
                    r.fadeFrames = k;
                }
            }
            if (notified && !effectorDone)
                ++r.effectorNotifications;
            if (!effectorDone && page->GetOpacity() >= 1.0f)
            {
                effectorDone = true;
                r.effectorSeconds = static_cast<double>(rig.now - start) / 1000.0;
            }
        }
        manager.CancelEffector(effector, nullptr);
        UIClock::gUIClock().StopListening(&listener);
        return r;
    }

    void testPacing()
    {
        const int rates[] = { 30, 60, 91, 144, 300 };
        for (const int rate : rates)
        {
            const PacingResult r = run(rate);
            std::printf("%3d frames a second: %d of %d frames notified in the first second; the one second fade-in takes %.3f s (%d frames); the opacity effector "
                        "0 -> 1 at speed 1 takes %.3f s (%d notifications)\n",
                        rate, r.notifiedFrames, r.frames, r.fadeSeconds, r.fadeFrames, r.effectorSeconds, r.effectorNotifications);
            if (rate == 30)
            {
                CHECK_EQ(r.notifiedFrames, r.frames);                           // every frame: two ticks, one notification
                CHECK(r.fadeSeconds >= 0.99 && r.fadeSeconds <= 1.07);
                CHECK(r.effectorSeconds >= 1.95 && r.effectorSeconds <= 2.1);    // 60 steps at 30 a second
            }
            else if (rate == 60)
            {
                CHECK(r.notifiedFrames >= 55 && r.notifiedFrames <= r.frames);
                CHECK(r.fadeSeconds >= 0.99 && r.fadeSeconds <= 1.12);
                CHECK(r.effectorSeconds >= 0.95 && r.effectorSeconds <= 1.1);
            }
            else
            {
                CHECK(r.notifiedFrames >= 55 && r.notifiedFrames <= 66);         // at most one notification per frame, about 62.5 a second
                CHECK(r.notifiedFrames < r.frames);
                CHECK(r.fadeSeconds >= rate / 66.0 && r.fadeSeconds <= rate / 55.0);   // fps / 62.5 seconds instead of one
                CHECK(r.fadeSeconds > 1.3);
                CHECK(r.effectorSeconds >= 0.9 && r.effectorSeconds <= 1.1);
            }
        }
    }

    void testTimerPeriod()
    {
        std::printf("UISystemDependancies: timer period %u ms held: %d\n", UISystemDependancies::kTimerPeriodMilliseconds, UISystemDependancies::isTimerPeriodHeld() ? 1 : 0);
        CHECK_EQ(UISystemDependancies::kTimerPeriodMilliseconds, 10u);
        CHECK(UISystemDependancies::isTimerPeriodHeld());
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testPacing();
    testTimerPeriod();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
