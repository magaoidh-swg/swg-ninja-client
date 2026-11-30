// FileClasses.cpp -- MemoryFile, ZlibFile, FileStreamerFile.  See FileClasses.h.
#include "FileClasses.h"
#include "TreeFile.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include <cstring>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

// object sizes of the original (the MemoryBlockManager element sizes passed to the pool constructors, see FileClasses.h)
SWG_ORIGINAL_LAYOUT(sizeof(AbstractFile) == 0x8, "AbstractFile: vptr + priority");
SWG_ORIGINAL_LAYOUT(sizeof(MemoryFile) == 0x14, "MemoryFile element size 0x14");
SWG_ORIGINAL_LAYOUT(sizeof(ZlibFile) == 0x1c, "ZlibFile element size 0x1c");
SWG_ORIGINAL_LAYOUT(sizeof(FileStreamerFile) == 0x1c, "FileStreamerFile element size 0x1c");
SWG_ORIGINAL_LAYOUT(sizeof(FileStreamer::File) == 0x8, "FileStreamer::File element size 8");
SWG_ORIGINAL_LAYOUT(sizeof(FileStreamerThread::Request) == 0x28, "FileStreamerThread::Request element size 0x28");
SWG_PORTABLE_LAYOUT(sizeof(TreeFile::SearchTree::TableOfContentsEntry) == 0x18, "TRE TOC record");
SWG_PORTABLE_LAYOUT(sizeof(TreeFile::SearchTree::Header) == 0x24, "TRE header");
SWG_PORTABLE_LAYOUT(sizeof(TreeFile::SearchTOC::TableOfContentsEntry) == 0x18, "TOC record");
SWG_PORTABLE_LAYOUT(sizeof(TreeFile::SearchTOC::Header) == 0x24, "TOC header");

static MemoryBlockManager *s_memoryFileManager;
static MemoryBlockManager *s_zlibFileManager;
static MemoryBlockManager *s_fileStreamerFileManager;

// ===============================================================================================================
// MemoryFile
// ===============================================================================================================

void MemoryFile::install()
{
    s_memoryFileManager = new MemoryBlockManager("MemoryFile::memoryBlockManager", true, memoryBlockElementSize<MemoryFile>(0x14), 0, 0, 0);
    ExitChain::add(&MemoryFile::remove, "MemoryFile::remove", 0, false);
}

void MemoryFile::remove()
{
    delete s_memoryFileManager;
    s_memoryFileManager = nullptr;
}

void *MemoryFile::operator new(size_t) { return s_memoryFileManager->allocate(false); }
void MemoryFile::operator delete(void *pointer) { s_memoryFileManager->free(pointer); }

MemoryFile::MemoryFile(unsigned char *data, int length) : AbstractFile(PriorityData), m_data(data), m_length(length), m_offset(0) {}

// length first, then the data via readEntireFileAndClose
MemoryFile::MemoryFile(AbstractFile &file) : AbstractFile(PriorityData), m_data(nullptr), m_length(file.length()), m_offset(0)
{
    m_data = file.readEntireFileAndClose();
}

MemoryFile::~MemoryFile() { close(); }

bool MemoryFile::isOpen() const { return m_data != nullptr; }
int MemoryFile::length() const { return m_length; }
int MemoryFile::tell() const { return m_offset; }

// set/advance/from-end, then clamp to [0, length]; always true
bool MemoryFile::seek(SeekType seekType, int offset)
{
    switch (seekType)
    {
        case SeekBegin: m_offset = offset; break;
        case SeekCurrent: m_offset += offset; break;
        case SeekEnd: m_offset = m_length + offset; break;
        default: break;
    }
    if (m_offset < 0)
        m_offset = 0;
    else if (m_offset > m_length)
        m_offset = m_length;
    return true;
}

// the request is clamped to what is left; returns the number of bytes copied
int MemoryFile::read(void *destinationBuffer, int numberOfBytes)
{
    if (m_offset + numberOfBytes > m_length)
        numberOfBytes = m_length - m_offset;
    std::memcpy(destinationBuffer, m_data + m_offset, static_cast<size_t>(numberOfBytes));
    m_offset += numberOfBytes;
    return numberOfBytes;
}

int MemoryFile::write(int, const void *) { return 0; }

void MemoryFile::close()
{
    sfFree(m_data);
    m_data = nullptr;
}

// the buffer changes hands without a copy
unsigned char *MemoryFile::readEntireFileAndClose()
{
    unsigned char *data = m_data;
    m_data = nullptr;
    return data;
}

// ===============================================================================================================
// ZlibFile
// ===============================================================================================================

void ZlibFile::install()
{
    s_zlibFileManager = new MemoryBlockManager("ZlibFile::memoryBlockManager", true, memoryBlockElementSize<ZlibFile>(0x1c), 0, 0, 0);
    ExitChain::add(&ZlibFile::remove, "ZlibFile::remove", 0, false);
}

void ZlibFile::remove()
{
    delete s_zlibFileManager;
    s_zlibFileManager = nullptr;
}

void *ZlibFile::operator new(size_t) { return s_zlibFileManager->allocate(false); }
void ZlibFile::operator delete(void *pointer) { s_zlibFileManager->free(pointer); }

ZlibFile::ZlibFile(int uncompressedLength, unsigned char *compressedData, int compressedLength, bool ownsData)
    : AbstractFile(PriorityData), m_uncompressedLength(uncompressedLength), m_compressedData(compressedData),
      m_compressedLength(compressedLength), m_ownsData(ownsData), m_memoryFile(nullptr)
{
}

ZlibFile::~ZlibFile() { close(); }

// compressed data present or a decompressed MemoryFile exists
bool ZlibFile::isOpen() const { return m_compressedData != nullptr || m_memoryFile != nullptr; }

int ZlibFile::length() const { return m_uncompressedLength; }

// the decompressed file's position (0 before it exists)
int ZlibFile::tell() const { return m_memoryFile ? m_memoryFile->tell() : 0; }

// decompress on first use
bool ZlibFile::seek(SeekType seekType, int offset)
{
    if (!m_memoryFile)
        createMemoryFile();
    return m_memoryFile->seek(seekType, offset);
}

int ZlibFile::read(void *destinationBuffer, int numberOfBytes)
{
    if (!m_memoryFile)
        createMemoryFile();
    return m_memoryFile->read(destinationBuffer, numberOfBytes);
}

int ZlibFile::write(int, const void *) { return 0; }

// release the compressed data (if owned) and the decompressed copy
void ZlibFile::close()
{
    if (m_ownsData)
        sfFree(m_compressedData);
    m_compressedData = nullptr;
    delete m_memoryFile;
    m_memoryFile = nullptr;
}

// allocate the uncompressed length and inflate into it
unsigned char *ZlibFile::decompress() const
{
    unsigned char *buffer = static_cast<unsigned char *>(sfAlloc(static_cast<size_t>(m_uncompressedLength)));
    sfZlibExpand(m_compressedData, m_compressedLength, buffer, m_uncompressedLength);
    return buffer;
}

// MemoryFile over the inflated bytes; close runs BEFORE the new file is stored
void ZlibFile::createMemoryFile()
{
    MemoryFile *memoryFile = new MemoryFile(decompress(), m_uncompressedLength);
    close();
    m_memoryFile = memoryFile;
}

unsigned char *ZlibFile::readEntireFileAndClose()
{
    unsigned char *buffer = decompress();
    close();
    return buffer;
}

bool ZlibFile::isZlibCompressed() const { return true; }
int ZlibFile::getZlibCompressedLength() const { return m_compressedLength; }

// an owning file hands its buffer over, otherwise the compressed bytes are copied
void ZlibFile::getZlibCompressedDataAndClose(unsigned char *&compressedBuffer, int &compressedBufferLength)
{
    if (m_ownsData)
    {
        compressedBuffer = m_compressedData;
        m_compressedData = nullptr;
        compressedBufferLength = m_compressedLength;
        close();
        return;
    }
    compressedBuffer = static_cast<unsigned char *>(sfAlloc(static_cast<size_t>(m_compressedLength)));
    std::memcpy(compressedBuffer, m_compressedData, static_cast<size_t>(m_compressedLength));
    compressedBufferLength = m_compressedLength;
    close();
}

// ===============================================================================================================
// FileStreamerFile
// ===============================================================================================================

void FileStreamerFile::install()
{
    s_fileStreamerFileManager = new MemoryBlockManager("FileStreamerFile::memoryBlockManager", true, memoryBlockElementSize<FileStreamerFile>(0x1c), 0, 0, 0);
    ExitChain::add(&FileStreamerFile::remove, "FileStreamerFile::remove", 0, false);
}

void FileStreamerFile::remove()
{
    delete s_fileStreamerFileManager;
    s_fileStreamerFileManager = nullptr;
}

void *FileStreamerFile::operator new(size_t) { return s_fileStreamerFileManager->allocate(false); }
void FileStreamerFile::operator delete(void *pointer) { s_fileStreamerFileManager->free(pointer); }

// owns the File; the length is the whole file
FileStreamerFile::FileStreamerFile(PriorityType priority, FileStreamer::File &file)
    : AbstractFile(priority), m_file(&file), m_owner(true), m_baseOffset(0), m_length(file.length()), m_offset(0)
{
}

// a window onto a File owned by someone else
FileStreamerFile::FileStreamerFile(PriorityType priority, FileStreamer::File &file, int baseOffset, int length)
    : AbstractFile(priority), m_file(&file), m_owner(false), m_baseOffset(baseOffset), m_length(length), m_offset(0)
{
}

FileStreamerFile::~FileStreamerFile() { close(); }

bool FileStreamerFile::isOpen() const { return m_file != nullptr; }
int FileStreamerFile::length() const { return m_length; }
int FileStreamerFile::tell() const { return m_offset; }

// same clamping as MemoryFile::seek
bool FileStreamerFile::seek(SeekType seekType, int offset)
{
    switch (seekType)
    {
        case SeekBegin: m_offset = offset; break;
        case SeekCurrent: m_offset += offset; break;
        case SeekEnd: m_offset = m_length + offset; break;
        default: break;
    }
    if (m_offset < 0)
        m_offset = 0;
    else if (m_offset > m_length)
        m_offset = m_length;
    return true;
}

// clamp to the window, read at baseOffset + offset with this file's priority
int FileStreamerFile::read(void *destinationBuffer, int numberOfBytes)
{
    if (m_offset + numberOfBytes > m_length)
        numberOfBytes = m_length - m_offset;
    const int amountRead = m_file->read(m_baseOffset + m_offset, destinationBuffer, numberOfBytes, m_priority);
    m_offset += amountRead;
    return amountRead;
}

int FileStreamerFile::write(int, const void *) { return 0; }
void FileStreamerFile::flush() {}

// only an owning file deletes the underlying File
void FileStreamerFile::close()
{
    if (m_owner && m_file)
        delete m_file;
    m_file = nullptr;
}
