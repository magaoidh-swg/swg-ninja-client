// InputMap.cpp -- see InputMap.h for the layout.
#include "InputMap.h"

#include "ConfigFile.h"
#include "Fatal.h"
#include "HighFrameRate.h"
#include "IffWriter.h"
#include "InputMap_Command.h"
#include "InputMap_Shifts.h"
#include "InputMap_SparseMap.h"
#include "Iff.h"
#include "MessageQueue.h"
#include "Os.h"
#include "StlportSort.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>

#ifdef _MSC_VER
#define SWG_STRICMP _stricmp
#else
#include <strings.h>
#define SWG_STRICMP strcasecmp
#endif

namespace
{
    const Tag TAG_IMAP = TAG_STR("IMAP");
    const Tag TAG_0005 = TAG_STR("0005");
    const Tag TAG_0006 = TAG_STR("0006");
    const Tag TAG_MAP  = TAG_STR("MAP ");
    const Tag TAG_SHFT = TAG_STR("SHFT");
    const Tag TAG_CMDS = TAG_STR("CMDS");
    const Tag TAG_NAME = TAG_STR("NAME");

    const float s_repeatDelayTime = 0.5f;   // constant 0x3f000000

    struct CommandComparator
    {
        bool operator()(const InputMap::Command *a, const InputMap::Command *b) const;
    };

    InputMap::FileReader s_fileReader;
    InputMap::FileWriter s_fileWriter;
    const ConfigFile *s_config = nullptr;

    int readUseJoystick()
    {
        return s_config ? s_config->getKeyInt("ClientDirectInput", "useJoystick", 0, 0) : 0;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Repeat state: the buttons currently held (in press order) and the POV hats (0x44 bytes in the original: 4 hats * 0x10 + list head).
struct InputMap::Repeat
{
    enum State { Up = 0, JustPressed = 1, Repeating = 2 };

    struct Button
    {
        State           state;                  // +0x08 in the list node
        const Command  *cmd;                    // +0x0c
        uint32          shiftBits;              // +0x10
        int             value;                  // +0x14
        InputType       type;                   // +0x18
        float           repeatStartCountdown;   // +0x1c
        bool operator==(const Button &rhs) const { return rhs.type == type && rhs.value == value; }
    };

    struct PovHat
    {
        State           state;
        const Command  *cmd;
        float           direction;
        float           repeatStartCountdown;
    };

    PovHat joystickPovHat[MAX_JOYSTICKS][MAX_JOYSTICK_POV_HATS];
    std::list<Button> buttons;
    // New code, no counterpart in the original: the frames of the original's 30 frames a second pacing as this map's handleRepeats sees them
    OriginalPacing repeatPacing;

    Repeat() : buttons(), repeatPacing() { std::memset(joystickPovHat, 0, sizeof(joystickPovHat)); }
};

bool CommandComparator::operator()(const InputMap::Command *a, const InputMap::Command *b) const
{
    return a->name < b->name;
}

// ---------------------------------------------------------------------------------------------------------------------
void InputMap::setFileReader(const FileReader &reader) { s_fileReader = reader; }
void InputMap::setFileWriter(const FileWriter &writer) { s_fileWriter = writer; }
void InputMap::setConfig(const ConfigFile *config) { s_config = config; }

namespace
{
    uint32_t be32(const uint8_t *p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]); }

    // Iff::isValid structure walk: every chunk header must fit and every FORM payload must itself walk cleanly.
    bool iffStructureValid(const uint8_t *p, int remaining)
    {
        for (;;)
        {
            if (remaining < 1)
                return true;
            if (remaining < 4)
                return false;
            const uint32_t tag = be32(p);
            p += 4;
            remaining -= 4;
            if (remaining < 4)
                return false;
            const int size = static_cast<int>(be32(p));
            p += 4;
            remaining -= 4;
            if (size < 0 || remaining < size)
                return false;
            if (tag == TAG_FORM && !iffStructureValid(p + 4, size - 4))
                return false;
            remaining -= size;
            p += size;
        }
    }
}

bool InputMap::hasFileReader()
{
    return static_cast<bool>(s_fileReader);
}

// Iff::open(name): the file must exist. With `validate` it must also walk as a well-formed IFF -- the original only does that for the custom
// map (Iff::isValid(name) before the open); the base map and the command file are opened without any structure check.
bool InputMap::readFile(const char *path, std::vector<uint8_t> &out, bool validate)
{
    out.clear();
    if (!path || !*path || !s_fileReader)
        return false;
    if (!s_fileReader(path, out))
        return false;
    if (!validate)
        return true;
    return !out.empty() && iffStructureValid(out.data(), static_cast<int>(out.size()));
}

// private default constructor (used by getRebindingMap)
InputMap::InputMap()
: m_firstSparseMap(nullptr), m_lastSparseMap(nullptr), m_defaultSparseMap(nullptr), m_messageQueue(nullptr),
  m_keyboardNumber(0), m_mouseNumber(0), m_shifts(new Shifts), m_currentMap(), m_repeat(new Repeat), m_shiftState(0),
  m_cmds(new CommandVector), m_ownsCmds(true), m_baseFilename(), m_customFilename(), m_commandFilename(),
  m_commandCategories(new StringVector)
{
    std::memset(&m_currentMap, 0, sizeof(m_currentMap));
    std::memset(m_shiftStateBitCount, 0, sizeof(m_shiftStateBitCount));
    m_joystickNumber[0] = readUseJoystick();
}

InputMap::InputMap(const char *fileName, const char *customFileName, MessageQueue *messageQueue)
: m_firstSparseMap(nullptr), m_lastSparseMap(nullptr), m_defaultSparseMap(nullptr), m_messageQueue(messageQueue),
  m_keyboardNumber(0), m_mouseNumber(0), m_shifts(new Shifts), m_currentMap(), m_repeat(new Repeat), m_shiftState(0),
  m_cmds(new CommandVector), m_ownsCmds(true), m_baseFilename(fileName ? fileName : ""), m_customFilename(customFileName ? customFileName : ""),
  m_commandFilename(), m_commandCategories(new StringVector)
{
    std::memset(&m_currentMap, 0, sizeof(m_currentMap));
    std::memset(m_shiftStateBitCount, 0, sizeof(m_shiftStateBitCount));
    for (int j = 0; j < MAX_JOYSTICKS; ++j)
        m_joystickNumber[j] = (j == 0) ? 0 : -1;

    bool loaded = false;
    std::vector<uint8_t> bytes;
    if (readFile(m_customFilename.c_str(), bytes, true))
    {
        try
        {
            Iff iff(bytes);
            if (load(iff, true, m_customFilename.c_str()))
                loaded = true;
            else
                Warning("Failed to load from [%s], trying base.", m_customFilename.c_str());
        }
        catch (const std::exception &e)
        {
            Warning("InputMap: [%s] is malformed (%s); trying base.", m_customFilename.c_str(), e.what());
        }
    }
    if (!loaded)
    {
        // Iff::open(base, false) -> TreeFile::open(name, 1, allowFail=false): a missing base map is fatal
        // (only reload() opens the base with allowFail=true and warns instead)
        if (readFile(m_baseFilename.c_str(), bytes))
        {
            try
            {
                Iff iff(bytes);
                load(iff, false, m_baseFilename.c_str());
            }
            catch (const std::exception &e)
            {
                Warning("InputMap: [%s] is malformed (%s).", m_baseFilename.c_str(), e.what());
            }
        }
        else
            Fatal("open '%s' not found", m_baseFilename.c_str());   // string (TreeFile::open)
    }
    activateNewShiftState();
    m_joystickNumber[0] = readUseJoystick();
}

// deleting destructor: destruct, then the pointer members are dropped
InputMap::~InputMap()
{
    destruct();
}

void InputMap::destruct()
{
    for (SparseMap *sparseMap = m_firstSparseMap, *nextMap = nullptr; sparseMap; sparseMap = nextMap)
    {
        nextMap = sparseMap->next;
        delete sparseMap;
    }
    m_firstSparseMap = nullptr;
    m_lastSparseMap = nullptr;
    m_defaultSparseMap = nullptr;

    if (m_ownsCmds && m_cmds)
    {
        for (CommandVector::iterator it = m_cmds->begin(); it != m_cmds->end(); ++it)
            delete const_cast<Command *>(*it);
        delete m_cmds;
        m_cmds = nullptr;
    }
    m_messageQueue = nullptr;
    delete m_repeat;
    m_repeat = nullptr;
    delete m_shifts;
    m_shifts = nullptr;
    delete m_commandCategories;
    m_commandCategories = nullptr;
}

void InputMap::setBaseFileName(const char *filename)
{
    m_baseFilename = filename;
}

bool InputMap::reload(bool forceBase)
{
    const std::string copyFilename = m_customFilename;
    const std::string copyBaseFilename = m_baseFilename;
    const std::string copyCommandFilename = m_commandFilename;
    MessageQueue *const messageQueue = m_messageQueue;

    destruct();

    m_cmds = new CommandVector;
    m_commandFilename = copyCommandFilename;
    m_customFilename = copyFilename;
    m_baseFilename = copyBaseFilename;
    m_messageQueue = messageQueue;
    m_repeat = new Repeat;
    m_shifts = new Shifts;
    m_commandCategories = new StringVector;
    std::memset(m_shiftStateBitCount, 0, sizeof(m_shiftStateBitCount));

    bool loaded = false;
    std::vector<uint8_t> bytes;
    if (!forceBase && readFile(m_customFilename.c_str(), bytes, true))
    {
        try
        {
            Iff iff(bytes);
            if (load(iff, true, m_customFilename.c_str()))
                loaded = true;
            else
                Warning("Failed to reload from [%s], trying base.", m_customFilename.c_str());
        }
        catch (const std::exception &e)
        {
            Warning("InputMap: reload of [%s] is malformed (%s); trying base.", m_customFilename.c_str(), e.what());
        }
    }
    if (!loaded)
    {
        if (!readFile(m_baseFilename.c_str(), bytes))
        {
            Warning("Unable to open base inputmap from [%s]", m_baseFilename.c_str());
            return false;
        }
        try
        {
            Iff iff(bytes);
            loaded = load(iff, false, m_baseFilename.c_str());
        }
        catch (const std::exception &e)
        {
            Warning("InputMap: reload of [%s] is malformed (%s).", m_baseFilename.c_str(), e.what());
            loaded = false;
        }
    }
    if (loaded)
        handleInputReset();
    return loaded;
}

// serialises into a byte vector instead of an Iff object
void InputMap::writeIff(std::vector<uint8_t> &out) const
{
    IffWriter iff;
    iff.insertForm(TAG_IMAP);
    iff.insertForm(TAG_0006);
    iff.insertForm(TAG_CMDS);
    iff.insertChunk(TAG_NAME);
    iff.insertChunkString(m_commandFilename.c_str());
    iff.exitChunk();
    Command::write_0006_all(iff, *m_cmds, true);
    iff.exitForm();
    iff.insertForm(TAG_SHFT);
    m_shifts->write_0006(iff);
    iff.exitForm();
    for (const SparseMap *sm = m_firstSparseMap; sm; sm = sm->next)
    {
        iff.insertForm(TAG_MAP);
        sm->write_0006(iff);
        iff.exitForm();
    }
    iff.exitForm();
    iff.exitForm();
    out = iff.data();
}

void InputMap::write(std::vector<uint8_t> &out) const
{
    writeIff(out);
}

// filename == null picks the base (forceBase) or the custom file name; the directory part is created first
bool InputMap::write(const char *filename, bool forceBase) const
{
    std::vector<uint8_t> bytes;
    writeIff(bytes);

    std::string path;
    if (filename)
        path = filename;
    else if (forceBase)
        path = m_baseFilename;
    else
        path = m_customFilename;

    const size_t slashpos = path.find_last_of("\\/");
    if (slashpos != std::string::npos)
        Os::createDirectories(path.substr(0, slashpos).c_str());

    if (s_fileWriter)
        return s_fileWriter(path.c_str(), bytes);
    std::ofstream f(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!f)
        return false;
    f.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(f);
}

// The retail code enters the IMAP form optionally; a file without it falls through the version switch.
bool InputMap::load(Iff &iff, bool allowFail, const char *fileName)
{
    (void)allowFail;
    std::memset(&m_currentMap, 0, sizeof(m_currentMap));
    bool ok = false;
    if (!iff.enterForm(TAG_IMAP))
    {
        Warning("InputMap::load unknown version number %s in %s, should be _0006", "????", fileName);
        return false;
    }
    const Tag version = iff.getCurrentName();
    if (version == TAG_0005)
    {
        Warning("InputMap skipping old version 0005 [%s]", fileName);
    }
    else if (version == TAG_0006)
    {
        iff.enterForm(TAG_0006);
        load_0006(iff);
        ok = true;
        iff.exitForm();
    }
    else
    {
        // Iff::formatLocation: the file name followed by the forms entered so far (only IMAP here)
        Warning("InputMap::load unknown version number %s in %s/IMAP, should be _0006", tagToString(version).c_str(), fileName);
    }
    iff.exitForm();
    return ok;
}

void InputMap::load_0006(Iff &iff)
{
    iff.enterForm(TAG_CMDS);
    iff.enterChunk(TAG_NAME);
    m_commandFilename = iff.read_string();
    iff.exitChunk();
    if (!Command::load_0006_from_file(m_commandFilename, *m_cmds, *m_commandCategories))
        Warning("Unable to load commands from file [%s]", m_commandFilename.c_str());
    Command::load_0006_all(iff, *m_cmds, *m_commandCategories);
    iff.exitForm();

    if (iff.enterForm(TAG_SHFT))
    {
        m_shifts->load_0006(*this, iff);
        iff.exitForm();
    }

    while (!iff.atEndOfForm())
    {
        iff.enterForm(TAG_MAP);
        SparseMap *const newMap = new SparseMap;
        newMap->load_0006(*this, iff);
        if (newMap->shiftState == 0)
            m_defaultSparseMap = newMap;
        newMap->next = nullptr;
        if (m_lastSparseMap)
            m_lastSparseMap->next = newMap;
        else
            m_firstSparseMap = newMap;
        m_lastSparseMap = newMap;
        iff.exitForm();
    }
}

void InputMap::addShiftBits(uint32 bits)
{
    for (int i = 0; i < MAX_SHIFT_BITS; ++i, bits >>= 1)
        if (bits & 1)
            ++m_shiftStateBitCount[i];
    activateNewShiftState();
}

void InputMap::removeShiftBits(uint32 bits)
{
    for (int i = 0; i < MAX_SHIFT_BITS; ++i, bits >>= 1)
        if (bits & 1)
            --m_shiftStateBitCount[i];
    activateNewShiftState();
}

// overwrite the current map with the sparse map's entries (only the command pointers, not the shift bits)
void InputMap::expandSparseMap(const SparseMap &sparseMap)
{
    for (uint32 i = 0; i < sparseMap.numberOfKeys; ++i)
        m_currentMap.key[sparseMap.key[i].id].cmd = sparseMap.key[i].cmd;
    for (uint32 i = 0; i < sparseMap.numberOfMouseButtons; ++i)
        m_currentMap.mouseButton[sparseMap.mouseButton[i].id].cmd = sparseMap.mouseButton[i].cmd;
    for (uint32 j = 0; j < MAX_JOYSTICKS; ++j)
    {
        const SparseMap::Joystick &sj = sparseMap.joystick[j];
        Map::Joystick &mj = m_currentMap.joystick[j];
        for (uint32 i = 0; i < sj.numberOfJoystickButtons; ++i)
            mj.joystickButton[sj.joystickButton[i].id].cmd = sj.joystickButton[i].cmd;
        for (uint32 i = 0; i < sj.numberOfJoystickAxis; ++i)
            mj.joystickAxis[sj.joystickAxis[i].id].cmd = sj.joystickAxis[i].cmd;
        for (uint32 i = 0; i < sj.numberOfJoystickSliders; ++i)
            mj.joystickSlider[sj.joystickSlider[i].id].cmd = sj.joystickSlider[i].cmd;
        for (uint32 i = 0; i < sj.numberOfJoystickPovHats; ++i)
            mj.joystickPovHat[sj.joystickPovHat[i].id].cmd = sj.joystickPovHat[i].cmd;
    }
}

void InputMap::activateNewShiftState()
{
    m_shiftState = 0;
    for (uint32 i = 0; i < MAX_SHIFT_BITS; ++i)
        if (m_shiftStateBitCount[i])
            m_shiftState |= 1u << i;

    std::memset(&m_currentMap, 0, sizeof(m_currentMap));

    SparseMap *sparseMap = m_firstSparseMap;
    for (; sparseMap && sparseMap->shiftState != m_shiftState; sparseMap = sparseMap->next)
        ;
    if (sparseMap)
    {
        if (m_defaultSparseMap && sparseMap->absorbDefaultShiftMaps)
            expandSparseMap(*m_defaultSparseMap);
        expandSparseMap(*sparseMap);
    }

    for (uint32 i = 0; i < m_shifts->numberOfKeys; ++i)
        m_currentMap.key[m_shifts->key[i].button].shiftBits = m_shifts->key[i].bits;
    for (uint32 i = 0; i < m_shifts->numberOfMouseButtons; ++i)
        m_currentMap.mouseButton[m_shifts->mouseButton[i].button].shiftBits = m_shifts->mouseButton[i].bits;
    for (uint32 j = 0; j < MAX_JOYSTICKS; ++j)
        for (uint32 i = 0; i < m_shifts->joystick[j].numberOfJoystickButtons; ++i)
            m_currentMap.joystick[j].joystickButton[m_shifts->joystick[j].joystickButton[i].button].shiftBits = m_shifts->joystick[j].joystickButton[i].bits;
}

void InputMap::processButtonPress(const Map::Button &mapButton, InputType type, int value)
{
    Repeat::Button repeatButton = { Repeat::JustPressed, nullptr, 0, value, type, 0.0f };

    if (m_messageQueue && mapButton.cmd)
        mapButton.cmd->pressEvent.execute(*m_messageQueue, nullptr);

    // already down: no second repeat entry
    if (std::find(m_repeat->buttons.begin(), m_repeat->buttons.end(), repeatButton) != m_repeat->buttons.end())
        return;

    repeatButton.cmd = mapButton.cmd;
    repeatButton.repeatStartCountdown = (mapButton.cmd && mapButton.cmd->repeatStartDelay) ? s_repeatDelayTime : 0.0f;
    if (mapButton.shiftBits)
    {
        repeatButton.shiftBits = mapButton.shiftBits;
        addShiftBits(mapButton.shiftBits);
    }
    else
        repeatButton.shiftBits = 0;
    m_repeat->buttons.remove(repeatButton);
    m_repeat->buttons.push_back(repeatButton);
}

void InputMap::processButtonRelease(InputType type, int value)
{
    const Repeat::Button finder = { Repeat::JustPressed, nullptr, 0, value, type, 0.0f };
    std::list<Repeat::Button>::iterator found = std::find(m_repeat->buttons.begin(), m_repeat->buttons.end(), finder);
    if (found == m_repeat->buttons.end())
        return;
    const Repeat::Button &repeatButton = *found;
    if (repeatButton.shiftBits)
        removeShiftBits(repeatButton.shiftBits);
    if (m_messageQueue && repeatButton.cmd)
        repeatButton.cmd->releaseEvent.execute(*m_messageQueue, nullptr);
    m_repeat->buttons.erase(found);
}

void InputMap::processJoystickPovHat(int joystickIndex, int hatNumber, float direction)
{
    Repeat::PovHat &repeatPovHat = m_repeat->joystickPovHat[joystickIndex][hatNumber];
    if (direction >= 0)
    {
        if (repeatPovHat.state == Repeat::Up || direction != repeatPovHat.direction)
        {
            const Map::PovHat &mapPovHat = m_currentMap.joystick[joystickIndex].joystickPovHat[hatNumber];
            repeatPovHat.cmd = mapPovHat.cmd;
            repeatPovHat.state = Repeat::JustPressed;
            repeatPovHat.direction = direction;
            repeatPovHat.repeatStartCountdown = (mapPovHat.cmd && mapPovHat.cmd->repeatStartDelay) ? s_repeatDelayTime : 0.0f;
            if (m_messageQueue && repeatPovHat.cmd)
                repeatPovHat.cmd->pressEvent.execute(*m_messageQueue, nullptr);
        }
    }
    else if (repeatPovHat.state != Repeat::Up)
    {
        if (m_messageQueue && repeatPovHat.cmd)
            repeatPovHat.cmd->releaseEvent.execute(*m_messageQueue, nullptr);
        repeatPovHat.state = Repeat::Up;
    }
}

void InputMap::beginFrame()
{
    m_messageQueue->beginFrame();
}

// no range checks in the retail build: the event arguments index the map directly
void InputMap::processEvent(const IoEvent *event)
{
    switch (event->type)
    {
    case IOET_InputReset:
        handleInputReset();
        break;
    case IOET_KeyDown:
        if (event->arg1 == m_keyboardNumber)
            processButtonPress(m_currentMap.key[event->arg2], IT_Key, event->arg2);
        break;
    case IOET_KeyUp:
        if (event->arg1 == m_keyboardNumber)
            processButtonRelease(IT_Key, event->arg2);
        break;
    case IOET_JoystickMove:
        if (m_messageQueue)
        {
            const Command *const cmd = m_currentMap.joystick[0].joystickAxis[event->arg2].cmd;
            if (event->arg1 == m_joystickNumber[0] && cmd && cmd->pressEvent.message)
                m_messageQueue->appendMessage(cmd->pressEvent.message, event->arg3 * cmd->pressEvent.value);
        }
        break;
    case IOET_JoystickButtonDown:
        if (event->arg1 == m_joystickNumber[0])
            processButtonPress(m_currentMap.joystick[0].joystickButton[event->arg2], IT_JoyButton, event->arg2);
        break;
    case IOET_JoystickButtonUp:
        if (event->arg1 == m_joystickNumber[0])
            processButtonRelease(IT_JoyButton, event->arg2);
        break;
    case IOET_JoystickPovHat:
        if (event->arg1 == m_joystickNumber[0])
            processJoystickPovHat(0, event->arg2, event->arg3);
        break;
    case IOET_JoystickSlider:
        if (m_messageQueue)
        {
            const Command *const cmd = m_currentMap.joystick[0].joystickSlider[event->arg2].cmd;
            if (event->arg1 == m_joystickNumber[0] && cmd && cmd->pressEvent.message)
                m_messageQueue->appendMessage(cmd->pressEvent.message, event->arg3 * cmd->pressEvent.value);
        }
        break;
    case IOET_MouseButtonDown:
        if (event->arg1 == m_mouseNumber)
            processButtonPress(m_currentMap.mouseButton[event->arg2], IT_MouseButton, event->arg2);
        break;
    case IOET_MouseButtonUp:
        if (event->arg1 == m_mouseNumber)
            processButtonRelease(IT_MouseButton, event->arg2);
        break;
    default:
        break;
    }
}

void InputMap::handleInputReset()
{
    while (!m_repeat->buttons.empty())
    {
        const Repeat::Button &button = m_repeat->buttons.front();
        if (m_messageQueue && button.cmd)
            button.cmd->resetEvent.execute(*m_messageQueue, nullptr);
        m_repeat->buttons.pop_front();
    }
    for (int i = 0; i < MAX_JOYSTICK_AXIS; ++i)
    {
        const Command *cmd = m_currentMap.joystick[0].joystickAxis[i].cmd;
        if (m_messageQueue && cmd)
            cmd->resetEvent.execute(*m_messageQueue, nullptr);
    }
    for (int i = 0; i < MAX_JOYSTICK_SLIDERS; ++i)
    {
        const Command *cmd = m_currentMap.joystick[0].joystickSlider[i].cmd;
        if (m_messageQueue && cmd)
            cmd->resetEvent.execute(*m_messageQueue, nullptr);
    }
    for (int i = 0; i < MAX_JOYSTICK_POV_HATS; ++i)
    {
        Repeat::PovHat &hat = m_repeat->joystickPovHat[0][i];
        if (hat.state != Repeat::Up)
        {
            if (m_messageQueue && hat.cmd)
                hat.cmd->resetEvent.execute(*m_messageQueue, nullptr);
            hat.state = Repeat::Up;
        }
    }
    std::memset(m_shiftStateBitCount, 0, sizeof(m_shiftStateBitCount));
    activateNewShiftState();
}

// a held button leaves JustPressed once its countdown reaches <= 0 and from the NEXT call on repeats; POV hats pass their direction.
// Improvement, not in the original: the repeat of a command with a repeat start delay is the key's auto-repeat (the client's maps give the delay to the chat editing
// keys, the UI's navigation keys of ui_inputmap and the ship's weapon group commands; each repeat is one more step of the command), sent once per call: 30 a second
// at the original's 30 frames a second.  On the paced path (HighFrameRate active) it is sent only in a call in which a frame of the original's pacing ended, so the
// auto-repeat keeps the original's rate.  The repeats of the commands without the delay are the "held" state of a key (walk, turn, the ship's stick and fire
// keys, the camera keys) that their consumers read every frame (the counting ones among them, the throttle and the zoom keys, are paced by their consumers): sent
// every call as before.  The countdown is time based.  Off: every call (v1.0)
void InputMap::handleRepeats(float elapsedTime)
{
    const bool autoRepeatDue = !HighFrameRate::isActive() || m_repeat->repeatPacing.step(elapsedTime) > 0.0f;
    for (std::list<Repeat::Button>::iterator it = m_repeat->buttons.begin(); it != m_repeat->buttons.end(); ++it)
    {
        Repeat::Button &button = *it;
        if (button.state == Repeat::JustPressed)
        {
            button.repeatStartCountdown -= elapsedTime;
            if (button.repeatStartCountdown <= 0.0f)
                button.state = Repeat::Repeating;
        }
        else if (m_messageQueue && button.cmd && button.state == Repeat::Repeating && (autoRepeatDue || !button.cmd->repeatStartDelay))
            button.cmd->repeatEvent.execute(*m_messageQueue, nullptr);
    }
    for (int j = 0; j < MAX_JOYSTICKS; ++j)
    {
        for (int i = 0; i < MAX_JOYSTICK_POV_HATS; ++i)
        {
            Repeat::PovHat &hat = m_repeat->joystickPovHat[j][i];
            if (hat.state == Repeat::JustPressed)
            {
                hat.repeatStartCountdown -= elapsedTime;
                if (hat.repeatStartCountdown <= 0.0f)
                    hat.state = Repeat::Repeating;
            }
            else if (m_messageQueue && hat.state == Repeat::Repeating && hat.cmd && (autoRepeatDue || !hat.cmd->repeatStartDelay))
                hat.cmd->repeatEvent.execute(*m_messageQueue, &hat.direction);
        }
    }
}

InputMap::CommandBindInfoSet::~CommandBindInfoSet()
{
    delete[] binds;
    binds = nullptr;
    cmd = nullptr;
}

void InputMap::removeBindings(const Command *cmd)
{
    for (SparseMap *sm = m_firstSparseMap; sm; sm = sm->next)
        sm->removeBindings(cmd);
}

InputMap::uint32 InputMap::getCommandBindings(CommandBindInfoSet *&cmdBindInfoSets, const Command *cmd) const
{
    uint32 setSize = 0;
    if (cmd == nullptr)
        setSize = static_cast<uint32>(m_cmds->size());
    else
        for (CommandVector::const_iterator it = m_cmds->begin(); it != m_cmds->end(); ++it)
            if (*it == cmd)
                ++setSize;
    if (setSize == 0)
    {
        cmdBindInfoSets = nullptr;
        return 0;
    }
    cmdBindInfoSets = new CommandBindInfoSet[setSize];
    uint32 arrayIndex = 0;
    for (CommandVector::const_iterator it = m_cmds->begin(); it != m_cmds->end(); ++it)
    {
        const Command *const theCmd = *it;
        if (cmd && cmd != theCmd)
            continue;
        CommandBindInfoSet &bindInfoSet = cmdBindInfoSets[arrayIndex++];
        bindInfoSet.cmd = theCmd;
        std::vector<BindInfo> bindInfos;
        m_shifts->getCommandBindings(bindInfos, theCmd);
        for (SparseMap *sm = m_firstSparseMap; sm; sm = sm->next)
            sm->getCommandBindings(bindInfos, theCmd);
        if (bindInfos.empty())
        {
            bindInfoSet.binds = nullptr;
            bindInfoSet.numBinds = 0;
        }
        else
        {
            bindInfoSet.numBinds = static_cast<uint32>(bindInfos.size());
            bindInfoSet.binds = new BindInfo[bindInfoSet.numBinds];
            for (uint32 j = 0; j < bindInfoSet.numBinds; ++j)
                bindInfoSet.binds[j] = bindInfos[j];
        }
    }
    return setSize;
}

bool InputMap::addBinding(const BindInfo &binfo, const Command *cmd)
{
    SparseMap *sm = m_firstSparseMap;
    for (; sm && sm->shiftState != binfo.shiftState; sm = sm->next)
        ;
    if (sm == nullptr)
    {
        sm = new SparseMap;
        sm->shiftState = binfo.shiftState;
        if (m_lastSparseMap)
            m_lastSparseMap->next = sm;
        else
            m_firstSparseMap = sm;
        m_lastSparseMap = sm;
    }
    const bool result = sm->addBinding(binfo, cmd);
    activateNewShiftState();
    return result;
}

// an unknown shift state falls back to the unshifted map
const InputMap::Command *InputMap::getCommandByBinding(const BindInfo &binfo) const
{
    for (const SparseMap *sm = m_firstSparseMap; sm; sm = sm->next)
        if (sm->shiftState == binfo.shiftState)
            return sm->getCommandByBinding(binfo);
    if (binfo.shiftState != 0)
    {
        BindInfo unshifted(binfo);
        unshifted.shiftState = 0;
        return getCommandByBinding(unshifted);
    }
    return nullptr;
}

InputMap::BindInfo InputMap::getBindInfo() const
{
    BindInfo bindInfo;
    const Repeat::Button *shiftButton = nullptr;
    for (std::list<Repeat::Button>::const_reverse_iterator rit = m_repeat->buttons.rbegin(); rit != m_repeat->buttons.rend(); ++rit)
    {
        if (rit->shiftBits)
        {
            if (shiftButton == nullptr)
                shiftButton = &*rit;
        }
        else
        {
            bindInfo.shiftState = m_shiftState;
            bindInfo.type = rit->type;
            bindInfo.value = rit->value;
            return bindInfo;
        }
    }
    if (shiftButton)
    {
        bindInfo.shiftState = m_shiftState & ~(shiftButton->shiftBits);
        bindInfo.value = shiftButton->value;
        bindInfo.type = shiftButton->type;
    }
    if (bindInfo.type == IT_None)
    {
        for (uint32 j = 0; j < MAX_JOYSTICKS && bindInfo.type == IT_None; ++j)
            for (uint32 i = 0; i < MAX_JOYSTICK_POV_HATS; ++i)
                if (m_repeat->joystickPovHat[j][i].state != Repeat::Up)
                {
                    bindInfo.value = static_cast<int32>(i);
                    bindInfo.type = IT_JoyPovHat;
                    break;
                }
    }
    return bindInfo;
}

// replace this map's sparse maps with deep copies of rhs's
void InputMap::applyRebindingMapChanges(const InputMap &rhs)
{
    while (m_firstSparseMap)
    {
        SparseMap *doomed = m_firstSparseMap;
        m_firstSparseMap = doomed->next;
        delete doomed;
    }
    m_firstSparseMap = nullptr;
    m_lastSparseMap = nullptr;
    m_defaultSparseMap = nullptr;

    for (const SparseMap *sm = rhs.m_firstSparseMap; sm; sm = sm->next)
    {
        SparseMap *newMap = new SparseMap;
        newMap->copyFrom(*sm);
        if (sm->shiftState == 0)
            m_defaultSparseMap = newMap;
        if (m_lastSparseMap)
            m_lastSparseMap->next = newMap;
        else
            m_firstSparseMap = newMap;
        m_lastSparseMap = newMap;
    }
    activateNewShiftState();
}

// a scratch map that shares the command vector (and does not own it)
InputMap *InputMap::getRebindingMap() const
{
    InputMap *const rebindingMap = new InputMap;
    delete rebindingMap->m_cmds;
    rebindingMap->m_cmds = m_cmds;
    rebindingMap->m_keyboardNumber = m_keyboardNumber;
    rebindingMap->m_mouseNumber = m_mouseNumber;
    rebindingMap->m_commandFilename = m_commandFilename;
    rebindingMap->m_customFilename = m_customFilename;
    rebindingMap->m_baseFilename = m_baseFilename;
    *rebindingMap->m_commandCategories = *m_commandCategories;
    rebindingMap->m_joystickNumber[0] = m_joystickNumber[0];
    rebindingMap->m_ownsCmds = false;
    rebindingMap->m_shifts->copy(*m_shifts);
    rebindingMap->applyRebindingMapChanges(*this);
    return rebindingMap;
}

bool InputMap::executeCommandByName(const char *name, const float *overrideValuePress, const float *overrideValueRepeat,
                                    const float *overrideValueRelease)
{
    const Command *const cmd = findCommandByName(name, true);
    if (cmd)
    {
        cmd->execute(*m_messageQueue, overrideValuePress, overrideValueRepeat, overrideValueRelease);
        return true;
    }
    return false;
}

// case-insensitive match of the press event's string
const InputMap::Command *InputMap::findCommandByString(const char *name, bool) const
{
    for (CommandVector::const_iterator it = m_cmds->begin(); it != m_cmds->end(); ++it)
        if (!SWG_STRICMP(name, (*it)->pressEvent.str.c_str()))
            return *it;
    return nullptr;
}

// an empty name is not an error and finds nothing
const InputMap::Command *InputMap::findCommandByName(const char *name, bool) const
{
    if (!*name)
        return nullptr;
    for (CommandVector::const_iterator it = m_cmds->begin(); it != m_cmds->end(); ++it)
        if (!SWG_STRICMP(name, (*it)->name.c_str()))
            return *it;
    return nullptr;
}

InputMap::uint32 InputMap::getNumCommands() const
{
    return static_cast<uint32>(m_cmds->size());
}

void InputMap::getCommandsByCategory(const std::string &category, CommandVector &cv)
{
    for (CommandVector::const_iterator it = m_cmds->begin(); it != m_cmds->end(); ++it)
        if ((*it)->category == category)
            cv.push_back(*it);
}

bool InputMap::addCustomCommand(const std::string &name, int message, const std::string &str, bool canModify)
{
    Command cmd;
    cmd.name = name;
    cmd.pressEvent.message = message;
    cmd.pressEvent.str = str;
    cmd.types = Command::T_ANY;
    cmd.category = "custom";
    cmd.userDefined = true;
    return addCustomCommand(cmd, canModify);
}

// Release build: modifying an existing command that is not user defined (or adding without canModify) simply returns false
// after DEBUG_FATAL, which is compiled out; the existing entry is left untouched.
bool InputMap::addCustomCommand(const Command &cmd, bool canModify)
{
    Command *const existing = const_cast<Command *>(findCommandByName(cmd.name.c_str(), true));
    if (existing)
    {
        if (!canModify)
            return false;
        if (!existing->userDefined)
            return false;
        existing->copy(cmd);
        existing->userDefined = true;
    }
    else
    {
        Command *const newCmd = new Command;
        newCmd->copy(cmd);
        newCmd->userDefined = true;
        m_cmds->push_back(newCmd);
        StlportSort::sort(&(*m_cmds)[0], &(*m_cmds)[0] + m_cmds->size(), CommandComparator());
    }
    return true;
}

bool InputMap::removeCustomCommand(const std::string &name)
{
    const Command *const existing = findCommandByName(name.c_str(), true);
    if (!existing)
    {
        Warning("InputMap::removeCustomCommand can't remove existing command [%s]", name.c_str());
        return false;
    }
    if (!existing->userDefined)
        return false;
    removeBindings(existing);
    m_shifts->removeBindings(*existing);
    m_cmds->erase(std::remove(m_cmds->begin(), m_cmds->end(), existing), m_cmds->end());
    delete const_cast<Command *>(existing);
    return true;
}

int InputMap::getRepeatButtonCount() const
{
    return static_cast<int>(m_repeat->buttons.size());
}

void InputMap::getRepeatDebug(std::vector<std::string> &lines) const
{
    for (std::list<Repeat::Button>::const_iterator it = m_repeat->buttons.begin(); it != m_repeat->buttons.end(); ++it)
    {
        uint32_t countdown;
        std::memcpy(&countdown, &it->repeatStartCountdown, 4);
        lines.push_back("B " + std::to_string(static_cast<int>(it->state)) + " " + std::to_string(it->value) + " " + std::to_string(static_cast<int>(it->type)) + " " +
                        std::to_string(it->shiftBits) + " " + (it->cmd ? it->cmd->name : std::string("-")) + " " + std::to_string(countdown));
    }
    for (int h = 0; h < MAX_JOYSTICK_POV_HATS; ++h)
    {
        const Repeat::PovHat &hat = m_repeat->joystickPovHat[0][h];
        uint32_t direction, countdown;
        std::memcpy(&direction, &hat.direction, 4);
        std::memcpy(&countdown, &hat.repeatStartCountdown, 4);
        lines.push_back("P " + std::to_string(h) + " " + std::to_string(static_cast<int>(hat.state)) + " " + (hat.state != Repeat::Up && hat.cmd ? hat.cmd->name : std::string("-")) + " " +
                        std::to_string(direction) + " " + std::to_string(countdown));
    }
}
