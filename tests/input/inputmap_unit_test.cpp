// inputmap_unit_test.cpp -- InputMap behaviour on synthetic IFF data. Every expectation is derived from the behaviour of the original client.
#include "TestSupport.h"

#include "Fatal.h"
#include "IffWriter.h"
#include "InputMap.h"
#include "InputMap_Command.h"
#include "InputMap_Shifts.h"
#include "InputMap_SparseMap.h"
#include "MemoryBlockManager.h"
#include "MessageQueue.h"
#include "PerThreadData.h"
#include "StlportSort.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    std::map<std::string, std::vector<uint8_t> > g_files;
    std::map<std::string, std::vector<uint8_t> > g_written;
    std::vector<std::string> g_warnings;
    std::vector<std::string> g_fatals;

    void fatalHook(const char *text) { g_fatals.push_back(text ? text : ""); }

    void sink(int flags, const char *text)
    {
        if ((flags & 5) == 5 || flags == FoundationDebug::RF_warning)
            g_warnings.push_back(text);
    }

    struct Ev { int message; float value; const char *str; };
    struct CmdSpec
    {
        const char *name; const char *category; uint32_t types; bool userDefined; bool repeatStartDelay;
        Ev press, repeat, release, reset;
    };

    const uint32_t BUTTON = 1, POVHAT = 2, AXIS = 4, SLIDER = 8;

    void writeEv(IffWriter &w, const Ev &e)
    {
        w.insertChunkData<int32_t>(e.message);
        w.insertChunkData<float>(e.value);
        w.insertChunkString(e.str);
    }

    // CMDS / 0006 / CATE...   (the command definition file)
    std::vector<uint8_t> makeCommandFile(const std::vector<CmdSpec> &cmds)
    {
        IffWriter w;
        w.insertForm(TAG_STR("CMDS"));
        w.insertForm(TAG_STR("0006"));
        std::vector<std::string> cats;
        for (size_t i = 0; i < cmds.size(); ++i)
            if (std::find(cats.begin(), cats.end(), cmds[i].category) == cats.end()) cats.push_back(cmds[i].category);
        for (size_t c = 0; c < cats.size(); ++c)
        {
            w.insertForm(TAG_STR("CATE"));
            w.insertChunk(TAG_STR("NAME"));
            w.insertChunkString(cats[c].c_str());
            w.exitChunk();
            for (size_t i = 0; i < cmds.size(); ++i)
            {
                if (cats[c] != cmds[i].category) continue;
                const CmdSpec &s = cmds[i];
                w.insertChunk(TAG_STR("CMD "));
                w.insertChunkString(s.name);
                w.insertChunkData<uint32_t>(s.types);
                w.insertChunkData<uint8_t>(s.userDefined ? 1 : 0);
                w.insertChunkData<uint8_t>(s.repeatStartDelay ? 1 : 0);
                writeEv(w, s.press); writeEv(w, s.repeat); writeEv(w, s.release); writeEv(w, s.reset);
                w.exitChunk();
            }
            w.exitForm();
        }
        w.exitForm();
        w.exitForm();
        return w.data();
    }

    struct Bind { int id; const char *cmd; };
    struct MapSpec
    {
        uint32_t shiftState; bool absorb;
        std::vector<Bind> keys, mouse, joyb, joyx, joys, pov;
    };
    struct ShiftSpec { int button; uint32_t bits; const char *cmd; };

    void writeBinds(IffWriter &w, const char *tag, const std::vector<Bind> &b)
    {
        if (b.empty()) return;
        w.insertForm(TAG_STR(tag));
        for (size_t i = 0; i < b.size(); ++i)
        {
            w.insertChunk(TAG_STR("DATA"));
            w.insertChunkData<int32_t>(b[i].id);
            w.insertChunkString(b[i].cmd);
            w.exitChunk();
        }
        w.exitForm();
    }

    void writeShifts(IffWriter &w, const char *tag, const std::vector<ShiftSpec> &s)
    {
        w.insertForm(TAG_STR(tag));
        for (size_t i = 0; i < s.size(); ++i)
        {
            w.insertChunk(TAG_STR("DATA"));
            w.insertChunkData<int32_t>(s[i].button);
            w.insertChunkData<uint32_t>(s[i].bits);
            w.insertChunkString(s[i].cmd);
            w.exitChunk();
        }
        w.exitForm();
    }

    std::vector<uint8_t> makeInputMap(const char *version, const char *cmdFile, const std::vector<ShiftSpec> &shiftKeys, const std::vector<MapSpec> &maps,
                                      const std::vector<CmdSpec> *inlineCmds = nullptr)
    {
        IffWriter w;
        w.insertForm(TAG_STR("IMAP"));
        w.insertForm(TAG_STR(version));
        w.insertForm(TAG_STR("CMDS"));
        w.insertChunk(TAG_STR("NAME"));
        w.insertChunkString(cmdFile);
        w.exitChunk();
        if (inlineCmds)
        {
            // inline CATE forms right after the NAME chunk
            std::vector<uint8_t> tmp = makeCommandFile(*inlineCmds);
            (void)tmp;
        }
        w.exitForm();
        w.insertForm(TAG_STR("SHFT"));
        writeShifts(w, "KEY ", shiftKeys);
        writeShifts(w, "MOSB", std::vector<ShiftSpec>());
        writeShifts(w, "JOYB", std::vector<ShiftSpec>());
        w.exitForm();
        for (size_t i = 0; i < maps.size(); ++i)
        {
            w.insertForm(TAG_STR("MAP "));
            w.insertChunk(TAG_STR("INFO"));
            w.insertChunkData<uint32_t>(maps[i].shiftState);
            w.insertChunkData<uint8_t>(maps[i].absorb ? 1 : 0);
            w.exitChunk();
            writeBinds(w, "KEYS", maps[i].keys);
            writeBinds(w, "MOSB", maps[i].mouse);
            writeBinds(w, "JOYB", maps[i].joyb);
            writeBinds(w, "JOYX", maps[i].joyx);
            writeBinds(w, "JOYS", maps[i].joys);
            writeBinds(w, "POV ", maps[i].pov);
            w.exitForm();
        }
        w.exitForm();
        w.exitForm();
        return w.data();
    }

    std::vector<CmdSpec> standardCommands()
    {
        std::vector<CmdSpec> c;
        CmdSpec a = {"CMD_a", "character", BUTTON, false, true, {100, 1.0f, ""}, {101, 2.0f, ""}, {102, 3.0f, ""}, {103, 4.0f, ""}};
        CmdSpec b = {"CMD_b", "character", BUTTON, false, false, {200, 1.0f, "/hello"}, {201, 1.0f, ""}, {202, 1.0f, ""}, {203, 1.0f, ""}};
        CmdSpec ax = {"CMD_axis", "camera", AXIS, false, false, {300, 2.0f, ""}, {0, 0, ""}, {0, 0, ""}, {304, 1.0f, ""}};
        CmdSpec sl = {"CMD_slider", "camera", SLIDER, false, false, {310, 3.0f, ""}, {0, 0, ""}, {0, 0, ""}, {0, 0, ""}};
        CmdSpec pv = {"CMD_pov", "camera", POVHAT, false, false, {400, 1.0f, ""}, {401, 5.0f, ""}, {402, 1.0f, ""}, {403, 1.0f, ""}};
        CmdSpec sh = {"CMD_shiftlabel", "internal", BUTTON, false, false, {0, 0, ""}, {0, 0, ""}, {0, 0, ""}, {0, 0, ""}};
        c.push_back(b); c.push_back(a); c.push_back(pv); c.push_back(sh); c.push_back(sl); c.push_back(ax);   // unsorted on purpose
        return c;
    }

    std::vector<MapSpec> standardMaps()
    {
        std::vector<MapSpec> maps(3);
        maps[0].shiftState = 0; maps[0].absorb = false;
        maps[0].keys.push_back(Bind{30, "CMD_a"}); maps[0].keys.push_back(Bind{31, "CMD_b"}); maps[0].keys.push_back(Bind{32, "cmd_A"});   // case insensitive
        maps[0].mouse.push_back(Bind{0, "CMD_a"});
        maps[0].joyb.push_back(Bind{2, "CMD_b"});
        maps[0].joyx.push_back(Bind{1, "CMD_axis"});
        maps[0].joys.push_back(Bind{0, "CMD_slider"});
        maps[0].pov.push_back(Bind{0, "CMD_pov"});
        maps[1].shiftState = 1; maps[1].absorb = true;
        maps[1].keys.push_back(Bind{30, "CMD_b"}); maps[1].keys.push_back(Bind{33, "CMD_missing"});
        maps[2].shiftState = 3; maps[2].absorb = false;
        maps[2].keys.push_back(Bind{30, "CMD_axis"});   // wrong command type for a key: loads, warns
        return maps;
    }

    std::vector<ShiftSpec> standardShifts()
    {
        std::vector<ShiftSpec> s;
        s.push_back(ShiftSpec{42, 1, ""});
        s.push_back(ShiftSpec{54, 1, ""});
        s.push_back(ShiftSpec{29, 2, ""});
        return s;
    }

    void install(const std::vector<CmdSpec> &cmds, const std::vector<ShiftSpec> &shifts, const std::vector<MapSpec> &maps)
    {
        g_files.clear();
        g_files["input/test_cmds.iff"] = makeCommandFile(cmds);
        g_files["input/test_map.iff"] = makeInputMap("0006", "input/test_cmds.iff", shifts, maps);
        InputMap::setFileReader([](const char *path, std::vector<uint8_t> &out) -> bool {
            std::map<std::string, std::vector<uint8_t> >::const_iterator it = g_files.find(path);
            if (it == g_files.end()) return false;
            out = it->second;
            return true;
        });
        InputMap::setFileWriter([](const char *path, const std::vector<uint8_t> &data) -> bool { g_written[path] = data; return true; });
    }

    // message queue helpers: appended messages become readable after beginFrame
    struct Msg { int message; float value; std::string str; };
    std::vector<Msg> drain(MessageQueue &mq)
    {
        mq.beginFrame();
        std::vector<Msg> out;
        for (int i = 0; i < mq.getNumberOfMessages(); ++i)
        {
            int m; float v; MessageQueue::Data *d = nullptr;
            mq.getMessage(i, &m, &v, &d);
            Msg x = {m, v, std::string()};
            if (const MessageQueueDataTemplateString *s = dynamic_cast<const MessageQueueDataTemplateString *>(d)) x.str = s->value;
            out.push_back(x);
        }
        return out;
    }
    bool is(const std::vector<Msg> &got, std::initializer_list<Msg> want)
    {
        if (got.size() != want.size()) return false;
        size_t i = 0;
        for (std::initializer_list<Msg>::const_iterator it = want.begin(); it != want.end(); ++it, ++i)
            if (got[i].message != it->message || got[i].value != it->value || got[i].str != it->str) return false;
        return true;
    }

    IoEvent ev(IoEventType t, int a1, int a2, float a3 = 0.0f)
    {
        IoEvent e;
        std::memset(&e, 0, sizeof(e));
        e.type = t; e.arg1 = a1; e.arg2 = a2; e.arg3 = a3;
        return e;
    }
    void feed(InputMap &im, IoEventType t, int a1, int a2, float a3 = 0.0f)
    {
        IoEvent e = ev(t, a1, a2, a3);
        im.processEvent(&e);
    }
}

static void testLoadStructure()
{
    install(standardCommands(), standardShifts(), standardMaps());
    g_warnings.clear();
    MessageQueue mq;
    InputMap im("input/test_map.iff", nullptr, &mq);
    CHECK_EQ(im.getNumCommands(), 6u);
    // sorted by name (byte order): CMD_a, CMD_axis, CMD_b, CMD_pov, CMD_shiftlabel, CMD_slider
    const char *sorted[] = {"CMD_a", "CMD_axis", "CMD_b", "CMD_pov", "CMD_shiftlabel", "CMD_slider"};
    for (int i = 0; i < 6 && i < static_cast<int>(im.getCommands().size()); ++i) CHECK_STR(im.getCommands()[i]->name, sorted[i]);
    CHECK_EQ(im.getCommandCategories().size(), static_cast<size_t>(3));
    CHECK_STR(im.getCommandCategories()[0], "character");     // order of first appearance in the file
    CHECK_STR(im.getCommandFilename(), "input/test_cmds.iff");
    CHECK_EQ(im.getShifts().numberOfKeys, 3u);
    // "CMD_missing" is an unknown command: warns once per failed binding; CMD_axis on a key warns about the type mask
    int notFound = 0, typeMask = 0, failedKeys = 0;
    for (size_t i = 0; i < g_warnings.size(); ++i)
    {
        if (g_warnings[i].find("but command not found") != std::string::npos) ++notFound;
        if (g_warnings[i].find("Attempt to assign command CMD_axis to key 30 in shiftstate 3, allowed bits: 4") != std::string::npos) ++typeMask;
        if (g_warnings[i].find("failed to load 1 key bindings for shift state 1") != std::string::npos) ++failedKeys;
    }
    CHECK_EQ(notFound, 1);
    CHECK_EQ(typeMask, 1);
    CHECK_EQ(failedKeys, 1);
    const InputMap::SparseMap *sm = im.getFirstSparseMap();
    CHECK(sm && sm->shiftState == 0 && !sm->absorbDefaultShiftMaps && sm->numberOfKeys == 3);
    CHECK(sm->next && sm->next->shiftState == 1 && sm->next->absorbDefaultShiftMaps);
    CHECK(sm->next->key[1].cmd == nullptr);   // the unresolved binding keeps id 33 with a null command
    CHECK_EQ(sm->next->key[1].id, 33);
    // lookups are case insensitive; an empty name finds nothing and is not an error
    CHECK(im.findCommandByName("cmd_A") == im.getCommands()[0]);
    CHECK(im.findCommandByName("") == nullptr);
    CHECK(im.findCommandByName("nope", true) == nullptr);
    CHECK(im.findCommandByString("/HELLO") == im.findCommandByName("CMD_b"));
    CHECK(im.findCommandByString("zzz") == nullptr);
    // the unshifted map is active: key 32 was bound as "cmd_A" and resolves to the canonical command
    CHECK(im.getCurrentMap().key[32].cmd == im.findCommandByName("CMD_a"));
    CHECK(im.getCurrentMap().key[42].shiftBits == 1);
    CHECK(im.getCurrentMap().key[29].shiftBits == 2);
    CHECK(im.getCurrentMap().joystick[0].joystickAxis[1].cmd == im.findCommandByName("CMD_axis"));
    CHECK(im.getCurrentMap().joystick[0].joystickPovHat[0].cmd == im.findCommandByName("CMD_pov"));
    CHECK(im.getCurrentMap().joystick[0].joystickSlider[0].cmd == im.findCommandByName("CMD_slider"));
}

static void testPressReleaseAndShifts()
{
    install(standardCommands(), standardShifts(), standardMaps());
    MessageQueue mq;
    InputMap im("input/test_map.iff", nullptr, &mq);
    feed(im, IOET_KeyDown, 0, 30);
    CHECK(is(drain(mq), {{100, 1.0f, ""}}));
    feed(im, IOET_KeyDown, 0, 30);      // second press of a held key: the press event fires again, no second repeat entry
    CHECK(is(drain(mq), {{100, 1.0f, ""}}));
    CHECK_EQ(im.getRepeatButtonCount(), 1);
    feed(im, IOET_KeyUp, 0, 30);
    CHECK(is(drain(mq), {{102, 3.0f, ""}}));
    CHECK_EQ(im.getRepeatButtonCount(), 0);
    feed(im, IOET_KeyUp, 0, 30);        // release without press: nothing
    CHECK(is(drain(mq), {}));
    feed(im, IOET_KeyDown, 1, 30);      // other keyboard number: ignored
    CHECK(is(drain(mq), {}));
    im.setKeyboard(1);
    feed(im, IOET_KeyDown, 1, 31);
    CHECK(is(drain(mq), {{200, 1.0f, "/hello"}}));   // string payload travels in a MessageQueueDataTemplate<std::string>
    feed(im, IOET_KeyUp, 1, 31);
    drain(mq);
    im.setKeyboard(0);

    // shift key: pressing key 42 sets shift bit 1; the shifted map (state 1, absorbs the default map) is now active
    feed(im, IOET_KeyDown, 0, 42);
    CHECK_EQ(im.getShiftState(), 1u);
    CHECK(is(drain(mq), {}));                               // the shift key itself has no command
    feed(im, IOET_KeyDown, 0, 30);                         // shifted: CMD_b
    CHECK(is(drain(mq), {{200, 1.0f, "/hello"}}));
    feed(im, IOET_KeyDown, 0, 31);                         // absorbed from the default map: CMD_b as well
    CHECK(is(drain(mq), {{200, 1.0f, "/hello"}}));
    feed(im, IOET_KeyUp, 0, 42);                           // releasing the shift: shift state 0 again
    CHECK_EQ(im.getShiftState(), 0u);
    // key 30 is still held with the command it had when it was pressed: release uses the stored command (CMD_b) -> 202
    feed(im, IOET_KeyUp, 0, 30);
    feed(im, IOET_KeyUp, 0, 31);
    CHECK(is(drain(mq), {{202, 1.0f, ""}, {202, 1.0f, ""}}));

    // two shift keys with the same bit: the bit stays set until BOTH are released (reference counted)
    feed(im, IOET_KeyDown, 0, 42);
    feed(im, IOET_KeyDown, 0, 54);
    CHECK_EQ(im.getShiftState(), 1u);
    feed(im, IOET_KeyUp, 0, 42);
    CHECK_EQ(im.getShiftState(), 1u);
    feed(im, IOET_KeyUp, 0, 54);
    CHECK_EQ(im.getShiftState(), 0u);
    // bit combination with no sparse map: nothing is bound (the sparse map list has no state 3 entry for bit 2 alone)
    feed(im, IOET_KeyDown, 0, 29);
    CHECK_EQ(im.getShiftState(), 2u);
    CHECK(im.getCurrentMap().key[30].cmd == nullptr);
    feed(im, IOET_KeyDown, 0, 42);
    CHECK_EQ(im.getShiftState(), 3u);
    CHECK(im.getCurrentMap().key[30].cmd == im.findCommandByName("CMD_axis"));
    feed(im, IOET_KeyUp, 0, 42);
    feed(im, IOET_KeyUp, 0, 29);
    drain(mq);

    // mouse and joystick buttons
    feed(im, IOET_MouseButtonDown, 0, 0);
    feed(im, IOET_MouseButtonUp, 0, 0);
    CHECK(is(drain(mq), {{100, 1.0f, ""}, {102, 3.0f, ""}}));
    feed(im, IOET_JoystickButtonDown, 0, 2);
    feed(im, IOET_JoystickButtonUp, 0, 2);
    CHECK(is(drain(mq), {{200, 1.0f, "/hello"}, {202, 1.0f, ""}}));
    feed(im, IOET_JoystickButtonDown, 1, 2);     // joystick number 1 is not watched
    CHECK(is(drain(mq), {}));
}

static void testAxisSliderPov()
{
    install(standardCommands(), standardShifts(), standardMaps());
    MessageQueue mq;
    InputMap im("input/test_map.iff", nullptr, &mq);
    feed(im, IOET_JoystickMove, 0, 1, 0.5f);       // press value 2.0 * 0.5
    feed(im, IOET_JoystickMove, 0, 0, 0.5f);       // axis 0 unbound
    feed(im, IOET_JoystickMove, 1, 1, 0.5f);       // other joystick
    feed(im, IOET_JoystickSlider, 0, 0, 0.25f);    // 3.0 * 0.25
    CHECK(is(drain(mq), {{300, 1.0f, ""}, {310, 0.75f, ""}}));

    feed(im, IOET_JoystickPovHat, 0, 0, 1.5f);     // press
    CHECK(is(drain(mq), {{400, 1.0f, ""}}));
    feed(im, IOET_JoystickPovHat, 0, 0, 1.5f);     // same direction while held: nothing
    CHECK(is(drain(mq), {}));
    feed(im, IOET_JoystickPovHat, 0, 0, 3.0f);     // new direction: press again
    CHECK(is(drain(mq), {{400, 1.0f, ""}}));
    CHECK(im.getBindInfo().type == InputMap::IT_JoyPovHat);
    im.handleRepeats(0.1f);                        // JustPressed -> Repeating (no start delay): nothing yet
    CHECK(is(drain(mq), {}));
    im.handleRepeats(0.1f);                        // repeat event gets the hat direction as its value
    CHECK(is(drain(mq), {{401, 3.0f, ""}}));
    feed(im, IOET_JoystickPovHat, 0, 0, -1.0f);    // centred: release
    CHECK(is(drain(mq), {{402, 1.0f, ""}}));
    feed(im, IOET_JoystickPovHat, 0, 0, -1.0f);    // centred again: nothing
    CHECK(is(drain(mq), {}));
    CHECK(im.getBindInfo().type == InputMap::IT_None);
}

static void testRepeatTiming()
{
    install(standardCommands(), standardShifts(), standardMaps());
    MessageQueue mq;
    InputMap im("input/test_map.iff", nullptr, &mq);
    feed(im, IOET_KeyDown, 0, 30);       // CMD_a: repeatStartDelay -> 0.5 s countdown
    feed(im, IOET_KeyDown, 0, 32);       // also CMD_a (separate key)
    feed(im, IOET_KeyDown, 0, 36);       // unbound key: tracked for the release, no command
    drain(mq);
    im.handleRepeats(0.3f);
    CHECK(is(drain(mq), {}));
    im.handleRepeats(0.3f);              // countdown reaches <= 0: the state flips but the repeat event is sent from the NEXT call
    CHECK(is(drain(mq), {}));
    im.handleRepeats(0.1f);
    CHECK(is(drain(mq), {{101, 2.0f, ""}, {101, 2.0f, ""}}));
    feed(im, IOET_KeyUp, 0, 30);
    feed(im, IOET_KeyUp, 0, 32);
    feed(im, IOET_KeyUp, 0, 36);
    drain(mq);

    feed(im, IOET_KeyDown, 0, 31);       // CMD_b: no start delay -> repeating after the first handleRepeats
    drain(mq);
    im.handleRepeats(0.016f);
    CHECK(is(drain(mq), {}));
    im.handleRepeats(0.016f);
    CHECK(is(drain(mq), {{201, 1.0f, ""}}));
    // exact boundary: a countdown of exactly zero counts as expired (<= 0)
    feed(im, IOET_KeyUp, 0, 31);
    drain(mq);
    feed(im, IOET_KeyDown, 0, 30);
    drain(mq);
    im.handleRepeats(0.5f);              // 0.5 - 0.5 == 0
    im.handleRepeats(0.0f);
    CHECK(is(drain(mq), {{101, 2.0f, ""}}));
}

static void testInputReset()
{
    install(standardCommands(), standardShifts(), standardMaps());
    MessageQueue mq;
    InputMap im("input/test_map.iff", nullptr, &mq);
    feed(im, IOET_KeyDown, 0, 42);       // shift held
    feed(im, IOET_KeyDown, 0, 30);       // CMD_b (shifted)
    feed(im, IOET_JoystickPovHat, 0, 0, 1.0f);
    drain(mq);
    CHECK_EQ(im.getShiftState(), 1u);
    feed(im, IOET_InputReset, 0, 0);
    // the retail client: only the RESET events are sent (key 42 has no command; CMD_b reset 203; axis 1 reset 304; hat reset 403), NO release events
    std::vector<Msg> got = drain(mq);
    CHECK(is(got, {{203, 1.0f, ""}, {304, 1.0f, ""}, {403, 1.0f, ""}}));
    CHECK_EQ(im.getShiftState(), 0u);
    CHECK_EQ(im.getRepeatButtonCount(), 0);
    CHECK(im.getBindInfo().type == InputMap::IT_None);
}

static void testBindingApi()
{
    install(standardCommands(), standardShifts(), standardMaps());
    MessageQueue mq;
    InputMap im("input/test_map.iff", nullptr, &mq);
    const InputMap::Command *a = im.findCommandByName("CMD_a");
    const InputMap::Command *b = im.findCommandByName("CMD_b");
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_Key, 30)) == a);
    CHECK(im.getCommandByBinding(InputMap::BindInfo(1, InputMap::IT_Key, 30)) == b);
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_Key, 99)) == nullptr);
    // a shift state that has no sparse map falls back to the unshifted map
    CHECK(im.getCommandByBinding(InputMap::BindInfo(8, InputMap::IT_Key, 30)) == a);
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_MouseButton, 0)) == a);
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_JoyButton, 2)) == b);
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_JoyAxis, 1)) == im.findCommandByName("CMD_axis"));
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_JoySlider, 0)) == im.findCommandByName("CMD_slider"));
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_JoyPovHat, 0)) == im.findCommandByName("CMD_pov"));
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_None, 0)) == nullptr);

    // getCommandBindings(CMD_a): shifts first (none), then every sparse map in order: key 30, key 32, mouse 0
    InputMap::CommandBindInfoSet *sets = nullptr;
    CHECK_EQ(im.getCommandBindings(sets, a), 1u);
    CHECK(sets != nullptr && sets[0].cmd == a);
    CHECK_EQ(sets[0].numBinds, 3u);
    if (sets && sets[0].numBinds == 3)
    {
        CHECK(sets[0].binds[0].type == InputMap::IT_Key && sets[0].binds[0].value == 30 && sets[0].binds[0].shiftState == 0);
        CHECK(sets[0].binds[1].type == InputMap::IT_Key && sets[0].binds[1].value == 32);
        CHECK(sets[0].binds[2].type == InputMap::IT_MouseButton && sets[0].binds[2].value == 0);
    }
    delete[] sets;
    CHECK_EQ(im.getCommandBindings(sets, nullptr), 6u);   // all commands
    delete[] sets;

    // addBinding creates the sparse map for an unknown shift state and replaces an existing id
    CHECK(im.addBinding(InputMap::BindInfo(4, InputMap::IT_Key, 77), a));
    CHECK(im.getCommandByBinding(InputMap::BindInfo(4, InputMap::IT_Key, 77)) == a);
    CHECK(im.addBinding(InputMap::BindInfo(4, InputMap::IT_Key, 77), b));
    CHECK(im.getCommandByBinding(InputMap::BindInfo(4, InputMap::IT_Key, 77)) == b);
    CHECK(im.addBinding(InputMap::BindInfo(0, InputMap::IT_Key, 30), b));     // rebinding the active map is reflected at once
    CHECK(im.getCurrentMap().key[30].cmd == b);
    CHECK(!im.addBinding(InputMap::BindInfo(0, InputMap::IT_None, 1), a));
    im.removeBindings(b);
    CHECK(im.getCommandByBinding(InputMap::BindInfo(4, InputMap::IT_Key, 77)) == nullptr);
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_Key, 31)) == nullptr);
}

static void testBindInfo()
{
    install(standardCommands(), standardShifts(), standardMaps());
    MessageQueue mq;
    InputMap im("input/test_map.iff", nullptr, &mq);
    CHECK(im.getBindInfo().type == InputMap::IT_None);
    feed(im, IOET_KeyDown, 0, 42);                  // only a shift key down: reported with the shift removed
    InputMap::BindInfo bi = im.getBindInfo();
    CHECK(bi.type == InputMap::IT_Key && bi.value == 42 && bi.shiftState == 0);
    feed(im, IOET_KeyDown, 0, 30);                  // a non-shift key wins over the shift key and carries the shift state
    bi = im.getBindInfo();
    CHECK(bi.type == InputMap::IT_Key && bi.value == 30 && bi.shiftState == 1);
    feed(im, IOET_MouseButtonDown, 0, 0);           // most recently pressed non-shift wins
    bi = im.getBindInfo();
    CHECK(bi.type == InputMap::IT_MouseButton && bi.value == 0 && bi.shiftState == 1);
}

static void testCustomCommands()
{
    install(standardCommands(), standardShifts(), standardMaps());
    MessageQueue mq;
    InputMap im("input/test_map.iff", nullptr, &mq);
    CHECK(im.addCustomCommand("CMD_custom1", 777, "/macro", true));
    CHECK_EQ(im.getNumCommands(), 7u);
    const InputMap::Command *c = im.findCommandByName("CMD_custom1");
    CHECK(c != nullptr && c->userDefined && c->category == "custom" && c->types == InputMap::Command::T_ANY && c->pressEvent.message == 777);
    CHECK_STR(c->pressEvent.str, "/macro");
    // inserted in sorted position
    for (size_t i = 1; i < im.getCommands().size(); ++i) CHECK(im.getCommands()[i - 1]->name < im.getCommands()[i]->name);
    // modify an existing user command only when allowed
    CHECK(!im.addCustomCommand("cmd_custom1", 778, "/x", false));
    CHECK(c->pressEvent.message == 777);
    CHECK(im.addCustomCommand("cmd_custom1", 778, "/x", true));
    CHECK(c->pressEvent.message == 778);
    // a built-in command cannot be replaced
    CHECK(!im.addCustomCommand("CMD_a", 1, "", true));
    CHECK(!im.removeCustomCommand("CMD_a"));
    CHECK(im.findCommandByName("CMD_a") != nullptr);
    // bind it, then remove: bindings are cleared and the command disappears
    CHECK(im.addBinding(InputMap::BindInfo(0, InputMap::IT_Key, 88), c));
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_Key, 88)) == c);
    g_warnings.clear();
    CHECK(im.removeCustomCommand("CMD_custom1"));
    CHECK_EQ(im.getNumCommands(), 6u);
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_Key, 88)) == nullptr);
    CHECK(!im.removeCustomCommand("CMD_custom1"));    // unknown now: warns
    bool warned = false;
    for (size_t i = 0; i < g_warnings.size(); ++i) warned = warned || g_warnings[i].find("can't remove existing command [CMD_custom1]") != std::string::npos;
    CHECK(warned);

    // execute by name sends press, repeat and release in that order (events with message 0 are skipped)
    CHECK(im.executeCommandByName("cmd_a"));
    CHECK(is(drain(mq), {{100, 1.0f, ""}, {101, 2.0f, ""}, {102, 3.0f, ""}}));
    float press = 9.0f;
    CHECK(im.executeCommandByName("CMD_a", &press, nullptr, nullptr));
    CHECK(is(drain(mq), {{100, 9.0f, ""}, {101, 2.0f, ""}, {102, 3.0f, ""}}));
    CHECK(!im.executeCommandByName("nonexistent"));
    InputMap::CommandVector cv;
    im.getCommandsByCategory("camera", cv);
    CHECK_EQ(cv.size(), static_cast<size_t>(3));
}

static void testRebindingMap()
{
    install(standardCommands(), standardShifts(), standardMaps());
    MessageQueue mq;
    InputMap im("input/test_map.iff", nullptr, &mq);
    InputMap *rb = im.getRebindingMap();
    CHECK(&rb->getCommands() == &im.getCommands());                 // the command vector is shared
    CHECK(rb->getFirstSparseMap() != im.getFirstSparseMap());       // the sparse maps are copies
    const InputMap::Command *b = im.findCommandByName("CMD_b");
    CHECK(rb->addBinding(InputMap::BindInfo(0, InputMap::IT_Key, 90), b));
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_Key, 90)) == nullptr);    // not yet applied
    CHECK(rb->getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_Key, 90)) == b);
    im.applyRebindingMapChanges(*rb);
    CHECK(im.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_Key, 90)) == b);
    CHECK(im.getCurrentMap().key[90].cmd == b);
    CHECK_STR(rb->getCommandFilename(), "input/test_cmds.iff");
    CHECK_EQ(rb->getCommandCategories().size(), im.getCommandCategories().size());
    delete rb;                                                       // does not free the shared commands
    CHECK(im.findCommandByName("CMD_a") != nullptr);
    CHECK_STR(im.findCommandByName("CMD_a")->name, "CMD_a");
}

static void testVersions()
{
    install(standardCommands(), standardShifts(), standardMaps());
    g_files["input/old.iff"] = makeInputMap("0005", "input/test_cmds.iff", standardShifts(), standardMaps());
    g_files["input/new.iff"] = makeInputMap("0007", "input/test_cmds.iff", standardShifts(), standardMaps());
    {
        g_warnings.clear();
        MessageQueue mq;
        InputMap im("input/old.iff", nullptr, &mq);
        CHECK_EQ(im.getNumCommands(), 0u);
        CHECK(im.getFirstSparseMap() == nullptr);
        bool skipped = false;
        for (size_t i = 0; i < g_warnings.size(); ++i) skipped = skipped || g_warnings[i].find("InputMap skipping old version 0005 [input/old.iff]") != std::string::npos;
        CHECK(skipped);
    }
    {
        g_warnings.clear();
        MessageQueue mq;
        InputMap im("input/new.iff", nullptr, &mq);
        CHECK_EQ(im.getNumCommands(), 0u);
        bool unknown = false;
        for (size_t i = 0; i < g_warnings.size(); ++i) unknown = unknown || g_warnings[i].find("InputMap::load unknown version number 0007 in input/new.iff/IMAP, should be _0006") != std::string::npos;
        CHECK(unknown);
    }
    {
        // missing command file: the map still loads, with a warning and unresolved bindings
        g_files.erase("input/test_cmds.iff");
        g_warnings.clear();
        MessageQueue mq;
        InputMap im("input/test_map.iff", nullptr, &mq);
        CHECK_EQ(im.getNumCommands(), 0u);
        CHECK(im.getFirstSparseMap() != nullptr);
        bool w = false;
        for (size_t i = 0; i < g_warnings.size(); ++i) w = w || g_warnings[i].find("Unable to load commands from file [input/test_cmds.iff]") != std::string::npos;
        CHECK(w);
    }
    {
        // a truncated custom map fails Iff::isValid and is skipped silently: the base map is loaded instead
        install(standardCommands(), standardShifts(), standardMaps());
        std::vector<uint8_t> cut = g_files["input/test_map.iff"];
        cut.resize(cut.size() - 7);
        g_files["input/cut.inp"] = cut;
        g_warnings.clear();
        MessageQueue mq;
        InputMap im("input/test_map.iff", "input/cut.inp", &mq);
        CHECK_EQ(im.getNumCommands(), 6u);
        CHECK(im.getFirstSparseMap() != nullptr);
        for (size_t i = 0; i < g_warnings.size(); ++i) CHECK(g_warnings[i].find("cut.inp") == std::string::npos);
    }
    {
        // the constructor opens the base map with allowFail = false (through Iff::open(name, false) and TreeFile::open): missing is FATAL,
        // while reload opens it with allowFail = true and only warns
        install(standardCommands(), standardShifts(), standardMaps());
        g_fatals.clear();
        FoundationDebug::setFatalHook(&fatalHook);
        {
            MessageQueue mq;
            InputMap present("input/test_map.iff", "profile/none.inp", &mq);   // custom missing (allowFail): no fatal
            CHECK(g_fatals.empty());
            g_files.erase("input/test_map.iff");
            g_warnings.clear();
            CHECK(!present.reload(false));
            CHECK(g_fatals.empty());
            bool w = false;
            for (size_t i = 0; i < g_warnings.size(); ++i) w = w || g_warnings[i].find("Unable to open base inputmap from [input/test_map.iff]") != std::string::npos;
            CHECK(w);
        }
        {
            MessageQueue mq;
            InputMap missing("input/test_map.iff", nullptr, &mq);
            CHECK_EQ(g_fatals.size(), size_t(1));
            CHECK(!g_fatals.empty() && g_fatals[0].find("open 'input/test_map.iff' not found") != std::string::npos);
        }
        FoundationDebug::setFatalHook(nullptr);
    }
}

static void testCustomFileAndWriteRoundTrip()
{
    install(standardCommands(), standardShifts(), standardMaps());
    g_written.clear();
    MessageQueue mq;
    InputMap im("input/test_map.iff", "profile/custom.inp", &mq);       // no custom file yet: the base is used
    CHECK_EQ(im.getNumCommands(), 6u);
    CHECK(im.addCustomCommand("CMD_mine", 555, "/mine", true));
    CHECK(im.addBinding(InputMap::BindInfo(0, InputMap::IT_Key, 100), im.findCommandByName("CMD_mine")));
    CHECK(im.addBinding(InputMap::BindInfo(2, InputMap::IT_JoyPovHat, 1), im.findCommandByName("CMD_pov")));
    CHECK(im.write(nullptr, false));      // filename null + !forceBase -> the custom file name
    CHECK(g_written.count("profile/custom.inp") == 1);
    CHECK(im.write(nullptr, true));       // forceBase -> the base name
    CHECK(g_written.count("input/test_map.iff") == 1);

    // load the written custom file: the custom command (userDefined) travels inside the map's own CMDS form, everything else comes from the base
    g_files["profile/custom.inp"] = g_written["profile/custom.inp"];
    MessageQueue mq2;
    InputMap again("input/test_map.iff", "profile/custom.inp", &mq2);
    CHECK_EQ(again.getNumCommands(), 7u);
    const InputMap::Command *mine = again.findCommandByName("CMD_mine");
    CHECK(mine && mine->userDefined && mine->pressEvent.message == 555 && mine->pressEvent.str == "/mine" && mine->category == "custom");
    CHECK(again.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_Key, 100)) == mine);
    CHECK(again.getCommandByBinding(InputMap::BindInfo(2, InputMap::IT_JoyPovHat, 1)) == again.findCommandByName("CMD_pov"));
    CHECK(again.getCommandByBinding(InputMap::BindInfo(0, InputMap::IT_Key, 30)) == again.findCommandByName("CMD_a"));
    // writing it again is stable
    std::vector<uint8_t> second;
    again.write(second);
    CHECK(second == g_written["profile/custom.inp"]);

    // reload(forceBase=false) prefers the custom file, reload(true) the base; both send resets for held keys
    CHECK(again.reload(false));
    CHECK(again.findCommandByName("CMD_mine") != nullptr);
    CHECK(again.reload(true));
    CHECK(again.findCommandByName("CMD_mine") == nullptr);
    g_files.erase("input/test_map.iff");
    g_warnings.clear();
    CHECK(!again.reload(true));
    CHECK_EQ(again.getNumCommands(), 0u);
}

static void testDuplicateCommands()
{
    // two commands with the same name: after the STLport sort the first of the equal run survives, the other is deleted with a warning
    std::vector<CmdSpec> c = standardCommands();
    CmdSpec d1 = {"CMD_dup", "character", BUTTON, false, false, {1, 1.0f, ""}, {0, 0, ""}, {0, 0, ""}, {0, 0, ""}};
    CmdSpec d2 = {"CMD_dup", "character", BUTTON, false, false, {2, 1.0f, ""}, {0, 0, ""}, {0, 0, ""}, {0, 0, ""}};
    c.push_back(d1);
    c.push_back(d2);
    install(c, standardShifts(), standardMaps());
    g_warnings.clear();
    MessageQueue mq;
    InputMap im("input/test_map.iff", nullptr, &mq);
    CHECK_EQ(im.getNumCommands(), 7u);
    int dupWarnings = 0;
    for (size_t i = 0; i < g_warnings.size(); ++i) dupWarnings += g_warnings[i].find("duplicate command [CMD_dup] found in inputmap.") != std::string::npos ? 1 : 0;
    CHECK_EQ(dupWarnings, 1);
    CHECK(im.findCommandByName("CMD_dup") != nullptr);
}

static void testStlportSort()
{
    // the introsort must sort correctly for sizes around the insertion-sort threshold (16) and with many equal keys
    uint32_t seed = 12345;
    for (int n = 0; n < 200; ++n)
    {
        std::vector<int> v;
        for (int i = 0; i < n; ++i) { seed = seed * 1664525u + 1013904223u; v.push_back(static_cast<int>(seed >> 24) % 10); }
        std::vector<int> expect = v;
        std::sort(expect.begin(), expect.end());
        if (!v.empty()) StlportSort::sort(&v[0], &v[0] + v.size(), std::less<int>());
        CHECK(v == expect);
    }
    // heap fallback (depth limit exhausted): force it with a tiny depth through the lower-level routine
    std::vector<int> v;
    for (int i = 0; i < 100; ++i) v.push_back((i * 37) % 101);
    StlportSort::introsortLoop(&v[0], &v[0] + v.size(), 0, std::less<int>());
    StlportSort::finalInsertionSort(&v[0], &v[0] + v.size(), std::less<int>());
    CHECK(std::is_sorted(v.begin(), v.end()));
}

#define RUN(f) do { std::puts("-- " #f); f(); } while (0)

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    PerThreadData::threadInstall();
    MemoryBlockManager::install(false);
    FoundationDebug::setReportSink(&sink);
    RUN(testLoadStructure);
    RUN(testPressReleaseAndShifts);
    RUN(testAxisSliderPov);
    RUN(testRepeatTiming);
    RUN(testInputReset);
    RUN(testBindingApi);
    RUN(testBindInfo);
    RUN(testCustomCommands);
    RUN(testRebindingMap);
    RUN(testVersions);
    RUN(testCustomFileAndWriteRoundTrip);
    RUN(testDuplicateCommands);
    RUN(testStlportSort);
    return TestSupport::finish("inputmap_unit_test");
}
