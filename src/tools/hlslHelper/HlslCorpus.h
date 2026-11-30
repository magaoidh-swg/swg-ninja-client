// the vertex programs of a client install, and an include handler on its files.
// HlslCorpus.h
//
#pragma once

#include "ConfigFile.h"
#include "ShaderAssembler.h"
#include "ShaderCache.h"
#include "TreeFile.h"

#include <string>
#include <vector>

namespace HlslCorpus
{
    class Install
    {
    public:
        bool load(const std::string &clientDirectory);
        TreeFile &files() { return m_vfs; }
        // the vertex_program/*.vsh names of the install's archives, sorted
        std::vector<std::string> vertexPrograms(const std::string &clientDirectory) const;
        bool read(const std::string &name, std::vector<uint8_t> &out) { return m_vfs.open(name.c_str(), out); }

    private:
        ConfigFile m_config;
        TreeFile m_vfs;
        std::vector<std::string> m_missing;
    };

    class VfsInclude : public ShaderAssembler::Include
    {
    public:
        explicit VfsInclude(Install &install) : m_install(install) {}
        std::vector<ShaderCache::IncludeRecord> records;
        long __stdcall Open(unsigned type, const char *fileName, const void *parentData, const void **data, unsigned *bytes) override;
        long __stdcall Close(const void *data) override;
        ~VfsInclude();

    private:
        Install &m_install;
        std::vector<char *> m_open;
    };

    const uint32_t kAbsentInclude = 0xffffffffu;
}
