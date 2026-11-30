// StaticStrings.cpp -- see StaticStrings.h.
#include "StaticStrings.h"

#include <memory>
#include <vector>

namespace residual
{
    namespace
    {
        const StaticStringSpec kSpecs[] = {
#include "StaticStringTable.inc"
        };
        constexpr std::size_t kCount = sizeof(kSpecs) / sizeof(kSpecs[0]);

        // One object per initialiser (the same literal at several addresses stays several objects, as in the original).
        std::vector<std::unique_ptr<std::string> > &objects()
        {
            static std::vector<std::unique_ptr<std::string> > instance(kCount);
            return instance;
        }
    }

    std::size_t staticStringCount() { return kCount; }
    const StaticStringSpec &staticStringSpec(std::size_t index) { return kSpecs[index]; }

    const std::string &staticString(std::size_t index)
    {
        std::unique_ptr<std::string> &slot = objects()[index];
        if (!slot)
            slot.reset(new std::string(kSpecs[index].literal));   // the initialiser: allocate, copy the literal, terminate
        return *slot;
    }

    const std::string *findStaticString(uint32_t globalAddr)
    {
        for (std::size_t i = 0; i < kCount; ++i)
            if (kSpecs[i].globalAddr == globalAddr)
                return &staticString(i);
        return nullptr;
    }
}
