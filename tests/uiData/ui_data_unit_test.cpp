// ui_data_unit_test -- behaviour of the notification server and UIData with hand-derived expectations (no client install).
#include "TestHarness.h"

#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UILowerString.h"
#include "UINotification.h"

#include <cstdio>
#include <string>
#include <vector>

namespace
{
    UIString W(const char *s) { return UIUnicode::narrowToWide(s); }

    struct Recorder : public UINotification
    {
        std::vector<int> codes;
        std::vector<UIBaseObject *> contexts;
        virtual void Notify(UINotificationServer *, UIBaseObject *context, Code code) { codes.push_back(code); contexts.push_back(context); }
    };

    void testNotification()
    {
        std::printf("UINotificationServer\n");
        UINotificationServer server;
        Recorder a, b;
        server.Listen(&a);
        server.Listen(&b);
        server.SendNotification(UINotification::ChildAdded, nullptr);
        CHECK_EQ(a.codes.size(), 1u);
        CHECK_EQ(b.codes.size(), 1u);
        server.StopListening(&b);
        server.SendNotification(UINotification::ChildRemoved, nullptr);
        CHECK_EQ(a.codes.size(), 2u);
        CHECK_EQ(b.codes.size(), 1u);
        // per-frame listeners are skipped by a repeating notification
        Recorder c;
        server.ListenPerFrame(&c);
        server.SendNotification(UINotification::ObjectChanged, nullptr, true);
        CHECK_EQ(c.codes.size(), 0u);
        CHECK_EQ(a.codes.size(), 3u);
        server.SendNotification(UINotification::ObjectChanged, nullptr, false);
        CHECK_EQ(c.codes.size(), 1u);
        server.StopListening(&a);
        server.StopListening(&c);
    }

    void testData()
    {
        std::printf("UIData\n");
        UIData *data = new UIData;
        data->Attach(nullptr);
        Recorder r;
        data->Listen(&r);
        CHECK(data->IsA(TUIData));
        CHECK(!data->IsA(TUIDataSource));
        CHECK_STR(data->GetTypeName(), "Data");
        CHECK(data->SetProperty(UILowerString("Text"), W("hello")));
        CHECK_EQ(r.codes.size(), 1u);
        CHECK(data->getHasChanged());
        // the localized twin is only kept when the localized text differs from the source
        UIString out;
        CHECK(!data->GetProperty(UILowerString("localText"), out));
        data->StopListening(&r);
        data->Detach(nullptr);
    }
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    testNotification();
    testData();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
