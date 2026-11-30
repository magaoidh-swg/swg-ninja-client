// FileNameUtils.h -- path splitting helpers (drive / directory / file name / extension) and tiny file probes.
#ifndef SWG_SHAREDFILE_FILENAMEUTILS_H
#define SWG_SHAREDFILE_FILENAMEUTILS_H

#include <string>

class FileNameUtils
{
public:
    enum { drive = 1 << 0, directory = 1 << 1, fileName = 1 << 2, extension = 1 << 3 };

    static std::string get(const std::string &path, int flags);
    static std::string getDrive(const std::string &path);
    static std::string getDirectory(const std::string &path);
    static std::string getFileName(const std::string &path);
    static std::string getExtension(const std::string &path);
    static bool isReadable(const std::string &path);
    static bool isWritable(const std::string &path);
    static bool isIff(const std::string &path);
    static void swapChar(std::string &path, char sourceCharacter, char destinationCharacter);
private:
    FileNameUtils();
};

#endif
