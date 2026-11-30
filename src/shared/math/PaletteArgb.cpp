// PaletteArgb.cpp -- see PaletteArgb.h.
#include "PaletteArgb.h"
#include "ExitChain.h"
#include "TreeFile.h"

#include <cstdio>

bool PaletteArgb::ms_installed = false;

namespace
{
    const int kMaxEntryCount = 1024;                         // 0x400
    const int kBufferSize    = kMaxEntryCount * 4 + 24;      // 0x1018

    PaletteArgb::FileSource s_fileSource;
}

void PaletteArgb::setFileSource(const FileSource &source) { s_fileSource = source; }

void PaletteArgb::setFileSource(const TreeFile *vfs)
{
    FileSource source;
    source.exists = [vfs](const std::string &name) { return vfs->exists(name); };
    source.open = [vfs](const std::string &name, std::vector<uint8_t> &out) { return vfs->open(name, out); };
    s_fileSource = source;
}

bool PaletteArgb::fileExists(const char *name)
{
    return s_fileSource.exists && s_fileSource.exists(name);
}

// creates the MemoryBlockManager("PaletteArgb", true, 0x18, 0, 0, 0) (not reconstructed: plain new/delete
// is used), marks the class installed and registers the "PaletteArgb" exit-chain entry.
void PaletteArgb::install()
{
    ms_installed = true;
    ExitChain::add(&PaletteArgb::remove, "PaletteArgb", 0, false);
}

void PaletteArgb::remove() { ms_installed = false; }

bool PaletteArgb::isInstalled() { return ms_installed; }

// vector of `entryCount` zeroed entries; negative counts leave it empty
PaletteArgb::PaletteArgb(int entryCount) : m_name(), m_referenceCount(0), m_entries(new std::vector<PackedArgb>())
{
    if (entryCount >= 0)
        m_entries->assign(static_cast<size_t>(entryCount), PackedArgb(0u));
}

PaletteArgb::PaletteArgb(const std::vector<PackedArgb> &packedArgbs)
    : m_name(), m_referenceCount(0), m_entries(new std::vector<PackedArgb>(packedArgbs)) {}

// name stored normalised; file opened with TreeFile::open(name, PriorityData, false); then load.
PaletteArgb::PaletteArgb(const CrcString &pathName)
    : m_name(pathName.getString(), true), m_referenceCount(0), m_entries(new std::vector<PackedArgb>())
{
    std::vector<uint8_t> bytes;
    if (s_fileSource.open && s_fileSource.open(pathName.getString(), bytes))
        load(bytes);
    else
        load(nullptr, 0, 0);   // reports "too small to be a palette file" exactly like an empty file
}

PaletteArgb::~PaletteArgb() { delete m_entries; }

const PackedArgb &PaletteArgb::getEntry(int index) const
{
    const std::vector<PackedArgb> &v = *m_entries;
    if (index < 0 || static_cast<int>(v.size()) <= index)
        index = 0;
    return v[static_cast<size_t>(index)];
}

PackedArgb &PaletteArgb::getEntry(int index)
{
    const int size = static_cast<int>(m_entries->size());
    if (index < 0 || size <= index)
    {
        Warning("[%s] Invalid index %d for range [%d-%d), clamping to 0", m_name.getString(), index, 0, size);
        index = 0;
    }
    return (*m_entries)[static_cast<size_t>(index)];
}

bool PaletteArgb::write(const char *pathName) const
{
    uint8_t buffer[kBufferSize];
    int numberOfBytesWritten = 0;
    if (!writeToBuffer(buffer, kBufferSize, numberOfBytesWritten))
    {
        Warning("failed to write palette to temporary buffer.");
        return false;
    }
    FILE *file = std::fopen(pathName, "wb");
    if (!file)
    {
        Warning("failed to open file [%s] for writing.", pathName);
        return false;
    }
    if (std::fwrite(buffer, static_cast<size_t>(numberOfBytesWritten), 1, file) != 1)
    {
        Warning("failed to write palette data (%d bytes) to file [%s].", numberOfBytesWritten, pathName);
        std::fclose(file);
        return false;
    }
    std::fclose(file);
    return true;
}

int PaletteArgb::findClosestMatch(const PackedArgb &t) const
{
    int bestDistance = 0x7fffffff;
    int bestIndex = -1;
    int index = 0;
    for (std::vector<PackedArgb>::const_iterator it = m_entries->begin(); it != m_entries->end(); ++it, ++index)
    {
        const int dr = static_cast<int>(it->getR()) - t.getR();
        const int dg = static_cast<int>(it->getG()) - t.getG();
        const int db = static_cast<int>(it->getB()) - t.getB();
        const int da = static_cast<int>(it->getA()) - t.getA();
        const int d = dr * dr + dg * dg + db * db + da * da;
        if (d < bestDistance)
        {
            bestDistance = d;
            bestIndex = index;
        }
    }
    return bestIndex;
}

namespace
{
    inline uint32_t le32(const uint8_t *p) { return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24); }
}

bool PaletteArgb::load(const uint8_t *buffer, int fileSize, int bytesRead)
{
    const char *name = m_name.getString();
    if (fileSize > kBufferSize)
    {
        Warning("palette file [%s] too large, can't open, skipping data.", name);
        return false;
    }
    if (fileSize < 24)
    {
        Warning("palette file [%s] is too small to be a palette file, skipping data.", name);
        return false;
    }
    if (bytesRead != fileSize)
    {
        Warning("palette file [%s] reported %d bytes, but only read %d bytes, skipping data.", name, fileSize, bytesRead);
        return false;
    }
    if (buffer[0] != 'R' || buffer[1] != 'I' || buffer[2] != 'F' || buffer[3] != 'F')
    {
        Warning("palette file [%s] is missing RIFF header, skipping data.", name);
        return false;
    }
    const uint32_t riffLength = le32(buffer + 4);
    if (buffer[8] != 'P' || buffer[9] != 'A' || buffer[10] != 'L' || buffer[11] != ' ')
    {
        Warning("palette file [%s] is missing PAL riff data designation, skipping data.", name);
        return false;
    }
    if (buffer[12] != 'd' || buffer[13] != 'a' || buffer[14] != 't' || buffer[15] != 'a')
    {
        Warning("palette file [%s] is missing data chunk, skipping data.", name);
        return false;
    }
    const uint32_t paletteChunkLength = le32(buffer + 16);
    if (riffLength != paletteChunkLength + 12)
    {
        Warning("palette file [%s] riff chunk expected to be %u bytes, file says it is %u bytes, skipping data.", name, paletteChunkLength + 12, riffLength);
        return false;
    }
    if (buffer[20] != 0)
        Warning("palette file [%s] has unknown palette value, usually 0, as [%u], just a warning.", name, static_cast<unsigned>(buffer[20]));
    if (buffer[21] != 3)
    {
        Warning("palette file [%s] has component/version != 3 [%u], skipping data.", name, static_cast<unsigned>(buffer[21]));
        return false;
    }
    const uint32_t entryCount = static_cast<uint32_t>(buffer[22]) | (static_cast<uint32_t>(buffer[23]) << 8);
    if (static_cast<int>(entryCount) > kMaxEntryCount)
    {
        Warning("palette file [%s] has has %u entries, we support a max of %d, skipping data.", name, entryCount, kMaxEntryCount);
        return false;
    }
    if (paletteChunkLength != entryCount * 4 + 4)
    {
        Warning("palette file [%s] palette chunk expected to be %u bytes, file says it is %u bytes, skipping data.", name, entryCount * 4 + 4, paletteChunkLength);
        return false;
    }
    // The loader never reads past the 24 byte header + entryCount*4 bytes; a file shorter than that is not detected
    // by the original either (it reads from its fixed stack buffer).  Guard the read so a truncated file cannot
    // run off the supplied buffer.
    if (24 + static_cast<int>(entryCount) * 4 > fileSize)
    {
        Warning("palette file [%s] palette chunk expected to be %u bytes, file says it is %u bytes, skipping data.", name, entryCount * 4 + 4, static_cast<unsigned>(fileSize - 20));
        return false;
    }
    m_entries->assign(entryCount, PackedArgb(0u));
    const uint8_t *p = buffer + 24;
    for (uint32_t i = 0; i < entryCount; ++i, p += 4)
        (*m_entries)[i] = PackedArgb(255, p[0], p[1], p[2]);   // R,G,B bytes; the 4th (flags) byte is ignored, alpha forced to 0xff
    return true;
}

bool PaletteArgb::writeToBuffer(uint8_t *buffer, int bufferSize, int &numberOfBytesWritten) const
{
    const uint32_t count = static_cast<uint32_t>(getEntryCount());
    const int required = static_cast<int>(count * 4 + 24);
    if (required > bufferSize)
    {
        Warning("writeToBuffer(): requires buffer size of %d, caller bufferSize is %d.", required, bufferSize);
        return false;
    }
    uint8_t *p = buffer;
    auto put32 = [&p](uint32_t v) { *p++ = static_cast<uint8_t>(v); *p++ = static_cast<uint8_t>(v >> 8); *p++ = static_cast<uint8_t>(v >> 16); *p++ = static_cast<uint8_t>(v >> 24); };
    *p++ = 'R'; *p++ = 'I'; *p++ = 'F'; *p++ = 'F';
    put32(count * 4 + 16);
    *p++ = 'P'; *p++ = 'A'; *p++ = 'L'; *p++ = ' ';
    *p++ = 'd'; *p++ = 'a'; *p++ = 't'; *p++ = 'a';
    put32(count * 4 + 4);
    *p++ = 0;                                   // unknown/version low byte
    *p++ = 3;                                   // component count / version
    *p++ = static_cast<uint8_t>(count);
    *p++ = static_cast<uint8_t>(count >> 8);
    for (uint32_t i = 0; i < count; ++i)
    {
        const PackedArgb &e = (*m_entries)[i];
        *p++ = e.getR();
        *p++ = e.getG();
        *p++ = e.getB();
        *p++ = e.getA();
    }
    numberOfBytesWritten = static_cast<int>(p - buffer);
    return true;
}
