// PlaybackTestSupport.h -- TEST-ONLY helpers shared by the playback tests: an IFF byte builder and a loose-file TreeFile fixture.
#ifndef SWG_TESTS_PLAYBACK_PLAYBACKTESTSUPPORT_H
#define SWG_TESTS_PLAYBACK_PLAYBACKTESTSUPPORT_H

#include "Iff.h"
#include "Tag.h"
#include "TreeFile.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

// Builds IFF files: FORM { type, children... } and chunks; sizes are big endian, payload values little endian.
class IffBuilder
{
public:
    void beginForm(const char *type)
    {
        put4("FORM");
        m_stack.push_back(m_data.size());
        put32be(0);
        put4(type);
    }
    void beginChunk(const char *tag)
    {
        put4(tag);
        m_stack.push_back(m_data.size());
        put32be(0);
    }
    void end()
    {
        const size_t sizeOffset = m_stack.back();
        m_stack.pop_back();
        const uint32_t size = static_cast<uint32_t>(m_data.size() - sizeOffset - 4);
        m_data[sizeOffset + 0] = static_cast<uint8_t>(size >> 24);
        m_data[sizeOffset + 1] = static_cast<uint8_t>(size >> 16);
        m_data[sizeOffset + 2] = static_cast<uint8_t>(size >> 8);
        m_data[sizeOffset + 3] = static_cast<uint8_t>(size);
    }
    IffBuilder &u8(unsigned v) { m_data.push_back(static_cast<uint8_t>(v)); return *this; }
    IffBuilder &i16(int v) { m_data.push_back(static_cast<uint8_t>(v)); m_data.push_back(static_cast<uint8_t>(v >> 8)); return *this; }
    IffBuilder &u32(uint32_t v) { for (int i = 0; i < 4; ++i) m_data.push_back(static_cast<uint8_t>(v >> (8 * i))); return *this; }
    IffBuilder &tag(const char *t) { return u32(TAG_STR(t)); }
    IffBuilder &f32(float v) { uint32_t b; std::memcpy(&b, &v, 4); return u32(b); }
    IffBuilder &cstr(const char *s) { for (; *s; ++s) m_data.push_back(static_cast<uint8_t>(*s)); m_data.push_back(0); return *this; }
    const std::vector<uint8_t> &bytes() const { return m_data; }

private:
    void put4(const char *s) { for (int i = 0; i < 4; ++i) m_data.push_back(static_cast<uint8_t>(s[i])); }
    void put32be(uint32_t v) { for (int i = 3; i >= 0; --i) m_data.push_back(static_cast<uint8_t>(v >> (8 * i))); }
    std::vector<uint8_t> m_data;
    std::vector<size_t> m_stack;
};

// A temporary directory used as the loose root of a TreeFile.
class LooseFileFixture
{
public:
    LooseFileFixture()
    {
        char buffer[MAX_PATH];
        GetTempPathA(MAX_PATH, buffer);
        m_root = std::string(buffer) + "swg_playback_test_" + std::to_string(static_cast<unsigned long>(GetCurrentProcessId())) + "/";
        CreateDirectoryA(m_root.c_str(), nullptr);
        CreateDirectoryA((m_root + "playback").c_str(), nullptr);
        m_vfs.setLooseRoot(m_root);
    }
    ~LooseFileFixture()
    {
        for (size_t i = 0; i < m_files.size(); ++i)
            DeleteFileA((m_root + m_files[i]).c_str());
        RemoveDirectoryA((m_root + "playback").c_str());
        RemoveDirectoryA(m_root.c_str());
    }
    void write(const std::string &name, const std::vector<uint8_t> &bytes)
    {
        FILE *f = std::fopen((m_root + name).c_str(), "wb");
        if (f)
        {
            std::fwrite(bytes.data(), 1, bytes.size(), f);
            std::fclose(f);
            m_files.push_back(name);
        }
    }
    const TreeFile &vfs() const { return m_vfs; }

private:
    std::string m_root;
    TreeFile m_vfs;
    std::vector<std::string> m_files;
};

#endif
