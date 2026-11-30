// vkd_01_options_test.cpp -- the renderer choice in options.cfg (SwgClientSetup's Options).
//
// x64: [ClientImprovements] renderer=vulkan | d3d9 | (absent = Vulkan, the default; a choice is written explicitly, an untouched default writes nothing) round trip through Options::save / Options::load, nothing else in the file changes, a file that says d3d9 or
//      any other word reads as Direct3D 9, a file without the key as Vulkan, and the real reader of the client (ConfigFile, src/shared/config: the class the plugin uses for swgemu.cfg and
//      its .include files) finds the key in the written file through swgemu.cfg's  .include "options.cfg".
// x86: the setup has NO renderer choice: a [ClientImprovements] section in the file is ignored by the reader, and what the setup writes is byte for byte what it writes
//      without that section -- no [ClientImprovements] and no renderer key ever appears.
#include "HardwareInfo.h"
#include "Options.h"
#include "SetupTestSupport.h"

#ifdef _WIN64
#include "ConfigFile.h"
#endif

#include <string>

namespace
{
    std::string readText(const std::wstring &path)
    {
        const std::vector<unsigned char> bytes = SetupTest::readFile(path);
        std::string text;   // the setup writes text-mode files (CRLF): compared with LF
        for (unsigned char c : bytes)
            if (c != '\r')
                text.push_back(static_cast<char>(c));
        return text;
    }

    // the text Options::save writes for the current state
    std::string saved(const SetupTest::TempDirectory &dir, const wchar_t *name = L"out.cfg")
    {
        SETUP_CHECK(Options::save(dir.file(name)));
        return readText(dir.file(name));
    }

    bool loadText(const SetupTest::TempDirectory &dir, const std::string &text, const wchar_t *name = L"in.cfg")
    {
        SETUP_CHECK(SetupTest::writeFile(dir.file(name), text));
        Options::reset();
        Options::load(0, dir.file(name));
        return true;
    }

    const std::string block = "\n[ClientImprovements]\n\trenderer=vulkan\n";
    const std::string blockD3d9 = "\n[ClientImprovements]\n\trenderer=d3d9\n";

#ifdef _WIN64
    // the expected text with Vulkan chosen: the baseline with the block in front of [SharedFile] (when written) or [SharedUtility]
    std::string withBlock(const std::string &baseline, const std::string &block)
    {
        size_t at = baseline.find("\n[SharedFile]\n");
        if (at == std::string::npos)
            at = baseline.find("\n[SharedUtility]\n");
        SETUP_CHECK(at != std::string::npos);
        return baseline.substr(0, at) + block + baseline.substr(at);
    }

    void testX64()
    {
        SetupTest::TempDirectory dir(L"vkd01opt");
        // Vulkan is the default of the client; a default nobody touched writes nothing, a choice is written explicitly (vulkan or d3d9)
        Options::reset();
        const std::string baseline = saved(dir);
        SETUP_CHECK(baseline.find("ClientImprovements") == std::string::npos);   // the untouched default writes nothing
        SETUP_CHECK(baseline.find("renderer") == std::string::npos);
        SETUP_CHECK(Options::getUseVulkan());

        Options::setUseVulkan(true);                           // the default chosen again is not a change
        SETUP_CHECK_EQ(baseline, saved(dir));
        Options::setUseVulkan(false);
        const std::string d3d9 = saved(dir);
        SETUP_CHECK_EQ(withBlock(baseline, blockD3d9), d3d9);   // exactly the block, nothing else moved or changed
        Options::setUseVulkan(true);
        const std::string vulkan = saved(dir);
        SETUP_CHECK_EQ(withBlock(baseline, block), vulkan);   // changed back: Vulkan is written explicitly

        // the default (key absent) and both values through the reader
        loadText(dir, baseline);
        SETUP_CHECK(Options::getUseVulkan());
        SETUP_CHECK_EQ(baseline, saved(dir, L"default.cfg"));   // a default file loads and saves to the same bytes
        loadText(dir, d3d9);
        SETUP_CHECK(!Options::getUseVulkan());
        SETUP_CHECK_EQ(d3d9, saved(dir, L"again.cfg"));
        loadText(dir, vulkan);
        SETUP_CHECK(Options::getUseVulkan());
        SETUP_CHECK_EQ(vulkan, saved(dir, L"again2.cfg"));   // a file the setup wrote loads and saves to the same bytes
        Options::setUseVulkan(false);
        SETUP_CHECK_EQ(d3d9, saved(dir));

        // a machine that cannot run Vulkan (the Graphics page greys it out and calls dropUnavailableVulkan): the untouched default and a file's
        // "vulkan" are dropped without becoming a choice (no key written: the client's default and its fallback decide); a file's d3d9 is kept
        Options::reset();
        Options::dropUnavailableVulkan();
        SETUP_CHECK(!Options::getUseVulkan());
        SETUP_CHECK_EQ(baseline, saved(dir, L"drop_default.cfg"));
        loadText(dir, vulkan);
        Options::dropUnavailableVulkan();
        SETUP_CHECK(!Options::getUseVulkan());
        SETUP_CHECK_EQ(baseline, saved(dir, L"drop_vulkan.cfg"));
        loadText(dir, d3d9);
        Options::dropUnavailableVulkan();
        SETUP_CHECK(!Options::getUseVulkan());
        SETUP_CHECK_EQ(d3d9, saved(dir, L"drop_d3d9.cfg"));
        Options::reset();
        Options::dropUnavailableVulkan();
        Options::setUseVulkan(false);                          // Direct3D 9 again (the greyed out page's apply): still no choice
        SETUP_CHECK_EQ(baseline, saved(dir, L"drop_apply.cfg"));

        // the reader: every word but vulkan is Direct3D 9; case and surrounding blanks of the value do not matter; other sections and keys do not count
        loadText(dir, "[ClientImprovements]\n\trenderer=d3d9\n");
        SETUP_CHECK(!Options::getUseVulkan());
        loadText(dir, "[ClientImprovements]\n\trenderer=VULKAN\n");
        SETUP_CHECK(Options::getUseVulkan());
        loadText(dir, "[ClientImprovements]\n\trenderer= Vulkan \n");
        SETUP_CHECK(Options::getUseVulkan());
        loadText(dir, "[ClientImprovements]\n\trenderer=metal\n");
        SETUP_CHECK(!Options::getUseVulkan());
        loadText(dir, "[ClientImprovements]\n\trenderer=1\n");
        SETUP_CHECK(!Options::getUseVulkan());
        loadText(dir, "[ClientImprovements]\n\tenabled=1\n\trenderer=vulkan\n\tfastAlters=1\n");
        SETUP_CHECK(Options::getUseVulkan());
        loadText(dir, "[ClientGraphics]\n\trenderer=d3d9\n");   // another section's renderer does not count: the default (Vulkan) stands
        SETUP_CHECK(Options::getUseVulkan());
        loadText(dir, "[ClientImprovements]\n\tRenderer=d3d9\n");   // keys are case sensitive in the client's ConfigFile too: not the key, the default stands
        SETUP_CHECK(Options::getUseVulkan());
        loadText(dir, "[ClientImprovements]\n\trenderer=vulkan\n[ClientImprovements]\n\trenderer=d3d9\n");   // the last one wins, as in the client
        SETUP_CHECK(!Options::getUseVulkan());
        loadText(dir, "[ClientImprovements]\n\trenderer=vulkan\n\n[ClientGraphics]\n\tscreenWidth=1280\n");
        SETUP_CHECK(Options::getUseVulkan() && Options::getScreenWidth() == 1280);   // the other options of the file are read as before

        // the client's reader (ConfigFile, the class of the plugin's rendererWord): swgemu.cfg includes options.cfg, the key is there
        Options::reset();
        loadText(dir, "[ClientImprovements]\n\trenderer=vulkan\n");   // Vulkan chosen (the file has the key): written back explicitly
        Options::setScreenWidth(1920);
        SETUP_CHECK(Options::save(dir.file(L"options.cfg")));
        SETUP_CHECK(SetupTest::writeFile(dir.file(L"swgemu.cfg"), ".include \"options.cfg\"\n.include \"user.cfg\"\n"));
        SETUP_CHECK(SetupTest::writeFile(dir.file(L"user.cfg"), "[ClientGame]\n\tskipIntro=1\n"));
        {
            char narrowDir[MAX_PATH * 2] = {};
            WideCharToMultiByte(CP_ACP, 0, dir.path().c_str(), -1, narrowDir, sizeof narrowDir, nullptr, nullptr);
            ConfigFile client;
            SETUP_CHECK(client.load(std::string(narrowDir) + "/swgemu.cfg"));
            SETUP_CHECK_EQ(std::string("vulkan"), client.getKeyString("ClientImprovements", "renderer", 0, "unset"));
            SETUP_CHECK_EQ(std::string("1920"), client.getKeyString("ClientGraphics", "screenWidth", 0, "unset"));

            Options::reset();
            SETUP_CHECK(Options::save(dir.file(L"options.cfg")));   // the untouched default: the key is absent, the client's default (Vulkan) stands
            ConfigFile client2;
            SETUP_CHECK(client2.load(std::string(narrowDir) + "/swgemu.cfg"));
            SETUP_CHECK_EQ(std::string("unset"), client2.getKeyString("ClientImprovements", "renderer", 0, "unset"));
            Options::setUseVulkan(false);
            SETUP_CHECK(Options::save(dir.file(L"options.cfg")));   // Direct3D 9 chosen: written explicitly, the client reads d3d9
            ConfigFile client3;
            SETUP_CHECK(client3.load(std::string(narrowDir) + "/swgemu.cfg"));
            SETUP_CHECK_EQ(std::string("d3d9"), client3.getKeyString("ClientImprovements", "renderer", 0, "unset"));
        }
    }
#else
    void testX86()
    {
        SetupTest::TempDirectory dir(L"vkd01opt");
        Options::reset();
        const std::string baseline = saved(dir);
        SETUP_CHECK(baseline.find("ClientImprovements") == std::string::npos);
        SETUP_CHECK(baseline.find("renderer=") == std::string::npos);

        // a file with the section: ignored, the rest is read as before, and the file the setup writes is the one it writes without the section
        const std::string plain = "[ClientGraphics]\n\tscreenWidth=1280\n\tscreenHeight=720\n\twindowed=1\n";
        loadText(dir, plain);
        const std::string expected = saved(dir, L"plain.cfg");
        loadText(dir, "[ClientImprovements]\n\trenderer=vulkan\n" + plain + "[ClientImprovements]\n\tenabled=1\n");
        SETUP_CHECK_EQ(expected, saved(dir, L"section.cfg"));
        SETUP_CHECK(expected.find("ClientImprovements") == std::string::npos);
        SETUP_CHECK(expected.find("screenWidth=1280") != std::string::npos);
    }
#endif
}

int main()
{
#ifdef _WIN64
    testX64();
#else
    testX86();
#endif
    return SetupTest::summary("vkd_01_options_test");
}
