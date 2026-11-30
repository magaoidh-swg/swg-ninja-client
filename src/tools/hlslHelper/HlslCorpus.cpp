// see HlslCorpus.h
// HlslCorpus.cpp
//
#include "HlslCorpus.h"

#include <algorithm>
#include <cstring>
#include <set>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace HlslCorpus
{
    bool Install::load(const std::string &dir)
    {
        if (!m_config.loadClientConfig(dir))
            return false;
        std::vector<TreeMount> mounts;
        const std::vector<ConfigFile::SearchTree> trees = m_config.searchTrees();
        for (size_t i = 0; i < trees.size(); ++i)
        {
            TreeMount t;
            t.file = trees[i].file;
            t.sku = trees[i].sku;
            t.priority = trees[i].priority;
            mounts.push_back(t);
        }
        m_vfs.mountTrees(dir, mounts, &m_missing);
        m_vfs.setLooseRoot(dir);
        return true;
    }

    std::vector<std::string> Install::vertexPrograms(const std::string &client) const
    {
        std::vector<std::string> names;
        std::set<std::string> seen;
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA((client + "\\*.tre").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
            {
                TreeFileArchive archive;
                if (!archive.open(client + "\\" + fd.cFileName))
                    continue;
                for (size_t i = 0; i < archive.entries().size(); ++i)
                {
                    const std::string &n = archive.entries()[i].name;
                    if (n.size() > 4 && n.compare(0, 15, "vertex_program/") == 0 && n.compare(n.size() - 4, 4, ".vsh") == 0 && seen.insert(n).second)
                        names.push_back(n);
                }
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    long __stdcall VfsInclude::Open(unsigned type, const char *fileName, const void *, const void **data, unsigned *bytes)
    {
        ShaderCache::IncludeRecord record;
        record.name = fileName ? fileName : "";
        record.type = type;
        std::string name = record.name;
        if (name.compare(0, 6, "../../") == 0)
            name.erase(0, 6);
        std::vector<uint8_t> content;
        if (!m_install.read(name, content))
        {
            record.length = kAbsentInclude;
            records.push_back(record);
            return static_cast<long>(0x80030002L);
        }
        char *buffer = new char[content.size() + 1];
        if (!content.empty())
            std::memcpy(buffer, content.data(), content.size());
        buffer[content.size()] = 0;
        *data = buffer;
        *bytes = static_cast<unsigned>(content.size());
        m_open.push_back(buffer);
        record.length = static_cast<uint32_t>(content.size());
        record.digest = ShaderCache::sha256(content.data(), content.size());
        records.push_back(record);
        return 0;
    }

    long __stdcall VfsInclude::Close(const void *data)
    {
        std::vector<char *>::iterator it = std::find(m_open.begin(), m_open.end(), static_cast<const char *>(data));
        if (it != m_open.end())
        {
            delete[] *it;
            m_open.erase(it);
        }
        return 0;
    }

    VfsInclude::~VfsInclude()
    {
        for (size_t i = 0; i < m_open.size(); ++i)
            delete[] m_open[i];
    }
}
