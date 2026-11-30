// AbstractFile.cpp -- see AbstractFile.h.
#include "AbstractFile.h"
#include <cstring>
#include <new>

static AbstractFile::AudioServeFunction s_audioServe;

void AbstractFile::setAudioServe(AudioServeFunction audioServeFunction) { s_audioServe = audioServeFunction; }

AbstractFile::AbstractFile(PriorityType priority) : m_priority(priority) {}

AbstractFile::~AbstractFile() {}

void AbstractFile::flush() {}

// serve audio, seek(begin,0), allocate length bytes, read them, close
unsigned char *AbstractFile::readEntireFileAndClose()
{
    if (s_audioServe)
        s_audioServe();
    seek(SeekBegin, 0);
    const int size = length();
    unsigned char *buffer = static_cast<unsigned char *>(::operator new(static_cast<size_t>(size ? size : 1)))   /* sfAlloc */;
    read(buffer, size);
    close();
    return buffer;
}

bool AbstractFile::isZlibCompressed() const { return false; }

int AbstractFile::getZlibCompressedLength() const { return -1; }

void AbstractFile::getZlibCompressedDataAndClose(unsigned char *&compressedBuffer, int &compressedBufferLength)
{
    compressedBuffer = nullptr;
    compressedBufferLength = -1;
}

// AbstractFile(PriorityData == 1), fopen(fileName, mode), lastWrite = false
StdioFile::StdioFile(const char *fileName, const char *mode) : AbstractFile(PriorityData), m_file(fopen(fileName, mode)), m_lastWrite(false) {}

StdioFile::~StdioFile() { close(); }

// fclose, null the handle
void StdioFile::close()
{
    if (m_file)
    {
        fclose(m_file);
        m_file = nullptr;
    }
}

bool StdioFile::isOpen() const { return m_file != nullptr; }

// remember tell, seek to end, tell, restore
int StdioFile::length() const
{
    const int saved = tell();
    const_cast<StdioFile *>(this)->seek(SeekEnd, 0);
    const int result = tell();
    const_cast<StdioFile *>(this)->seek(SeekBegin, saved);
    return result;
}

// 0 when not open, else ftell
int StdioFile::tell() const { return m_file ? static_cast<int>(ftell(m_file)) : 0; }

// clears the write flag, then fseek with SEEK_SET/SEEK_CUR/SEEK_END; true when fseek returned 0.  An unknown
// seek type does not call fseek and returns TRUE (jumps straight to the result computation, where the
// result register still holds the 0 written).
bool StdioFile::seek(SeekType seekType, int offset)
{
    m_lastWrite = false;
    int origin;
    switch (seekType)
    {
        case SeekBegin: origin = SEEK_SET; break;
        case SeekCurrent: origin = SEEK_CUR; break;
        case SeekEnd: origin = SEEK_END; break;
        default: return true;
    }
    return fseek(m_file, offset, origin) == 0;
}

// a pending write must be positioned (fseek(0, SEEK_CUR)) before reading
void StdioFile::switchToRead()
{
    if (m_lastWrite)
    {
        fseek(m_file, 0, SEEK_CUR);
        m_lastWrite = false;
    }
}

int StdioFile::read(void *destinationBuffer, int numberOfBytes)
{
    switchToRead();
    return static_cast<int>(fread(destinationBuffer, 1, static_cast<size_t>(numberOfBytes), m_file));
}

int StdioFile::write(int numberOfBytes, const void *sourceBuffer)
{
    m_lastWrite = true;
    return static_cast<int>(fwrite(sourceBuffer, 1, static_cast<size_t>(numberOfBytes), m_file));
}

// fflush, lastWrite = false
void StdioFile::flush()
{
    fflush(m_file);
    m_lastWrite = false;
}

// both strings must be non-null and non-empty
AbstractFile *StdioFileFactory::createFile(const char *filename, const char *openType)
{
    if (filename && openType && filename[0] && openType[0])
        return new StdioFile(filename, openType);
    return nullptr;
}
