// InputMap_Command.cpp -- see InputMap_Command.h for the layout.
#include "InputMap_Command.h"

#include "Fatal.h"
#include "IffWriter.h"
#include "Iff.h"
#include "StlportSort.h"

#include <algorithm>
#include <map>

namespace
{
    const Tag TAG_CMD  = TAG_STR("CMD ");
    const Tag TAG_CATE = TAG_STR("CATE");
    const Tag TAG_CMDS = TAG_STR("CMDS");
    const Tag TAG_0006 = TAG_STR("0006");
    const Tag TAG_NAME = TAG_STR("NAME");

    // compiled std::string operator< as used by the comparator
    struct CommandComparator
    {
        bool operator()(const InputMap::Command *a, const InputMap::Command *b) const { return a->name < b->name; }
    };
}

const uint32_t InputMap::Command::T_BUTTON    = 0x0001;
const uint32_t InputMap::Command::T_POVHAT    = 0x0002;
const uint32_t InputMap::Command::T_AXIS      = 0x0004;
const uint32_t InputMap::Command::T_SLIDER    = 0x0008;
const uint32_t InputMap::Command::T_PRESSABLE = T_BUTTON | T_POVHAT;
const uint32_t InputMap::Command::T_ANY       = T_BUTTON | T_POVHAT | T_AXIS | T_SLIDER;

// message (int32), value (float), str (NUL terminated)
void InputMap::Command::EventData::load_0006(Iff &iff)
{
    message = iff.read_int32();
    value = iff.read_float();
    str = iff.read_string();
}

void InputMap::Command::EventData::write_0006(IffWriter &iff) const
{
    iff.insertChunkData<int32_t>(message);
    iff.insertChunkData<float>(value);
    iff.insertChunkString(str.c_str());
}

// chunk "CMD " = name, types (uint32), userDefined (uint8), repeatStartDelay (uint8), then the events in the file order
// press, repeat, release, reset
void InputMap::Command::load_0006(Iff &iff)
{
    iff.enterChunk(TAG_CMD);
    name = iff.read_string();
    types = iff.read_uint32();
    userDefined = iff.read_uint8() != 0;
    repeatStartDelay = iff.read_uint8() != 0;
    pressEvent.load_0006(iff);
    repeatEvent.load_0006(iff);
    releaseEvent.load_0006(iff);
    resetEvent.load_0006(iff);
    iff.exitChunk();
}

void InputMap::Command::write_0006(IffWriter &iff) const
{
    iff.insertChunk(TAG_CMD);
    iff.insertChunkString(name.c_str());
    iff.insertChunkData<uint32_t>(types);
    iff.insertChunkData<uint8_t>(userDefined ? 1 : 0);
    iff.insertChunkData<uint8_t>(repeatStartDelay ? 1 : 0);
    pressEvent.write_0006(iff);
    repeatEvent.write_0006(iff);
    releaseEvent.write_0006(iff);
    resetEvent.write_0006(iff);
    iff.exitChunk();
}

// commands grouped by category (std::map order == sorted category names), one CATE form per category
void InputMap::Command::write_0006_all(IffWriter &iff, const CommandVector &cv, bool userDefinedOnly)
{
    std::map<std::string, CommandVector> commandsByCategory;
    for (CommandVector::const_iterator it = cv.begin(); it != cv.end(); ++it)
    {
        const Command *cmd = *it;
        if (userDefinedOnly && !cmd->userDefined)
            continue;
        commandsByCategory[cmd->category].push_back(cmd);
    }
    for (std::map<std::string, CommandVector>::const_iterator it = commandsByCategory.begin(); it != commandsByCategory.end(); ++it)
    {
        iff.insertForm(TAG_CATE);
        iff.insertChunk(TAG_NAME);
        iff.insertChunkString(it->first.c_str());
        iff.exitChunk();
        for (CommandVector::const_iterator cit = it->second.begin(); cit != it->second.end(); ++cit)
            (*cit)->write_0006(iff);
        iff.exitForm();
    }
}

// reads every CATE form. The vector is re-sorted by name (STLport introsort) after each category and adjacent
// same-name entries are dropped (first of the run survives) with a warning.
void InputMap::Command::load_0006_all(Iff &iff, CommandVector &cv, StringVector &categories)
{
    while (iff.enterForm(TAG_CATE))
    {
        std::string category;
        iff.enterChunk(TAG_NAME);
        category = iff.read_string();
        if (!category.empty())
            if (std::find(categories.begin(), categories.end(), category) == categories.end())
                categories.push_back(category);
        iff.exitChunk();

        const uint32_t numCmds = static_cast<uint32_t>(iff.getNumberOfBlocksLeft());
        cv.reserve(numCmds);
        if (numCmds)
        {
            for (uint32_t i = 0; i < numCmds; ++i)
            {
                Command *const cmd = new Command;
                cmd->load_0006(iff);
                cmd->category = category;
                if (category.empty())
                {
                    Warning("InputMap::Command empty category for command [%s]", cmd->name.c_str());
                    delete cmd;
                }
                else
                    cv.push_back(cmd);
            }
            if (!cv.empty())
                StlportSort::sort(&cv[0], &cv[0] + cv.size(), CommandComparator());

            std::string lastName;
            for (CommandVector::iterator it = cv.begin(); it != cv.end();)
            {
                const Command *const cmd = *it;
                if (cmd->name == lastName)
                {
                    Warning("duplicate command [%s] found in inputmap.", cmd->name.c_str());
                    delete cmd;
                    it = cv.erase(it);
                }
                else
                {
                    ++it;
                    lastName = cmd->name;
                }
            }
        }
        iff.exitForm();
    }
}

// opens the file, "CMDS" form, version 0006 -> load_0006_all. Any other version: Warning-less fall-through, false.
bool InputMap::Command::load_0006_from_file(const std::string &filename, CommandVector &cv, StringVector &categories)
{
    std::vector<uint8_t> bytes;
    if (!InputMap::readFile(filename.c_str(), bytes))
    {
        Warning("InputMap::Command::load_0006_from_file [%s] unable to open", filename.c_str());
        return false;
    }
    bool ok = false;
    try
    {
        Iff iff(bytes);
        if (iff.enterForm(TAG_CMDS))
        {
            if (iff.getCurrentName() == TAG_0006)
            {
                iff.enterForm(TAG_0006);
                load_0006_all(iff, cv, categories);
                iff.exitForm();
                ok = true;
            }
            iff.exitForm();
        }
    }
    catch (const std::exception &e)
    {
        Warning("InputMap::Command::load_0006_from_file [%s] malformed: %s", filename.c_str(), e.what());
        return false;
    }
    return ok;
}

void InputMap::Command::execute(MessageQueue &mq, const float *overrideValuePress, const float *overrideValueRepeat,
                                const float *overrideValueRelease) const
{
    pressEvent.execute(mq, overrideValuePress);
    repeatEvent.execute(mq, overrideValueRepeat);
    releaseEvent.execute(mq, overrideValueRelease);
}

// message 0 means "no event". An event with a string attaches MessageQueueDataTemplate<std::string> (flags/size argument 0x10).
bool InputMap::Command::EventData::execute(MessageQueue &mq, const float *overrideValue) const
{
    if (!message)
        return false;
    const float theValue = overrideValue ? *overrideValue : value;
    if (str.empty())
        mq.appendMessage(message, theValue);
    else
        mq.appendMessage(message, theValue, new MessageQueueDataTemplateString(str), 0x10);
    return true;
}

// copies name, types, the four events, category and both flags
void InputMap::Command::copy(const Command &rhs)
{
    name = rhs.name;
    types = rhs.types;
    pressEvent = rhs.pressEvent;
    releaseEvent = rhs.releaseEvent;
    repeatEvent = rhs.repeatEvent;
    resetEvent = rhs.resetEvent;
    userDefined = rhs.userDefined;
    repeatStartDelay = rhs.repeatStartDelay;
    category = rhs.category;
}
