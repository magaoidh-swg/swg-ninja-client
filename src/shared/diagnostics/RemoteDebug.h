// RemoteDebug.h -- sharedDebug RemoteDebug / RemoteDebugServer / RemoteDebugClient: network-independent remote output channels.
#ifndef SWG_DIAGNOSTICS_REMOTEDEBUG_H
#define SWG_DIAGNOSTICS_REMOTEDEBUG_H

#include <cstdarg>
#include <cstdint>
#include <list>
#include <map>
#include <string>

class RemoteDebug
{
public:
    class Channel;
    class Variable;

    enum MESSAGE_TYPE
    {
        STREAM,
        NEW_STREAM,
        STREAM_SQUELCH,
        STREAM_UNSQUELCH,
        NEW_VARIABLE,
        VARIABLE_TYPE,
        VARIABLE_VALUE,
        NEW_STATIC,
        STATIC_SQUELCH,
        STATIC_UNSQUELCH,
        STATIC_BEGIN_FRAME,
        STATIC_END_FRAME,
        STATIC_LINE,
        STATIC_INPUT_TARGET,
        STATIC_UP,
        STATIC_DOWN,
        STATIC_LEFT,
        STATIC_RIGHT,
        STATIC_ENTER,
        REQUEST_ALL_CHANNELS
    };

    enum VARIABLE_TYPES
    {
        INT,
        FLOAT,
        CSTRING,
        BOOL
    };

    typedef void (*RemoveFunction)();
    typedef void (*OpenFunction)(const char *server, uint16_t port);
    typedef void (*CloseFunction)();
    typedef void (*SendFunction)(void *buffer, uint32_t bufferLen);
    typedef void (*IsReadyFunction)();
    typedef void (*UpFunction)();
    typedef UpFunction DownFunction;
    typedef UpFunction LeftFunction;
    typedef UpFunction RightFunction;
    typedef UpFunction EnterFunction;

    enum { MAX_BUFFER_SIZE = 8192 };

    virtual ~RemoteDebug() = 0;

    static void install(RemoveFunction, OpenFunction, CloseFunction, SendFunction, IsReadyFunction);
    static void open(const char *server = nullptr, uint16_t port = 0);
    static void send(MESSAGE_TYPE type, const char *name = "");
    static void translateVarArgs(const char *format, ...);
    static uint32_t registerVariable(const char *variableName, void *memLoc, VARIABLE_TYPES type, bool sendToClients);
    static void updateVariable(const char *variableName);
    static void setVariableValue(const char *variableName, void *newValue, bool sendToClients);
    static bool registerUpFunction(const char *staticViewName, UpFunction);
    static bool registerDownFunction(const char *staticViewName, DownFunction);
    static bool registerLeftFunction(const char *staticViewName, LeftFunction);
    static bool registerRightFunction(const char *staticViewName, RightFunction);
    static bool registerEnterFunction(const char *staticViewName, EnterFunction);

    // reconstruction-only observers (tests / tools)
    static bool isInstalled();
    static bool isOpened();
    static int  getNumberOfStreams();
    static int  getNumberOfVariables();
    static int  getNumberOfStaticViews();
    static bool isStreamSquelched(uint32_t number);
    static bool isStaticSquelched(uint32_t number);
    static const char *getVarArgsBuffer();
    static int32_t findStream(const std::string &name);
    static int32_t findStaticView(const std::string &name);
    static int32_t findVariable(const std::string &name);
    static Variable *getVariable(uint32_t number);

protected:
    static void remove();
    static uint32_t registerStream(const std::string &streamName);
    static uint32_t registerStaticView(const std::string &staticViewName);
    static void vprintf(const char *format, va_list va);

    typedef std::map<uint32_t, Channel *>        ChannelMap;
    typedef std::map<uint32_t, Variable *>       VariableValueMap;
    typedef std::map<uint32_t, UpFunction>       MovementFunctionMap;

    static RemoveFunction ms_removeFunction;
    static OpenFunction   ms_openFunction;
    static CloseFunction  ms_closeFunction;
    static SendFunction   ms_sendFunction;
    static IsReadyFunction ms_isReadyFunction;

    static ChannelMap *ms_streams;
    static ChannelMap *ms_staticViews;
    static ChannelMap *ms_variables;
    static std::map<uint32_t, bool> *ms_squelchedStream;
    static std::map<uint32_t, bool> *ms_squelchedStatic;
    static VariableValueMap *ms_variableValues;
    static MovementFunctionMap *ms_upFunctionMap;
    static MovementFunctionMap *ms_downFunctionMap;
    static MovementFunctionMap *ms_leftFunctionMap;
    static MovementFunctionMap *ms_rightFunctionMap;
    static MovementFunctionMap *ms_enterFunctionMap;

    static char ms_buffer[MAX_BUFFER_SIZE];
    static char ms_varArgs_buffer[MAX_BUFFER_SIZE];
    static bool ms_installed;
    static bool ms_opened;
    static uint32_t ms_nextStream;
    static uint32_t ms_nextVariable;
    static uint32_t ms_nextStaticView;
};

// Fully qualified channel node ("Foundation\\MemoryManager\\MemoryMap")
class RemoteDebug::Channel
{
public:
    Channel(const std::string &name, Channel *parent);
    ~Channel();
    void addChild(Channel *child);
    const std::string &name();

private:
    Channel(const Channel &);
    Channel &operator=(const Channel &);
    std::list<Channel *> *m_children;   // +0
    std::string          *m_name;       // +4
    Channel              *m_parent;     // +8
};

// A registered variable: the value lives in the object, memLoc points at the application's variable (NULL on the client)
class RemoteDebug::Variable
{
public:
    union VARIABLEVALUE
    {
        int32_t intValue;
        float   floatValue;
        int32_t boolValue;
        char   *stringValue;
    };

    Variable(const std::string &name, void *memLoc, VARIABLE_TYPES type);
    ~Variable();
    void setValue(VARIABLEVALUE v);
    void setValue(void *memLoc);
    VARIABLEVALUE value();
    const std::string &name();
    void setType(VARIABLE_TYPES type);
    VARIABLE_TYPES type();
    void pushValue();

private:
    Variable(const Variable &);
    Variable &operator=(const Variable &);
    VARIABLEVALUE  m_value;     // +0
    void          *m_memLoc;    // +4
    std::string   *m_name;      // +8
    VARIABLE_TYPES m_type;      // +0xc
};

// The client side (the RemoteDebug tool): receives channel definitions and stream/variable output.
class RemoteDebugClient : public RemoteDebug
{
public:
    typedef void (*NewStreamFunction)(uint32_t streamNumber, const char *streamName);
    typedef void (*StreamMessageFunction)(uint32_t streamNumber, const char *message);
    typedef void (*NewVariableFunction)(uint32_t variableNumber, const char *variableName);
    typedef void (*VariableTypeFunction)(uint32_t variableNumber, VARIABLE_TYPES type);
    typedef void (*VariableValueFunction)(uint32_t variableNumber, const char *message);
    typedef void (*BeginFrameFunction)(uint32_t staticViewNumber);
    typedef void (*EndFrameFunction)(uint32_t staticViewNumber);
    typedef void (*NewStaticViewFunction)(uint32_t variableNumber, const char *variableName);
    typedef void (*LineFunction)(uint32_t staticViewNumber, const char *message);

    static void install(RemoveFunction rf, OpenFunction of, CloseFunction cf, SendFunction sf, IsReadyFunction irf, NewStreamFunction ncf,
                        StreamMessageFunction cmf, NewVariableFunction nvf, VariableValueFunction vvf, VariableTypeFunction vtf,
                        BeginFrameFunction bff, EndFrameFunction eff, NewStaticViewFunction nsvf, LineFunction lf);
    static void close();
    static void receive(const unsigned char *const buffer, const uint32_t bufferLen);

private:
    static NewStreamFunction     ms_newStreamFunction;
    static StreamMessageFunction ms_streamMessageFunction;
    static NewVariableFunction   ms_newVariableFunction;
    static VariableValueFunction ms_variableValueFunction;
    static VariableTypeFunction  ms_variableTypeFunction;
    static BeginFrameFunction    ms_beginFrameFunction;
    static EndFrameFunction      ms_endFrameFunction;
    static NewStaticViewFunction ms_newStaticViewFunction;
    static LineFunction          ms_lineFunction;
};

// The server side (the game client): sends channels and obeys squelch / input messages from the tool.
class RemoteDebugServer : public RemoteDebug
{
public:
    static void install(RemoveFunction rmf, OpenFunction of, CloseFunction cf, SendFunction sf, IsReadyFunction irf);
    static void remove();
    static void receive(const unsigned char *const message, const uint32_t bufferLen);
    static void close();
    static void isReady();

    static uint32_t getInputTarget();

protected:
    static void sendAllChannels();
    static uint32_t ms_inputTarget;
};

#endif
