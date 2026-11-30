// AsynchronousLoader.h -- background pre-reading of the files an object will need (driven by an "ASYN" data file).
//
// Locking (the original's, kept exactly): ONE mutex guards the two request deques, the cached-files pool, the cached byte and
//   postponed request counters and the alreadyCached byte of the file records.  It is never held while a file is read, a fetch / release
//   function runs or a callback runs.  The worker thread blocks on the semaphore (one count per submitted request; processCallbacks
//   signals once per postponed request).  The enabled counter and the installed flag are main-thread state and are not locked.
//   The fetch functions run on the worker thread: each bound list takes its own lock (TextureList, ShaderTemplateList
//   ShaderEffectList, the vertex / pixel shader lists, MeshGeneratorTemplateList
//   PaletteArgbList).  Release functions, callbacks and the cached-file hand over (addCachedFile / clearCachedFiles) run on the main
//   thread in processCallbacks.
//
// The file system: the original calls sharedFile's Iff / TreeFile / MemoryFile directly.  The reconstruction has two file libraries
// -- the binary-bound src/shared/sharedFile one and the client's src/shared/file one (the TreeFile the client actually reads through); they
// define the same class names and are never linked together -- so the loader reaches the file calls through the FileSystem table below.
// AsynchronousLoaderSharedFile (../AsynchronousLoaderSharedFile.cpp) binds it to the bound TreeFile, AsynchronousLoaderTreeFile
// (src/shared/file/AsynchronousLoaderTreeFile.cpp) to the client's.  Each entry names the call of the original it stands for.
#ifndef SWG_SHAREDFILE_ASYNCHRONOUSLOADER_H
#define SWG_SHAREDFILE_ASYNCHRONOUSLOADER_H

#include <vector>

class AsynchronousLoader
{
public:
    typedef void (*Callback)(void *data);
    typedef const void *(*FetchFunction)(const char *fileName);
    typedef void (*ReleaseFunction)(const void *resource);

    // The three chunks of the data file as install reads them: NAME (the string pool), EXTN (one int32 offset into the pool per
    // extension), LOAD (lists of int32 FileRecord offsets into the pool).
    struct DataFile
    {
        std::vector<char>             names;
        std::vector<int>              extensionOffsets;
        std::vector<std::vector<int>> fileRecordLists;
    };

    struct FileSystem
    {
        // Iff::open(fileName, true) and the reads (enterForm ASYN / 0001, the NAME / EXTN / LOAD chunks).  false: the file
        // does not exist (the loader stays uninstalled).
        bool (*readDataFile)(const char *fileName, DataFile &dataFile);
        // the worker thread: TreeFile::open(fileName, PriorityLow, true); a zlib compressed file is kept as it is, any
        // other one is read into a MemoryFile and closed.  Returns null when the file does not exist; `bytes` is the
        // number of bytes held (getZlibCompressedLength / length).
        void *(*openFile)(const char *fileName, int &bytes);
        // isZlibCompressed ? getZlibCompressedLength : length of a held file (processCallbacks)
        int (*getFileBytes)(const void *file);
        // TreeFile::addCachedFile: the file is handed over; TreeFile::open serves it once
        void (*addCachedFile)(const char *fileName, void *file);
        // TreeFile::clearCachedFiles: every file still cached is deleted
        void (*clearCachedFiles)();
        // the deleting destructor of a held file (vtable slot 0)
        void (*destroyFile)(void *file);
        // TreeFile::fixUpFileName(in, out); out holds 512 bytes
        void (*fixUpFileName)(const char *fileName, char *outName);
    };
    static void setFileSystem(const FileSystem *fileSystem);              // reconstruction: the binding (null: none, install does nothing)
    static const FileSystem *getFileSystem();

    static void install(const char *fileName);
    static bool isInstalled();
    static void disable();
    static void enable();
    static bool isEnabled();
    static bool isIdle();
    static void bindFetchReleaseFunctions(const char *extension, FetchFunction fetchFunction, ReleaseFunction releaseFunction);
    static void add(const char *fileName, Callback callback, void *data);
    static void remove(Callback callback, void *data);
    static void processCallbacks();
    // New code, no counterpart in the original ([ClientImprovements] smoothPlay): processCallbacks stops after the callback that took it past
    // `milliseconds` (at least one callback a frame runs); the rest wait, in their order, for the next frame -- the same as the original's own
    // [SharedFile] asynchronousLoaderCallbacksPerFrame count limit, by time.  0 (the default): no time limit, the original's behaviour.  The game sets it
    // for the frames of play only (Game::runGameLoopOnce); a loading screen keeps the original's behaviour.
    static void setCallbackTimeBudget(double milliseconds);
    static double getCallbackTimeBudget();
    static int  getNumberOfBudgetStops();                                 // diagnostics: the frames processCallbacks left callbacks for the next one (budget)
    static void shutdown();                                               // the exit chain entry; callable directly

    // reconstruction-only diagnostics (tests, the replay report)
    static int  getNumberOfCachedBytes();
    static int  getNumberOfPostponedRequests();
    static int  getNumberOfFileRecordLists();                             // the entries of the file map (one per LOAD list)
    static int  getNumberOfExtensions();
    static const char *getExtension(int index);                           // the extension of an EXTN entry (after its last '.')
    static bool isExtensionBound(const char *extension);                  // a fetch function was bound to the extension
    static bool isFileNameLess(const char *a, const char *b);            // the comparator of the file map (byte wise, strcmp order)
    static int  getNumberOfRequestsSubmitted();                           // requests queued by add() since install
    static int  getNumberOfCallbacksRun();                                // request callbacks run by processCallbacks since install
    static int  getNumberOfRequestsCancelled();                           // requests processCallbacks found without a callback (remove) since install
    static int  getNumberOfFilesRead();                                   // files the worker thread read ahead since install
    static int  getEnabledCounter();
    // the Win32 priority of the worker thread for a [SharedFile] asynchronousLoaderPriority value: the switch of maps it to a
    // Thread::ePriority; Thread::setPriority maps it through the table { -15, -2, 0, 2, 15 }
    static int  getThreadPriorityForConfigValue(int configPriority);
};

#endif
