// ClientInstall.h -- opens a client install's TRE search chain (swgemu.cfg) and lists/reads files; used by the terrain tools/tests.
// Same startup order as tests/assets/InstallVfs.h: swgemu.cfg + includes, optional
// misc/override.cfg, eager ascending (sku, priority) mounts, loose files probed first.
#ifndef SWG_CLIENT_TERRAIN_CLIENTINSTALL_H
#define SWG_CLIENT_TERRAIN_CLIENTINSTALL_H

#include "ConfigFile.h"
#include "TreeFile.h"
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <vector>

struct ClientInstall
{
    std::string dir;
    ConfigFile cfg;
    TreeFile vfs;

    // Client dir: explicit argument, else env SWG_CLIENT_DIR, else compiled default (SWG_CLIENT_DIR of the configure), else empty: none.
    static std::string defaultDir()
    {
        if (const char *e = std::getenv("SWG_CLIENT_DIR")) return e;
#ifdef SWG_DEFAULT_CLIENT_DIR
        return SWG_DEFAULT_CLIENT_DIR;
#else
        return "";
#endif
    }

    bool load(const std::string &clientDir)
    {
        dir = clientDir;
        if (dir.empty() || !cfg.loadClientConfig(dir)) return false;
        std::vector<TreeMount> mounts;
        for (const ConfigFile::SearchTree &st : cfg.searchTrees())
        {
            TreeMount mount;
            mount.file = st.file;
            mount.sku = st.sku;
            mount.priority = st.priority;
            mounts.push_back(mount);
        }
        vfs.mountTrees(dir, mounts, nullptr);
        vfs.setLooseRoot(dir);
        return true;
    }

    // Logical names (lower case) of every non-tombstone entry in any mounted archive whose name starts with `prefix` and ends with `suffix`.
    std::vector<std::string> list(const std::string &prefix, const std::string &suffix) const
    {
        std::set<std::string> names;
        for (const ConfigFile::SearchTree &st : cfg.searchTrees())
        {
            TreeFileArchive a;
            if (!a.open(dir + "/" + st.file)) continue;
            for (const TreeFileEntry &e : a.entries())
                if (e.name.size() >= prefix.size() + suffix.size() && e.name.compare(0, prefix.size(), prefix) == 0 &&
                    e.name.compare(e.name.size() - suffix.size(), suffix.size(), suffix) == 0)
                    names.insert(e.name);
        }
        std::vector<std::string> out;
        for (const std::string &n : names) if (vfs.exists(n)) out.push_back(n);
        return out;
    }
};

#endif
