// OtTestSupport.h -- shared helpers of the object template tests: check macros, IFF byte builder/walker.
#pragma once
#include "ConfigFile.h"
#include "ObjectTemplateList.h"
#include "ObjectTemplateSupport.h"
#include "SharedObjectTemplateInstall.h"
#include "TreeFile.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ_INT(a, b) do { ++g_checks; long long _a = (long long)(a), _b = (long long)(b); if (_a != _b) { ++g_failures; std::printf("FAIL %s:%d  %s == %s  (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, _a, _b); } } while (0)
#define CHECK_EQ_STR(a, b) do { ++g_checks; std::string _a = (a), _b = (b); if (_a != _b) { ++g_failures; std::printf("FAIL %s:%d  %s == %s  ('%s' vs '%s')\n", __FILE__, __LINE__, #a, #b, _a.c_str(), _b.c_str()); } } while (0)
#define CHECK_NEAR(a, b) do { ++g_checks; double _a = (a), _b = (b); if (_a - _b > 1e-4 || _b - _a > 1e-4) { ++g_failures; std::printf("FAIL %s:%d  %s ~ %s  (%g vs %g)\n", __FILE__, __LINE__, #a, #b, _a, _b); } } while (0)

// ---- raw IFF walker (independent of Iff.h) -----------------------------------------------------------------------------
struct RawIff
{
    static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
    static std::string tag(const uint8_t *p) { return std::string((const char *)p, 4); }
    struct Node { std::string name; bool isForm; size_t dataOff, dataLen; };   // children of a form start at dataOff (after the form type)

    // children of the form whose payload (after form type) is [off, off+len)
    static std::vector<Node> children(const std::vector<uint8_t> &d, size_t off, size_t len)
    {
        std::vector<Node> r;
        size_t p = off, end = off + len;
        while (p + 8 <= end)
        {
            const uint32_t sz = be32(&d[p + 4]);
            Node n;
            const std::string t = tag(&d[p]);
            if (t == "FORM" || t == "CAT " || t == "LIST") { n.isForm = true; n.name = tag(&d[p + 8]); n.dataOff = p + 12; n.dataLen = sz - 4; }
            else { n.isForm = false; n.name = t; n.dataOff = p + 8; n.dataLen = sz; }
            r.push_back(n);
            p += 8 + sz;
        }
        return r;
    }
    struct Level { std::string cls, version, derv; };
    // walks FORM <cls> { [FORM DERV], FORM <version>, FORM <parent cls> {...} }; returns the chain, leaf first
    static std::vector<Level> chain(const std::vector<uint8_t> &d)
    {
        std::vector<Level> out;
        if (d.size() < 12 || tag(&d[0]) != "FORM") return out;
        size_t off = 12, len = be32(&d[4]) - 4;
        std::string cls = tag(&d[8]);
        for (;;)
        {
            Level L; L.cls = cls;
            std::vector<Node> ch = children(d, off, len);
            size_t next = (size_t)-1;
            for (size_t i = 0; i < ch.size(); ++i)
            {
                if (ch[i].isForm && ch[i].name == "DERV")
                {
                    std::vector<Node> dc = children(d, ch[i].dataOff, ch[i].dataLen);
                    if (!dc.empty() && !dc[0].isForm)
                        L.derv = std::string((const char *)&d[dc[0].dataOff]);
                }
                else if (ch[i].isForm && L.version.empty() && ch[i].name.size() == 4 && isdigit((unsigned char)ch[i].name[0]))
                    L.version = ch[i].name;
                else if (ch[i].isForm)
                    next = i;
            }
            out.push_back(L);
            if (next == (size_t)-1) break;
            cls = ch[next].name; off = ch[next].dataOff; len = ch[next].dataLen;
        }
        return out;
    }
};

// ---- IFF builder (for synthetic templates) -----------------------------------------------------------------------------
struct IffBuilder
{
    std::vector<uint8_t> bytes;
    std::vector<size_t> stack;      // offsets of the size fields of open forms/chunks
    static void put32be(std::vector<uint8_t> &v, uint32_t x) { v.push_back((uint8_t)(x >> 24)); v.push_back((uint8_t)(x >> 16)); v.push_back((uint8_t)(x >> 8)); v.push_back((uint8_t)x); }
    void beginForm(const char *type)
    {
        bytes.insert(bytes.end(), {'F', 'O', 'R', 'M'});
        stack.push_back(bytes.size());
        put32be(bytes, 0);
        bytes.insert(bytes.end(), type, type + 4);
    }
    void beginChunk(const char *tagText)
    {
        bytes.insert(bytes.end(), tagText, tagText + 4);
        stack.push_back(bytes.size());
        put32be(bytes, 0);
    }
    void end()
    {
        const size_t at = stack.back(); stack.pop_back();
        const uint32_t sz = (uint32_t)(bytes.size() - at - 4);
        bytes[at] = (uint8_t)(sz >> 24); bytes[at + 1] = (uint8_t)(sz >> 16); bytes[at + 2] = (uint8_t)(sz >> 8); bytes[at + 3] = (uint8_t)sz;
    }
    void u8(unsigned v) { bytes.push_back((uint8_t)v); }
    void i32(int32_t v) { for (int i = 0; i < 4; ++i) bytes.push_back((uint8_t)((uint32_t)v >> (8 * i))); }
    void f32(float f) { uint32_t u; std::memcpy(&u, &f, 4); i32((int32_t)u); }
    void str(const std::string &s) { bytes.insert(bytes.end(), s.begin(), s.end()); bytes.push_back(0); }
    // parameter payload helpers (see TemplateParameter.h for the format)
    void intSingle(int v, char delta = ' ') { u8(1); u8((unsigned char)delta); i32(v); }
    void floatSingle(float v, char delta = ' ') { u8(1); u8((unsigned char)delta); f32(v); }
    void boolSingle(bool v) { u8(1); u8(v ? 1 : 0); }
    void stringSingle(const std::string &s) { u8(1); str(s); }
    void none() { u8(0); }
};
