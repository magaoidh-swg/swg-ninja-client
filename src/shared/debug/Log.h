// Log.h -- minimal file + OutputDebugString logger.
#ifndef SWG_SHARED_DEBUG_LOG_H
#define SWG_SHARED_DEBUG_LOG_H

#include <cstdio>
#include <string>

namespace Log
{
    // Opens (truncates) the log file. Returns false if it cannot be created (OutputDebugString still works).
    bool install(const std::string &filePath);
    void remove();
    // printf-style; a timestamp (ms since install) and newline are added.
    void write(const char *format, ...);
    void setEchoToStderr(bool enable);
    void setEchoFile(FILE *file);      // echo to this stream instead of stderr (the client's console while stderr itself is captured into the log)
    const std::string &path();
}

#endif
