// see HlslProgram.h
// HlslProgram.cpp
//
#include "HlslProgram.h"

#include <cstring>

namespace HlslProgram
{
    namespace
    {
        void readToken(const char *&cursor, std::string &out)
        {
            out.clear();
            while (*cursor == ' ' || *cursor == '\r' || *cursor == '\n' || *cursor == '\t')
                ++cursor;
            while (*cursor && *cursor != ' ' && *cursor != '\n' && *cursor != '\r' && *cursor != '\t')
                out += *cursor++;
        }

        void skipLine(const char *&cursor)
        {
            while (*cursor && *cursor != '\n' && *cursor != '\r')
            {
                if (*cursor == '\\')
                {
                    ++cursor;
                    if (*cursor == '\r')
                        ++cursor;
                    if (*cursor == '\n')
                        ++cursor;
                }
                else
                    ++cursor;
            }
        }
    }

    Program scan(const std::string &text)
    {
        Program program;
        const char *cursor = text.c_str();
        for (;;)
        {
            const char *start = cursor;
            std::string token;
            readToken(cursor, token);
            if (token == "//hlsl")
            {
                program.hlsl = true;
                skipLine(cursor);
                continue;
            }
            if (token == "//asm")
            {
                program.assembly = true;
                skipLine(cursor);
                continue;
            }
            if (token == "#define")
            {
                readToken(cursor, token);
                const char *name = nullptr;
                if (program.hlsl && token.compare(0, 20, "textureCoordinateSet") == 0)
                    name = token.c_str() + 20;
                if (program.assembly && token.compare(0, 21, "vTextureCoordinateSet") == 0)
                    name = token.c_str() + 21;
                if (name)
                {
                    const size_t length = std::strlen(name);
                    unsigned tag = 0;
                    for (int i = 0; i < 4; ++i)
                        tag = (tag << 8) | static_cast<unsigned>(static_cast<size_t>(i) < length ? static_cast<int>(static_cast<signed char>(name[i])) : ' ');
                    program.tags.push_back(tag);
                }
                skipLine(cursor);
                continue;
            }
            program.source.assign(start);
            break;
        }
        return program;
    }

    std::string tagText(unsigned tag)
    {
        std::string text;
        for (int shift = 24; shift >= 0; shift -= 8)
        {
            const unsigned c = (tag >> shift) & 0xffu;
            text += (c >= 0x20 && c <= 0x7e) ? static_cast<char>(c) : '?';
        }
        return text;
    }

    const char *HlslMacros::keep(const std::string &s)
    {
        m_strings.push_back(s);
        return m_strings.back().c_str();
    }

    HlslMacros::HlslMacros(const Program &program, unsigned mask)
    {
        if (!program.tags.empty())
        {
            int components[8] = {};
            std::string declarations;
            for (size_t i = 0; i < program.tags.size(); ++i)
            {
                const unsigned setIndex = (mask >> (3 * i)) & 7u;
                components[setIndex] = (program.tags[i] == 0x444f5433u ? 2 : 0) + 2;          // 'DOT3' sets carry four components
                const char *name = keep("textureCoordinateSet" + tagText(program.tags[i]));
                const char *definition = keep("textureCoordinateSet" + std::to_string(setIndex));
                m_macros.push_back(ShaderAssembler::Macro{ name, definition });
            }
            for (int i = 0; i < 8; ++i)
            {
                if (components[i] != 0)
                    declarations += "float" + std::to_string(components[i]) + " textureCoordinateSet" + std::to_string(i) + " : TEXCOORD" + std::to_string(i) +
                                    " : register(v" + std::to_string(i + 7) + ");";
            }
            const char *name = "DECLARE_textureCoordinateSets";
            m_macros.push_back(ShaderAssembler::Macro{ name, keep(declarations) });
        }
        m_macros.push_back(ShaderAssembler::Macro{ nullptr, nullptr });
    }

    std::vector<std::pair<const char *, const char *>> HlslMacros::pairs() const
    {
        std::vector<std::pair<const char *, const char *>> out;
        for (size_t i = 0; i < m_macros.size(); ++i)
            out.push_back(std::make_pair(m_macros[i].name, m_macros[i].definition));
        return out;
    }

    std::vector<unsigned> defaultMasks(const Program &program)
    {
        std::vector<unsigned> masks(1, 0u);
        if (program.tags.size() > 1)
        {
            unsigned identity = 0;
            for (size_t t = 0; t < program.tags.size() && t < 8; ++t)
                identity |= static_cast<unsigned>(t) << (3 * t);
            masks.push_back(identity);
        }
        return masks;
    }
}
