// PaletteArgb.h -- reference counted colour palette loaded from a RIFF "PAL " file (.pal), plus its registry.
#ifndef SWG_SHARED_MATH_PALETTEARGB_H
#define SWG_SHARED_MATH_PALETTEARGB_H

#include "Colors.h"
#include "CrcStrings.h"   // sharedFoundation CrcString / PersistentCrcString / TemporaryCrcString (src/shared/foundation)

#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <vector>

class TreeFile;

class PaletteArgb
{
public:
    // Stand-in for the global TreeFile::exists()/open(): both must be set before names can be fetched.
    struct FileSource
    {
        std::function<bool(const std::string &)>                         exists;
        std::function<bool(const std::string &, std::vector<uint8_t> &)> open;
    };
    static void setFileSource(const FileSource &source);
    // Convenience adaptor around the repo's TreeFile (the object must outlive the palettes).
    static void setFileSource(const TreeFile *vfs);
    // TreeFile::exists, as PaletteArgbList::fetch uses it
    static bool fileExists(const char *name);

    static void install();
    static void remove();
    static bool isInstalled();

    explicit PaletteArgb(int entryCount);
    explicit PaletteArgb(const std::vector<PackedArgb> &packedArgbs);
    ~PaletteArgb();

    const CrcString &getName() const { return m_name; }
    void fetch() const { ++m_referenceCount; }
    void release() const { if (m_referenceCount > 0) --m_referenceCount; }
    int  getReferenceCount() const { return m_referenceCount; }
    int  getEntryCount() const { return static_cast<int>(m_entries->size()); }
    // out-of-range indices silently clamp to entry 0
    const PackedArgb &getEntry(int index) const;
    // out-of-range indices warn ("[%s] Invalid index %d for range [%d-%d), clamping to 0") and clamp
    PackedArgb &getEntry(int index);
    // serialise to a .pal file.  false (with a warning) if the buffer or the file cannot be written.
    bool write(const char *pathName) const;
    // index of the entry with the smallest squared distance (a,r,g,b), -1 if empty
    int  findClosestMatch(const PackedArgb &target) const;

    // parse a complete .pal image.  `reportedLength` is the file length the VFS reported and
    // `bytesRead` what a read returned (the original checks that they agree).  Problems raise the exact warnings of
    // the original and leave the palette empty.  Returns true if entries were loaded.
    bool load(const uint8_t *data, int reportedLength, int bytesRead);
    bool load(const std::vector<uint8_t> &fileBytes) { return load(fileBytes.data(), static_cast<int>(fileBytes.size()), static_cast<int>(fileBytes.size())); }

    // RIFF "PAL " image: header (24 bytes) + R,G,B,A per entry
    bool writeToBuffer(uint8_t *buffer, int bufferSize, int &numberOfBytesWritten) const;

private:
    friend class PaletteArgbList;
    explicit PaletteArgb(const CrcString &pathName);   // loads the file named by pathName

    PaletteArgb(const PaletteArgb &);
    PaletteArgb &operator=(const PaletteArgb &);

    PersistentCrcString        m_name;            // +0x00 (0x10 bytes in the original: vtable, crc, string ptr/size)
    mutable int                m_referenceCount;  // +0x10
    std::vector<PackedArgb>   *m_entries;         // +0x14

    static bool ms_installed;
};

#endif
