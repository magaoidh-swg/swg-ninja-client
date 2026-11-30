// MappedFile.h -- read-only memory-mapped access to a TRE archive (improvement; no original counterpart).
//
// The v1.0 TreeFileArchive reads an entry with fseek + fread on one FILE * under the archive's mutex: two system calls per read, one thread at a time.
// A MappedFile maps the archive into memory instead.  The client is a 32-bit process and the install's 63 archives hold 3.5 GB, so an archive is never
// mapped whole: reads go through a process-wide cache of views ("windows" of 4 MB, each mapped 1 MB longer so that any read of up to 1 MB that starts in
// a window ends in it), least recently used views are unmapped when the views would use more address space than the budget (96 MB by default), and a
// longer read gets a view of its own for the read.  Several threads read at the same time without a lock around the copy.
//
// A read error of a mapped file (a damaged disk, a file on a network share that went away) is an EXCEPTION_IN_PAGE_ERROR, not an error code: every access
// to a view runs inside __try / __except and such an exception makes the access return false; the caller then reads the file the v1.0 way.
#ifndef SWG_FILE_PARALLELLOADING_MAPPEDFILE_H
#define SWG_FILE_PARALLELLOADING_MAPPEDFILE_H

#include <cstddef>
#include <cstdint>
#include <string>

class MappedFile
{
public:
    // called with the mapped bytes of [offset, offset + length); runs inside the in-page-error guard, so it must not own objects that need unwinding
    typedef bool (*AccessFunction)(const uint8_t *data, size_t length, void *context);

    struct Statistics
    {
        uint64_t accesses;
        uint64_t windowHits;
        uint64_t windowsMapped;
        uint64_t windowsUnmapped;
        uint64_t privateViews;
        uint64_t failures;
        size_t mappedBytes;
    };

    MappedFile();
    ~MappedFile();
    MappedFile(const MappedFile &) = delete;
    MappedFile &operator=(const MappedFile &) = delete;

    bool open(const std::string &path);
    bool isOpen() const { return m_mapping != nullptr; }
    uint64_t getSize() const { return m_size; }

    // false: out of the file, the view could not be mapped, the access function returned false or a read error happened
    bool access(uint64_t offset, size_t length, AccessFunction function, void *context) const;
    bool read(uint64_t offset, void *destination, size_t length) const;

    // the address space all views together may use (process wide; the default is 96 MB)
    static void setViewBudget(size_t bytes);
    static size_t getViewBudget();
    static Statistics getStatistics();

private:
    void *m_file;       // HANDLE
    void *m_mapping;    // HANDLE of the file mapping object
    uint64_t m_size;
};

#endif
