// InputMap_Command.h -- InputMap::Command (a named command with press/release/repeat/reset events) and its IFF loader.
#ifndef SWG_SHARED_INPUTMAP_INPUTMAP_COMMAND_H
#define SWG_SHARED_INPUTMAP_INPUTMAP_COMMAND_H

#include "InputMap.h"
#include "MessageQueue.h"

// MessageQueueDataTemplate<std::string>: the data block attached to a message whose event carries a string.
class MessageQueueDataTemplateString : public MessageQueue::Data
{
public:
    explicit MessageQueueDataTemplateString(const std::string &v) : value(v) {}
    std::string value;
};

class InputMap::Command
{
public:
    class EventData
    {
    public:
        int         message;
        float       value;
        std::string str;

        EventData() : message(0), value(0.0f), str() {}
        EventData(int m, float v, const std::string &s) : message(m), value(v), str(s) {}
        EventData(int m, float v) : message(m), value(v), str() {}

        void load_0006(Iff &iff);
        void write_0006(class IffWriter &iff) const;
        bool execute(MessageQueue &mq, const float *overrideValue) const;
    };

    static const uint32 T_BUTTON;      // 1
    static const uint32 T_POVHAT;      // 2
    static const uint32 T_AXIS;        // 4
    static const uint32 T_SLIDER;      // 8
    static const uint32 T_PRESSABLE;   // T_BUTTON | T_POVHAT
    static const uint32 T_ANY;         // all four

    std::string name;
    std::string category;
    uint32      types;
    EventData   pressEvent;
    EventData   releaseEvent;
    EventData   repeatEvent;
    EventData   resetEvent;
    bool        userDefined;
    bool        repeatStartDelay;

    Command() : name(), category(), types(0), pressEvent(), releaseEvent(), repeatEvent(), resetEvent(), userDefined(false), repeatStartDelay(false) {}

    void copy(const Command &rhs);

    void load_0006(Iff &iff);
    void write_0006(class IffWriter &iff) const;
    // Loads the command definition file (IFF "CMDS"/"0006"); false when the file cannot be opened or has another version.
    static bool load_0006_from_file(const std::string &filename, CommandVector &cv, StringVector &categories);
    static void load_0006_all(Iff &iff, CommandVector &cv, StringVector &categories);
    static void write_0006_all(class IffWriter &iff, const CommandVector &cv, bool userDefinedOnly);
    void execute(MessageQueue &mq, const float *overrideValuePress, const float *overrideValueRepeat, const float *overrideValueRelease) const;
};

#endif
