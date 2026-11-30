// CrashTestSwitch.h -- TEST ONLY (not part of the original client): `SwgClient_r --crash-test <kind>` faults on purpose right after the crash capture is
// installed, so that tests/w10j_04 can check in a child process that every kind of process death leaves its record in the log.
//   kind                 what it does                                          exit code
//   access-violation     writes through a null pointer                         0xC0000005
//   divide-by-zero       integer division by zero                              0xC0000094
//   stack-overflow       unbounded recursion                                   0xC00000FD
//   terminate            std::terminate()                                      CrashCapture::kExitTerminate
//   uncaught-exception   throw std::runtime_error out of WinMain               0xE06D7363 (the unhandled exception filter sees the MSVC C++ exception)
//   invalid-parameter    strcpy_s(nullptr, 0, ...) (CRT invalid parameter)     CrashCapture::kExitInvalidParameter
//   purecall             _purecall()                                           CrashCapture::kExitPureCall
//   abort                abort()                                               CrashCapture::kExitAbort
//   fatal                Fatal("...") (the client's Fatal ends the process)    8 (DllExportBridge::fatal -> TerminateProcess(8))
//   exit-127             ExitProcess(127)                                      127
//   crt-exit-127         exit(127) (the CRT path to ExitProcess)               127
#ifndef SWG_SWGCLIENT_CRASHTESTSWITCH_H
#define SWG_SWGCLIENT_CRASHTESTSWITCH_H

#include <string>

namespace CrashTestSwitch
{
    bool isKnownKind(std::string const &kind);
    void trigger(std::string const &kind);   // does not return for a known kind
}

#endif
