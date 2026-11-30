// AsynchronousLoader.cpp -- see AsynchronousLoader.h.
// The file calls go through AsynchronousLoader::FileSystem (the loader is shared by the bound and the client file library); everything
// else follows the original function by function.
#include "AsynchronousLoader.h"
#include "../ConfigSharedFile.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include <cstring>
#include <deque>
#include <map>
#include <vector>

namespace
{
    struct ExtensionFunctions
    {
        char                                *extension;
        AsynchronousLoader::FetchFunction    fetchFunction;
        AsynchronousLoader::ReleaseFunction  releaseFunction;
    };

    // lives inside the NAME chunk: {alreadyCached, extensionFunctionsIndex, fileName...}
    struct FileRecord
    {
        signed char alreadyCached;
        signed char extensionFunctionsIndex;
        char        fileName[2];
    };
    typedef std::vector<FileRecord *> FileRecordList;

    // 12 bytes in the original: {FileRecord *, AbstractFile *, resource}
    struct CachedFile
    {
        FileRecord *fileRecord;
        void       *file;
        const void *resource;
    };
    typedef std::vector<CachedFile> CachedFiles;

    // the 0x10 byte block of the request pool: {fileRecordList, callback, data, cachedFiles}
    struct Request
    {
        FileRecordList                 *fileRecordList;
        AsynchronousLoader::Callback    callback;
        void                           *data;
        CachedFiles                    *cachedFiles;
    };

    // the bytes are compared unsigned, two at a time, until they differ or end -- strcmp order
    struct FileMapLess { bool operator()(const char *a, const char *b) const { return std::strcmp(a, b) < 0; } };
    typedef std::map<const char *, FileRecordList *, FileMapLess> FileMap;

    const AsynchronousLoader::FileSystem *s_fileSystem;           // the binding (reconstruction)
    bool                              s_installed;
    int                               s_enabled;
    int                               s_numberOfCachedBytes;
    int                               s_numberOfPostponedRequests;
    const int                         kPostponeThreshold = 0x800000;
    HANDLE                            s_threadHandle;              // the original's ThreadHandle of runNamedThread
    SfSemaphore                       s_eventsPending;
    SfMutex                           s_mutex;
    std::deque<Request *>             s_pendingRequests;           // the file thread pops its front
    std::deque<Request *>             s_completedRequests;         // processCallbacks pops its front
    char                             *s_fileData;
    FileMap                           s_fileMap;
    std::vector<ExtensionFunctions>   s_extensionFunctions;
    std::vector<CachedFiles *>        s_cachedFilesPool;
    MemoryBlockManager               *s_requestMemoryBlockManager;

    // reconstruction-only counters (diagnostics); s_filesRead is written under s_mutex
    int s_requestsSubmitted;
    int s_callbacksRun;
    int s_requestsCancelled;
    int s_filesRead;

    void submitRequest(Request *request)
    {
        s_mutex.enter();
        s_pendingRequests.push_back(request);
        s_mutex.leave();
        s_eventsPending.signal(1);
    }

    DWORD WINAPI threadRoutine(LPVOID)
    {
        PerThreadData::threadInstall();   // Thread::threadFunc does this around the function of runNamedThread
        for (;;)
        {
            bool postpone;
            Request *request;
            FileRecordList *fileRecordList;
            do
            {
                s_eventsPending.wait();
                postpone = false;
                s_mutex.enter();
                request = s_pendingRequests.front();
                fileRecordList = request->fileRecordList;
                if (fileRecordList && s_numberOfCachedBytes > kPostponeThreshold)
                {
                    ++s_numberOfPostponedRequests;
                    postpone = true;
                }
                s_mutex.leave();
            } while (postpone);

            int bytes = 0;
            int filesRead = 0;
            if (fileRecordList && request->callback)
            {
                for (FileRecordList::const_iterator j = fileRecordList->begin(); j != fileRecordList->end(); ++j)
                {
                    FileRecord *fileRecord = *j;
                    CachedFile cachedFile = { fileRecord, nullptr, nullptr };
                    if (fileRecord->alreadyCached != 0)
                        continue;
                    const ExtensionFunctions &functions = s_extensionFunctions[static_cast<size_t>(fileRecord->extensionFunctionsIndex)];
                    if (functions.fetchFunction)
                        cachedFile.resource = functions.fetchFunction(fileRecord->fileName);
                    if (!cachedFile.resource)
                    {
                        int fileBytes = 0;
                        cachedFile.file = s_fileSystem->openFile(fileRecord->fileName, fileBytes);   // TreeFile::open(name, 0, true) + MemoryFile
                        if (cachedFile.file)
                        {
                            bytes += fileBytes;
                            ++filesRead;
                            if (functions.fetchFunction)
                            {
                                s_mutex.enter();
                                fileRecord->alreadyCached = 1;
                                s_mutex.leave();
                            }
                        }
                    }
                    if (cachedFile.file || cachedFile.resource)
                    {
                        if (!request->cachedFiles)
                        {
                            s_mutex.enter();
                            if (!s_cachedFilesPool.empty())
                            {
                                request->cachedFiles = s_cachedFilesPool.back();
                                s_cachedFilesPool.pop_back();
                            }
                            s_mutex.leave();
                            if (!request->cachedFiles)
                                request->cachedFiles = new CachedFiles;
                        }
                        request->cachedFiles->push_back(cachedFile);
                    }
                }
            }

            s_mutex.enter();
            s_pendingRequests.pop_front();
            s_completedRequests.push_back(request);
            s_numberOfCachedBytes += bytes;
            s_filesRead += filesRead;
            s_mutex.leave();
            if (!fileRecordList)
                break;   // a request without files is the quit signal
        }
        PerThreadData::threadRemove();
        return 0;
    }
}

void AsynchronousLoader::setFileSystem(const FileSystem *fileSystem) { s_fileSystem = fileSystem; }
const AsynchronousLoader::FileSystem *AsynchronousLoader::getFileSystem() { return s_fileSystem; }

// { -2, -1, 0 (default), 1, 2 } -> ePriority { 0, 1, 2, 3, 4 } -> { -15, -2, 0, 2, 15 }
int AsynchronousLoader::getThreadPriorityForConfigValue(int configPriority)
{
    static const int priorities[5] = { THREAD_PRIORITY_IDLE, THREAD_PRIORITY_LOWEST, THREAD_PRIORITY_NORMAL, THREAD_PRIORITY_HIGHEST, THREAD_PRIORITY_TIME_CRITICAL };
    int index;
    switch (configPriority)
    {
        case -2: index = 0; break;
        case -1: index = 1; break;
        case 1: index = 3; break;
        case 2: index = 4; break;
        default: index = 2; break;
    }
    return priorities[index];
}

void AsynchronousLoader::install(const char *fileName)
{
    if (!ConfigSharedFile::getEnableAsynchronousLoader())
        return;
    DataFile dataFile;
    if (!s_fileSystem || !s_fileSystem->readDataFile(fileName, dataFile))
    {
        s_installed = false;
        return;
    }
    ExitChain::add(&AsynchronousLoader::shutdown, "AsynchronousLoader::remove", 0, false);

    // NAME: the string pool (allocation)
    const size_t poolSize = dataFile.names.size();
    s_fileData = static_cast<char *>(sfAlloc(poolSize));
    if (poolSize)
        std::memcpy(s_fileData, dataFile.names.data(), poolSize);

    // EXTN
    s_extensionFunctions.reserve(dataFile.extensionOffsets.size());
    for (size_t i = 0; i < dataFile.extensionOffsets.size(); ++i)
    {
        ExtensionFunctions functions;
        functions.extension = s_fileData + dataFile.extensionOffsets[i];
        // the data sometimes points at the whole file name instead of just the extension
        char *dot = std::strrchr(functions.extension, '.');
        if (dot)
            functions.extension = dot + 1;
        functions.fetchFunction = nullptr;
        functions.releaseFunction = nullptr;
        s_extensionFunctions.push_back(functions);
    }

    // LOAD: one record list per entry, keyed by the name of its first record (first insertion wins)
    for (size_t i = 0; i < dataFile.fileRecordLists.size(); ++i)
    {
        const std::vector<int> &offsets = dataFile.fileRecordLists[i];
        FileRecordList *list = new FileRecordList;
        list->reserve(offsets.size());
        for (size_t j = 0; j < offsets.size(); ++j)
            list->push_back(reinterpret_cast<FileRecord *>(s_fileData + offsets[j]));
        // the original reads the first record of the list unconditionally (an empty list would read past the vector); a list without records
        // is not entered (none of the data files has one)
        if (list->empty() || !s_fileMap.insert(std::make_pair(static_cast<const char *>(list->front()->fileName), list)).second)
            delete list;
    }

    s_requestMemoryBlockManager = new MemoryBlockManager("AsynchronousLoader::Request", true, memoryBlockElementSize<Request>(0x10), 0, 0, 0);
#if !defined(_DEBUG)
    SWG_ORIGINAL_LAYOUT(sizeof(Request) <= 0x10, "pool element 0x10 holds an AsynchronousLoader request");
#endif
    s_threadHandle = CreateThread(nullptr, 0, &threadRoutine, nullptr, 0, nullptr);   // runNamedThread("AsynchronousLoader")
    SetThreadPriority(s_threadHandle, getThreadPriorityForConfigValue(ConfigSharedFile::getAsynchronousLoaderPriority()));
    s_installed = true;
    s_enabled = 0;
    s_requestsSubmitted = 0;
    s_callbacksRun = 0;
    s_requestsCancelled = 0;
    s_filesRead = 0;
}

// submit an empty (quit) request, pump callbacks until everything drained, join, free the tables.
// The original leaves the installed flag and the extension table as they are (it only runs at exit); the reconstruction clears both
// so that a test can install the loader again.
void AsynchronousLoader::shutdown()
{
    if (!s_requestMemoryBlockManager)
        return;   // not installed / already shut down (the exit chain entry may run after an explicit call)
    Request *request = static_cast<Request *>(s_requestMemoryBlockManager->allocate(false));
    request->fileRecordList = nullptr;
    request->callback = nullptr;
    request->data = nullptr;
    request->cachedFiles = nullptr;
    submitRequest(request);
    // smoothPlay: the drain below runs every remaining callback each pass, as the original does; a time budget left by the last frame of play would
    // stretch the exit by one 250 ms sleep per budget's worth of callbacks
    setCallbackTimeBudget(0.0);

    bool empty = false;
    while (!empty)
    {
        Sleep(250);   // Os::sleep(250)
        processCallbacks();
        s_mutex.enter();
        empty = s_pendingRequests.empty() && s_completedRequests.empty();
        s_mutex.leave();
    }
    WaitForSingleObject(s_threadHandle, INFINITE);   // Thread::wait
    CloseHandle(s_threadHandle);
    s_threadHandle = nullptr;

    sfFree(s_fileData);
    s_fileData = nullptr;
    for (FileMap::iterator i = s_fileMap.begin(); i != s_fileMap.end(); ++i)
        delete i->second;
    s_fileMap.clear();
    for (size_t j = 0; j < s_cachedFilesPool.size(); ++j)
        delete s_cachedFilesPool[j];
    s_cachedFilesPool.clear();
    delete s_requestMemoryBlockManager;
    s_requestMemoryBlockManager = nullptr;
    s_extensionFunctions.clear();
    s_installed = false;
}

bool AsynchronousLoader::isInstalled() { return s_installed; }
bool AsynchronousLoader::isEnabled() { return s_installed && s_enabled == 0; }
bool AsynchronousLoader::isIdle()
{
    s_mutex.enter();
    const bool idle = s_pendingRequests.empty() && s_completedRequests.empty();
    s_mutex.leave();
    return idle;
}
void AsynchronousLoader::disable() { --s_enabled; }
void AsynchronousLoader::enable() { ++s_enabled; }
int AsynchronousLoader::getNumberOfCachedBytes() { return s_numberOfCachedBytes; }
int AsynchronousLoader::getNumberOfPostponedRequests() { return s_numberOfPostponedRequests; }
int AsynchronousLoader::getNumberOfFileRecordLists() { return static_cast<int>(s_fileMap.size()); }
int AsynchronousLoader::getNumberOfExtensions() { return static_cast<int>(s_extensionFunctions.size()); }
int AsynchronousLoader::getNumberOfRequestsSubmitted() { return s_requestsSubmitted; }
int AsynchronousLoader::getNumberOfCallbacksRun() { return s_callbacksRun; }
int AsynchronousLoader::getNumberOfRequestsCancelled() { return s_requestsCancelled; }
int AsynchronousLoader::getEnabledCounter() { return s_enabled; }
int AsynchronousLoader::getNumberOfFilesRead()
{
    s_mutex.enter();
    const int filesRead = s_filesRead;
    s_mutex.leave();
    return filesRead;
}

const char *AsynchronousLoader::getExtension(int index)
{
    if (index < 0 || index >= static_cast<int>(s_extensionFunctions.size()))
        return nullptr;
    return s_extensionFunctions[static_cast<size_t>(index)].extension;
}

bool AsynchronousLoader::isFileNameLess(const char *a, const char *b) { return FileMapLess()(a, b); }

bool AsynchronousLoader::isExtensionBound(const char *extension)
{
    for (size_t i = 0; i < s_extensionFunctions.size(); ++i)
        if (std::strcmp(s_extensionFunctions[i].extension, extension) == 0)
            return s_extensionFunctions[i].fetchFunction != nullptr;
    return false;
}

// the first extension entry with this name gets the functions
void AsynchronousLoader::bindFetchReleaseFunctions(const char *extension, FetchFunction fetchFunction, ReleaseFunction releaseFunction)
{
    for (size_t i = 0; i < s_extensionFunctions.size(); ++i)
    {
        if (std::strcmp(s_extensionFunctions[i].extension, extension) == 0)
        {
            s_extensionFunctions[i].fetchFunction = fetchFunction;
            s_extensionFunctions[i].releaseFunction = releaseFunction;
            return;
        }
    }
}

// a known file queues a request; otherwise the callback runs immediately
void AsynchronousLoader::add(const char *fileName, Callback callback, void *data)
{
    // the file map is empty without an install, so the original calls back at once; without a file system binding there is no fixUpFileName to call
    if (!s_fileSystem || s_fileMap.empty())
    {
        callback(data);
        return;
    }
    char buffer[512];
    s_fileSystem->fixUpFileName(fileName, buffer);   // TreeFile::fixUpFileName
    FileMap::const_iterator i = s_fileMap.find(buffer);
    if (i == s_fileMap.end())
    {
        callback(data);
        return;
    }
    Request *request = static_cast<Request *>(s_requestMemoryBlockManager->allocate(false));
    request->fileRecordList = i->second;
    request->callback = callback;
    request->data = data;
    request->cachedFiles = nullptr;
    ++s_requestsSubmitted;
    submitRequest(request);
}

// cancel the callbacks of matching pending and completed requests
void AsynchronousLoader::remove(Callback callback, void *data)
{
    s_mutex.enter();
    for (size_t i = 0; i < s_pendingRequests.size(); ++i)
        if (s_pendingRequests[i]->callback == callback && s_pendingRequests[i]->data == data)
        {
            s_pendingRequests[i]->callback = nullptr;
            s_pendingRequests[i]->data = nullptr;
        }
    for (size_t i = 0; i < s_completedRequests.size(); ++i)
        if (s_completedRequests[i]->callback == callback && s_completedRequests[i]->data == data)
        {
            s_completedRequests[i]->callback = nullptr;
            s_completedRequests[i]->data = nullptr;
        }
    s_mutex.leave();
}

// New code, no counterpart in the original ([ClientImprovements] smoothPlay): the time budget of processCallbacks (0: none, the original's behaviour)
namespace
{
    double s_callbackTimeBudgetMs = 0.0;
    int s_budgetStops = 0;

    double millisecondsNow()
    {
        LARGE_INTEGER counter, frequency;
        QueryPerformanceCounter(&counter);
        QueryPerformanceFrequency(&frequency);
        return static_cast<double>(counter.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
    }
}

void AsynchronousLoader::setCallbackTimeBudget(double milliseconds) { s_callbackTimeBudgetMs = milliseconds > 0.0 ? milliseconds : 0.0; }
double AsynchronousLoader::getCallbackTimeBudget() { return s_callbackTimeBudgetMs; }
int AsynchronousLoader::getNumberOfBudgetStops() { return s_budgetStops; }

void AsynchronousLoader::processCallbacks()
{
    int callbacksAllowed = ConfigSharedFile::getAsynchronousLoaderCallbacksPerFrame();
    // smoothPlay: the time budget; never read when the budget is 0 (the original's behaviour)
    const double budgetMs = s_callbackTimeBudgetMs;
    const double budgetStart = budgetMs > 0.0 ? millisecondsNow() : 0.0;
    s_mutex.enter();
    while (!s_completedRequests.empty())
    {
        Request *request = s_completedRequests.front();
        s_completedRequests.pop_front();
        s_mutex.leave();

        int bytes = 0;
        if (request->callback)
        {
            if (request->cachedFiles)
            {
                for (size_t i = 0; i < request->cachedFiles->size(); ++i)
                {
                    CachedFile &cachedFile = (*request->cachedFiles)[i];
                    if (cachedFile.file)
                    {
                        bytes += s_fileSystem->getFileBytes(cachedFile.file);
                        s_fileSystem->addCachedFile(cachedFile.fileRecord->fileName, cachedFile.file);   // TreeFile::addCachedFile
                        cachedFile.file = nullptr;
                    }
                }
            }
            request->callback(request->data);
            ++s_callbacksRun;
            s_fileSystem->clearCachedFiles();                                                             // TreeFile::clearCachedFiles
        }
        else if (request->fileRecordList)
            ++s_requestsCancelled;                                                                        // remove() took its callback (diagnostics)

        if (request->cachedFiles)
        {
            for (size_t i = 0; i < request->cachedFiles->size(); ++i)
            {
                CachedFile &cachedFile = (*request->cachedFiles)[i];
                s_mutex.enter();
                cachedFile.fileRecord->alreadyCached = 0;
                s_mutex.leave();
                if (cachedFile.file)
                {
                    bytes += s_fileSystem->getFileBytes(cachedFile.file);
                    s_fileSystem->destroyFile(cachedFile.file);
                    cachedFile.file = nullptr;
                }
                if (cachedFile.resource)
                {
                    s_extensionFunctions[static_cast<size_t>(cachedFile.fileRecord->extensionFunctionsIndex)].releaseFunction(cachedFile.resource);
                    cachedFile.resource = nullptr;
                }
            }
            request->cachedFiles->clear();
            s_mutex.enter();
            s_cachedFilesPool.push_back(request->cachedFiles);
            request->cachedFiles = nullptr;
            s_mutex.leave();
        }

        s_mutex.enter();
        s_numberOfCachedBytes -= bytes;
        s_mutex.leave();
        s_requestMemoryBlockManager->free(request);
        if (callbacksAllowed != 0 && --callbacksAllowed == 0)
        {
            s_mutex.enter();
            break;
        }
        if (budgetMs > 0.0 && millisecondsNow() - budgetStart >= budgetMs)
        {
            s_mutex.enter();
            if (!s_completedRequests.empty())
                ++s_budgetStops;
            break;
        }
        s_mutex.enter();
    }
    s_mutex.leave();

    s_mutex.enter();
    int postponed = s_numberOfPostponedRequests;
    s_numberOfPostponedRequests = 0;
    s_mutex.leave();
    while (postponed--)
        s_eventsPending.signal(1);
}
