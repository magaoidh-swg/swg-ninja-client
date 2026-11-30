// FileLogObserver.h -- sharedLog FileLogObserver: appends "<timestamp>:<procId>:<channel>:<text>[:<attachment>]\n" lines to a file ("file:<name>" log target).
#ifndef SWG_LOG_FILELOGOBSERVER_H
#define SWG_LOG_FILELOGOBSERVER_H

#include "LogObserver.h"

#include <string>

class AbstractFile;

class FileLogObserver : public LogObserver
{
public:
    static void install();
    static LogObserver *create(std::string const &spec);

    explicit FileLogObserver(std::string const &filename);
    ~FileLogObserver() override;

    void log(LogMessage const &msg) override;
    void flush() override;

    // reconstruction-only
    static int  getRollOverSize();
    static void setRollOverSize(int bytes);                   // default 2000000000
    int getFileIndex() const { return m_fileIndex; }

private:
    FileLogObserver(FileLogObserver const &);
    FileLogObserver &operator=(FileLogObserver const &);

    void prepareFile();

    std::string   m_filename;     // +0x08
    AbstractFile *m_file;         // +0x14
    int           m_fileIndex;    // +0x18
};

#endif
