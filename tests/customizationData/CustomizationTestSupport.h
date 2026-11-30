// CustomizationTestSupport.h -- helpers shared by the customization tests: an in-memory CIDM (customization id manager) file and
// a recorder for the warnings of the code under test.
#ifndef SWG_TESTS_CUSTOMIZATIONDATA_TESTSUPPORT_H
#define SWG_TESTS_CUSTOMIZATIONDATA_TESTSUPPORT_H

#include "CustomizationIdManager.h"
#include "Fatal.h"
#include "Iff.h"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace CdTest
{
    // The variable names every test registers (ids 1..N in this order); mixed case on purpose (the manager normalises).
    inline const std::vector<std::string> &variableNames()
    {
        static std::vector<std::string> names;
        if (names.empty())
        {
            static const char *const base[] = {
                "/shared_owner/blend1", "/shared_owner/blend2", "/shared_owner/blend3", "/shared_owner/hair_style",
                "/private/index_color_1", "/private/index_color_2", "/private/index_color_skin", "/private/index_color_hair",
                "/shared_owner/height", "/shared_owner/body_size", "/Private/Index_Texture_1", "/private/index_texture_2",
                "/shared_owner/wide/deep/leaf_a", "/shared_owner/wide/deep/leaf_b", "/shared_owner/wide/other", "/a", "/b/c", "/b/d",
                "/shared_owner/age", "/shared_owner/color_lips", "/private/shirt_color", "/private/pants_color", "/private/hat_color",
                "/private/belt_color"
            };
            for (size_t i = 0; i < sizeof(base) / sizeof(base[0]); ++i)
                names.push_back(base[i]);
        }
        return names;
    }

    inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
    inline std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); s += payload; return s; }
    inline std::string form(const char *type, const std::string &children) { std::string s("FORM", 4); be32(s, static_cast<uint32_t>(children.size() + 4)); s += std::string(type, 4); s += children; return s; }

    // installs FORM CIDM > FORM 0001 > CHUNK DATA { int16 id; cstring name }*
    inline void loadCustomizationIdManager()
    {
        CustomizationIdManager::remove();   // load() does not mark the manager installed: always start from an empty table
        std::string data;
        const std::vector<std::string> &names = variableNames();
        for (size_t i = 0; i < names.size(); ++i)
        {
            data += static_cast<char>((i + 1) & 0xff);
            data += static_cast<char>(((i + 1) >> 8) & 0xff);
            data += names[i];
            data += '\0';
        }
        const std::string file = form("CIDM", form("0001", chunk("DATA", data)));
        Iff iff(std::vector<uint8_t>(file.begin(), file.end()));
        CustomizationIdManager::load(iff);
    }

    // strips "unknown location : WARNING xxxxxxxx: " and the trailing newline, normalises 0x%08x pointer values
    inline std::string warningMessage(const char *text)
    {
        std::string s(text);
        const std::string::size_type w = s.find("WARNING ");
        if (w != std::string::npos)
        {
            const std::string::size_type colon = s.find(": ", w);
            if (colon != std::string::npos)
                s = s.substr(colon + 2);
        }
        while (!s.empty() && (s[s.size() - 1] == '\n' || s[s.size() - 1] == '\r'))
            s.erase(s.size() - 1);
        for (std::string::size_type p = s.find("0x"); p != std::string::npos; p = s.find("0x", p + 1))
        {
            if (p + 10 <= s.size())
            {
                bool hex = true;
                for (int i = 0; i < 8; ++i)
                    if (!std::isxdigit(static_cast<unsigned char>(s[p + 2 + static_cast<std::string::size_type>(i)]))) hex = false;
                if (hex)
                    s.replace(p, 10, "0xPTR");
            }
        }
        return s;
    }

    inline std::vector<std::string> &recordedWarnings() { static std::vector<std::string> w; return w; }
    inline void warningSink(int flags, const char *text)
    {
        if (flags == FoundationDebug::RF_warning)
            recordedWarnings().push_back(warningMessage(text));
    }
}

#endif
