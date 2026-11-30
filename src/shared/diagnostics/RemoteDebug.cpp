// RemoteDebug.cpp -- remote debug channels (streams, static views, variables) over a transport the host installs.
#include "RemoteDebug.h"

#include "ExitChain.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

// ======================================================================
// static data (addresses in RemoteDebug.h)

RemoteDebug::RemoveFunction RemoteDebug::ms_removeFunction = nullptr;
RemoteDebug::OpenFunction RemoteDebug::ms_openFunction = nullptr;
RemoteDebug::CloseFunction RemoteDebug::ms_closeFunction = nullptr;
RemoteDebug::SendFunction RemoteDebug::ms_sendFunction = nullptr;
RemoteDebug::IsReadyFunction RemoteDebug::ms_isReadyFunction = nullptr;
RemoteDebug::ChannelMap *RemoteDebug::ms_streams = nullptr;
RemoteDebug::ChannelMap *RemoteDebug::ms_staticViews = nullptr;
RemoteDebug::ChannelMap *RemoteDebug::ms_variables = nullptr;
std::map<uint32_t, bool> *RemoteDebug::ms_squelchedStream = nullptr;
std::map<uint32_t, bool> *RemoteDebug::ms_squelchedStatic = nullptr;
RemoteDebug::VariableValueMap *RemoteDebug::ms_variableValues = nullptr;
RemoteDebug::MovementFunctionMap *RemoteDebug::ms_upFunctionMap = nullptr;
RemoteDebug::MovementFunctionMap *RemoteDebug::ms_downFunctionMap = nullptr;
RemoteDebug::MovementFunctionMap *RemoteDebug::ms_leftFunctionMap = nullptr;
RemoteDebug::MovementFunctionMap *RemoteDebug::ms_rightFunctionMap = nullptr;
RemoteDebug::MovementFunctionMap *RemoteDebug::ms_enterFunctionMap = nullptr;
char RemoteDebug::ms_buffer[RemoteDebug::MAX_BUFFER_SIZE];
char RemoteDebug::ms_varArgs_buffer[RemoteDebug::MAX_BUFFER_SIZE];
bool RemoteDebug::ms_installed = false;
bool RemoteDebug::ms_opened = false;
uint32_t RemoteDebug::ms_nextStream = 0;
uint32_t RemoteDebug::ms_nextVariable = 0;
uint32_t RemoteDebug::ms_nextStaticView = 0;

RemoteDebugClient::NewStreamFunction RemoteDebugClient::ms_newStreamFunction = nullptr;
RemoteDebugClient::StreamMessageFunction RemoteDebugClient::ms_streamMessageFunction = nullptr;
RemoteDebugClient::NewVariableFunction RemoteDebugClient::ms_newVariableFunction = nullptr;
RemoteDebugClient::VariableValueFunction RemoteDebugClient::ms_variableValueFunction = nullptr;
RemoteDebugClient::VariableTypeFunction RemoteDebugClient::ms_variableTypeFunction = nullptr;
RemoteDebugClient::BeginFrameFunction RemoteDebugClient::ms_beginFrameFunction = nullptr;
RemoteDebugClient::EndFrameFunction RemoteDebugClient::ms_endFrameFunction = nullptr;
RemoteDebugClient::NewStaticViewFunction RemoteDebugClient::ms_newStaticViewFunction = nullptr;
RemoteDebugClient::LineFunction RemoteDebugClient::ms_lineFunction = nullptr;
uint32_t RemoteDebugServer::ms_inputTarget = 0;

namespace
{
    using Channels = std::map<uint32_t, RemoteDebug::Channel *>;
    using Squelches = std::map<uint32_t, bool>;

    // packet: u8 type, u32 channel, u32 payload length, payload
    const std::size_t kTypeBytes = 1;
    const std::size_t kHeaderBytes = kTypeBytes + 4 + 4;

    // Calls visit with every proper prefix of a "a\b\c" path that ends before a backslash ("a", "a\b"), in order -- the separator
    // walk shared by registerStream, registerStaticView and registerVariable.
    template <typename Visit>
    void forEachParentPath(const std::string &path, Visit visit)
    {
        for (std::size_t slash = path.find('\\'); slash != std::string::npos; slash = path.find('\\', slash + 1))
            visit(path.substr(0, slash));
    }

    // the lowest number whose channel has exactly this name, -1 when none does
    int32_t numberOf(const Channels &channels, const std::string &name)
    {
        for (const Channels::value_type &entry : channels)
            if (entry.second->name() == name)
                return static_cast<int32_t>(entry.first);
        return -1;
    }

    // a new channel under the given number counter; returns its number
    uint32_t addChannel(Channels &channels, Squelches &squelches, uint32_t &nextNumber, const std::string &name, RemoteDebug::Channel *parent,
                        bool squelched, RemoteDebug::Channel **created)
    {
        RemoteDebug::Channel *const channel = new RemoteDebug::Channel(name, parent);
        if (parent != nullptr)
            parent->addChild(channel);
        const uint32_t number = nextNumber++;
        channels[number] = channel;
        squelches[number] = squelched;
        if (created != nullptr)
            *created = channel;
        return number;
    }

    template <typename Map>
    void deleteValues(Map &map)
    {
        for (typename Map::value_type &entry : map)
            delete entry.second;
    }

    template <typename T>
    void destroy(T *&pointer)
    {
        delete pointer;
        pointer = nullptr;
    }

    void copyPayload(char *destination, const unsigned char *packet)
    {
        uint32_t length = 0;
        std::memcpy(&length, packet + kTypeBytes + 4, sizeof(length));
        std::memcpy(destination, packet + kHeaderBytes, length);
    }

    uint32_t channelOf(const unsigned char *packet)
    {
        uint32_t channel = 0;
        std::memcpy(&channel, packet + kTypeBytes, sizeof(channel));
        return channel;
    }
}

RemoteDebug::~RemoteDebug()
{
}

// ======================================================================
// Channel (0xc bytes: children list, name, parent)

RemoteDebug::Channel::Channel(const std::string &name, Channel *parent)
    : m_children(new std::list<Channel *>), m_name(new std::string(name)), m_parent(parent)
{
}

RemoteDebug::Channel::~Channel()   // the children are not owned
{
    m_parent = nullptr;
    destroy(m_name);
    destroy(m_children);
}

void RemoteDebug::Channel::addChild(Channel *child)
{
    m_children->push_back(child);
}

const std::string &RemoteDebug::Channel::name()
{
    return *m_name;
}

// ======================================================================
// Variable (0x10 bytes: value, application address, name, type)

// The original points a CSTRING value at a byte of its own stack frame; an owned empty string is used instead.
RemoteDebug::Variable::Variable(const std::string &name, void *memLoc, VARIABLE_TYPES type)
    : m_memLoc(memLoc), m_name(new std::string(name)), m_type(type)
{
    m_value.intValue = 0;
    if (m_type == CSTRING)
        m_value.stringValue = new char[1]();
    else if (m_type == FLOAT)
        m_value.floatValue = 0.0f;
}

RemoteDebug::Variable::~Variable()
{
    if (m_type == CSTRING)
        delete[] m_value.stringValue;
    destroy(m_name);
}

void RemoteDebug::Variable::setValue(VARIABLEVALUE v)   // the member of the variable's type is taken
{
    switch (m_type)
    {
    case INT:
        m_value.intValue = v.intValue;
        break;
    case FLOAT:
        m_value.floatValue = v.floatValue;
        break;
    case CSTRING:
        m_value.stringValue = v.stringValue;
        break;
    case BOOL:
        m_value.boolValue = v.boolValue;
        break;
    }
}

// reads the value from memory (four bytes, or a NUL-terminated copy for CSTRING; the original's copy buffer is one byte
// short, this one is not)
void RemoteDebug::Variable::setValue(void *memLoc)
{
    if (memLoc == nullptr)
        return;
    if (m_type == CSTRING)
    {
        const char *const text = static_cast<const char *>(memLoc);
        const std::size_t bytes = std::strlen(text) + 1;
        delete[] m_value.stringValue;
        m_value.stringValue = new char[bytes];
        std::memcpy(m_value.stringValue, text, bytes);
    }
    else if (m_type == INT || m_type == FLOAT || m_type == BOOL)
        std::memcpy(&m_value, memLoc, 4);
}

RemoteDebug::Variable::VARIABLEVALUE RemoteDebug::Variable::value()
{
    return m_value;
}

const std::string &RemoteDebug::Variable::name()
{
    return *m_name;
}

void RemoteDebug::Variable::setType(VARIABLE_TYPES type)
{
    m_type = type;
}

RemoteDebug::VARIABLE_TYPES RemoteDebug::Variable::type()
{
    return m_type;
}

// writes the value back to the application's memory
void RemoteDebug::Variable::pushValue()
{
    if (m_memLoc == nullptr)
        return;
    if (m_type == CSTRING)
        std::strcpy(static_cast<char *>(m_memLoc), m_value.stringValue);
    else if (m_type == INT || m_type == FLOAT || m_type == BOOL)
        std::memcpy(m_memLoc, &m_value, 4);
}

// ======================================================================
// RemoteDebug

void RemoteDebug::install(RemoveFunction rm, OpenFunction o, CloseFunction c, SendFunction s, IsReadyFunction irf)
{
    ms_streams = new ChannelMap;
    ms_staticViews = new ChannelMap;
    ms_variables = new ChannelMap;
    ms_squelchedStream = new std::map<uint32_t, bool>;
    ms_squelchedStatic = new std::map<uint32_t, bool>;
    ms_variableValues = new VariableValueMap;
    ms_upFunctionMap = new MovementFunctionMap;
    ms_downFunctionMap = new MovementFunctionMap;
    ms_leftFunctionMap = new MovementFunctionMap;
    ms_rightFunctionMap = new MovementFunctionMap;
    ms_enterFunctionMap = new MovementFunctionMap;
    ms_nextStream = 0;
    ms_nextStaticView = 0;
    ms_nextVariable = 0;
    ms_removeFunction = rm;
    ms_openFunction = o;
    ms_closeFunction = c;
    ms_sendFunction = s;
    ms_isReadyFunction = irf;
    ms_opened = false;
    ms_installed = true;
}

// the transport functions except isReady are dropped; "opened" is left as it is
void RemoteDebug::remove()
{
    if (!ms_installed)
        return;

    ms_removeFunction = nullptr;
    ms_openFunction = nullptr;
    ms_closeFunction = nullptr;
    ms_sendFunction = nullptr;

    deleteValues(*ms_streams);
    destroy(ms_streams);
    deleteValues(*ms_staticViews);
    destroy(ms_staticViews);
    deleteValues(*ms_variables);
    destroy(ms_variables);
    deleteValues(*ms_variableValues);
    destroy(ms_variableValues);
    ms_nextStream = 0;
    ms_nextStaticView = 0;
    ms_nextVariable = 0;
    destroy(ms_squelchedStream);
    destroy(ms_squelchedStatic);
    destroy(ms_upFunctionMap);
    destroy(ms_downFunctionMap);
    destroy(ms_leftFunctionMap);
    destroy(ms_rightFunctionMap);
    destroy(ms_enterFunctionMap);
    ms_installed = false;
}

void RemoteDebug::open(const char *server, uint16_t port)
{
    ms_openFunction(server, port);
}

// every missing parent path becomes a channel of its own (announced with NEW_STREAM) and the parent of the next one; the
// full name always gets a new channel.  A parent path that already exists does not become the parent of what follows (as in the
// original).
uint32_t RemoteDebug::registerStream(const std::string &streamName)
{
    Channel *parent = nullptr;
    forEachParentPath(streamName, [&parent](const std::string &path) {
        if (findStream(path) != -1)
            return;
        addChannel(*ms_streams, *ms_squelchedStream, ms_nextStream, path, parent, false, &parent);
        send(NEW_STREAM, path.c_str());
    });
    return addChannel(*ms_streams, *ms_squelchedStream, ms_nextStream, streamName, parent, false, nullptr);
}

// as registerStream (parents announced with NEW_STATIC), but the view itself starts squelched
uint32_t RemoteDebug::registerStaticView(const std::string &channelName)
{
    Channel *parent = nullptr;
    forEachParentPath(channelName, [&parent](const std::string &path) {
        if (findStaticView(path) != -1)
            return;
        addChannel(*ms_staticViews, *ms_squelchedStatic, ms_nextStaticView, path, parent, false, &parent);
        send(NEW_STATIC, path.c_str());
    });
    return addChannel(*ms_staticViews, *ms_squelchedStatic, ms_nextStaticView, channelName, parent, true, nullptr);
}

// a key handler for a known static view
namespace
{
    bool bindKey(int32_t view, std::map<uint32_t, RemoteDebug::UpFunction> *handlers, RemoteDebug::UpFunction handler)
    {
        if (view == -1)
            return false;
        (*handlers)[static_cast<uint32_t>(view)] = handler;
        return true;
    }
}

bool RemoteDebug::registerUpFunction(const char *staticViewName, UpFunction func)
{
    return ms_installed && bindKey(findStaticView(staticViewName), ms_upFunctionMap, func);
}

bool RemoteDebug::registerDownFunction(const char *staticViewName, DownFunction func)
{
    return ms_installed && bindKey(findStaticView(staticViewName), ms_downFunctionMap, func);
}

bool RemoteDebug::registerLeftFunction(const char *staticViewName, LeftFunction func)
{
    return ms_installed && bindKey(findStaticView(staticViewName), ms_leftFunctionMap, func);
}

bool RemoteDebug::registerRightFunction(const char *staticViewName, RightFunction func)
{
    return ms_installed && bindKey(findStaticView(staticViewName), ms_rightFunctionMap, func);
}

bool RemoteDebug::registerEnterFunction(const char *staticViewName, EnterFunction func)
{
    return ms_installed && bindKey(findStaticView(staticViewName), ms_enterFunctionMap, func);
}

// the parent paths of "a\b\c" become BOOL group variables without an address; an existing name returns 0
uint32_t RemoteDebug::registerVariable(const char *variableName, void *memLoc, VARIABLE_TYPES type, bool sendToClients)
{
    if (!ms_installed)
        return 0;

    const std::string fullName(variableName);
    forEachParentPath(fullName, [sendToClients](const std::string &path) {
        if (findVariable(path) == -1)
            registerVariable(path.c_str(), nullptr, BOOL, sendToClients);
    });
    if (findVariable(fullName) != -1)
        return 0;

    const uint32_t number = ms_nextVariable++;
    (*ms_variables)[number] = new Channel(fullName, nullptr);
    (*ms_variableValues)[number] = new Variable(fullName, memLoc, type);
    if (sendToClients)
    {
        send(NEW_VARIABLE, fullName.c_str());
        send(VARIABLE_TYPE, fullName.c_str());
        send(VARIABLE_VALUE, fullName.c_str());
    }
    setVariableValue(fullName.c_str(), memLoc, sendToClients);
    return number;
}

void RemoteDebug::updateVariable(const char *variableName)
{
    send(VARIABLE_VALUE, variableName);
}

// an unknown name looks up number 0xFFFFFFFF (the map gets an empty slot there, as in the original)
void RemoteDebug::setVariableValue(const char *variableName, void *newValue, bool sendToClients)
{
    if (!ms_installed)
        return;
    Variable *const variable = (*ms_variableValues)[static_cast<uint32_t>(findVariable(variableName))];
    if (variable != nullptr)
        variable->setValue(newValue);
    if (sendToClients)
        send(VARIABLE_VALUE, variableName);
}

// builds one packet in ms_buffer from the message type, the channel the name resolves to and the payload in
// ms_varArgs_buffer (text unless a variable value sets an explicit length), sends it and empties the payload.
void RemoteDebug::send(MESSAGE_TYPE type, const char *theName)
{
    if (!ms_installed || !ms_opened || ExitChain::isFataling())
        return;

    const std::string name(theName);
    uint32_t channel = 0;
    uint32_t payloadLength = 0;   // 0: the payload is the text in ms_varArgs_buffer

    // number of a known channel, 0 when unknown
    const auto knownOrZero = [](int32_t number) { return number == -1 ? 0u : static_cast<uint32_t>(number); };

    switch (type)
    {
    case STREAM:
    {
        const int32_t found = findStream(name);
        if (found == -1)
        {
            channel = registerStream(name);
            send(NEW_STREAM, name.c_str());
        }
        else
            channel = static_cast<uint32_t>(found);
        // the squelch is looked up under the find result: a stream registered just now is looked up as 0xFFFFFFFF
        if ((*ms_squelchedStream)[static_cast<uint32_t>(found)])
            return;
        break;
    }

    case NEW_STREAM:
    {
        const int32_t found = findStream(name);
        channel = found == -1 ? registerStream(name) : static_cast<uint32_t>(found);
        std::strcpy(ms_varArgs_buffer, name.c_str());
        break;
    }

    case STREAM_SQUELCH:
    case STREAM_UNSQUELCH:
        channel = knownOrZero(findStream(name));
        break;

    case NEW_VARIABLE:
        channel = knownOrZero(findVariable(name));
        std::strcpy(ms_varArgs_buffer, name.c_str());
        break;

    case VARIABLE_TYPE:
    {
        channel = knownOrZero(findVariable(name));
        Variable *const variable = (*ms_variableValues)[channel];
        if (variable == nullptr)   // the original reads through the null slot
            return;
        char digits[16];
        _itoa(variable->type(), digits, 10);
        std::strcpy(ms_varArgs_buffer, digits);
        break;
    }

    case VARIABLE_VALUE:
    {
        channel = knownOrZero(findVariable(name));
        Variable *const variable = (*ms_variableValues)[channel];
        if (variable == nullptr)
            return;
        const Variable::VARIABLEVALUE value = variable->value();
        const VARIABLE_TYPES valueType = variable->type();
        if (valueType == CSTRING)
        {
            std::strcpy(ms_varArgs_buffer, value.stringValue);
            payloadLength = static_cast<uint32_t>(std::strlen(value.stringValue) + 1);
        }
        else if (valueType == INT || valueType == FLOAT || valueType == BOOL)
        {
            std::memcpy(ms_varArgs_buffer, &value, 4);
            payloadLength = 4;
        }
        break;
    }

    case NEW_STATIC:
        channel = knownOrZero(findStaticView(name));
        std::strcpy(ms_varArgs_buffer, name.c_str());
        break;

    case STATIC_SQUELCH:
    case STATIC_UNSQUELCH:
    {
        const int32_t found = findStaticView(name);
        if (found == -1)
        {
            channel = registerStaticView(name);
            send(NEW_STATIC, name.c_str());
        }
        else
            channel = static_cast<uint32_t>(found);
        break;
    }

    case STATIC_INPUT_TARGET:
    {
        const int32_t found = findStaticView(name);
        if (found == -1)
            return;
        channel = static_cast<uint32_t>(found);
        break;
    }

    case STATIC_LINE:
    case STATIC_BEGIN_FRAME:
    case STATIC_END_FRAME:
    {
        // a view that appears through output is announced squelched; the squelch is looked up under the find result
        const int32_t found = findStaticView(name);
        if (found == -1)
        {
            channel = registerStaticView(name);
            send(NEW_STATIC, name.c_str());
            send(STATIC_SQUELCH, name.c_str());
        }
        else
            channel = static_cast<uint32_t>(found);
        if ((*ms_squelchedStatic)[static_cast<uint32_t>(found)])
            return;
        break;
    }

    default:   // the input keys and REQUEST_ALL_CHANNELS: channel 0, whatever text is in the buffer
        break;
    }

    if (payloadLength == 0)
        payloadLength = static_cast<uint32_t>(std::strlen(ms_varArgs_buffer) + 1);

    ms_buffer[0] = static_cast<char>(type);
    std::memcpy(ms_buffer + kTypeBytes, &channel, sizeof(channel));
    std::memcpy(ms_buffer + kTypeBytes + sizeof(channel), &payloadLength, sizeof(payloadLength));
    std::memcpy(ms_buffer + kHeaderBytes, ms_varArgs_buffer, payloadLength);
    ms_sendFunction(ms_buffer, static_cast<uint32_t>(kHeaderBytes) + payloadLength);
    ms_varArgs_buffer[0] = '\0';
}

int32_t RemoteDebug::findStream(const std::string &name)
{
    return numberOf(*ms_streams, name);
}

int32_t RemoteDebug::findStaticView(const std::string &name)
{
    return numberOf(*ms_staticViews, name);
}

int32_t RemoteDebug::findVariable(const std::string &name)
{
    return numberOf(*ms_variables, name);
}

// formats into the payload buffer; a truncated text ends in "+"
void RemoteDebug::vprintf(const char *format, va_list va)
{
    const int written = _vsnprintf(ms_varArgs_buffer, sizeof(ms_varArgs_buffer), format, va);
    if (written >= 0)
        return;
    ms_varArgs_buffer[sizeof(ms_varArgs_buffer) - 2] = '+';
    ms_varArgs_buffer[sizeof(ms_varArgs_buffer) - 1] = '\0';
}

void RemoteDebug::translateVarArgs(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    vprintf(format, arguments);
    va_end(arguments);
}

bool RemoteDebug::isInstalled()
{
    return ms_installed;
}

bool RemoteDebug::isOpened()
{
    return ms_opened;
}

int RemoteDebug::getNumberOfStreams()
{
    return ms_streams != nullptr ? static_cast<int>(ms_streams->size()) : 0;
}

int RemoteDebug::getNumberOfVariables()
{
    return ms_variables != nullptr ? static_cast<int>(ms_variables->size()) : 0;
}

int RemoteDebug::getNumberOfStaticViews()
{
    return ms_staticViews != nullptr ? static_cast<int>(ms_staticViews->size()) : 0;
}

bool RemoteDebug::isStreamSquelched(uint32_t number)
{
    const Squelches::const_iterator found = ms_squelchedStream->find(number);
    return found != ms_squelchedStream->end() && found->second;
}

bool RemoteDebug::isStaticSquelched(uint32_t number)
{
    const Squelches::const_iterator found = ms_squelchedStatic->find(number);
    return found != ms_squelchedStatic->end() && found->second;
}

const char *RemoteDebug::getVarArgsBuffer()
{
    return ms_varArgs_buffer;
}

RemoteDebug::Variable *RemoteDebug::getVariable(uint32_t number)
{
    const VariableValueMap::const_iterator found = ms_variableValues->find(number);
    return found != ms_variableValues->end() ? found->second : nullptr;
}

// ======================================================================
// RemoteDebugClient: the tool side

void RemoteDebugClient::install(RemoveFunction rf, OpenFunction of, CloseFunction cf, SendFunction sf, IsReadyFunction irf, NewStreamFunction ncf,
                                StreamMessageFunction cmf, NewVariableFunction nvf, VariableValueFunction vvf, VariableTypeFunction vtf,
                                BeginFrameFunction bff, EndFrameFunction eff, NewStaticViewFunction nsvf, LineFunction lf)
{
    RemoteDebug::install(rf, of, cf, sf, irf);
    ms_newStreamFunction = ncf;
    ms_streamMessageFunction = cmf;
    ms_newVariableFunction = nvf;
    ms_variableValueFunction = vvf;
    ms_variableTypeFunction = vtf;
    ms_beginFrameFunction = bff;
    ms_endFrameFunction = eff;
    ms_newStaticViewFunction = nsvf;
    ms_lineFunction = lf;
}

// definitions are only taken for numbers not seen yet; output goes to the installed callbacks
void RemoteDebugClient::receive(const unsigned char *const message, const uint32_t)
{
    const MESSAGE_TYPE type = static_cast<MESSAGE_TYPE>(static_cast<signed char>(message[0]));
    const uint32_t channel = channelOf(message);
    switch (type)
    {
    case STREAM:
    case STATIC_LINE:
    case NEW_STATIC:
    case NEW_STREAM:
    case VARIABLE_TYPE:
    case VARIABLE_VALUE:
    case NEW_VARIABLE:
        copyPayload(ms_buffer, message);
        break;
    default:
        break;
    }

    switch (type)
    {
    case STREAM:
        if (ms_streamMessageFunction != nullptr)
            ms_streamMessageFunction(channel, ms_buffer);
        break;

    case NEW_STREAM:
        if (channel < ms_nextStream)
            return;
        registerStream(std::string(ms_buffer));
        if (ms_newStreamFunction != nullptr)
            ms_newStreamFunction(channel, ms_buffer);
        break;

    case NEW_VARIABLE:
        if (channel < ms_nextVariable)
            return;
        registerVariable(ms_buffer, nullptr, BOOL, false);
        if (ms_newVariableFunction != nullptr)
            ms_newVariableFunction(channel, ms_buffer);
        break;

    case VARIABLE_TYPE:
    {
        const VARIABLE_TYPES announced = static_cast<VARIABLE_TYPES>(std::atoi(ms_buffer));
        if (Variable *const variable = (*ms_variableValues)[channel])
            variable->setType(announced);
        if (ms_variableTypeFunction != nullptr)
            ms_variableTypeFunction(channel, announced);
        break;
    }

    case VARIABLE_VALUE:
        if (Variable *const variable = (*ms_variableValues)[channel])
            variable->setValue(static_cast<void *>(ms_buffer));
        if (ms_variableValueFunction != nullptr)
            ms_variableValueFunction(channel, ms_buffer);
        break;

    case NEW_STATIC:
        if (channel < ms_nextStaticView)
            return;
        registerStaticView(std::string(ms_buffer));
        if (ms_newStaticViewFunction != nullptr)
            ms_newStaticViewFunction(channel, ms_buffer);
        break;

    case STATIC_LINE:
        if (ms_lineFunction != nullptr)
            ms_lineFunction(channel, ms_buffer);
        break;

    case STATIC_BEGIN_FRAME:
        if (ms_beginFrameFunction != nullptr)
            ms_beginFrameFunction(channel);
        break;

    case STATIC_END_FRAME:
        if (ms_endFrameFunction != nullptr)
            ms_endFrameFunction(channel);
        break;

    default:
        break;
    }
}

// the tool forgets every channel when the session ends
void RemoteDebugClient::close()
{
    if (!ms_opened)
        return;
    if (ms_closeFunction != nullptr)
        ms_closeFunction();
    ms_opened = false;

    deleteValues(*ms_streams);
    ms_streams->clear();
    deleteValues(*ms_staticViews);
    ms_staticViews->clear();
    deleteValues(*ms_variables);
    ms_variables->clear();
    deleteValues(*ms_variableValues);
    ms_variableValues->clear();
    ms_squelchedStream->clear();
    ms_squelchedStatic->clear();
    ms_nextStream = 0;
    ms_nextStaticView = 0;
    ms_nextVariable = 0;
}

// ======================================================================
// RemoteDebugServer: the game side

void RemoteDebugServer::install(RemoveFunction rmf, OpenFunction of, CloseFunction cf, SendFunction sf, IsReadyFunction irf)
{
    RemoteDebug::install(rmf, of, cf, sf, irf);
    ms_inputTarget = 0;
}

void RemoteDebugServer::remove()
{
    if (ms_opened)
        close();
    RemoteDebug::remove();
}

void RemoteDebugServer::isReady()
{
    ms_opened = true;
    if (ms_isReadyFunction != nullptr)
        ms_isReadyFunction();
}

void RemoteDebugServer::close()   // the channels stay for the next session
{
    if (ms_closeFunction != nullptr)
        ms_closeFunction();
    ms_opened = false;
}

// squelch switches, variable writes, the input target and its key handlers
void RemoteDebugServer::receive(const unsigned char *const message, const uint32_t)
{
    const MESSAGE_TYPE type = static_cast<MESSAGE_TYPE>(static_cast<signed char>(message[0]));
    const uint32_t channel = channelOf(message);
    switch (type)
    {
    case STREAM:
    case NEW_STREAM:
    case VARIABLE_TYPE:
    case VARIABLE_VALUE:
    case NEW_VARIABLE:
        copyPayload(ms_buffer, message);
        break;
    default:
        break;
    }

    MovementFunctionMap *keyHandlers = nullptr;
    switch (type)
    {
    case STREAM_SQUELCH:
    case STREAM_UNSQUELCH:
        (*ms_squelchedStream)[channel] = type == STREAM_SQUELCH;
        return;

    case STATIC_SQUELCH:
    case STATIC_UNSQUELCH:
        (*ms_squelchedStatic)[channel] = type == STATIC_SQUELCH;
        return;

    case VARIABLE_VALUE:
        if (Variable *const variable = (*ms_variableValues)[channel])
        {
            variable->setValue(static_cast<void *>(ms_buffer));
            variable->pushValue();
        }
        return;

    case REQUEST_ALL_CHANNELS:
        sendAllChannels();
        return;

    case STATIC_INPUT_TARGET:
        ms_inputTarget = channel;
        return;

    case STATIC_UP:
        keyHandlers = ms_upFunctionMap;
        break;
    case STATIC_DOWN:
        keyHandlers = ms_downFunctionMap;
        break;
    case STATIC_LEFT:
        keyHandlers = ms_leftFunctionMap;
        break;
    case STATIC_RIGHT:
        keyHandlers = ms_rightFunctionMap;
        break;
    case STATIC_ENTER:
        keyHandlers = ms_enterFunctionMap;
        break;

    default:
        return;
    }

    UpFunction const handler = (*keyHandlers)[ms_inputTarget];
    if (handler != nullptr)
        handler();
}

// every stream, every variable (definition, type, value) and every static view
void RemoteDebugServer::sendAllChannels()
{
    for (const ChannelMap::value_type &entry : *ms_streams)
        send(NEW_STREAM, entry.second->name().c_str());
    for (const ChannelMap::value_type &entry : *ms_variables)
    {
        const char *const name = entry.second->name().c_str();
        send(NEW_VARIABLE, name);
        send(VARIABLE_TYPE, name);
        send(VARIABLE_VALUE, name);
    }
    for (const ChannelMap::value_type &entry : *ms_staticViews)
        send(NEW_STATIC, entry.second->name().c_str());
}

uint32_t RemoteDebugServer::getInputTarget()
{
    return ms_inputTarget;
}
