// EnvironmentTestSupport.h -- shared set-up of the environment / music tests: the client install VFS behind the Iff / TreeFile seams, the shared
// engine singletons the environment classes need, and a fake texture / shader / render world.
#pragma once

#include "InstallVfs.h"

#include "AppearanceTemplateList.h"
#include "CrcStrings.h"
#include "EnvironmentExternals.h"
#include "Fatal.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "SetupSharedObjectCore.h"
#include "SetupSharedUtility.h"
#include "Transform.h"
#include "Watcher.h"
#include "TreeFile.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace entest
{
    struct Env
    {
        InstallVfs install;
        std::string clientDir;
        bool ok = false;
        bool synthetic = false;      // no client install: every appearance file "exists" (as an empty NRND form)
    };
    inline Env &env()
    {
        static Env e;
        return e;
    }

    inline std::string lower(std::string s)
    {
        for (size_t i = 0; i < s.size(); ++i)
            if (s[i] >= 'A' && s[i] <= 'Z')
                s[i] = static_cast<char>(s[i] - 'A' + 'a');
        return s;
    }

    // appearance seam: every appearance template file of the install is answered with an empty 'NRND' form (the mesh / lod loaders belong to other
    // libraries), so a camera appearance name creates a NoRenderAppearance
    inline bool aptExists(const char *path) { return env().synthetic || env().install.vfs.exists(lower(path)); }
    inline bool aptRead(const char *path, std::vector<uint8_t> &data)
    {
        const std::string p = lower(path);
        const bool isApt = p.size() > 4 && p.compare(p.size() - 4, 4, ".apt") == 0;
        const bool isPln = p.size() > 4 && p.compare(p.size() - 4, 4, ".pln") == 0;
        if ((isApt || isPln) && !env().synthetic)
            return env().install.vfs.open(p, data);
        if (!env().synthetic && !env().install.vfs.exists(p))
            return false;
        if (isApt)
        {
            // synthetic redirector: FORM APT { FORM 0000 { NAME "appearance/mesh/synthetic.msh" } }
            const char name[] = "appearance/mesh/synthetic.msh";
            const uint32_t nameLength = static_cast<uint32_t>(sizeof(name));
            const uint32_t chunk = nameLength, form0 = 4 + 8 + chunk, apt = 4 + 8 + form0;
            data.clear();
            auto put4 = [&](const char *t) { data.insert(data.end(), t, t + 4); };
            auto put32 = [&](uint32_t v) { for (int i = 3; i >= 0; --i) data.push_back(static_cast<uint8_t>(v >> (8 * i))); };
            put4("FORM"); put32(apt); put4("APT ");
            put4("FORM"); put32(form0); put4("0000");
            put4("NAME"); put32(chunk);
            data.insert(data.end(), name, name + nameLength);
            return true;
        }
        static const uint8_t nrnd[12] = {'F', 'O', 'R', 'M', 0, 0, 0, 4, 'N', 'R', 'N', 'D'};
        data.assign(nrnd, nrnd + 12);
        return true;
    }
    inline bool aptLogging() { return false; }
    inline void aptTouch(const char *) {}

    // ---- fake texture / shader / render world (counts every fetch and release) --------------------------------------------------------------------
    struct Fakes
    {
        int textureFetches = 0;
        int textureReleases = 0;
        int defaultEnvFetches = 0;
        int shaderFetches = 0;
        int shaderReleases = 0;
        int notifications = 0;
        std::set<std::string> textureNames;
        std::set<std::string> shaderNames;
        uint8_t textureStorage[4096];
        uint8_t shaderStorage[4096];
        int nextTexture = 0;
        int nextShader = 0;
        std::map<std::string, const Texture *> textures;
        std::map<std::string, const Shader *> shaders;
    };
    inline Fakes &fakes()
    {
        static Fakes f;
        return f;
    }

    inline const Texture *fakeFetchTexture(const char *name)
    {
        Fakes &f = fakes();
        ++f.textureFetches;
        f.textureNames.insert(name);
        std::map<std::string, const Texture *>::iterator i = f.textures.find(name);
        if (i == f.textures.end())
            i = f.textures.insert(std::make_pair(std::string(name), reinterpret_cast<const Texture *>(&f.textureStorage[(f.nextTexture++) % 4000]))).first;
        return i->second;
    }
    inline const Texture *fakeFetchDefaultEnvironmentTexture()
    {
        ++fakes().defaultEnvFetches;
        return reinterpret_cast<const Texture *>(&fakes().textureStorage[4090]);
    }
    inline void fakeReleaseTexture(const Texture *) { ++fakes().textureReleases; }
    inline const Shader *fakeFetchShader(const char *name)
    {
        Fakes &f = fakes();
        ++f.shaderFetches;
        f.shaderNames.insert(name);
        std::map<std::string, const Shader *>::iterator i = f.shaders.find(name);
        if (i == f.shaders.end())
            i = f.shaders.insert(std::make_pair(std::string(name), reinterpret_cast<const Shader *>(&f.shaderStorage[(f.nextShader++) % 4000]))).first;
        return i->second;
    }
    inline void fakeReleaseShader(const Shader *) { ++fakes().shaderReleases; }
    inline void fakeAddObjectNotifications(Object &) { ++fakes().notifications; }

    inline void installFakeHooks()
    {
        EnvironmentExternals::hooks().fetchTexture = &fakeFetchTexture;
        EnvironmentExternals::hooks().fetchDefaultEnvironmentTexture = &fakeFetchDefaultEnvironmentTexture;
        EnvironmentExternals::hooks().releaseTexture = &fakeReleaseTexture;
        EnvironmentExternals::hooks().fetchShader = &fakeFetchShader;
        EnvironmentExternals::hooks().releaseShader = &fakeReleaseShader;
        EnvironmentExternals::hooks().addObjectNotifications = &fakeAddObjectNotifications;
    }

    // names of all files of the install that start with `prefix` and end with `suffix` (union over the mounted archives, sorted)
    inline std::set<std::string> listFiles(const std::string &prefix, const std::string &suffix)
    {
        std::set<std::string> found;
        const std::vector<std::string> &order = env().install.vfs.mountOrder();
        for (size_t m = 0; m < order.size(); ++m)
        {
            TreeFileArchive a;
            if (!a.open(order[m]))
                continue;
            for (size_t k = 0; k < a.entries().size(); ++k)
            {
                const std::string &n = a.entries()[k].name;
                if (n.size() >= prefix.size() + suffix.size() && n.compare(0, prefix.size(), prefix) == 0 &&
                    n.compare(n.size() - suffix.size(), suffix.size(), suffix) == 0)
                    found.insert(n);
            }
        }
        return found;
    }

    // ---- a tiny IFF writer for synthetic files -----------------------------------------------------------------------------------------------
    class IffBuilder
    {
    public:
        void beginForm(const char *tag)
        {
            put4("FORM");
            m_open.push_back(m_data.size());
            put32(0);
            put4(tag);
        }
        void endForm()
        {
            const size_t at = m_open.back();
            m_open.pop_back();
            const uint32_t size = static_cast<uint32_t>(m_data.size() - at - 4);
            m_data[at] = static_cast<uint8_t>(size >> 24);
            m_data[at + 1] = static_cast<uint8_t>(size >> 16);
            m_data[at + 2] = static_cast<uint8_t>(size >> 8);
            m_data[at + 3] = static_cast<uint8_t>(size);
        }
        void beginChunk(const char *tag)
        {
            put4(tag);
            m_open.push_back(m_data.size());
            put32(0);
        }
        void endChunk()
        {
            const size_t at = m_open.back();
            m_open.pop_back();
            const uint32_t size = static_cast<uint32_t>(m_data.size() - at - 4);
            m_data[at] = static_cast<uint8_t>(size >> 24);
            m_data[at + 1] = static_cast<uint8_t>(size >> 16);
            m_data[at + 2] = static_cast<uint8_t>(size >> 8);
            m_data[at + 3] = static_cast<uint8_t>(size);
        }
        void str(const std::string &v) { m_data.insert(m_data.end(), v.begin(), v.end()); m_data.push_back(0); }
        void i32(int32_t v) { for (int i = 0; i < 4; ++i) m_data.push_back(static_cast<uint8_t>(static_cast<uint32_t>(v) >> (8 * i))); }
        void f32(float v) { uint32_t u; std::memcpy(&u, &v, 4); i32(static_cast<int32_t>(u)); }
        const std::vector<uint8_t> &data() const { return m_data; }

    private:
        void put4(const char *t) { for (int i = 0; i < 4; ++i) m_data.push_back(static_cast<uint8_t>(t[i])); }
        void put32(uint32_t v) { for (int i = 3; i >= 0; --i) m_data.push_back(static_cast<uint8_t>(v >> (8 * i))); }
        std::vector<uint8_t> m_data;
        std::vector<size_t> m_open;
    };

    // IffProvider over an in-memory file map (synthetic files for IffSource / EnvironmentExternals::readFile)
    class MemoryFiles : public IffProvider
    {
    public:
        std::map<std::string, std::vector<uint8_t> > files;
        virtual bool exists(const std::string &path) const { return files.count(path) != 0; }
        virtual bool read(const std::string &path, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::vector<uint8_t> >::const_iterator i = files.find(path);
            if (i == files.end())
                return false;
            out = i->second;
            return true;
        }
    };

    // Opens the client install (when `needInstall`) and installs the engine singletons.  Returns false when the install is not available.
    inline bool init(int &argc, char **argv, bool needInstall = true)
    {
        Env &e = env();
        e.clientDir = clientDirFromArgs(argc, argv);
        const bool loaded = e.install.load(e.clientDir);
        e.synthetic = !loaded;
        if (needInstall && !loaded)
        {
            std::printf("cannot load the client config from %s\n", e.clientDir.c_str());
            return false;
        }
        PerThreadData::install();
        Transform::install();
        MemoryBlockManager::install(false);
        PersistentCrcString::install();
        CrcLowerString::install();
        WatchedByList::install();
        FoundationDebug::setThrowOnFatal(true);
        SetupSharedUtility::install();
        if (loaded)
        {
            IffSource::setTreeFile(&e.install.vfs);
            EnvironmentExternals::setTreeFile(&e.install.vfs);
        }

        static AppearanceTemplateList::FileProvider provider;
        provider.exists = &aptExists;
        provider.readFile = &aptRead;
        provider.isLoggingFiles = &aptLogging;
        provider.touchFile = &aptTouch;
        AppearanceTemplateList::setFileProvider(&provider);
        SetupSharedObjectCore::Data data;
        data.slot.setUseSlotIdManager(true);
        data.useTimedTemplates = false;
        data.ensureDefaultAppearanceExists = false;
        SetupSharedObjectCore::install(data, e.install.cfg);
        AppearanceTemplateList::setFileProvider(&provider);

        installFakeHooks();
        e.ok = true;
        return true;
    }
}
