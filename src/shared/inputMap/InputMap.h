// InputMap.h -- maps input events (keys, mouse buttons, joystick buttons/axes/sliders/POV hats, with shift states) to named commands and
// turns them into MessageQueue messages.
#ifndef SWG_SHARED_INPUTMAP_INPUTMAP_H
#define SWG_SHARED_INPUTMAP_INPUTMAP_H

#include "IoEvent.h"

#include <cstdint>
#include <functional>
#include <list>
#include <string>
#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ConfigFile;
class Iff;
class MessageQueue;

class InputMap
{
public:
    typedef uint32_t uint32;
    typedef int32_t  int32;

    enum
    {
        MAX_JOYSTICKS         = 1,
        MAX_KEYS              = 255,
        MAX_MOUSE_BUTTONS     = 8,
        MAX_JOYSTICK_BUTTONS  = 32,
        MAX_JOYSTICK_AXIS     = 6,
        MAX_JOYSTICK_SLIDERS  = 2,
        MAX_JOYSTICK_POV_HATS = 4,
        MAX_SHIFT_BITS        = 32
    };

    class Command;

    enum InputType
    {
        IT_None,
        IT_Key,
        IT_MouseButton,
        IT_JoyButton,
        IT_JoyAxis,
        IT_JoySlider,
        IT_JoyPovHat
    };

    // Which control is bound to a command, and under which shift state.
    struct BindInfo
    {
        uint32    shiftState;
        InputType type;
        int32     value;
        BindInfo() : shiftState(0), type(IT_None), value(0) {}
        BindInfo(uint32 theShiftState, InputType theType, int32 theValue) : shiftState(theShiftState), type(theType), value(theValue) {}
    };

    struct CommandBindInfoSet
    {
        const Command *cmd;
        BindInfo      *binds;
        uint32         numBinds;

        ~CommandBindInfoSet();   // deleting: delete binds
        CommandBindInfoSet() : cmd(nullptr), binds(nullptr), numBinds(0) {}
    private:
        CommandBindInfoSet &operator=(const CommandBindInfoSet &);
        CommandBindInfoSet(const CommandBindInfoSet &);
    };

    typedef std::vector<const Command *> CommandVector;
    typedef std::vector<std::string>      StringVector;

    struct Shifts;
    struct SparseMap;

    // The map the current shift state expands to (0x20..0x988 in the object).
    struct Map
    {
        struct Button   { const Command *cmd; uint32 shiftBits; };
        struct Axis     { const Command *cmd; };
        struct Slider   { const Command *cmd; };
        struct PovHat   { const Command *cmd; };
        struct Joystick
        {
            Button joystickButton[MAX_JOYSTICK_BUTTONS];
            Axis   joystickAxis[MAX_JOYSTICK_AXIS];
            Slider joystickSlider[MAX_JOYSTICK_SLIDERS];
            PovHat joystickPovHat[MAX_JOYSTICK_POV_HATS];
        };
        Button   key[MAX_KEYS];
        Button   mouseButton[MAX_MOUSE_BUTTONS];
        Joystick joystick[MAX_JOYSTICKS];
    };

    // ---- file access (the original goes through the global TreeFile/Iff::open) ----
    typedef std::function<bool(const char *path, std::vector<uint8_t> &out)> FileReader;
    typedef std::function<bool(const char *path, const std::vector<uint8_t> &data)> FileWriter;
    static bool hasFileReader();                            // a reader is installed (the CuiIoWin loads input/ui_inputmap.iff only then)
    static void setFileReader(const FileReader &reader);    // path (logical, '/' separated) -> bytes; false when missing
    static void setFileWriter(const FileWriter &writer);    // default: create directories + write the file on disk
    static void setConfig(const ConfigFile *config);        // source of ClientDirectInput.useJoystick (default 0)

    InputMap(const char *fileName, const char *customFileName, MessageQueue *messageQueue);
    ~InputMap();
    void destruct();

    bool write(const char *filename, bool forceBase) const;
    void write(std::vector<uint8_t> &out) const;                 // Iff variant: returns the IFF bytes
    void setBaseFileName(const char *filename);
    bool reload(bool forceBase = true);

    void setKeyboard(int newKeyboardNumber) { m_keyboardNumber = newKeyboardNumber; }
    void setMouse(int newMouseNumber) { m_mouseNumber = newMouseNumber; }
    void setJoystick(int joystickIndex, int newJoystickNumber) { m_joystickNumber[joystickIndex] = newJoystickNumber; }

    void handleInputReset();
    const MessageQueue *getMessageQueue() const { return m_messageQueue; }
    MessageQueue *getMessageQueue() { return m_messageQueue; }
    void setMessageQueue(MessageQueue *q) { m_messageQueue = q; }

    void beginFrame();                                           // MessageQueue::beginFrame
    void processEvent(const IoEvent *event);
    void handleRepeats(float elapsedTime);

    uint32 getNumCommands() const;
    const CommandVector &getCommands() const { return *m_cmds; }
    uint32 getCommandBindings(CommandBindInfoSet *&cmdBindInfoSets, const Command *cmd = nullptr) const;
    void removeBindings(const Command *cmd);
    const Shifts &getShifts() const { return *m_shifts; }
    bool addBinding(const BindInfo &binfo, const Command *cmd);
    const Command *getCommandByBinding(const BindInfo &binfo) const;
    BindInfo getBindInfo() const;
    InputMap *getRebindingMap() const;
    void applyRebindingMapChanges(const InputMap &rhs);
    uint32 getShiftState() const { return m_shiftState; }

    const Command *findCommandByName(const char *name, bool optional = false) const;
    const Command *findCommandByString(const char *name, bool optional = false) const;
    bool executeCommandByName(const char *name, const float *overrideValuePress = nullptr,
                              const float *overrideValueRepeat = nullptr, const float *overrideValueRelease = nullptr);

    const StringVector &getCommandCategories() const { return *m_commandCategories; }
    void getCommandsByCategory(const std::string &category, CommandVector &cv);

    bool addCustomCommand(const std::string &name, int message, const std::string &str, bool canModify);
    bool addCustomCommand(const Command &cmd, bool canModify);
    bool removeCustomCommand(const std::string &name);

    // ---- inspection helpers for tests (no counterpart in the original) ----
    const Map &getCurrentMap() const { return m_currentMap; }
    const std::string &getBaseFilename() const { return m_baseFilename; }
    const std::string &getCustomFilename() const { return m_customFilename; }
    const std::string &getCommandFilename() const { return m_commandFilename; }
    const SparseMap *getFirstSparseMap() const { return m_firstSparseMap; }
    int getRepeatButtonCount() const;
    int getShiftStateBitCount(int bit) const { return m_shiftStateBitCount[bit]; }
    int getKeyboardNumber() const { return m_keyboardNumber; }
    int getMouseNumber() const { return m_mouseNumber; }
    int getJoystickNumber(int index) const { return m_joystickNumber[index]; }
    // held buttons in press order ("B state value type shiftBits command countdownBits") then the POV hats ("P hat state command directionBits countdownBits")
    void getRepeatDebug(std::vector<std::string> &lines) const;

private:
    struct Repeat;

    static bool readFile(const char *path, std::vector<uint8_t> &out, bool validate = false);   // logical path -> bytes through the installed FileReader

    InputMap();
    InputMap &operator=(const InputMap &);
    InputMap(const InputMap &);

    bool load(Iff &iff, bool allowFail, const char *fileName);
    void load_0006(Iff &iff);
    void processButtonPress(const Map::Button &mapButton, InputType type, int value);
    void processButtonRelease(InputType type, int value);
    void processJoystickPovHat(int joystickIndex, int hatNumber, float direction);
    void addShiftBits(uint32 bits);
    void removeShiftBits(uint32 bits);
    void activateNewShiftState();
    void expandSparseMap(const SparseMap &sparseMap);
    void writeIff(std::vector<uint8_t> &out) const;

    SparseMap     *m_firstSparseMap;       // +0x000
    SparseMap     *m_lastSparseMap;        // +0x004
    SparseMap     *m_defaultSparseMap;     // +0x008
    MessageQueue  *m_messageQueue;         // +0x00c
    int            m_keyboardNumber;       // +0x010
    int            m_mouseNumber;          // +0x014
    int            m_joystickNumber[MAX_JOYSTICKS];   // +0x018
    Shifts        *m_shifts;               // +0x01c
    Map            m_currentMap;           // +0x020
    Repeat        *m_repeat;               // +0x988
    uint32         m_shiftState;           // +0x98c
    int            m_shiftStateBitCount[MAX_SHIFT_BITS];   // +0x990
    CommandVector *m_cmds;                 // +0xa10
    bool           m_ownsCmds;             // +0xa14
    std::string    m_baseFilename;         // +0xa18
    std::string    m_customFilename;       // +0xa24
    std::string    m_commandFilename;      // +0xa30
    StringVector  *m_commandCategories;    // +0xa3c
};

SWG_ORIGINAL_LAYOUT(sizeof(InputMap::Map) == 0x968, "InputMap::Map is 0x968 bytes (zeroes 0x1fe+0x10+0x4c dwords)");
SWG_ORIGINAL_LAYOUT(sizeof(InputMap::Map::Joystick) == 0x130, "joystick part of the map");

#endif
