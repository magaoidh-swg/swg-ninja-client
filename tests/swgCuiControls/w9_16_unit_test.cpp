// w9_16_unit_test -- behaviour of the pieces of the controls window that need neither a client install nor a UI page: the input scheme residual (scheme names, the
// pending scheme, the last scheme of the scene type), the key / shift name texts (CuiKeymap: a hand built input/inputnames.iff, the shift name table, the binding
// strings), the tab names of the command browser, the order of the icon keys of the macro editor and the host seams.  Every expectation was derived from the
// behaviour of the original client, not from the implementation.
#include "TestHarness.h"

#include "CommandHost.h"
#include "CuiKeymap.h"
#include "InputMap.h"
#include "InputMap_Shifts.h"
#include "InputScheme.h"
#include "SwgCuiCommandBrowser.h"
#include "SwgCuiNewMacro.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    // ---- a tiny IFF writer (sizes are big endian, chunk data little endian) -------------------------------------------------------------------------------------------
    struct IffBuilder
    {
        std::vector<uint8_t> bytes;
        std::vector<size_t> open;

        void tag(const char *t) { bytes.insert(bytes.end(), t, t + 4); }
        void be32(uint32_t v) { for (int i = 3; i >= 0; --i) bytes.push_back(static_cast<uint8_t>(v >> (i * 8))); }
        void le32(uint32_t v) { for (int i = 0; i < 4; ++i) bytes.push_back(static_cast<uint8_t>(v >> (i * 8))); }
        void beginForm(const char *type)
        {
            tag("FORM");
            open.push_back(bytes.size());
            be32(0);
            tag(type);
        }
        void endForm()
        {
            const size_t at = open.back();
            open.pop_back();
            const uint32_t size = static_cast<uint32_t>(bytes.size() - at - 4);
            for (int i = 0; i < 4; ++i)
                bytes[at + i] = static_cast<uint8_t>(size >> ((3 - i) * 8));
        }
        void codeChunk(uint32_t code, const char *name)
        {
            tag("CODE");
            be32(static_cast<uint32_t>(4 + std::strlen(name) + 1));
            le32(code);
            bytes.insert(bytes.end(), name, name + std::strlen(name) + 1);
        }
    };

    std::vector<uint8_t> makeInputNames()
    {
        IffBuilder b;
        b.beginForm("INMS");
        b.beginForm("0000");
        b.beginForm("KEYS");
        b.codeChunk(0x3b, "F1");
        b.codeChunk(0x2a, "LShift");
        b.codeChunk(0x36, "RShift");
        b.codeChunk(0x1d, "LCtrl");
        b.codeChunk(0x3c, "F2");
        b.endForm();
        b.beginForm("MBTS");
        b.codeChunk(0, "Mouse1");
        b.codeChunk(1, "Mouse2");
        b.endForm();
        b.beginForm("JOYB");
        b.codeChunk(0, "Joy1");
        b.endForm();
        b.endForm();                      // 0000
        b.beginForm("EQIV");
        b.beginForm("KEYS");
        b.codeChunk(0x36, "Shift");       // the right shift key is shown as "Shift"
        b.codeChunk(0x2a, "Shift");
        b.endForm();
        b.endForm();                      // EQIV
        b.endForm();                      // INMS
        return b.bytes;
    }

    void testInputNames()
    {
        CuiKeymap::remove();
        CHECK(!CuiKeymap::isInstalled());
        CuiKeymap::setFileReader([](const char *path, std::vector<uint8_t> &out) {
            if (std::strcmp(path, "input/inputnames.iff") != 0)
                return false;
            out = makeInputNames();
            return true;
        });
        CHECK(CuiKeymap::install());
        CHECK(CuiKeymap::isInstalled());

        std::string raw;
        CHECK(CuiKeymap::getRawName(InputMap::IT_Key, 0x3b, false, raw) && raw == "F1");        // KEYS
        CHECK(CuiKeymap::getRawName(InputMap::IT_MouseButton, 1, false, raw) && raw == "Mouse2");     // MBTS
        CHECK(CuiKeymap::getRawName(InputMap::IT_JoyButton, 0, false, raw) && raw == "Joy1");         // JOYB
        CHECK(!CuiKeymap::getRawName(InputMap::IT_JoyAxis, 0, false, raw));                           // no JOYA form
        CHECK(!CuiKeymap::getRawName(InputMap::IT_Key, 0x99, false, raw));
        CHECK(CuiKeymap::getRawName(InputMap::IT_Key, 0x36, true, raw) && raw == "Shift");           // the EQIV tables
        CHECK(!CuiKeymap::getRawName(InputMap::IT_Key, 0x3b, true, raw));

        // the EQIV set first, then the primary set, "UNKNOWN" otherwise (no string table is installed: the names are the table names)
        Unicode::String name;
        CuiKeymap::getBindName(InputMap::BindInfo(0, InputMap::IT_Key, 0x3b), name);
        CHECK(Unicode::wideToNarrow(name) == "F1");
        CuiKeymap::getBindName(InputMap::BindInfo(0, InputMap::IT_Key, 0x36), name);
        CHECK(Unicode::wideToNarrow(name) == "Shift");
        CuiKeymap::getBindName(InputMap::BindInfo(0, InputMap::IT_Key, 0x1d), name);
        CHECK(Unicode::wideToNarrow(name) == "LCtrl");
        CuiKeymap::getBindName(InputMap::BindInfo(0, InputMap::IT_Key, 0x99), name);
        CHECK(Unicode::wideToNarrow(name) == "UNKNOWN");
        CuiKeymap::getBindName(InputMap::BindInfo(0, InputMap::IT_MouseButton, 0), name);
        CHECK(Unicode::wideToNarrow(name) == "Mouse1");
        CuiKeymap::getBindName(InputMap::BindInfo(0, InputMap::IT_JoySlider, 3), name);          // an empty table is "UNKNOWN"
        CHECK(Unicode::wideToNarrow(name) == "UNKNOWN");
        CuiKeymap::getBindName(InputMap::BindInfo(0, InputMap::IT_None, 0), name);               // type 0 is the empty text, "found"
        CHECK(name.empty());

        // the shift names (left shift = bit 1, right shift = bit 1 too, left control = bit 2)
        InputMap::Shifts shifts;
        shifts.numberOfKeys = 3;
        shifts.key = new InputMap::Shifts::Button[3];
        shifts.key[0].button = 0x2a; shifts.key[0].cmd = nullptr; shifts.key[0].bits = 1;
        shifts.key[1].button = 0x1d; shifts.key[1].cmd = nullptr; shifts.key[1].bits = 2;
        shifts.key[2].button = 0x36; shifts.key[2].cmd = nullptr; shifts.key[2].bits = 1;
        CuiKeymap::setupShiftNames(shifts);

        // "Shift+Ctrl+F1": the bits are walked in ascending order; the equivalence name of the right shift key replaced the entry of bit 1
        Unicode::String text;
        CuiKeymap::formatBindInfo(InputMap::BindInfo(3, InputMap::IT_Key, 0x3b), text);
        CHECK(Unicode::wideToNarrow(text) == "Shift+LCtrl+F1");
        text.clear();
        CuiKeymap::formatBindInfo(InputMap::BindInfo(2, InputMap::IT_Key, 0x3c), text);
        CHECK(Unicode::wideToNarrow(text) == "LCtrl+F2");
        text.clear();
        CuiKeymap::formatBindInfo(InputMap::BindInfo(0, InputMap::IT_MouseButton, 1), text);
        CHECK(Unicode::wideToNarrow(text) == "Mouse2");          // no shift: no '+'
        text.clear();
        // a shift mask the table does not know leaves the bits out (nothing matched)
        CuiKeymap::formatBindInfo(InputMap::BindInfo(8, InputMap::IT_Key, 0x3b), text);
        CHECK(Unicode::wideToNarrow(text) == "F1");

        // the mouse loop: a mouse button whose shift bits are named already makes the loop read the KEY entry with the same index
        // key[0] (LShift, bits 1) has the EQIV name "Shift", so the bits-2 entry (LCtrl) is erased and ("Shift" under bits 1) is not inserted because bits 1 exist
        InputMap::Shifts mouseShifts;
        mouseShifts.numberOfKeys = 2;
        mouseShifts.key = new InputMap::Shifts::Button[2];
        mouseShifts.key[0].button = 0x2a; mouseShifts.key[0].cmd = nullptr; mouseShifts.key[0].bits = 1;
        mouseShifts.key[1].button = 0x1d; mouseShifts.key[1].cmd = nullptr; mouseShifts.key[1].bits = 2;
        mouseShifts.numberOfMouseButtons = 1;
        mouseShifts.mouseButton = new InputMap::Shifts::Button[1];
        mouseShifts.mouseButton[0].button = 0; mouseShifts.mouseButton[0].cmd = nullptr; mouseShifts.mouseButton[0].bits = 2;
        CuiKeymap::setupShiftNames(mouseShifts);
        text.clear();
        CuiKeymap::formatBindInfo(InputMap::BindInfo(3, InputMap::IT_Key, 0x3b), text);
        CHECK(Unicode::wideToNarrow(text) == "LShift+F1");
        text.clear();
        CuiKeymap::formatBindInfo(InputMap::BindInfo(2, InputMap::IT_Key, 0x3c), text);
        CHECK(Unicode::wideToNarrow(text) == "F2");
        CuiKeymap::setupShiftNames(shifts);

        // the bindings of one command, separated by ", "
        InputMap::CommandBindInfoSet set;
        set.numBinds = 2;
        set.binds = new InputMap::BindInfo[2];
        set.binds[0] = InputMap::BindInfo(0, InputMap::IT_Key, 0x3b);
        set.binds[1] = InputMap::BindInfo(2, InputMap::IT_Key, 0x3c);
        text.clear();
        CuiKeymap::formatCommandBindings(set, text);
        CHECK(Unicode::wideToNarrow(text) == "F1, LCtrl+F2");
        text.clear();
        InputMap::CommandBindInfoSet none;
        CuiKeymap::formatCommandBindings(none, text);
        CHECK(text.empty());

        CuiKeymap::remove();
        CHECK(!CuiKeymap::isInstalled());
        CHECK(!CuiKeymap::getRawName(InputMap::IT_Key, 0x3b, false, raw));
        // a file that is not an INMS form fails, install is retried by the next call
        CuiKeymap::setFileReader([](const char *, std::vector<uint8_t> &out) { IffBuilder b; b.beginForm("XXXX"); b.endForm(); out = b.bytes; return true; });
        CHECK(!CuiKeymap::install());
        CHECK(!CuiKeymap::isInstalled());
        CuiKeymap::setFileReader(CuiKeymap::FileReader());
        CHECK(!CuiKeymap::install());
    }

    void testInputScheme()
    {
        InputScheme::remove();
        InputScheme::install();
        // the scheme names of the ground scene in map order; the space scene has its own two
        std::vector<std::string> names;
        InputScheme::getSchemeNames(names);
        const char *const ground[] = { "fps", "iso", "ja101", "mmo", "mmo2", "swg", "swg2" };
        CHECK_EQ(names.size(), static_cast<size_t>(7));
        for (size_t i = 0; i < names.size() && i < 7; ++i)
            CHECK(names[i] == ground[i]);
        static int s_scene = 1;
        InputScheme::hooks().getSceneType = []() { return s_scene; };
        names.clear();
        InputScheme::getSchemeNames(names);
        CHECK_EQ(names.size(), static_cast<size_t>(2));
        CHECK(names.size() == 2 && names[0] == "space" && names[1] == "spaceja101");
        // an invalid scene type delivers nothing (the Warning is the original's)
        s_scene = 7;
        names.clear();
        InputScheme::getSchemeNames(names);
        CHECK(names.empty());
        // the last scheme of the scene type ({"", "space", ""}); an invalid type answers the ground entry
        s_scene = 1;
        CHECK(InputScheme::getCurrentLastSchemeName() == "space");
        s_scene = 0;
        CHECK(InputScheme::getCurrentLastSchemeName().empty());
        InputScheme::setLastSchemeName(0, "mmo");
        CHECK(InputScheme::getCurrentLastSchemeName() == "mmo");
        s_scene = 9;
        CHECK(InputScheme::getCurrentLastSchemeName() == "mmo");
        s_scene = 0;

        // without a held map: refused ("resetFromType with no input map")
        CHECK(!InputScheme::resetFromType("swg", true));
        CHECK(!InputScheme::resetFromType("swg", false));
        CHECK(InputScheme::getCallback() == nullptr);
        // the use count goes below zero without a map and nothing is deleted
        InputScheme::releaseGroundInputMap();
        CHECK_EQ(InputScheme::getGroundInputMapUseCount(), -1);
        CHECK(InputScheme::getGroundInputMap() == nullptr);
        InputScheme::remove();
        InputScheme::hooks().getSceneType = nullptr;
    }

    void testBrowserTabs()
    {
        // the tab data names (the statics) and the category chain (case insensitive)
        CHECK_EQ(SwgCuiCommandBrowser::categoryOfTabName("@ui_command:command_tab_combat"), static_cast<int>(SwgCuiCommandBrowser::C_Combat));
        CHECK_EQ(SwgCuiCommandBrowser::categoryOfTabName("@ui_command:command_tab_social"), static_cast<int>(SwgCuiCommandBrowser::C_Social));
        CHECK_EQ(SwgCuiCommandBrowser::categoryOfTabName("@UI_COMMAND:COMMAND_TAB_MOOD"), static_cast<int>(SwgCuiCommandBrowser::C_Mood));
        CHECK_EQ(SwgCuiCommandBrowser::categoryOfTabName("@ui_command:command_tab_space"), static_cast<int>(SwgCuiCommandBrowser::C_Space));
        CHECK_EQ(SwgCuiCommandBrowser::categoryOfTabName("@ui_command:command_tab_astromech"), static_cast<int>(SwgCuiCommandBrowser::C_Astromech));
        CHECK_EQ(SwgCuiCommandBrowser::categoryOfTabName("@ui_command:command_tab_chatter"), static_cast<int>(SwgCuiCommandBrowser::C_Chatter));
        CHECK_EQ(SwgCuiCommandBrowser::categoryOfTabName("@ui_command:command_tab_macro"), static_cast<int>(SwgCuiCommandBrowser::C_Macro));
        CHECK_EQ(SwgCuiCommandBrowser::categoryOfTabName("@ui_command:command_tab_other"), static_cast<int>(SwgCuiCommandBrowser::C_Other));
        CHECK_EQ(SwgCuiCommandBrowser::categoryOfTabName("@ui_command:command_tab_"), 0);
        CHECK_EQ(SwgCuiCommandBrowser::categoryOfTabName(""), 0);
        for (int c = 1; c <= 8; ++c)
            CHECK_EQ(SwgCuiCommandBrowser::categoryOfTabName(SwgCuiCommandBrowser::getTabName(c)), c);
        CHECK(SwgCuiCommandBrowser::getTabName(0) == nullptr && SwgCuiCommandBrowser::getTabName(9) == nullptr);
        CHECK(std::strcmp(SwgCuiCommandBrowser::IconChildName, "icon") == 0);
        CHECK(std::strcmp(SwgCuiCommandBrowser::NewMacroAction, "newMacro") == 0);
    }

    void testMacroEditorStatics()
    {
        // canvas first (unsigned), then left, right, top, bottom (signed)
        typedef SwgCuiNewMacro::IconKey Key;
        const Key a = { 5, 1, 2, 3, 4 };
        Key b = a;
        CHECK(!SwgCuiNewMacro::iconKeyLess(a, b) && !SwgCuiNewMacro::iconKeyLess(b, a));
        b.canvas = 6;
        CHECK(SwgCuiNewMacro::iconKeyLess(a, b) && !SwgCuiNewMacro::iconKeyLess(b, a));
        b = a; b.left = 2;
        CHECK(SwgCuiNewMacro::iconKeyLess(a, b));
        b = a; b.right = 4;                                         // the right edge (word 3) is compared before the top (word 2)
        b.top = 1;
        CHECK(SwgCuiNewMacro::iconKeyLess(a, b));                   // top is smaller in b, but right is larger in b -> a < b
        b = a; b.top = 3;
        CHECK(SwgCuiNewMacro::iconKeyLess(a, b));
        b = a; b.bottom = 5;
        CHECK(SwgCuiNewMacro::iconKeyLess(a, b));
        Key hi = a; hi.canvas = 0x80000000u;
        CHECK(SwgCuiNewMacro::iconKeyLess(a, hi));                  // unsigned
        Key neg = a; neg.left = -1;
        CHECK(SwgCuiNewMacro::iconKeyLess(neg, a));                 // signed
        CHECK(std::strcmp(SwgCuiNewMacro::PagePath, "/skill.newmacro") == 0);
        CHECK(std::strcmp(SwgCuiNewMacro::IconStyleProperty, "ImageStyleName") == 0);
    }

    void testHostSeams()
    {
        CommandHost::reset();
        CHECK(!CommandHost::services().findInputMapCommandText);
        CommandHost::reportUnimplemented("unit test report");
        CommandHost::reportUnimplemented("unit test report");
        CHECK_EQ(CommandHost::unimplementedReports().size(), static_cast<size_t>(1));            // once per distinct text
        CommandHost::clearUnimplementedReports();
        CHECK(CommandHost::unimplementedReports().empty());
    }
}

int main()
{
    testInputNames();
    testInputScheme();
    testBrowserTabs();
    testMacroEditorStatics();
    testHostSeams();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
