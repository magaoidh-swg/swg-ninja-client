// CdfTestSupport.h -- TEST-ONLY helpers of the ClientDataFile / GameLight / interior environment tests: an IFF builder, recording asset fakes and the
// object runtime set-up.
#ifndef SWG_TESTS_CLIENTDATAFILE_CDFTESTSUPPORT_H
#define SWG_TESTS_CLIENTDATAFILE_CDFTESTSUPPORT_H

#include "AppearanceTemplate.h"
#include "ClientDataFile.h"
#include "ClientDataFileExternals.h"
#include "Iff.h"
#include "ObjectTemplate.h"
#include "Tag.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace cdftest
{
    class IffBuilder
    {
    public:
        IffBuilder &beginForm(const char *type)
        {
            put4("FORM");
            m_stack.push_back(m_data.size());
            put32be(0);
            put4(type);
            return *this;
        }
        IffBuilder &beginChunk(const char *tag)
        {
            put4(tag);
            m_stack.push_back(m_data.size());
            put32be(0);
            return *this;
        }
        IffBuilder &end()
        {
            const size_t sizeOffset = m_stack.back();
            m_stack.pop_back();
            const uint32_t size = static_cast<uint32_t>(m_data.size() - sizeOffset - 4);
            for (int i = 0; i < 4; ++i)
                m_data[sizeOffset + static_cast<size_t>(i)] = static_cast<uint8_t>(size >> (24 - 8 * i));
            return *this;
        }
        IffBuilder &u8(unsigned v) { m_data.push_back(static_cast<uint8_t>(v)); return *this; }
        IffBuilder &u32(uint32_t v) { for (int i = 0; i < 4; ++i) m_data.push_back(static_cast<uint8_t>(v >> (8 * i))); return *this; }
        IffBuilder &i32(int v) { return u32(static_cast<uint32_t>(v)); }
        IffBuilder &f32(float v) { uint32_t b; std::memcpy(&b, &v, 4); return u32(b); }
        IffBuilder &vec(float x, float y, float z) { return f32(x).f32(y).f32(z); }
        IffBuilder &cstr(const char *s) { for (; *s; ++s) m_data.push_back(static_cast<uint8_t>(*s)); m_data.push_back(0); return *this; }
        IffBuilder &raw(const std::vector<uint8_t> &bytes) { m_data.insert(m_data.end(), bytes.begin(), bytes.end()); return *this; }
        const std::vector<uint8_t> &bytes() const { return m_data; }
        size_t depth() const { return m_stack.size(); }
    private:
        void put4(const char *s) { for (int i = 0; i < 4; ++i) m_data.push_back(static_cast<uint8_t>(s[i])); }
        void put32be(uint32_t v) { for (int i = 3; i >= 0; --i) m_data.push_back(static_cast<uint8_t>(v >> (8 * i))); }
        std::vector<uint8_t> m_data;
        std::vector<size_t> m_stack;
    };

    // a template whose only job is to exist (CHL2 / TURR fetch it; dynamic_cast to the weapon template fails)
    class TestObjectTemplate : public ObjectTemplate
    {
    public:
        explicit TestObjectTemplate(const std::string &name) : ObjectTemplate(name) {}
        virtual Tag getId() const { return TAG_STR("TEST"); }
        virtual Object *createObject() const;
    protected:
        virtual void load(Iff &) {}
    };

    // ---- recording asset fakes ------------------------------------------------------------------------------------------------------
    struct Recorder
    {
        std::vector<std::string> log;                           // "fetchApp name", "releaseApp name" ...
        std::map<std::string, AppearanceTemplate *> appearanceTemplates;
        std::map<std::string, TestObjectTemplate *> objectTemplates;
        std::vector<std::string> missingObjectTemplates;         // names the object template fetch fails for
        std::vector<std::string> existingFiles;                  // TreeFile::exists
        void clear() { log.clear(); }
    };
    Recorder &recorder();

    // installs the recording hooks (real AppearanceTemplate / TestObjectTemplate objects, tokens for sound / client effect / shader templates)
    void installFakeHooks(bool realAppearanceTemplates = true);
    void uninstallFakeHooks();

    // the tag-ordered list of names fetched of one kind ("fetchApp ", "fetchObj ", ...) in the recorder log
    std::vector<std::string> fetched(const char *kind);

    // little-endian helpers for the expected values
    inline float degreesToRadians(double degrees) { return static_cast<float>(degrees * 3.14159265358979323846 / 180.0); }
}

#endif
