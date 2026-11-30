// Thread.h -- sharedThread Thread / MainThread / FuncPtrThreadZero.
//
//   SetupSharedThread::install  PerThreadData::install then Thread::install
//   SetupSharedThread::remove  PerThreadData::remove
//   Thread::install  implindex = TlsAlloc; mainThread = new MainThread("Main")
//                                           mainThread->attach; ExitChain::add("Thread::remove", 0, 0); Mutex::install and
//                                           RecursiveMutex::install are `ret` in this build
//   Thread::remove (ExitChain callback)  delete mainThread (virtual deleting dtor, no refcount check)
//                                           TlsFree(implindex); Mutex::remove / RecursiveMutex::remove are `ret`; mainThread = 0
//   MainThread::run (empty)
//   Thread::Thread  refcount = 1, name = new std::string (8 byte buffer, "")
//   Thread::Thread(const std::string &)  refcount = 1, name = new std::string(copy)
//   Thread deleting destructor Thread::~Thread  CloseHandle(handle); delete name
//   Thread::start  handle = _beginthreadex(0, 0, threadFunc, this, 0, &id)
//   Thread::attach  id = GetCurrentThreadId; DuplicateHandle(self, DUPLICATE_SAME_ACCESS); TlsSetValue; Os::setThreadName
//   Thread::threadFunc  TlsSetValue(implindex, t); Os::setThreadName(id, name); PerThreadData::threadInstall
//                                           t->run; PerThreadData::threadRemove; t->kill; return 0
//   Thread::kill  h = getCurrentThread->handle; if (--refcount == 0) delete this
//                                           if (this == getCurrentThread) _endthreadex(1) else TerminateThread(h, 1)
//   Thread::wait  WaitForSingleObject(handle, INFINITE)
//   Thread::setName  *name = new; Os::setThreadName(id, name)
//   Thread::setPriority  SetThreadPriority(handle, priorities[p]); table = { -15, -2, 0, 2, 15 }
//   runThread(func)  new FuncPtrThreadZero(func); handle = ref + start  (TypedThreadHandle<T>(T *))
//   runNamedThread(name, func)  same with the named constructor
//   FuncPtrThreadZero::run  jmp [this + 0x14]
// Object layout (x86, vtable first): +0 vptr  +4 HANDLE handle  +8 uint id  +0xc InterlockedInteger refcount  +0x10 std::string *name
//   FuncPtrThreadZero: sizeof 0x18, +0x14 function pointer;  MainThread: sizeof 0x14.
//   Thread::done  WaitForSingleObject(handle, 0) == WAIT_OBJECT_0 (neg / sbb / inc)
//   Thread::suspend  SuspendThread(handle) Thread::resume  ResumeThread(handle)
//   Thread::getName  return name (the std::string * at +0x10)
//   (nothing in the client calls done / suspend / resume / getName, but the linker kept their code)
#ifndef SWG_SHARED_THREAD_THREAD_H
#define SWG_SHARED_THREAD_THREAD_H

#include <cstddef>
#include <cstdint>
#include <string>

class Thread
{
public:
    enum ePriority { kIdle = 0, kLow = 1, kNormal = 2, kHigh = 3, kCritical = 4 };

    // Platform services Thread calls (Os::setThreadName, PerThreadData::threadInstall / threadRemove).
    // The defaults call the real functions of src/shared/foundation. The seam exists so the tests can record the calls; the original
    // has no such indirection.
    struct Platform
    {
        void (*setThreadName)(uint32_t threadId, const char *name);
        void (*threadInstall)();
        void (*threadRemove)();
    };
    static const Platform *setPlatform(const Platform *platform);   // returns the previous one; nullptr restores the defaults

    static void install();
    static void remove();

    Thread();
    explicit Thread(const std::string &name);

    void kill();
    void wait();
    bool done();
    void setPriority(ePriority priority);
    void suspend();
    void resume();
    const std::string &getName() const;
    void setName(const std::string &name);

    static Thread *getCurrentThread();      // TlsGetValue(implindex), inline in the original
    static Thread *getMainThread();

    virtual ~Thread();
    virtual void run() = 0;

    void start();
    void attach();
    void ref();                             // InterlockedIncrement(refcount)
    void deref();                           // InterlockedDecrement; delete this at zero

    long refCount() const { return refcount_; }
    void *nativeHandle() const { return handle_; }
    unsigned threadId() const { return id_; }

    static unsigned __stdcall threadFunc(void *data);

private:
    Thread(const Thread &);
    Thread &operator=(const Thread &);

    void *handle_;          // +4
    unsigned id_;           // +8
    volatile long refcount_;   // +0xc
    std::string *name_;     // +0x10

    static int implindex_;
    static Thread *mainThread_;

    friend struct ThreadLayoutProbe;
};

// the thread that calls a plain function.
class FuncPtrThreadZero : public Thread
{
public:
    typedef void (*Function)();
    explicit FuncPtrThreadZero(Function function);
    FuncPtrThreadZero(const std::string &name, Function function);
    void run() override { function_(); }
private:
    Function function_;     // +0x14
    friend struct ThreadLayoutProbe;
};

// Test access to the binary layout (offsets are asserted in Thread.cpp).
struct ThreadLayoutProbe
{
    static std::size_t sizeofThread();
    static std::size_t sizeofFuncPtrThreadZero();
    static std::size_t offsetHandle();
    static std::size_t offsetId();
    static std::size_t offsetRefcount();
    static std::size_t offsetName();
    static std::size_t offsetFunction();
};

#endif
