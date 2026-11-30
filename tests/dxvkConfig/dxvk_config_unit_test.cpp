// dxvk_config_unit_test.cpp -- the DXVK_CONFIG text of a [ClientImprovements] dpiAware=0 client (src/client/graphics/Direct3d9/DxvkConfig.h).
//
// Checks DxvkConfig::setsDpiAware (an entry whose key is d3d9.dpiAware, with any blanks, among other entries; not a value, another key or a key that only
// starts or ends the same) and DxvkConfig::withDpiUnaware (the entry alone for an empty or blank text, appended after the user's entries with one separator,
// and a text that sets d3d9.dpiAware itself returned unchanged, whatever its value).
#include "DxvkConfig.h"

#include <cstdio>
#include <string>

namespace
{
    int s_failures = 0;
    int s_checks = 0;

    void check(bool condition, const std::string &what)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    void expectText(const std::string &in, const std::string &expected)
    {
        const std::string out = DxvkConfig::withDpiUnaware(in);
        check(out == expected, "withDpiUnaware(\"" + in + "\") = \"" + out + "\", expected \"" + expected + "\"");
    }
}

int main()
{
    // setsDpiAware
    check(!DxvkConfig::setsDpiAware(""), "empty text sets nothing");
    check(DxvkConfig::setsDpiAware("d3d9.dpiAware = True"), "the key alone");
    check(DxvkConfig::setsDpiAware("d3d9.dpiAware=False"), "the key without blanks");
    check(DxvkConfig::setsDpiAware("  d3d9.dpiAware   =  False  "), "the key with blanks around it");
    check(DxvkConfig::setsDpiAware("dxgi.syncInterval = 0; d3d9.dpiAware = True"), "the key after another entry");
    check(DxvkConfig::setsDpiAware("d3d9.dpiAware = True;dxgi.syncInterval = 0"), "the key before another entry");
    check(!DxvkConfig::setsDpiAware("dxgi.syncInterval = 0; d3d9.presentInterval = 1"), "other keys only");
    check(!DxvkConfig::setsDpiAware("d3d9.dpiAwareness = False"), "a key that starts the same");
    check(!DxvkConfig::setsDpiAware("xd3d9.dpiAware = False"), "a key that ends the same");
    check(!DxvkConfig::setsDpiAware("d3d9.customDeviceDesc = d3d9.dpiAware"), "the name as a value");
    check(!DxvkConfig::setsDpiAware("d3d9.dpiAware"), "the name without '='");

    // withDpiUnaware
    expectText("", "d3d9.dpiAware = False");
    expectText("   ", "d3d9.dpiAware = False");
    expectText("dxgi.syncInterval = 0", "dxgi.syncInterval = 0; d3d9.dpiAware = False");
    expectText("dxgi.syncInterval = 0; ", "dxgi.syncInterval = 0; d3d9.dpiAware = False");
    expectText("dxgi.syncInterval = 0;", "dxgi.syncInterval = 0; d3d9.dpiAware = False");
    expectText("d3d9.dpiAware = True", "d3d9.dpiAware = True");
    expectText("dxgi.syncInterval = 0; d3d9.dpiAware = False", "dxgi.syncInterval = 0; d3d9.dpiAware = False");
    check(DxvkConfig::setsDpiAware(DxvkConfig::withDpiUnaware("dxgi.syncInterval = 0")), "the result sets the key");

    std::printf("dxvk_config_unit_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
