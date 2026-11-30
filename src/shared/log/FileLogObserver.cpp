// FileLogObserver.cpp -- see FileLogObserver.h.
#include "FileLogObserver.h"

#include "Fatal.h"
#include "LogManager.h"
#include "LogMessage.h"
#include "StdioFile.h"
#include "UnicodeUtils.h"

#include <cstdio>

namespace
{
    int ms_rollOverSize = 2000000000;   // LOG_FILESIZE_NEXT
}

int FileLogObserver::getRollOverSize() { return ms_rollOverSize; }
void FileLogObserver::setRollOverSize(int bytes) { ms_rollOverSize = bytes; }

void FileLogObserver::install()
{
    LogManager::registerObserverType("file", &FileLogObserver::create);
}

LogObserver *FileLogObserver::create(std::string const &spec)
{
    return new FileLogObserver(spec);
}

FileLogObserver::FileLogObserver(std::string const &filename) : LogObserver(), m_filename(filename), m_file(nullptr), m_fileIndex(0)
{
    prepareFile();
}

void FileLogObserver::prepareFile()
{
    while (!m_file || m_file->tell() >= ms_rollOverSize)
    {
        if (m_file)
        {
            ++m_fileIndex;
            delete m_file;
            m_file = nullptr;
        }

        if (m_fileIndex == 0)
            m_file = new StdioFile(m_filename.c_str(), "a");
        else
        {
            char buf[512];
            _snprintf(buf, sizeof(buf), "%s-%d", m_filename.c_str(), m_fileIndex + 1);
            buf[sizeof(buf) - 1] = '\0';
            m_file = new StdioFile(buf, "a");
        }

        if (!m_file->isOpen())
            Fatal("Could not open %s", m_filename.c_str());
    }
}

FileLogObserver::~FileLogObserver()
{
    delete m_file;
}

void FileLogObserver::log(LogMessage const &msg)
{
    prepareFile();

    const uint64_t timestamp = msg.getTimestamp();
    std::string const &procId = msg.getProcId();
    std::string const &channel = msg.getChannel();
    std::string const &text = msg.getText();
    std::string uniAttach(Unicode::wideToNarrow(msg.getUnicodeAttach()));

    char tsbuf[16] = {};   // yyyymmddhhmmss is 14 digits (the original leaves the bytes after the terminator uninitialised and still writes 14 bytes)
    std::sprintf(tsbuf, "%I64u", timestamp);
    m_file->write(14, tsbuf);
    m_file->write(1, ":");
    m_file->write(static_cast<int>(procId.length()), procId.c_str());
    m_file->write(1, ":");
    m_file->write(static_cast<int>(channel.length()), channel.c_str());
    m_file->write(1, ":");
    m_file->write(static_cast<int>(text.length()), text.c_str());
    if (uniAttach.length())
    {
        m_file->write(1, ":");
        m_file->write(static_cast<int>(uniAttach.length()), uniAttach.c_str());
    }
    m_file->write(1, "\n");

    if (LogManager::getFlushOnWrite())
        m_file->flush();
}

void FileLogObserver::flush()
{
    if (m_file)
        m_file->flush();
}
