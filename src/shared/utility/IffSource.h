// IffSource.h -- file-provider adapter standing in for the original global Iff::open()/TreeFile::exists().
//
#ifndef SWG_SHARED_UTILITY_IFFSOURCE_H
#define SWG_SHARED_UTILITY_IFFSOURCE_H

#include "Iff.h"
#include <cstdint>
#include <string>
#include <vector>

class TreeFile;

class IffProvider
{
public:
    virtual ~IffProvider() {}
    virtual bool exists(const std::string &path) const = 0;
    virtual bool read(const std::string &path, std::vector<uint8_t> &out) const = 0;
};

class IffSource
{
public:
    static void setTreeFile(const TreeFile *tree);       // installs a provider that reads from `tree` (not owned)
    static void setProvider(const IffProvider *provider); // custom provider (not owned); nullptr clears
    static bool isAvailable();
    static bool exists(const std::string &path);          // TreeFile::exists
    // Iff::open(path, optional): returns false when absent.  Fatal when absent and !optional.
    static bool open(const std::string &path, Iff &out, bool optional);
};

#endif
