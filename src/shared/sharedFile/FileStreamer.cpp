// FileStreamer.cpp -- see FileStreamer.h.
#include "FileStreamer.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include <cstring>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

// File::read blocks on the per-thread Gate (the wait is WaitForSingleObject(event, INFINITE)).  Gate is a single HANDLE, so the
// event is read back from it.
SWG_PORTABLE_LAYOUT(sizeof(Gate) == sizeof(HANDLE), "Gate must be a lone event handle");
static void gateWait(Gate *gate) { WaitForSingleObject(*reinterpret_cast<HANDLE *>(gate), INFINITE); }

// ---------------------------------------------------------------------------------------------------------------
// OsFile
// ---------------------------------------------------------------------------------------------------------------

bool OsFile::exists(const char *fileName)
{
    const DWORD attributes = GetFileAttributesA(fileName);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// CreateFile(access 0, share 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL), GetFileSize, CloseHandle; -1 on failure
int OsFile::getFileSize(const char *fileName)
{
    HANDLE handle = CreateFileA(fileName, 0, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return -1;
    const DWORD size = GetFileSize(handle, nullptr);
    CloseHandle(handle);
    return static_cast<int>(size);
}

// GENERIC_READ, share read|write (3), OPEN_EXISTING (3), FILE_ATTRIBUTE_NORMAL | (randomAccess ? RANDOM_ACCESS)
OsFile *OsFile::open(const char *fileName, bool randomAccess)
{
    HANDLE handle = CreateFileA(fileName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL | (randomAccess ? FILE_FLAG_RANDOM_ACCESS : 0), nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return nullptr;
    return new OsFile(handle);
}

OsFile::OsFile(HANDLE handle) : m_handle(handle), m_offset(0) {}

OsFile::~OsFile() { CloseHandle(m_handle); }

int OsFile::length() const { return static_cast<int>(GetFileSize(m_handle, nullptr)); }

void OsFile::seek(int newFilePosition)
{
    if (m_offset != newFilePosition)
    {
        SetFilePointer(m_handle, newFilePosition, nullptr, FILE_BEGIN);
        m_offset = newFilePosition;
    }
}

int OsFile::read(void *destinationBuffer, int numberOfBytes)
{
    DWORD amountRead = static_cast<DWORD>(numberOfBytes);
    if (!ReadFile(m_handle, destinationBuffer, static_cast<DWORD>(numberOfBytes), &amountRead, nullptr))
    {
        const DWORD error = GetLastError();
        Fatal("FileStreamerThread::processRead ReadFile failed to read '%d' bytes with error '%d'", numberOfBytes, static_cast<int>(error));
    }
    m_offset += static_cast<int>(amountRead);
    return static_cast<int>(amountRead);
}

// ---------------------------------------------------------------------------------------------------------------
// FileStreamer
// ---------------------------------------------------------------------------------------------------------------
static bool s_fsInstalled;
static bool s_fsUseThread;
static bool s_fileUseThread;
static MemoryBlockManager *s_fileMemoryBlockManager;

bool FileStreamer::isInstalled() { return s_fsInstalled; }
bool FileStreamer::getUseThread() { return s_fsUseThread; }

void FileStreamer::install(bool useThread)
{
    s_fsInstalled = true;
    s_fsUseThread = useThread;
    File::install(useThread);
    if (s_fsUseThread)
        FileStreamerThread::install();
    ExitChain::add(&FileStreamer::remove, "FileStreamer::remove", 0, true);
}

void FileStreamer::remove() { s_fsInstalled = false; }

bool FileStreamer::exists(const char *fileName) { return OsFile::exists(fileName); }

int FileStreamer::getFileSize(const char *fileName) { return OsFile::getFileSize(fileName); }

FileStreamer::File *FileStreamer::open(const char *fileName, bool randomAccess)
{
    OsFile *osFile = OsFile::open(fileName, randomAccess);
    if (!osFile)
        return nullptr;
    return new File(osFile);
}

void FileStreamer::File::install(bool useThread)
{
    s_fileMemoryBlockManager = new MemoryBlockManager("FileStreamer::File::memoryBlockManager", true, memoryBlockElementSize<FileStreamer::File>(8), 0, 0, 0);
    ExitChain::add(&File::remove, "FileStreamer::File", 0, false);
    s_fileUseThread = useThread;
}

void FileStreamer::File::remove()
{
    delete s_fileMemoryBlockManager;
    s_fileMemoryBlockManager = nullptr;
}

void *FileStreamer::File::operator new(size_t) { return s_fileMemoryBlockManager->allocate(false); }

void FileStreamer::File::operator delete(void *memory) { s_fileMemoryBlockManager->free(memory); }

FileStreamer::File::File(OsFile *osFile) : m_osFile(osFile), m_offset(0) {}

FileStreamer::File::~File() { close(); }

bool FileStreamer::File::isOpen() const { return m_osFile != nullptr; }

int FileStreamer::File::length() const { return m_osFile->length(); }

void FileStreamer::File::close()
{
    if (isOpen())
    {
        delete m_osFile;
        m_osFile = nullptr;
    }
}

// synchronous seek+read, or a Read request handed to the file thread and waited for on the per-thread gate
int FileStreamer::File::read(int offset, void *destinationBuffer, int numberOfBytes, AbstractFile::PriorityType priority)
{
    if (!s_fileUseThread)
    {
        m_osFile->seek(offset);
        return m_osFile->read(destinationBuffer, numberOfBytes);
    }

    int returnValue = -1;
    Gate *gate = PerThreadData::getData()->m_gate;
    FileStreamerThread::Request *request = new FileStreamerThread::Request;
    request->type = FileStreamerThread::Request::Read;
    request->osFile = m_osFile;
    request->buffer = destinationBuffer;
    request->offset = offset;
    request->bytesToBeRead = numberOfBytes;
    request->bytesRead = 0;
    request->gate = gate;
    request->priority = static_cast<int>(priority);
    request->returnValue = &returnValue;
    FileStreamerThread::submitRequest(request);
    gateWait(gate);
    gate->close();
    return returnValue;
}

// ---------------------------------------------------------------------------------------------------------------
// FileStreamerThread
// ---------------------------------------------------------------------------------------------------------------
static bool s_threadInstalled;
static HANDLE s_threadHandle;
static SfSemaphore *s_eventsPending;
static SfMutex *s_queueMutex;
static FileStreamerThread::Request *s_firstAudioVideo, *s_lastAudioVideo;
static FileStreamerThread::Request *s_firstData, *s_lastData;
static FileStreamerThread::Request *s_firstLow, *s_lastLow;
static MemoryBlockManager *s_requestMemoryBlockManager;

bool FileStreamerThread::isInstalled() { return s_threadInstalled; }

void FileStreamerThread::Request::install()
{
    s_requestMemoryBlockManager = new MemoryBlockManager("FileStreamerThread::Request::memoryBlockManager", true, memoryBlockElementSize<FileStreamerThread::Request>(0x28), 0, 0, 0);
    ExitChain::add([] { delete s_requestMemoryBlockManager; s_requestMemoryBlockManager = nullptr; }, "FileStreamerThread::Request", 0, false);
}

void *FileStreamerThread::Request::operator new(size_t) { return s_requestMemoryBlockManager->allocate(false); }

void FileStreamerThread::Request::operator delete(void *pointer) { s_requestMemoryBlockManager->free(pointer); }

// next, type, osFile, buffer, bytesToBeRead, bytesRead, gate = 0; priority = PriorityData(1); returnValue = 0
FileStreamerThread::Request::Request()
    : next(nullptr), type(Unknown), osFile(nullptr), buffer(nullptr), offset(0), bytesToBeRead(0), bytesRead(0), gate(nullptr),
      priority(AbstractFile::PriorityData), returnValue(nullptr)
{
}

void FileStreamerThread::install()
{
    s_threadInstalled = true;
    Request::install();
    if (!s_eventsPending) s_eventsPending = new SfSemaphore;
    if (!s_queueMutex) s_queueMutex = new SfMutex;
    s_threadHandle = CreateThread(nullptr, 0, &FileStreamerThread::threadRoutine, nullptr, 0, nullptr);
    SetThreadPriority(s_threadHandle, 2);   // THREAD_PRIORITY_HIGHEST
    ExitChain::add(&FileStreamerThread::remove, "FileStreamerThread::remove", 0, false);
}

// queue a Quit request (priority Data) carrying this thread's gate, then join the file thread
void FileStreamerThread::remove()
{
    Request *request = new Request;
    request->type = Request::Quit;
    request->gate = PerThreadData::getData()->m_gate;
    submitRequest(request);
    WaitForSingleObject(s_threadHandle, INFINITE);
    CloseHandle(s_threadHandle);
    s_threadHandle = nullptr;
    s_threadInstalled = false;
}

static void appendRequest(FileStreamerThread::Request *request, FileStreamerThread::Request *&first, FileStreamerThread::Request *&last)
{
    if (last)
        last->next = request;
    else
        first = request;
    last = request;
}

// append to the queue of the request's priority (unknown priorities are queued nowhere but still signal)
void FileStreamerThread::submitRequest(Request *request)
{
    s_queueMutex->enter();
    switch (request->priority)
    {
        case AbstractFile::PriorityAudioVideo: appendRequest(request, s_firstAudioVideo, s_lastAudioVideo); break;
        case AbstractFile::PriorityData: appendRequest(request, s_firstData, s_lastData); break;
        case AbstractFile::PriorityLow: appendRequest(request, s_firstLow, s_lastLow); break;
        default: break;
    }
    s_queueMutex->leave();
    s_eventsPending->signal(1);
}

// processRead resubmission: the partially served request goes back to the HEAD of its queue
void FileStreamerThread::requeueAtFront(Request *request)
{
    s_queueMutex->enter();
    switch (request->priority)
    {
        case AbstractFile::PriorityAudioVideo:
            if (s_firstAudioVideo)
            {
                request->next = s_firstAudioVideo;
                s_firstAudioVideo = request;
            }
            else
            {
                s_firstAudioVideo = request;
                s_lastAudioVideo = request;
            }
            break;
        case AbstractFile::PriorityData:
            if (s_firstData)
            {
                request->next = s_firstData;
                s_firstData = request;
            }
            else
            {
                s_firstData = request;
                s_lastData = request;
            }
            break;
        case AbstractFile::PriorityLow:
            if (s_firstLow)
            {
                request->next = s_firstLow;
                s_firstLow = request;
            }
            else
            {
                s_firstLow = request;
                s_lastLow = request;
            }
            break;
        default: break;
    }
    s_queueMutex->leave();
    s_eventsPending->signal(1);
}

// run the file thread's exit chain, free the request, open the caller's gate
void FileStreamerThread::processQuit(Request *request)
{
    ExitChain::run();
    Gate *gate = request->gate;
    delete request;
    gate->open();
}

// reads of more than 131072 bytes (128 KiB) are served in slices of that size
void FileStreamerThread::processRead(Request *request)
{
    OsFile *osFile = request->osFile;
    osFile->seek(request->offset);
    if (request->bytesToBeRead <= 131072)
    {
        const int amountRead = osFile->read(request->buffer, request->bytesToBeRead);
        request->bytesRead += amountRead;
        request->bytesToBeRead -= amountRead;
        *request->returnValue = request->bytesRead;
        Gate *gate = request->gate;
        delete request;
        gate->open();
        return;
    }
    const int amountRead = osFile->read(request->buffer, 131072);
    request->offset += amountRead;
    request->bytesRead += amountRead;
    request->bytesToBeRead -= amountRead;
    request->buffer = static_cast<char *>(request->buffer) + amountRead;
    if (amountRead < 131072)
    {
        *request->returnValue = request->bytesRead;
        Gate *gate = request->gate;
        delete request;
        gate->open();
    }
    else
        requeueAtFront(request);
}

static FileStreamerThread::Request *popRequest(FileStreamerThread::Request *&first, FileStreamerThread::Request *&last)
{
    FileStreamerThread::Request *request = first;
    first = request->next;
    if (!first)
        last = nullptr;
    request->next = nullptr;
    return request;
}

// wait for work, pop AudioVideo then Data then Low, dispatch; stop after a Quit
DWORD WINAPI FileStreamerThread::threadRoutine(LPVOID)
{
    PerThreadData::threadInstall();
    bool quit = false;
    while (!quit)
    {
        s_eventsPending->wait();
        s_queueMutex->enter();
        Request *request = nullptr;
        if (s_firstAudioVideo) request = popRequest(s_firstAudioVideo, s_lastAudioVideo);
        else if (s_firstData) request = popRequest(s_firstData, s_lastData);
        else if (s_firstLow) request = popRequest(s_firstLow, s_lastLow);
        s_queueMutex->leave();
        if (!request)
            continue;
        if (request->type == Request::Quit)
        {
            processQuit(request);
            quit = true;
        }
        else if (request->type == Request::Read)
            processRead(request);
    }
    PerThreadData::threadRemove();
    return 0;
}
