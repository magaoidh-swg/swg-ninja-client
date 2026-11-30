// SharedFileSupport.cpp -- see SharedFileSupport.h.
// the configuration source (SharedFileConfig) and the heap helpers (sfAlloc / sfFree / sfDuplicateString) moved to
// asynchronousLoader/SharedFileConfig.cpp, the library both file libraries share (swg_shared_asynchronous_loader); the zlib expansion stays
// here because it needs the inflater this library compiles (../file/Inflate.cpp).
#include "SharedFileSupport.h"
#include "../file/Inflate.h"
#include <cstring>
#include <vector>

// contract: bytes produced or -1.  The original inflates until Z_STREAM_END (inflateEnd must succeed too).
int sfZlibExpand(const void *src, int srcLength, void *dst, int dstCapacity)
{
    std::vector<uint8_t> out;
    if (!zlibInflate(static_cast<const uint8_t *>(src), static_cast<size_t>(srcLength), out, static_cast<size_t>(dstCapacity)))
        return -1;
    if (static_cast<int>(out.size()) > dstCapacity)
        return -1;
    std::memcpy(dst, out.data(), out.size());
    return static_cast<int>(out.size());
}
