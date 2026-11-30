// FileStreamer.h -- OsFile, FileStreamer, FileStreamer::File, FileStreamerThread.
//
// Overview
//   FileStreamer::install  (sets installed and useThread; File::install; FileStreamerThread::install when the thread is used;
//                                                ExitChain "FileStreamer::remove" priority 0 always=true)
//   FileStreamer::exists -> OsFile::exists;  FileStreamer::getFileSize -> OsFile::getFileSize
//   FileStreamer::open (OsFile::open + File ctor)
//   FileStreamer::File::install (MemoryBlockManager "FileStreamer::File::memoryBlockManager" shared, elementSize 8;
//                                              ExitChain "FileStreamer::File"; remembers useThread)
//   File: operator new/delete, ~File/close, isOpen, length (-> OsFile::length), read
//   OsFile {+0 HANDLE, +4 int offset}: ctor, dtor/close, length, seek, read
//   FileStreamerThread: install, remove, submitRequest, processQuit, processRead (128 KiB slices)
//   Request: install, operator new, operator delete, ctor
//   Request layout (sizeof 0x28): +0 next +4 type(0 unknown,1 quit,2 read) +8 OsFile* +0xc buffer +0x10 offset
//                                 +0x14 bytesToBeRead +0x18 bytesRead +0x1c Gate* +0x20 priority +0x24 int* returnValue
#ifndef SWG_SHAREDFILE_FILESTREAMER_H
#define SWG_SHAREDFILE_FILESTREAMER_H

#include "AbstractFile.h"
#include "SharedFileSupport.h"

class MemoryBlockManager;
class Gate;

// ---------------------------------------------------------------------------------------------------------------
class OsFile
{
public:
    static bool    exists(const char *fileName);                         // attributes valid and not a directory
    static int     getFileSize(const char *fileName);                    // -1 when it cannot be opened
    static OsFile *open(const char *fileName, bool randomAccess);
    explicit OsFile(HANDLE handle);
    ~OsFile();
    int  length() const;
    void seek(int newFilePosition);                                      // SetFilePointer only when the cached offset differs
    int  read(void *destinationBuffer, int numberOfBytes);               // Fatal on ReadFile failure; returns bytes read
private:
    OsFile(const OsFile &);
    OsFile &operator=(const OsFile &);
    HANDLE m_handle;
    int    m_offset;
};

// ---------------------------------------------------------------------------------------------------------------
class FileStreamer
{
public:
    class File;
    static void install(bool useThread);
    static void remove();
    static bool exists(const char *fileName);
    static int  getFileSize(const char *fileName);
    static File *open(const char *fileName, bool randomAccess = false);
    static bool isInstalled();
    static bool getUseThread();
};

class FileStreamer::File
{
public:
    static void install(bool useThread);
    static void *operator new(size_t size);
    static void  operator delete(void *memory);
    explicit File(OsFile *osFile);
    ~File();                                                             // close
    bool isOpen() const;
    int  length() const;
    int  read(int offset, void *destinationBuffer, int numberOfBytes, AbstractFile::PriorityType priority);
    void close();
private:
    static void remove();
    File();
    File(const File &);
    File &operator=(const File &);
    OsFile *m_osFile;
    int     m_offset;
};

// ---------------------------------------------------------------------------------------------------------------
class FileStreamerThread
{
public:
    struct Request
    {
        enum Type { Unknown = 0, Quit = 1, Read = 2 };
        static void install();
        static void *operator new(size_t size);
        static void  operator delete(void *pointer);
        Request();
        Request *next;
        int      type;
        OsFile  *osFile;
        void    *buffer;
        int      offset;
        int      bytesToBeRead;
        int      bytesRead;
        Gate    *gate;
        int      priority;
        int     *returnValue;
    };
    static void install();
    static void remove();
    static void submitRequest(Request *request);
    static bool isInstalled();
private:
    static void processQuit(Request *request);
    static void processRead(Request *request);
    static DWORD WINAPI threadRoutine(LPVOID);
    static void requeueAtFront(Request *request);
};

#endif
