// InstallVfs.h -- build a TreeFile VFS from a client install's swgemu.cfg chain.
// [SharedFile] searchTree_<sku>_<priority>=<file.tre>  (the higher priority number wins; loose files are probed first)
#pragma once
#include "ConfigFile.h"
#include "TreeFile.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

// Client dir: "--client <dir>" argument (removed from argv), else env SWG_CLIENT_DIR, else compiled default (SWG_CLIENT_DIR of the configure),
// else empty: no installation.
inline std::string clientDirFromArgs(int &argc, char **argv)
{
    for (int i = 1; i + 1 < argc; ++i)
        if (std::string(argv[i]) == "--client")
        {
            std::string d = argv[i + 1];
            for (int j = i; j + 2 < argc; ++j) argv[j] = argv[j + 2];
            argc -= 2;
            return d;
        }
    if (const char *e = getenv("SWG_CLIENT_DIR")) return e;
#ifdef SWG_DEFAULT_CLIENT_DIR
    return SWG_DEFAULT_CLIENT_DIR;
#else
    return "";
#endif
}

struct InstallVfs
{
    ConfigFile cfg;
    TreeFile vfs;
    std::vector<std::string> missing;
    // Startup order of the original: swgemu.cfg + includes, misc/override.cfg probe,
    // eager ascending (sku, priority) mount with silent skips, loose files under the client dir probed first.
    bool load(const std::string &dir)
    {
        if (dir.empty() || !cfg.loadClientConfig(dir)) return false;
        std::vector<TreeMount> m;
        std::vector<ConfigFile::SearchTree> st = cfg.searchTrees();
        for (size_t i = 0; i < st.size(); ++i) { TreeMount t; t.file = st[i].file; t.sku = st[i].sku; t.priority = st[i].priority; m.push_back(t); }
        vfs.mountTrees(dir, m, &missing);
        vfs.setLooseRoot(dir);
        return true;
    }
};
