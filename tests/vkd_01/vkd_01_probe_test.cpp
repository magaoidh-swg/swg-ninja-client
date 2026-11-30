// vkd_01_probe_test.cpp -- x64: the check behind SwgClientSetup's renderer choice and Information rows (RendererChoice).
//
//   * the Vulkan loader missing (simulated: a library name that does not exist): not usable, a reason that names Vulkan -- the greyed out case;
//   * the DXVK library missing (simulated: a file name that does not exist) with a loader that loads: not usable, a reason that names DXVK;
//   * both there (kernel32.dll stands in for each: a library that loads, a file that exists): usable, no reason;
//   * the text of the two Information rows;
//   * mode "present", the machine the test runs on: the answer of run() is consistent with what it found.  SKIPPED (77) when Vulkan (DXVK) is not usable there.
#include "RendererChoice.h"
#include "SetupTestSupport.h"

#include <string>

namespace
{
    std::wstring systemLibrary(const wchar_t *name)
    {
        wchar_t directory[MAX_PATH] = {};
        GetSystemDirectoryW(directory, MAX_PATH);
        return std::wstring(directory) + L"\\" + name;
    }

    void testSimulated()
    {
        const std::wstring existingFile = systemLibrary(L"kernel32.dll");

        const RendererChoice::Probe noLoader = RendererChoice::run(L"vkd01-no-such-vulkan-loader.dll", existingFile.c_str());
        SETUP_CHECK(!noLoader.usable && !noLoader.loaderFound && noLoader.libraryFound);
        SETUP_CHECK(noLoader.reason.find(L"Vulkan is not available") == 0);
        SETUP_CHECK_EQ(std::wstring(L"not available"), RendererChoice::loaderRowText(noLoader));
        SETUP_CHECK_EQ(existingFile, RendererChoice::libraryRowText(noLoader));

        const RendererChoice::Probe noLibrary = RendererChoice::run(L"kernel32.dll", L"C:\\vkd01-no-such-folder\\d3d9.dll");
        SETUP_CHECK(!noLibrary.usable && noLibrary.loaderFound && !noLibrary.libraryFound);
        SETUP_CHECK(noLibrary.reason.find(L"Vulkan is not available") == 0 && noLibrary.reason.find(L"DXVK") != std::wstring::npos);
        SETUP_CHECK_EQ(std::wstring(L"installed"), RendererChoice::loaderRowText(noLibrary));
        SETUP_CHECK_EQ(std::wstring(L"not installed"), RendererChoice::libraryRowText(noLibrary));

        const RendererChoice::Probe both = RendererChoice::run(L"kernel32.dll", existingFile.c_str());
        SETUP_CHECK(both.usable && both.loaderFound && both.libraryFound && both.reason.empty());
    }

    int testThisMachine()
    {
        const RendererChoice::Probe p = RendererChoice::run();
        SETUP_CHECK(p.usable == (p.loaderFound && p.libraryFound));
        SETUP_CHECK(p.usable == p.reason.empty());
        SETUP_CHECK(!p.libraryPath.empty());
        if (!p.usable)
        {
            std::printf("vkd_01_probe_test: SKIP: Vulkan (DXVK) is not usable here (%ls)\n", p.reason.c_str());
            return 77;
        }
        return 0;
    }
}

int main(int argc, char **argv)
{
    // vkd_01_probe_missing / vkd_01_probe_present
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "missing")
    {
        testSimulated();
        return SetupTest::summary("vkd_01_probe_test missing");
    }
    if (mode == "present")
    {
        const int skipped = testThisMachine();
        if (skipped)
            return skipped;
        return SetupTest::summary("vkd_01_probe_test present");
    }
    std::printf("usage: vkd_01_probe_test missing|present\n");
    return 2;
}
