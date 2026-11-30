// EffectTestSupport.h -- TEST-ONLY helpers shared by the effect / combat playback tests: a loose-file fixture with arbitrary relative paths.
#ifndef SWG_TESTS_EFFECT_EFFECTTESTSUPPORT_H
#define SWG_TESTS_EFFECT_EFFECTTESTSUPPORT_H

#include "PlaybackTestSupport.h"   // IffBuilder

#include <algorithm>
#include <string>
#include <vector>

// A temporary directory used as the loose root of a TreeFile; files may live in sub directories.
class LooseFiles
{
public:
    explicit LooseFiles(const char *name)
    {
        char buffer[MAX_PATH];
        GetTempPathA(MAX_PATH, buffer);
        m_root = std::string(buffer) + name + "_" + std::to_string(static_cast<unsigned long>(GetCurrentProcessId())) + "/";
        CreateDirectoryA(m_root.c_str(), nullptr);
        m_vfs.setLooseRoot(m_root);
    }
    ~LooseFiles()
    {
        for (size_t i = 0; i < m_files.size(); ++i)
            DeleteFileA((m_root + m_files[i]).c_str());
        for (size_t i = m_dirs.size(); i > 0; --i)
            RemoveDirectoryA((m_root + m_dirs[i - 1]).c_str());
        RemoveDirectoryA(m_root.c_str());
    }
    void write(const std::string &name, const std::vector<uint8_t> &bytes)
    {
        // create the directories of the path
        for (size_t slash = name.find('/'); slash != std::string::npos; slash = name.find('/', slash + 1))
        {
            const std::string dir = name.substr(0, slash);
            if (std::find(m_dirs.begin(), m_dirs.end(), dir) == m_dirs.end())
            {
                CreateDirectoryA((m_root + dir).c_str(), nullptr);
                m_dirs.push_back(dir);
            }
        }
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
    std::vector<std::string> m_dirs;
};

#endif
