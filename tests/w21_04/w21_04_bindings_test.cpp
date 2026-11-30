// w21_04_bindings_test.cpp -- the production defaults of the GameNetwork crash report hooks: GameNetwork::install registers its "Cluster: ..." / "User: ..." status
// buffers with CrashReportInformation::addDynamicText (the POINTER is kept), the "Contact: 0|1" line with addStaticText, and
// GameNetwork::remove takes the dynamic lines out again.  The unit test of tests/gameNetwork replaces the hooks by recorders; this one keeps the defaults.
#include "CrashReportInformation.h"
#include "GameNetwork.h"
#include "GameNetworkExternals.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int g_checks = 0;
    int g_failures = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

    int fakeStationId() { return 1234567; }

    std::vector<std::string> reportLines()
    {
        std::vector<std::string> lines;
        for (int i = 0; CrashReportInformation::get(i); ++i)
            lines.push_back(CrashReportInformation::get(i));
        return lines;
    }

    bool contains(const std::vector<std::string> &lines, const std::string &line)
    {
        for (size_t i = 0; i < lines.size(); ++i)
            if (lines[i] == line)
                return true;
        return false;
    }

    void configure(bool anonymous, bool contact)
    {
        GameNetworkExternals::resetHooks();
        GameNetworkExternals::Hooks &h = GameNetworkExternals::hooks();
        h.config.anonymousCrashReports = anonymous;
        h.config.allowCustomerContact = contact;
        h.getConfiguredStationId = &fakeStationId;
        CrashReportInformation::clear();
    }

    void testDefaults()
    {
        std::printf("-- GameNetwork's crash report lines through the default hooks\n");
        configure(false, true);
        GameNetwork::install();
        std::vector<std::string> lines = reportLines();
        CHECK(contains(lines, "Contact: 1\n"));                    // static: a formatted copy
        CHECK(contains(lines, "Cluster: unknown\n"));              // dynamic
        CHECK(contains(lines, "User: 1234567 unknown\n"));         // dynamic (not anonymous)
        // the dynamic lines are the pointers of the status buffers: a changed buffer shows in the report
        const char *const cluster = GameNetwork::getClusterCrashText();
        bool pointerKept = false;
        for (int i = 0; CrashReportInformation::get(i); ++i)
            if (CrashReportInformation::get(i) == cluster)
                pointerKept = true;
        CHECK(pointerKept);

        GameNetwork::remove();
        lines = reportLines();
        CHECK(!contains(lines, "Cluster: unknown\n") && !contains(lines, "User: 1234567 unknown\n"));
        CHECK(contains(lines, "Contact: 1\n"));                    // the static line stays for the whole run

        // anonymous crash reports: only the cluster line, contact 0
        configure(true, false);
        GameNetwork::install();
        lines = reportLines();
        CHECK(contains(lines, "Cluster: unknown\n") && !contains(lines, "User: 1234567 unknown\n") && contains(lines, "Contact: 0\n"));
        GameNetwork::remove();
        CHECK(!contains(reportLines(), "Cluster: unknown\n"));
        CrashReportInformation::clear();
    }

    // the sharedObject seam of addDynamicText (AppearanceTemplate / MeshAppearanceTemplate / ShadowVolume register their static "last created" buffers)
    // defaults to CrashReportInformation::addDynamicText: the pointer is kept, so later writes to the buffer show in the report
    void testObjectExternalsDefault()
    {
        std::printf("-- ObjectExternals crash report seam through its default\n");
        ObjectExternals::resetHooks();
        CrashReportInformation::clear();
        static char buffer[64] = "";
        ObjectExternals::hooks().crashReportAddDynamicText(buffer);
        CHECK(CrashReportInformation::get(0) == buffer && CrashReportInformation::get(1) == 0);
        std::strcpy(buffer, "MeshAppearanceTemplate: appearance/mesh/a.msh\n");
        CHECK(CrashReportInformation::get(0) != 0 && std::strcmp(CrashReportInformation::get(0), "MeshAppearanceTemplate: appearance/mesh/a.msh\n") == 0);
        CrashReportInformation::removeDynamicText(buffer);          // what the exit chain callbacks do
        CHECK(CrashReportInformation::get(0) == 0);
        CrashReportInformation::clear();
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    testDefaults();
    testObjectExternalsDefault();
    std::printf("w21_04_bindings_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
