// TreeFileFactory.cpp -- see TreeFileFactory.h.
#include "TreeFileFactory.h"

#include "TreeFile.h"

#include <cstring>

bool StfMemoryFile::seek(SeekType seekType, int offset)
{
    long long target;
    switch (seekType)
    {
        case SeekBegin: target = offset; break;
        case SeekCurrent: target = static_cast<long long>(m_pos) + offset; break;
        case SeekEnd: target = static_cast<long long>(m_data.size()) + offset; break;
        default: return true;
    }
    if (target < 0 || target > static_cast<long long>(m_data.size()))
        return false;
    m_pos = static_cast<size_t>(target);
    return true;
}

int StfMemoryFile::read(void *destinationBuffer, int numberOfBytes)
{
    if (numberOfBytes <= 0)
        return 0;
    const size_t bytes = static_cast<size_t>(numberOfBytes);
    if (bytes > m_data.size() - m_pos)
        return 0;
    std::memcpy(destinationBuffer, &m_data[m_pos], bytes);
    m_pos += bytes;
    return numberOfBytes;
}

AbstractFile *TreeFileFactory::createFile(const char *filename, const char *mode)
{
    (void)mode;   // always "rb"
    if (!m_tree || !filename)
        return 0;
    std::vector<uint8_t> bytes;
    if (!m_tree->open(filename, bytes))
        return 0;
    return new StfMemoryFile(bytes);
}

AbstractFile *MemoryFileFactory::createFile(const char *filename, const char *mode)
{
    (void)mode;
    ++m_openCount;
    m_opened.push_back(filename ? filename : "");
    std::map<std::string, std::vector<uint8_t> >::const_iterator it = m_files.find(filename ? filename : "");
    if (it == m_files.end())
        return 0;
    return new StfMemoryFile(it->second);
}
