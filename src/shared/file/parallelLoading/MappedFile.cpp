// MappedFile.cpp -- see MappedFile.h (improvement, no original counterpart).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "MappedFile.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <vector>

namespace
{
    const uint64_t kWindow = 4u << 20;     // the stride of the cached views
    const uint64_t kOverlap = 1u << 20;    // each cached view is mapped this much longer: a read of up to 1 MB that starts in a window ends in it
    const size_t kPrefetchFrom = 256u << 10;

    struct View
    {
        const MappedFile *owner;
        uint64_t start;
        size_t length;
        uint8_t *base;
        int references;
        uint64_t lastUse;
    };

    struct ViewCache
    {
        std::mutex lock;
        std::vector<View *> views;
        size_t mappedBytes = 0;
        size_t budget = 96u << 20;
        uint64_t clock = 0;
        MappedFile::Statistics statistics = {};
    };

    // never destroyed: an archive closed during the exit of the process may still purge its views
    ViewCache &viewCache()
    {
        static ViewCache *const cache = new ViewCache;
        return *cache;
    }

    DWORD allocationGranularity()
    {
        static const DWORD granularity = []() {
            SYSTEM_INFO info;
            GetSystemInfo(&info);
            return info.dwAllocationGranularity ? info.dwAllocationGranularity : 65536u;
        }();
        return granularity;
    }

    typedef BOOL(WINAPI *PrefetchVirtualMemoryFunction)(HANDLE, ULONG_PTR, PWIN32_MEMORY_RANGE_ENTRY, ULONG);
    PrefetchVirtualMemoryFunction prefetchVirtualMemory()
    {
        static const PrefetchVirtualMemoryFunction function =
            reinterpret_cast<PrefetchVirtualMemoryFunction>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "PrefetchVirtualMemory")));
        return function;
    }

    // 1 the function returned true, 0 it returned false, -1 a read error of the mapped file (EXCEPTION_IN_PAGE_ERROR); no object of this function needs unwinding
    int guardedAccess(MappedFile::AccessFunction function, const uint8_t *data, size_t length, void *context)
    {
        __try
        {
            return function(data, length, context) ? 1 : 0;
        }
        __except (GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            return -1;
        }
    }

    bool copyOut(const uint8_t *data, size_t length, void *context)
    {
        if (length)
            std::memcpy(context, data, length);
        return true;
    }

    void hintPages(const uint8_t *data, size_t length)
    {
        if (length < kPrefetchFrom)
            return;
        if (const PrefetchVirtualMemoryFunction function = prefetchVirtualMemory())
        {
            WIN32_MEMORY_RANGE_ENTRY range;
            range.VirtualAddress = const_cast<uint8_t *>(data);
            range.NumberOfBytes = length;
            function(GetCurrentProcess(), 1, &range, 0);
        }
    }

    // under the cache's lock: unmap least recently used views nobody reads until `needed` more bytes fit the budget
    void evictFor(ViewCache &cache, size_t needed)
    {
        while (cache.mappedBytes + needed > cache.budget)
        {
            size_t victim = cache.views.size();
            for (size_t i = 0; i < cache.views.size(); ++i)
                if (cache.views[i]->references == 0 && (victim == cache.views.size() || cache.views[i]->lastUse < cache.views[victim]->lastUse))
                    victim = i;
            if (victim == cache.views.size())
                return;
            View *const view = cache.views[victim];
            UnmapViewOfFile(view->base);
            cache.mappedBytes -= view->length;
            cache.views.erase(cache.views.begin() + static_cast<std::ptrdiff_t>(victim));
            delete view;
            ++cache.statistics.windowsUnmapped;
        }
    }
}

MappedFile::MappedFile() : m_file(INVALID_HANDLE_VALUE), m_mapping(nullptr), m_size(0) {}

MappedFile::~MappedFile()
{
    ViewCache &cache = viewCache();
    {
        std::lock_guard<std::mutex> lock(cache.lock);
        for (size_t i = 0; i < cache.views.size();)
        {
            View *const view = cache.views[i];
            if (view->owner != this)
            {
                ++i;
                continue;
            }
            UnmapViewOfFile(view->base);
            cache.mappedBytes -= view->length;
            cache.views.erase(cache.views.begin() + static_cast<std::ptrdiff_t>(i));
            delete view;
            ++cache.statistics.windowsUnmapped;
        }
    }
    if (m_mapping)
        CloseHandle(static_cast<HANDLE>(m_mapping));
    if (m_file != INVALID_HANDLE_VALUE)
        CloseHandle(static_cast<HANDLE>(m_file));
}

bool MappedFile::open(const std::string &path)
{
    HANDLE file = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0)
    {
        CloseHandle(file);
        return false;
    }
    HANDLE mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (!mapping)
    {
        CloseHandle(file);
        return false;
    }
    m_file = file;
    m_mapping = mapping;
    m_size = static_cast<uint64_t>(size.QuadPart);
    return true;
}

bool MappedFile::access(uint64_t offset, size_t length, AccessFunction function, void *context) const
{
    if (!m_mapping || offset > m_size || length > m_size - offset)
        return false;
    ViewCache &cache = viewCache();
    if (length == 0)
        return function(nullptr, 0, context);

    const uint64_t windowStart = offset / kWindow * kWindow;
    if (offset + length <= windowStart + kWindow + kOverlap)
    {
        View *view = nullptr;
        {
            std::lock_guard<std::mutex> lock(cache.lock);
            ++cache.statistics.accesses;
            for (size_t i = 0; i < cache.views.size(); ++i)
            {
                if (cache.views[i]->owner == this && cache.views[i]->start == windowStart)
                {
                    view = cache.views[i];
                    ++cache.statistics.windowHits;
                    break;
                }
            }
            if (!view)
            {
                const size_t viewLength = static_cast<size_t>(std::min<uint64_t>(kWindow + kOverlap, m_size - windowStart));
                evictFor(cache, viewLength);
                if (cache.mappedBytes + viewLength <= cache.budget)
                {
                    void *const base = MapViewOfFile(static_cast<HANDLE>(m_mapping), FILE_MAP_READ, static_cast<DWORD>(windowStart >> 32),
                                                     static_cast<DWORD>(windowStart & 0xffffffffu), viewLength);
                    if (base)
                    {
                        view = new View{ this, windowStart, viewLength, static_cast<uint8_t *>(base), 0, 0 };
                        cache.views.push_back(view);
                        cache.mappedBytes += viewLength;
                        ++cache.statistics.windowsMapped;
                    }
                }
            }
            if (view)
            {
                ++view->references;
                view->lastUse = ++cache.clock;
            }
        }
        if (view)
        {
            const uint8_t *const data = view->base + (offset - windowStart);
            hintPages(data, length);
            const int result = guardedAccess(function, data, length, context);
            std::lock_guard<std::mutex> lock(cache.lock);
            --view->references;
            if (result < 0)
                ++cache.statistics.failures;
            return result == 1;
        }
    }

    // a read that does not fit a window (or the windows are all in use): a view of its own for this read
    const uint64_t aligned = offset / allocationGranularity() * allocationGranularity();
    const size_t viewLength = static_cast<size_t>(offset - aligned) + length;
    void *const base = MapViewOfFile(static_cast<HANDLE>(m_mapping), FILE_MAP_READ, static_cast<DWORD>(aligned >> 32), static_cast<DWORD>(aligned & 0xffffffffu),
                                     viewLength);
    {
        std::lock_guard<std::mutex> lock(cache.lock);
        ++cache.statistics.privateViews;
        if (!base)
            ++cache.statistics.failures;
    }
    if (!base)
        return false;
    const uint8_t *const data = static_cast<const uint8_t *>(base) + (offset - aligned);
    hintPages(data, length);
    const int result = guardedAccess(function, data, length, context);
    UnmapViewOfFile(base);
    if (result < 0)
    {
        std::lock_guard<std::mutex> lock(cache.lock);
        ++cache.statistics.failures;
    }
    return result == 1;
}

bool MappedFile::read(uint64_t offset, void *destination, size_t length) const
{
    return access(offset, length, &copyOut, destination);
}

void MappedFile::setViewBudget(size_t bytes)
{
    ViewCache &cache = viewCache();
    std::lock_guard<std::mutex> lock(cache.lock);
    cache.budget = std::max<size_t>(bytes, static_cast<size_t>(kWindow + kOverlap));
    evictFor(cache, 0);
}

size_t MappedFile::getViewBudget()
{
    ViewCache &cache = viewCache();
    std::lock_guard<std::mutex> lock(cache.lock);
    return cache.budget;
}

MappedFile::Statistics MappedFile::getStatistics()
{
    ViewCache &cache = viewCache();
    std::lock_guard<std::mutex> lock(cache.lock);
    Statistics statistics = cache.statistics;
    statistics.mappedBytes = cache.mappedBytes;
    return statistics;
}
