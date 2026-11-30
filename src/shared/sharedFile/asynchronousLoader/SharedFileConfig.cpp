// SharedFileConfig.cpp -- the [SharedFile] configuration source and the heap helpers of SharedFileSupport.h (../SharedFileSupport.h).
// They live here, not in SharedFileSupport.cpp, so that both file libraries can link them: the binary-bound sharedFile library
// (swg_shared_file_bound) and the client's file library (src/shared/file) through the asynchronous loader (swg_shared_asynchronous_loader).
#include "../SharedFileSupport.h"
#include <cstring>
#include <new>

namespace
{
    const SharedFileConfig::Source *s_configSource;
}

void SharedFileConfig::setSource(const Source *source) { s_configSource = source; }
const SharedFileConfig::Source *SharedFileConfig::getSource() { return s_configSource; }

void *sfAlloc(size_t size) { return ::operator new(size ? size : 1); }
void sfFree(void *pointer) { ::operator delete(pointer); }

char *sfDuplicateString(const char *source)
{
    if (!source)
        return nullptr;
    const size_t size = std::strlen(source) + 1;
    char *copy = static_cast<char *>(sfAlloc(size));
    std::memcpy(copy, source, size);
    return copy;
}
