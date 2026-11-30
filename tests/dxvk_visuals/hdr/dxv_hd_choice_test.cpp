// dxv_hd_choice_test.cpp -- the HDR route choice without a device (src/client/graphics/Direct3d9/HdrDisplay.h chooseRoute,
// parseDisplayOverride, the log texts).  Known answers for every branch of the choice: off, the system's Direct3D 9 (with and without a fallback reason),
// a DXVK without either interface, full screen, Windows HDR off / unknown, scRGB, HDR10 only, neither; the paper white and peak from the request, the
// display and the defaults (203 / 400).
#include "HdrDisplay.h"
#include "DxvkExtensions.h"

#include <cstdio>
#include <string>

using namespace Direct3d9Hdr;

namespace
{
    int g_checks = 0, g_failures = 0;
    void check(bool ok, const std::string &what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }
    bool contains(const std::string &s, const char *needle) { return s.find(needle) != std::string::npos; }

    // a DXVK with both interfaces on a monitor in Windows HDR mode (240 nits SDR white, 400 nits peak), the swap chain offering both colour spaces
    RouteInputs hdrMachine()
    {
        RouteInputs in;
        in.request.on = true;
        in.dxvk = true;
        in.windowed = true;
        in.display.valid = true;
        in.display.device = "\\\\.\\DISPLAY2";
        in.display.hdrKnown = true;
        in.display.advancedColorSupported = in.display.advancedColorEnabled = true;
        in.display.colorMode = 2;
        in.display.sdrWhiteValid = true;
        in.display.sdrWhiteNits = 240.0;
        in.display.dxgiValid = true;
        in.display.maxNits = 400.0;
        in.answers.asked = in.answers.extInterface = in.answers.extSwapchain = true;
        in.answers.swapChainResult = S_OK;
        in.answers.scRgb = in.answers.hdr10 = in.answers.srgb = true;
        return in;
    }

    void routes()
    {
        RouteInputs in = hdrMachine();
        RouteChoice c = chooseRoute(in);
        check(c.route == Route::ScRgb && c.backBufferFormat == D3DFMT_A16B16G16R16F && c.colorSpace == DxvkExt::kColorSpaceExtendedSrgbLinear,
              "both colour spaces: scRGB first");
        check(c.paperWhite == 240.0 && contains(c.paperWhiteFrom, "Windows SDR white level of \\\\.\\DISPLAY2"), "paper white from Windows");
        check(c.peak == 400.0 && contains(c.peakFrom, "DXGI MaxLuminance"), "peak from DXGI");
        check(c.why.empty(), "an HDR route has no reason");
        const std::string line = routeLine(c, in);
        check(contains(line, "scRGB (A16B16G16R16F back buffer, EXTENDED_SRGB_LINEAR); paper white 240 nits") && contains(line, "peak 400 nits") &&
              contains(line, "highlights off") && contains(line, "Windows HDR on") && !contains(line, "nothing is presented in HDR yet"), "scRGB line: " + line);

        in = hdrMachine();
        in.answers.scRgb = false;
        c = chooseRoute(in);
        // (the scRGB-only route: the convert pass writes scRGB, DXVK converts it to HDR10 where the surface lists only HDR10 -- and then answers
        // scRGB too; a swap chain answering HDR10 alone would need the PQ program, which is not built)
        check(c.route == Route::Sdr && contains(c.why, "HDR10 (HDR10_ST2084) but not scRGB") && c.backBufferFormat == D3DFMT_UNKNOWN, "HDR10 only: SDR, " + c.why);

        in = hdrMachine();
        in.answers.scRgb = in.answers.hdr10 = false;
        c = chooseRoute(in);
        check(c.route == Route::Sdr && contains(c.why, "neither scRGB") && !contains(c.why, "did not say"), "neither: SDR, " + c.why);
        check(c.backBufferFormat == D3DFMT_UNKNOWN && c.colorSpace == 0, "SDR: the game's format, no colour space");
        check(contains(routeLine(c, in), "SDR (the frame as with hdr=0): the swap chain offers neither"), "SDR line");

        in = hdrMachine();
        in.display.valid = false;                  // Windows cannot say: the colour spaces decide
        c = chooseRoute(in);
        check(c.route == Route::ScRgb, "Windows unknown, scRGB offered: scRGB");
        check(contains(routeLine(c, in), "Windows HDR unknown"), "unknown in the line");
        in.answers.scRgb = in.answers.hdr10 = false;
        c = chooseRoute(in);
        check(c.route == Route::Sdr && contains(c.why, "Windows did not say whether HDR is on"), "Windows unknown, nothing offered: " + c.why);

        in = hdrMachine();
        in.display.hdrKnown = false;               // the monitor found, but no advanced colour answer: the colour spaces decide
        in.display.advancedColorEnabled = false;
        c = chooseRoute(in);
        check(c.route == Route::ScRgb, "Windows found but HDR unknown, scRGB offered: scRGB");
        check(contains(routeLine(c, in), "Windows HDR unknown"), "unknown in the line (no advanced colour answer)");
        in.answers.scRgb = in.answers.hdr10 = false;
        c = chooseRoute(in);
        check(c.route == Route::Sdr && contains(c.why, "Windows did not say whether HDR is on"), "HDR unknown, nothing offered: " + c.why);

        in = hdrMachine();                         // Windows 11 automatic colour management on an SDR display: advanced colour, but WCG
        in.display.advancedColorEnabled = false;
        in.display.wideColor = true;
        in.display.colorMode = 1;
        c = chooseRoute(in);
        check(c.route == Route::Sdr && contains(c.why, "Windows HDR is off on") && contains(c.why, "wide colour only"), "WCG (ACM) is not HDR: " + c.why);

        in = hdrMachine();
        in.display.advancedColorEnabled = false;
        c = chooseRoute(in);
        check(c.route == Route::Sdr && c.why == "Windows HDR is off on \\\\.\\DISPLAY2", "Windows HDR off: " + c.why);
        in.display.advancedColorSupported = false;
        c = chooseRoute(in);
        check(c.route == Route::Sdr && contains(c.why, "(the display cannot do HDR)"), "an SDR display: " + c.why);

        in = hdrMachine();
        in.windowed = false;
        c = chooseRoute(in);
        check(c.route == Route::Sdr && c.why == "full screen: SDR (HDR is windowed only)", "full screen: " + c.why);

        in = hdrMachine();
        in.answers.extSwapchain = false;
        c = chooseRoute(in);
        check(c.route == Route::Sdr && contains(c.why, "no ID3D9VkExtSwapchain"), "no swap chain extension: " + c.why);
        in.answers.extInterface = false;
        c = chooseRoute(in);
        check(c.route == Route::Sdr && c.why == "this DXVK has no HDR interface (ID3D9VkExtInterface)", "no interface (an older DXVK): " + c.why);

        in = hdrMachine();
        in.dxvk = false;
        c = chooseRoute(in);
        check(c.route == Route::Unavailable && c.why == "Direct3D 9 has no HDR output (renderer=vulkan has): SDR, nothing changed", "system Direct3D 9: " + c.why);
        check(routeLine(c, in) == c.why, "the unavailable line is the reason");
        check(c.paperWhite == 0.0 && c.peak == 0.0, "unavailable: no numbers");
        in.fallbackReason = "DXVK found no Vulkan device it can use";
        c = chooseRoute(in);
        check(c.route == Route::Unavailable && contains(c.why, "(fell back from Vulkan: DXVK found no Vulkan device it can use)"), "fallback: " + c.why);

        in = hdrMachine();
        in.request.on = false;
        c = chooseRoute(in);
        check(c.route == Route::Off && routeLine(c, in) == "off", "request off: off");
    }

    void numbers()
    {
        RouteInputs in = hdrMachine();
        in.request.paperWhite = 300;
        in.request.peak = 1000;
        in.request.highlights = true;
        RouteChoice c = chooseRoute(in);
        check(c.paperWhite == 300.0 && c.paperWhiteFrom == "hdrPaperWhite" && c.peak == 1000.0 && c.peakFrom == "hdrPeak", "the request's numbers win");
        check(contains(routeLine(c, in), "highlights on"), "highlights in the line");

        in = hdrMachine();
        in.display.sdrWhiteValid = false;
        in.display.dxgiValid = false;
        c = chooseRoute(in);
        check(c.paperWhite == 203.0 && contains(c.paperWhiteFrom, "BT.2408"), "no SDR white level: 203");
        check(c.peak == 400.0 && c.peakFrom == "DXGI gives none: 400", "no DXGI: 400");
        in.display.dxgiValid = true;
        in.display.maxNits = 0.0;
        c = chooseRoute(in);
        check(c.peak == 400.0, "DXGI MaxLuminance 0: 400");

        in = hdrMachine();                         // the numbers are chosen also for an SDR answer of a DXVK (the log of later route changes)
        in.display.advancedColorEnabled = false;
        c = chooseRoute(in);
        check(c.paperWhite == 240.0 && c.peak == 400.0, "SDR on DXVK keeps the numbers");
    }

    void overrides()
    {
        DisplayHdrInfo d;
        std::string error;
        check(parseDisplayOverride("off", d, error) && d.valid && d.overridden && !d.advancedColorEnabled && d.advancedColorSupported, "off");
        check(d.hdrKnown && d.colorMode == 0 && !d.wideColor, "off: known, colour mode SDR");
        check(parseDisplayOverride(" On ", d, error) && d.advancedColorEnabled && d.sdrWhiteNits == 240.0 && d.maxNits == 400.0 && d.dxgiValid, "on: 240 / 400");
        check(parseDisplayOverride("on,203,1000", d, error) && d.sdrWhiteNits == 203.0 && d.maxNits == 1000.0 && d.maxFullFrameNits == 1000.0, "on,203,1000");
        check(d.white[0] > 0.3126f && d.white[0] < 0.3128f && d.red[0] > 0.639f, "the override's primaries are BT.709 / D65");
        check(!parseDisplayOverride("maybe", d, error) && contains(error, "not off | on"), "a wrong word: " + error);
        check(!parseDisplayOverride("on,203", d, error) && contains(error, "two numbers"), "one number: " + error);
        check(!parseDisplayOverride("on,203,x", d, error), "not a number");
        check(!parseDisplayOverride("on,0,400", d, error) && contains(error, "1 .. 10000"), "0 nits: " + error);
        check(!parseDisplayOverride("on,203,20000", d, error), "20000 nits");

        parseDisplayOverride("on,203,1000", d, error);
        const std::string text = describeDisplay(d);
        check(contains(text, "SWG_HDR_DISPLAY (a test switch, not Windows): Windows HDR on") && contains(text, "SDR white 203 nits") &&
              contains(text, "luminance 0.0000 .. 1000 nits"), "the override described: " + text);
        check(d.hdrKnown && d.colorMode == 2 && contains(text, "colour mode HDR"), "on: known, colour mode HDR: " + text);
        DisplayHdrInfo wcg = d;
        wcg.overridden = false;
        wcg.advancedColorEnabled = false;
        wcg.wideColor = true;
        wcg.colorMode = 1;
        check(contains(describeDisplay(wcg), "Windows HDR off") && contains(describeDisplay(wcg), "wide colour only") && contains(describeDisplay(wcg), "colour mode WCG"),
              "WCG described: " + describeDisplay(wcg));
        wcg.hdrKnown = false;
        check(contains(describeDisplay(wcg), "Windows HDR unknown (no advanced colour answer)"), "no advanced colour answer described: " + describeDisplay(wcg));
        wcg.hdrKnown = true;
        wcg.colorMode = -1;
        check(contains(describeDisplay(wcg), "no colour mode (before Windows 11 24H2)"), "type 9 only described");
        DisplayHdrInfo none;
        check(describeDisplay(none) == "the window's monitor could not be found", "no monitor");
    }

    void answers()
    {
        DxvkHdrAnswers a;
        check(describeAnswers(a) == "not asked", "not asked");
        a.asked = true;
        a.interfaceResult = E_NOINTERFACE;
        a.swapChainResult = S_OK;
        a.swapchainExtResult = E_NOINTERFACE;
        std::string t = describeAnswers(a);
        check(contains(t, "ID3D9VkExtInterface no (0x80004002)") && contains(t, "ID3D9VkExtSwapchain no (0x80004002)"), "the system's answers: " + t);
        a.extInterface = a.extSwapchain = true;
        a.scRgb = true;
        a.srgb = true;
        a.outputDescValid = true;
        a.outputMaxNits = 400.0f;
        t = describeAnswers(a);
        check(contains(t, "scRGB (EXTENDED_SRGB_LINEAR) yes, HDR10 (HDR10_ST2084) no, SRGB_NONLINEAR yes") && contains(t, "primary monitor's EDID") &&
              contains(t, ".. 400 nits"), "DXVK's answers: " + t);
        check(queryDxvk(nullptr, nullptr).asked == false && queryDxvk(nullptr, nullptr).calls == 0, "no object: nothing asked, no call");
    }

    void abi()
    {
        // the IIDs and the colour space values DxvkExtensions.h declares (DXVK v3.2 d3d9_interfaces.h; Vulkan VK_EXT_swapchain_colorspace)
        check(DxvkExt::IID_ID3D9VkExtSwapchain.Data1 == 0x13776e93u && DxvkExt::IID_ID3D9VkExtSwapchain.Data4[7] == 0xd5, "ID3D9VkExtSwapchain IID");
        check(DxvkExt::IID_ID3D9VkExtInterface.Data1 == 0x65b55086u && DxvkExt::IID_ID3D9VkExtInterface.Data4[7] == 0x4c, "ID3D9VkExtInterface IID");
        check(DxvkExt::kColorSpaceExtendedSrgbLinear == 1000104002 && DxvkExt::kColorSpaceHdr10St2084 == 1000104008 && DxvkExt::kColorSpaceSrgbNonlinear == 0,
              "colour space values");
        check(sizeof(DxvkExt::OutputMetadata) == 11 * sizeof(float), "D3D9VkExtOutputMetadata: 11 floats");
        check(sizeof(DxvkExt::VkHdrMetadata) == 64, "VkHdrMetadataEXT: 64 bytes on x64");
        check(sizeof(ReconHdrState) % 4 == 0, "ReconHdrState size");
    }
}

int main()
{
    routes();
    numbers();
    overrides();
    answers();
    abi();
    std::printf("dxv_hd_choice_test: %d checks, %d failures -> %s\n", g_checks, g_failures, g_failures ? "FAIL" : "PASS");
    return g_failures ? 1 : 0;
}
