// ResourceTestSupportEnc.h -- TEST-ONLY wire encoder of package 7 (the harvester's synchronized ui) independent of the implementation (little endian); the layout is the one
// the constructor registers: 15 variables.
#ifndef SWG_TESTS_SWGCUIRESOURCE_SUPPORTENC_H
#define SWG_TESTS_SWGCUIRESOURCE_SUPPORTENC_H

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace ResTest
{
    struct Enc
    {
        std::vector<uint8_t> b;
        void u8(unsigned v) { b.push_back(static_cast<uint8_t>(v)); }
        void u16(unsigned v) { u8(v & 0xff); u8((v >> 8) & 0xff); }
        void u32(uint32_t v) { u16(v & 0xffff); u16(v >> 16); }
        void i64(int64_t v) { u32(static_cast<uint32_t>(v & 0xffffffffll)); u32(static_cast<uint32_t>((static_cast<uint64_t>(v) >> 32) & 0xffffffffu)); }
        void f32(float f) { uint32_t v; std::memcpy(&v, &f, 4); u32(v); }
        void str(const std::string &s) { u16(static_cast<unsigned>(s.size())); b.insert(b.end(), s.begin(), s.end()); }
    };

    struct Package
    {
        uint8_t poolsModified = 1;
        std::vector<int64_t> pools;
        std::vector<int64_t> typeIds;
        std::vector<std::string> names;
        std::vector<std::string> parents;
        int64_t selectedPool = 0;
        uint8_t active = 0;
        int extractionMax = 0;
        float extractionCur = 0.0f;
        float extractionInstalled = 0.0f;
        float hopperCur = 0.0f;
        int hopperMax = 0;
        uint8_t hopperModified = 1;
        std::vector<std::pair<int64_t, float> > contents;
        int8_t condition = 0;
    };

    inline std::vector<uint8_t> makeBaseline(const Package &p)
    {
        Enc e;
        e.u16(15);
        e.u8(p.poolsModified);
        e.u32(static_cast<uint32_t>(p.pools.size())); e.u32(0);
        for (size_t i = 0; i < p.pools.size(); ++i) e.i64(p.pools[i]);
        e.u32(static_cast<uint32_t>(p.typeIds.size())); e.u32(0);
        for (size_t i = 0; i < p.typeIds.size(); ++i) e.i64(p.typeIds[i]);
        e.u32(static_cast<uint32_t>(p.names.size())); e.u32(0);
        for (size_t i = 0; i < p.names.size(); ++i) e.str(p.names[i]);
        e.u32(static_cast<uint32_t>(p.parents.size())); e.u32(0);
        for (size_t i = 0; i < p.parents.size(); ++i) e.str(p.parents[i]);
        e.i64(p.selectedPool);
        e.u8(p.active);
        e.u32(static_cast<uint32_t>(p.extractionMax));
        e.f32(p.extractionCur);
        e.f32(p.extractionInstalled);
        e.f32(p.hopperCur);
        e.u32(static_cast<uint32_t>(p.hopperMax));
        e.u8(p.hopperModified);
        e.u32(static_cast<uint32_t>(p.contents.size())); e.u32(0);
        for (size_t i = 0; i < p.contents.size(); ++i) { e.i64(p.contents[i].first); e.f32(p.contents[i].second); }
        e.u8(static_cast<uint8_t>(p.condition));
        return e.b;
    }
}

#endif
