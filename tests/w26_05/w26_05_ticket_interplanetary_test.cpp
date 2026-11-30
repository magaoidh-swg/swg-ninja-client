// w26_05_ticket_interplanetary_test -- the purchase window of the travel terminal (SwgCuiTicketPurchase) for an INTERPLANETARY trip.
#include "TicketScenario.h"

#include "Fatal.h"

#include <cstdlib>
#include <exception>

using namespace TravelTest;
using namespace W2605;

namespace
{
    // the 16 x 16 fare matrix of datatables/travel/travel.iff (row = planet, column = planet, same order)
    const int kFares[16][16] = {
        { 100, 500, 500, 500, 0, 500, 0, 500, 500, 500, 2500, 5000, 2500, 5000, 2500, 1000 },
        { 500, 100, 0, 0, 0, 0, 0, 0, 0, 0, 2500, 5000, 0, 5000, 0, 1000 },
        { 500, 0, 100, 0, 0, 0, 0, 0, 0, 0, 2500, 7500, 2500, 5000, 2500, 1000 },
        { 500, 0, 0, 100, 0, 500, 0, 0, 0, 0, 2500, 8000, 0, 5000, 0, 1000 },
        { 0, 0, 0, 0, 100, 500, 0, 0, 500, 0, 2500, 6500, 0, 5000, 0, 1000 },
        { 500, 0, 0, 500, 500, 100, 500, 0, 500, 0, 2500, 5000, 0, 5000, 0, 1000 },
        { 0, 0, 0, 0, 0, 500, 100, 0, 0, 0, 2500, 5000, 0, 5000, 0, 1000 },
        { 500, 0, 0, 0, 0, 0, 0, 100, 0, 0, 2500, 5000, 2500, 5000, 0, 1000 },
        { 500, 0, 0, 0, 500, 500, 0, 0, 100, 0, 2500, 5000, 0, 5000, 0, 1000 },
        { 500, 0, 0, 0, 0, 0, 0, 0, 0, 100, 2500, 7500, 0, 5000, 2500, 1000 },
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100, 2500, 2500, 5000, 2500, 1000 },
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100, 0, 5000, 0, 1000 },
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100, 5000, 2500, 1000 },
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100, 5000, 1000 },
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100, 1000 },
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 500 } };

    void installRealTable()
    {
        std::vector<std::string> planets(W2605::kPlanets, W2605::kPlanets + 16);
        std::vector<std::vector<int> > fares(16, std::vector<int>(16, 0));
        for (int r = 0; r < 16; ++r)
            for (int c = 0; c < 16; ++c)
                fares[static_cast<size_t>(r)][static_cast<size_t>(c)] = kFares[r][c];
        loadTravelTable(planets, fares);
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

    void testInterplanetary()
    {
        std::printf("-- interplanetary purchase: Theed Spaceport -> Coronet / Bestine Starport\n");
        installLocalization();
        installRealTable();
        RecordingManagersHost mh;
        CuiManagersHost::setHost(&mh);
        RecordingTravelHost th;
        SwgCuiTravelHost::setHost(&th);
        Fixture f;
        CHECK(f.window != nullptr);
        if (!f.window)
            return;
        FakeWorkspace workspace;
        interplanetaryScenario(*f.window, mh, workspace, f.top);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    try
    {
        testInterplanetary();
    }
    catch (const std::exception &e)
    {
        std::printf("FAIL: uncaught exception: %s\n", e.what());
        return 2;
    }
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
