// TestSupport.h -- shared helpers for the datatable / slot tests: CHECK macros, an in-memory IFF writer and a layered
// file provider (synthetic files over an optional real TreeFile).
#pragma once
#include "IffSource.h"
#include "TreeFile.h"
#include "UtilityDiag.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

static int g_fail = 0, g_pass = 0;
#define CHECK(c, ...) do { if (c) ++g_pass; else { ++g_fail; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// expression must throw UtilityDiag::FatalError whose message contains `needle`
#define CHECK_FATAL(expr, needle) do { bool got_ = false; std::string msg_; \
    try { expr; } catch (const UtilityDiag::FatalError &e_) { got_ = true; msg_ = e_.what(); } \
    if (got_ && msg_.find(needle) != std::string::npos) ++g_pass; \
    else { ++g_fail; printf("FAIL %s:%d: expected Fatal containing [%s], got %s [%s]\n", __FILE__, __LINE__, needle, got_ ? "Fatal" : "no Fatal", msg_.c_str()); } } while (0)

namespace iffw
{
    inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += (char)((v >> (8 * i)) & 0xFF); }
    inline void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += (char)((v >> (8 * i)) & 0xFF); }
    inline void le16(std::string &s, uint16_t v) { s += (char)(v & 0xFF); s += (char)(v >> 8); }
    inline void lef(std::string &s, float f) { uint32_t u; memcpy(&u, &f, 4); le32(s, u); }
    inline void cstr(std::string &s, const std::string &v) { s += v; s += '\0'; }
    inline std::string chunk(const char *tag, const std::string &payload)
    {
        std::string s(tag, 4); be32(s, (uint32_t)payload.size()); s += payload; return s;
    }
    inline std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4); be32(s, (uint32_t)(children.size() + 4)); s += std::string(type, 4); s += children; return s;
    }
}

// Provider: synthetic files first, then (optionally) the real TreeFile.
class LayeredProvider : public IffProvider
{
public:
    explicit LayeredProvider(const TreeFile *real = nullptr) : real_(real) {}
    std::map<std::string, std::string> files;
    mutable int reads = 0;
    bool exists(const std::string &p) const override { return files.count(p) != 0 || (real_ && real_->exists(p)); }
    bool read(const std::string &p, std::vector<uint8_t> &out) const override
    {
        ++reads;
        std::map<std::string, std::string>::const_iterator i = files.find(p);
        if (i != files.end()) { out.assign(i->second.begin(), i->second.end()); return true; }
        return real_ && real_->open(p, out);
    }
private:
    const TreeFile *real_;
};
