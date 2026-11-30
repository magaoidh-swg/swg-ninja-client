// SharedFileSupport.h -- small synchronisation / compression / config helpers the bound sharedFile code needs.
#ifndef SWG_SHAREDFILE_SUPPORT_H
#define SWG_SHAREDFILE_SUPPORT_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <string>

typedef unsigned char byte;

class SfMutex
{
public:
    SfMutex() { InitializeCriticalSection(&m_cs); }
    ~SfMutex() { DeleteCriticalSection(&m_cs); }
    void enter() { EnterCriticalSection(&m_cs); }
    void leave() { LeaveCriticalSection(&m_cs); }
private:
    SfMutex(const SfMutex &);
    SfMutex &operator=(const SfMutex &);
    CRITICAL_SECTION m_cs;
};

// A counting semaphore: signal is ReleaseSemaphore, wait is WaitForSingleObject(INFINITE).
class SfSemaphore
{
public:
    SfSemaphore() : m_handle(CreateSemaphoreA(nullptr, 0, 0x7fffffff, nullptr)) {}
    ~SfSemaphore() { if (m_handle) CloseHandle(m_handle); }
    void signal(int count = 1) { ReleaseSemaphore(m_handle, count, nullptr); }
    void wait() { WaitForSingleObject(m_handle, INFINITE); }
private:
    SfSemaphore(const SfSemaphore &);
    SfSemaphore &operator=(const SfSemaphore &);
    HANDLE m_handle;
};

// Returns the number of bytes produced, or -1 (contract).  dstCapacity is the destination size.
int sfZlibExpand(const void *src, int srcLength, void *dst, int dstCapacity);

// Source of [SharedFile] configuration values (stand-in for the static ConfigFile::getKey* calls).
namespace SharedFileConfig
{
    class Source
    {
    public:
        virtual ~Source() {}
        virtual int         getKeyInt(const char *section, const char *key, int index, int defaultValue) const = 0;
        virtual bool        getKeyBool(const char *section, const char *key, int index, bool defaultValue) const = 0;
        // returns nullptr when the (key, index) pair is not present
        virtual const char *getKeyString(const char *section, const char *key, int index, const char *defaultValue) const = 0;
    };
    void setSource(const Source *source);
    const Source *getSource();
}

// Simple string helpers matching the original's semantics.
// Heap helpers: the original routes these through MemoryManager (allocate / operator new /
// free).  Every buffer the bound code hands out (readEntireFileAndClose, Iff data ...) is allocated
// with sfAlloc and must be released with sfFree.
void *sfAlloc(size_t size);
void  sfFree(void *pointer);
char *sfDuplicateString(const char *source);   // pattern: sfAlloc(strlen+1) copy; nullptr -> nullptr

#endif
