// PerThreadData.h -- per-thread TLS block holding the ExitChain state.
#ifndef SWG_FOUNDATION_PERTHREADDATA_H
#define SWG_FOUNDATION_PERTHREADDATA_H

#include <cstdint>
#include "LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Gate
{
public:
    explicit Gate(bool openInitially);   // CreateEvent(NULL, manual-reset=TRUE, initial=openInitially, NULL)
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

SWG_ORIGINAL_LAYOUT(sizeof(PerThreadData) == 0x10, "PerThreadData is 0x10 bytes in SwgClient_r (operator new(0x10))");

#endif
