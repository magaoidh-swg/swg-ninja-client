// the vertex program file scan and the HLSL macro set, shared by the prewarm command and the tests.
// HlslProgram.h
//
#pragma once

#include "ShaderAssembler.h"

#include <list>
#include <string>
#include <vector>

namespace HlslProgram
{
    struct Program
    {
        bool hlsl = false;
        bool assembly = false;
        std::vector<unsigned> tags;       // the texture coordinate set tags (four characters, most significant first)
        std::string source;               // the text after the directive lines
    };

    Program scan(const std::string &text);
    std::string tagText(unsigned tag);

    // The macro array of an "//hlsl" program for the texture coordinate set assignment `mask` (3 bits per tag), up to and including the terminating entry
    // with a NULL name (Direct3d9Shader.cpp create(), the HLSL branch).  The strings live as long as this object.
    class HlslMacros
    {
    public:
        HlslMacros(const Program &program, unsigned mask);
        const std::vector<ShaderAssembler::Macro> &macros() const { return m_macros; }
        std::vector<std::pair<const char *, const char *>> pairs() const;

    private:
        const char *keep(const std::string &s);
        std::list<std::string> m_strings;
        std::vector<ShaderAssembler::Macro> m_macros;
    };

    // the assignments the prewarm command and the tests build: every tag at set 0, and the identity (tag i at set i) when there are several tags
    std::vector<unsigned> defaultMasks(const Program &program);
}
