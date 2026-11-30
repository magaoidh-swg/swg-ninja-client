// w31_01_ui_timing_unit_test.cpp -- the UI keeps the original's real-time behaviour above 30 frames a second.
//
// The real UIManager::Update, UIClock::Advance, the notification server, UIOpacityEffector (speed / 60 a
// notification) and UIColorEffector (_ftol(speed * 4.25) a channel and notification), driven frame by frame by the real Clock::update on a simulated
// 10 MHz counter (the UI's millisecond clock reads the same time).  A per-frame listener of the UI clock adds Clock::frameTime() inside its notification until the
// sum reaches one second -- what CuiWidget3dObjectListViewer::Notify does for the preview creature's fade (SkeletalAppearance2::handleFade).
//
//   original30  the v1.0 path at the original's 30 frames a second (WinMain): the reference.  Expectations from the original's arithmetic: one
//               notification per frame, the opacity effector 0 -> 1 at speed 1 in 61 notifications (2.03 s), the colour effector black -> white at speed 1 in
//               64 notifications, the one second fade in 30 or 31 frames (the sum of the frame times reaches 1 at the 30th frame or just after it)
//   improved    [ClientImprovements] on at 60 / 120 / 144 / 300 frames a second: the UI updates on the frames of the original's pacing
//               (UIManager::SetUpdatePacing with HighFrameRate::beginOriginalPacedUpdate / endOriginalPacedUpdate, as ClientMain sets it) -- every duration equals
//               the reference within one frame of the original (1/30 s) plus one frame of the run, 30 notifications a second
//   v1_144      the v1.0 path at 144 (the improvements off): the twin that shows what the improvement prevents -- about 62.5 notifications a second, the
//               effectors twice as fast (about 1 s), the fade 2.3 s
#include "TestHarness.h"

#include "Clock.h"
#include "ConfigSharedFoundation.h"
#include "HighFrameRate.h"
#include "PerThreadData.h"
#include "UIClock.h"
#include "UIColorEffector.h"
#include "UIManager.h"
#include "UINotification.h"
#include "UIOpacityEffector.h"
#include "UIPage.h"

#include <cmath>
#include <cstdio>

namespace
{
    int64_t g_now = 0;
    const int64_t kFrequency = 10000000;
    bool fakeFrequency(int64_t *f) { *f = kFrequency; return true; }
    bool fakeCounter(int64_t *c) { *c = g_now; return true; }
    void fakeSleep(unsigned ms) { g_now += kFrequency * ms / 1000; }
    const Clock::Platform kPlatform = { &fakeFrequency, &fakeCounter, &fakeSleep, nullptr };
    const UIManager::UpdatePacing kPacing = { &HighFrameRate::beginOriginalPacedUpdate, &HighFrameRate::endOriginalPacedUpdate };

    // a per-frame listener like the 3D viewers: the frame time it sees inside the notification is what it alters its objects with
    class ViewerLikeListener : public UINotification
    {
    public:
        int notifications = 0;
        float fade = 0.0f;
        bool done = false;
        int64_t doneAt = 0;
        void Notify(UINotificationServer *, UIBaseObject *, Code) override
        {
            ++notifications;
            if (done)
                return;
            const double sum = static_cast<double>(Clock::frameTime()) + static_cast<double>(fade);   // the arithmetic
            fade = static_cast<float>(sum);
            if (!(sum < 1.0))
            {
                done = true;
                doneAt = g_now;
            }
        }
    };

    struct Result
    {
        int notificationsFirstSecond = 0;
        double opacitySeconds = 0.0;
        double colorSeconds = 0.0;
        double fadeSeconds = 0.0;
        double frameSeconds = 0.0;
    };

    Result run(double rate, bool improved)
    {
        Result r;
        Clock::setPlatform(&kPlatform);
        g_now = 50000000;
        Clock::install(true, false);
        Clock::setMinFrameRate(0.0f);
        HighFrameRate::setActiveForTesting(improved);
        UIManager::SetUpdatePacing(improved ? &kPacing : nullptr);
        UIManager::SetTimeSource([]() { return static_cast<unsigned long>(g_now / (kFrequency / 1000)); });

        UIManager &manager = UIManager::gUIManager();
        UIPage *const root = new UIPage;
        root->SetName("root");
        manager.SetRootPage(root);
        ViewerLikeListener listener;
        UIClock::gUIClock().ListenPerFrame(&listener);

        UIPage *const faded = new UIPage;
        faded->SetName("faded");
        root->AddChild(faded);
        faded->SetOpacity(0.0f);
        UIOpacityEffector *const opacity = new UIOpacityEffector(1.0f, 1.0f, 1.0f, false);
        opacity->SetName("fadeIn");
        root->AddChild(opacity);

        UIPage *const tinted = new UIPage;
        tinted->SetName("tinted");
        root->AddChild(tinted);
        tinted->SetColor(UIColor(0, 0, 0));
        UIColorEffector *const color = new UIColorEffector(UIColor(255, 255, 255), 1.0f, false, false, false);
        color->SetName("toWhite");
        root->AddChild(color);

        // the first frame starts the effectors
        Clock::update();
        const int64_t start = g_now;
        manager.ExecuteEffector(opacity, faded);
        manager.ExecuteEffector(color, tinted);
        bool opacityDone = false, colorDone = false;
        const int count = static_cast<int>(rate * 10.0);
        for (int k = 1; k <= count && !(opacityDone && colorDone && listener.done); ++k)
        {
            g_now = start + static_cast<int64_t>(std::llround(static_cast<double>(k) * static_cast<double>(kFrequency) / rate));
            Clock::update();
            const int before = listener.notifications;
            manager.Update();
            const double t = static_cast<double>(g_now - start) / kFrequency;
            if (t <= 1.0 + 1e-9 && listener.notifications != before)
                ++r.notificationsFirstSecond;
            if (!opacityDone && faded->GetOpacity() >= 1.0f)
            {
                opacityDone = true;
                r.opacitySeconds = t;
            }
            if (!colorDone && tinted->GetColor() == UIColor(255, 255, 255))
            {
                colorDone = true;
                r.colorSeconds = t;
            }
        }
        r.fadeSeconds = listener.done ? static_cast<double>(listener.doneAt - start) / kFrequency : -1.0;
        r.frameSeconds = 1.0 / rate;
        manager.CancelEffector(opacity, nullptr);
        manager.CancelEffector(color, nullptr);
        UIClock::gUIClock().StopListening(&listener);
        manager.SetRootPage(nullptr);
        UIManager::SetTimeSource([]() { return 0ul; });
        UIManager::SetUpdatePacing(nullptr);
        HighFrameRate::setActiveForTesting(false);
        Clock::remove();
        Clock::setPlatform(nullptr);
        return r;
    }

    void print(const char *name, double rate, const Result &r)
    {
        std::printf("%-10s %5.0f frames a second: %2d UI clock notifications in the first second; opacity effector 0 -> 1 %.3f s, colour effector black -> white "
                    "%.3f s, the one second fade (alter time seen in the notification) %.3f s\n",
                    name, rate, r.notificationsFirstSecond, r.opacitySeconds, r.colorSeconds, r.fadeSeconds);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    ConfigSharedFoundation::Defaults defaults;
    ConfigSharedFoundation::installDefaults(defaults);

    const Result reference = run(30.0, false);
    print("original30", 30.0, reference);
    // the reference itself follows the original's arithmetic (see the header)
    CHECK(reference.notificationsFirstSecond >= 29 && reference.notificationsFirstSecond <= 31);
    CHECK(std::fabs(reference.opacitySeconds - 61.0 / 30.0) < 0.002);
    CHECK(std::fabs(reference.colorSeconds - 64.0 / 30.0) < 0.002);
    CHECK(reference.fadeSeconds >= 30.0 / 30.0 - 0.002 && reference.fadeSeconds <= 31.0 / 30.0 + 0.002);

    const double rates[] = { 60.0, 120.0, 144.0, 300.0 };
    for (const double rate : rates)
    {
        const Result r = run(rate, true);
        print("improved", rate, r);
        const double tolerance = 1.0 / 30.0 + 1.0 / rate + 1e-6;
        CHECK(r.notificationsFirstSecond >= 29 && r.notificationsFirstSecond <= 31);
        CHECK(std::fabs(r.opacitySeconds - reference.opacitySeconds) <= tolerance);
        CHECK(std::fabs(r.colorSeconds - reference.colorSeconds) <= tolerance);
        CHECK(std::fabs(r.fadeSeconds - reference.fadeSeconds) <= tolerance);
    }

    // the twin: the v1.0 path at 144 (what the improvement changes)
    const Result v1 = run(144.0, false);
    print("v1_144", 144.0, v1);
    CHECK(v1.notificationsFirstSecond >= 55 && v1.notificationsFirstSecond <= 66);
    CHECK(v1.opacitySeconds < 0.6 * reference.opacitySeconds);   // about twice as fast
    CHECK(v1.fadeSeconds > 1.5 * reference.fadeSeconds);         // about 2.3 s

    std::printf("w31_01_ui_timing_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
