// ShaderTestSupport.h -- shared helpers for the clientGraphics shader tests: check macros, an in-memory IFF writer, and a recording stand-in for the
// Graphics layer (graphics-data factories that count what the shader system asks of the plugin).
#ifndef SWG_TESTS_CLIENTSHADER_SUPPORT_H
#define SWG_TESTS_CLIENTSHADER_SUPPORT_H

#include "Fatal.h"
#include "Iff.h"
#include "ShaderHost.h"
#include "ShaderImplementation.h"
#include "StaticShader.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace shd
{
    // ------------------------------------------------------------------------------------------------------------------------------------
    // check macros
    inline int &failures() { static int n = 0; return n; }
    inline int &checks() { static int n = 0; return n; }
    inline void failf(const char *file, int line, const char *fmt, ...)
    {
        char b[2048];
        va_list ap; va_start(ap, fmt); std::vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
        std::printf("FAIL %s:%d: %s\n", file, line, b);
        ++failures();
    }
#define CHECK(cond) do { ++shd::checks(); if (!(cond)) shd::failf(__FILE__, __LINE__, "CHECK(%s)", #cond); } while (0)
#define CHECK_EQ(a, b) do { ++shd::checks(); const long long _a = static_cast<long long>(a), _b = static_cast<long long>(b); \
        if (_a != _b) shd::failf(__FILE__, __LINE__, "CHECK_EQ(%s, %s): %lld != %lld", #a, #b, _a, _b); } while (0)
#define CHECK_STR(a, b) do { ++shd::checks(); const std::string _a = (a), _b = (b); \
        if (_a != _b) shd::failf(__FILE__, __LINE__, "CHECK_STR(%s, %s): '%s' != '%s'", #a, #b, _a.c_str(), _b.c_str()); } while (0)

    // ------------------------------------------------------------------------------------------------------------------------------------
    // in-memory IFF writer (big-endian sizes, payload little-endian, no padding: the format)
    class IffWriter
    {
    public:
        IffWriter &put8(uint32_t v) { m_bytes.push_back(static_cast<uint8_t>(v)); return *this; }
        IffWriter &put32(uint32_t v) { for (int i = 0; i < 4; ++i) m_bytes.push_back(static_cast<uint8_t>(v >> (8 * i))); return *this; }
        IffWriter &putTag(const char *t) { return putBE(TAG_STR(t)); }
        IffWriter &putFloat(float f) { uint32_t u; std::memcpy(&u, &f, 4); return put32(u); }
        IffWriter &putString(const char *s) { while (*s) m_bytes.push_back(static_cast<uint8_t>(*s++)); m_bytes.push_back(0); return *this; }
        IffWriter &putBytes(const std::vector<uint8_t> &b) { m_bytes.insert(m_bytes.end(), b.begin(), b.end()); return *this; }
        IffWriter &putBE(uint32_t v) { for (int i = 3; i >= 0; --i) m_bytes.push_back(static_cast<uint8_t>(v >> (8 * i))); return *this; }
        const std::vector<uint8_t> &bytes() const { return m_bytes; }
    private:
        std::vector<uint8_t> m_bytes;
    };

    inline std::vector<uint8_t> chunk(const char *tag, const IffWriter &payload)
    {
        IffWriter w;
        w.putTag(tag).putBE(static_cast<uint32_t>(payload.bytes().size())).putBytes(payload.bytes());
        return w.bytes();
    }
    inline std::vector<uint8_t> form(const char *tag, const std::vector<std::vector<uint8_t>> &children)
    {
        IffWriter body;
        body.putTag(tag);
        for (size_t i = 0; i < children.size(); ++i) body.putBytes(children[i]);
        IffWriter w;
        w.putTag("FORM").putBE(static_cast<uint32_t>(body.bytes().size())).putBytes(body.bytes());
        return w.bytes();
    }
    inline std::vector<uint8_t> nameChunk(const char *path) { IffWriter p; p.putString(path); return chunk("NAME", p); }

    // ------------------------------------------------------------------------------------------------------------------------------------
    // recording Graphics layer
    struct FakeGl
    {
        int capability = 0x200;
        int implementationsCreated = 0, implementationsDestroyed = 0;
        int staticShadersCreated = 0, staticShadersDestroyed = 0, staticShaderUpdates = 0;
        int vertexShadersCreated = 0, vertexShadersDestroyed = 0;
        int programsCreated = 0, programsDestroyed = 0;
        std::vector<const ShaderImplementation *> implementationsSeen;
        std::vector<std::string> vertexShaderNames, programNames;
        std::vector<std::string> loadedFiles;                   // every successful loadFile() in order
        std::map<std::string, std::vector<uint8_t>> files;     // logical path (lower case) -> bytes: the fake VFS
        int nextSortKey = 100;
    };
    inline FakeGl &gl() { static FakeGl g; return g; }

    struct ImplGd : ShaderImplementationGraphicsData { ~ImplGd() { ++gl().implementationsDestroyed; } };
    struct StaticGd : StaticShaderGraphicsData
    {
        int sortKey;
        StaticGd() : sortKey(gl().nextSortKey++) {}
        ~StaticGd() { ++gl().staticShadersDestroyed; }
        virtual void update(const StaticShader &) { ++gl().staticShaderUpdates; }
        virtual int getTextureSortKey() const { return sortKey; }
    };
    struct VsGd : ShaderImplementationPassVertexShaderGraphicsData { ~VsGd() { ++gl().vertexShadersDestroyed; } };
    struct PsGd : ShaderImplementationPassPixelShaderProgramGraphicsData { ~PsGd() { ++gl().programsDestroyed; } };

    inline int hostCapability() { return gl().capability; }
    inline ShaderImplementationGraphicsData *hostCreateImpl(const ShaderImplementation &i) { ++gl().implementationsCreated; gl().implementationsSeen.push_back(&i); return new ImplGd; }
    inline StaticShaderGraphicsData *hostCreateStatic(const StaticShader &) { ++gl().staticShadersCreated; return new StaticGd; }
    inline ShaderImplementationPassVertexShaderGraphicsData *hostCreateVs(const ShaderImplementationPassVertexShader &v) { ++gl().vertexShadersCreated; gl().vertexShaderNames.push_back(v.getFilename()); return new VsGd; }
    inline ShaderImplementationPassPixelShaderProgramGraphicsData *hostCreatePs(const ShaderImplementationPassPixelShaderProgram &p) { ++gl().programsCreated; gl().programNames.push_back(p.getFileName()); return new PsGd; }
    inline bool hostLoadFile(const char *path, std::vector<uint8_t> &out)
    {
        std::map<std::string, std::vector<uint8_t>>::const_iterator i = gl().files.find(path);
        if (i == gl().files.end()) return false;
        out = i->second;
        gl().loadedFiles.push_back(path);
        return true;
    }
    inline bool hostFileExists(const char *path) { return gl().files.find(path) != gl().files.end(); }

    // Installs the recording layer into ShaderHost (file layer = the in-memory map above).
    inline void bindFakeGl(int capability, bool withFiles)
    {
        ShaderHost::resetToDefaults();
        FakeGl &g = gl();
        g = FakeGl();
        g.capability = capability;
        ShaderHost::Services &s = ShaderHost::services();
        s.getShaderCapability = hostCapability;
        s.createShaderImplementationGraphicsData = hostCreateImpl;
        s.createStaticShaderGraphicsData = hostCreateStatic;
        s.createVertexShaderData = hostCreateVs;
        s.createPixelShaderProgramData = hostCreatePs;
        if (withFiles) { s.loadFile = hostLoadFile; s.fileExists = hostFileExists; }
    }
}

#endif
