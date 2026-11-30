// Thread.cpp -- see Thread.h.
#include "Thread.h"

#include "ExitChain.h"
#include "Os.h"
#include "PerThreadData.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <process.h>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    void defaultSetThreadName(uint32_t id, const char *name) { Os::setThreadName(id, name); }
    void defaultThreadInstall() { PerThreadData::threadInstall(); }
    void defaultThreadRemove() { PerThreadData::threadRemove(); }

    const Thread::Platform kDefaultPlatform = { &defaultSetThreadName, &defaultThreadInstall, &defaultThreadRemove };
    const Thread::Platform *s_platform = &kDefaultPlatform;

    // THREAD_PRIORITY_IDLE, LOWEST, NORMAL, HIGHEST, TIME_CRITICAL
    const int kPriorities[5] = { THREAD_PRIORITY_IDLE, THREAD_PRIORITY_LOWEST, THREAD_PRIORITY_NORMAL, THREAD_PRIORITY_HIGHEST,
                                 THREAD_PRIORITY_TIME_CRITICAL };

    // The object that stands for the process's first thread.
    class MainThread : public Thread
    {
    public:
        explicit MainThread(const std::string &name) : Thread(name) {}
        void run() override {}
    private:
        MainThread(const MainThread &);
        MainThread &operator=(const MainThread &);
    };
}

int Thread::implindex_ = 0;
Thread *Thread::mainThread_ = nullptr;

const Thread::Platform *Thread::setPlatform(const Platform *platform)
{
    const Platform *previous = s_platform;
    s_platform = platform ? platform : &kDefaultPlatform;
    return previous;
}

void Thread::install()
{
    implindex_ = static_cast<int>(TlsAlloc());
    mainThread_ = new MainThread(std::string("Main"));
    mainThread_->attach();
    ExitChain::add(&Thread::remove, "Thread::remove", 0, false);
    // Mutex::install and RecursiveMutex::install: empty functions in this build
}

void Thread::remove()
{
    if (mainThread_)
        delete mainThread_;   // the original calls the deleting destructor directly: it does not look at the reference count
    TlsFree(static_cast<DWORD>(implindex_));
    // Mutex::remove and RecursiveMutex::remove: empty functions in this build
    mainThread_ = nullptr;
}

// The original stores only refcount, name and the vtable: handle and id keep whatever the allocator returned until start() / attach();
// they are zeroed here so that destroying a thread that never ran closes no stray handle.
Thread::Thread() : handle_(nullptr), id_(0), refcount_(1), name_(new std::string)
{
}

// handle and id: see Thread
Thread::Thread(const std::string &name) : handle_(nullptr), id_(0), refcount_(1), name_(new std::string(name))
{
}

Thread::~Thread()
{
    CloseHandle(static_cast<HANDLE>(handle_));
    delete name_;
}

void Thread::start()
{
    handle_ = reinterpret_cast<void *>(_beginthreadex(nullptr, 0, &Thread::threadFunc, this, 0, &id_));
}

void Thread::attach()
{
    id_ = GetCurrentThreadId();
    HANDLE process = GetCurrentProcess();
    HANDLE duplicate = nullptr;
    DuplicateHandle(process, GetCurrentThread(), process, &duplicate, 0, FALSE, DUPLICATE_SAME_ACCESS);
    handle_ = duplicate;
    TlsSetValue(static_cast<DWORD>(implindex_), this);
    s_platform->setThreadName(id_, name_->c_str());
}

unsigned __stdcall Thread::threadFunc(void *data)
{
    Thread *thread = static_cast<Thread *>(data);
    TlsSetValue(static_cast<DWORD>(implindex_), thread);
    s_platform->setThreadName(thread->id_, thread->name_->c_str());
    s_platform->threadInstall();
    thread->run();
    s_platform->threadRemove();
    thread->kill();
    return 0;
}

void Thread::kill()
{
    void *currentThreadHandle = getCurrentThread()->handle_;
    deref();
    if (this == getCurrentThread())
        _endthreadex(1);
    else
        TerminateThread(static_cast<HANDLE>(currentThreadHandle), 1);
}

void Thread::wait()
{
    WaitForSingleObject(static_cast<HANDLE>(handle_), INFINITE);
}

bool Thread::done()
{
    return WaitForSingleObject(static_cast<HANDLE>(handle_), 0) == WAIT_OBJECT_0;
}

void Thread::setName(const std::string &name)
{
    *name_ = name;
    s_platform->setThreadName(id_, name_->c_str());
}

void Thread::setPriority(ePriority priority)
{
    SetThreadPriority(static_cast<HANDLE>(handle_), kPriorities[priority]);
}

void Thread::suspend() { SuspendThread(static_cast<HANDLE>(handle_)); }
void Thread::resume() { ResumeThread(static_cast<HANDLE>(handle_)); }
const std::string &Thread::getName() const { return *name_; }

Thread *Thread::getCurrentThread() { return static_cast<Thread *>(TlsGetValue(static_cast<DWORD>(implindex_))); }
Thread *Thread::getMainThread() { return mainThread_; }

void Thread::ref() { InterlockedIncrement(&refcount_); }

void Thread::deref()
{
    if (InterlockedDecrement(&refcount_) == 0)
        delete this;
}

// inlined constructor: Thread::Thread then the function pointer at +0x14
FuncPtrThreadZero::FuncPtrThreadZero(Function function) : Thread(), function_(function)
{
}

FuncPtrThreadZero::FuncPtrThreadZero(const std::string &name, Function function) : Thread(name), function_(function)
{
}

// ---- binary layout (x86): see the header comment ----
SWG_ORIGINAL_LAYOUT(sizeof(void *) == 4, "x86 layout");
std::size_t ThreadLayoutProbe::sizeofThread() { return sizeof(Thread); }
std::size_t ThreadLayoutProbe::sizeofFuncPtrThreadZero() { return sizeof(FuncPtrThreadZero); }
std::size_t ThreadLayoutProbe::offsetHandle() { return offsetof(Thread, handle_); }
std::size_t ThreadLayoutProbe::offsetId() { return offsetof(Thread, id_); }
std::size_t ThreadLayoutProbe::offsetRefcount() { return offsetof(Thread, refcount_); }
std::size_t ThreadLayoutProbe::offsetName() { return offsetof(Thread, name_); }
std::size_t ThreadLayoutProbe::offsetFunction() { return offsetof(FuncPtrThreadZero, function_); }
