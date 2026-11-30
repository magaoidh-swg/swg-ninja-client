// PerThreadData.h -- per-thread TLS block holding the ExitChain state.
#ifndef SWG_FOUNDATION_PERTHREADDATA_H
#define SWG_FOUNDATION_PERTHREADDATA_H

#include <cstdint>

class Gate
{
public:
    explicit Gate(bool open);   // CreateEvent(NULL, manual-reset=TRUE, initial=open, NULL)
    ~Gate();                    // CloseHandle
    void open();
    void close();
    bool isOpen() const;        // zero-timeout wait
    void wait();                // blocks until the gate is open
private:
    Gate(const Gate &);
    Gate &operator=(const Gate &);
    void *m_event;
};

class PerThreadData
{
public:
    struct ExitChainEntry;   // defined in ExitChain.cpp

    static void install();
    static void remove();
    static void threadInstall();
    static void threadRemove();
    static bool isThreadInstalled();
    static PerThreadData *getData();  // nullptr when not installed for this thread

public:
    bool            m_exitChainRunning;
    bool            m_exitChainFataling;
    ExitChainEntry *m_exitChainFirstEntry;
    uint32_t        m_reserved;
    Gate           *m_gate;
};

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(PerThreadData) == 0x10, "PerThreadData is 0x10 bytes in SwgClient_r (operator new(0x10))");
#endif

#endif
