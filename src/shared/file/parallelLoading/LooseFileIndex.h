// LooseFileIndex.h -- an index of the loose files under the client directory (improvement; no original counterpart).
//
// The client's TreeFile probes <client dir>/<name> on every lookup before it searches the archives (the original's SearchAbsolute node
// GetFileAttributesA; TreeFile::resolve, std::filesystem::is_regular_file -> NtQueryFullAttributesFile).  Those
// probes are the largest part of the main thread's loading time in a scene load.  The index answers the same question from a set of the directory tree's file names:
//   * it is built by enumerating the tree once; a directory change notification (FindFirstChangeNotification over the whole tree, file and directory
//     names) is tested on every query.  A signalled notification makes every query answer Unknown (the caller probes, as v1.0 does) while a background
//     thread enumerates the tree again, so a file created, deleted or renamed before the query is seen exactly as the probe would see it, and no query
//     waits for an enumeration (a client directory of ~15,000 files takes tens of milliseconds to enumerate);
//   * a name the index cannot answer exactly the way Windows resolves a path (anything but plain ASCII names, '.' / ' ' at the end of a part, 8.3
//     short names ('~'), stream names (':'), wildcards, a path of MAX_PATH or more, ...) answers Unknown and the caller probes the file system as before;
//   * a directory the index cannot model exactly -- one that holds a reparse point (link, junction) or a non-ASCII name (the file system's case folding
//     is not modelled: a non-ASCII name may match an ASCII spelling), or that cannot be enumerated -- is "uncertain": every query at or below it answers
//     Unknown.  The rest of the tree is still answered from the index (a single odd file name somewhere in the client directory does not turn it off);
//   * a root that cannot be enumerated or watched, or a tree beyond the size limits, leaves the index unusable (always Unknown).
#ifndef SWG_FILE_PARALLELLOADING_LOOSEFILEINDEX_H
#define SWG_FILE_PARALLELLOADING_LOOSEFILEINDEX_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_set>

class LooseFileIndex
{
public:
    enum class Answer
    {
        yes,        // a regular file of this name exists
        no,         // no regular file of this name exists
        unknown     // the caller must probe the file system
    };

    LooseFileIndex();
    ~LooseFileIndex();
    LooseFileIndex(const LooseFileIndex &) = delete;
    LooseFileIndex &operator=(const LooseFileIndex &) = delete;

    // enumerates `root` (a directory) and arms the change notification; false: the index is unusable (every query answers unknown)
    bool open(const std::string &root);
    bool isUsable() const { return m_usable.load(); }

    // `relativePath` is the logical path exactly as the TreeFile appends it to the root ("<root>/<relativePath>")
    Answer find(const std::string &relativePath) const;

    // the key a relative path is looked up with (lower case ASCII, '/' separated, runs of separators collapsed); false: the index cannot decide it
    static bool canonicalize(const std::string &relativePath, std::string &key);

    size_t getNumberOfFiles() const;
    // the directories every query at or below answers unknown for (see above)
    size_t getNumberOfUncertainDirectories() const;
    // bumped by every enumeration after the first (data read before a change is not used after it)
    uint32_t getGeneration() const { return m_generation.load(); }
    unsigned getNumberOfRebuilds() const { return m_rebuilds.load(); }
    // true while a background enumeration runs (every query answers unknown meanwhile); for the tests
    bool isRebuilding() const { return m_rebuilding.load(); }

private:
    struct Tree
    {
        std::unordered_set<std::string> files;
        std::unordered_set<std::string> uncertainDirectories;   // "" = the root, else "a/b" (no trailing separator)
    };
    bool enumerate(Tree &tree) const;
    void startRebuild() const;   // m_rebuilding was set by the caller
    void rebuilderLoop() const;  // the background thread
    void rebuild() const;
    void stopRebuilder() const;

    std::string m_root;
    void *m_change;                                  // the change notification handle (INVALID_HANDLE_VALUE when not armed)
    mutable std::shared_mutex m_lock;
    mutable Tree m_tree;
    mutable std::atomic<bool> m_usable;
    mutable std::atomic<bool> m_rebuilding;
    // the rebuild thread lives as long as the index: it re-arms the notification, and Windows cancels the I/O of a thread that exits (which would
    // signal the handle at once and make every query probe)
    mutable std::mutex m_rebuilderLock;              // guards the four members below
    mutable std::condition_variable m_rebuilderWake;
    mutable std::thread m_rebuilder;
    mutable bool m_rebuildRequested;
    mutable bool m_stopRebuilder;
    mutable std::atomic<uint32_t> m_generation;
    mutable std::atomic<unsigned> m_rebuilds;
    mutable unsigned long long m_lastRebuildTick;    // written by open and the rebuild thread only (open joins it first)
};

#endif
