// ClientObjectTestSupport.h -- shared set-up of the asset based clientGame object tests: the client install VFS behind the object template / iff /
// appearance seams, the fake NetworkIdManager, and an independent raw reader of object template parameters.
#pragma once

#include "InstallVfs.h"

#include "AppearanceTemplateList.h"
#include "ArrangementDescriptorList.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplateInstall.h"
#include "IffSource.h"
#include "NoRenderAppearance.h"
#include "ObjectExternals.h"
#include "ObjectTemplateList.h"
#include "ObjectTemplateSupport.h"
#include "SlotDescriptorList.h"
#include "SlotIdManager.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "SetupSharedObjectCore.h"
#include "SetupSharedUtility.h"
#include "Transform.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace cotest
{
    struct Env
    {
        InstallVfs install;
        std::string clientDir;
        bool ok = false;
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

    // ---- the appearance seam: .apt files come from the install, everything else is replaced by an empty 'NRND' form (the mesh / lod / skeletal loaders belong to the
    // client appearance library) so that only the NAME of the appearance template is exercised
    inline bool aptExists(const char *path) { return env().install.vfs.exists(path); }
    inline bool aptRead(const char *path, std::vector<uint8_t> &data)
    {
        const std::string p = lower(path);
        if (p.size() > 4 && p.compare(p.size() - 4, 4, ".apt") == 0)
            return env().install.vfs.open(p, data);
        if (!env().install.vfs.exists(p))
            return false;
        static const uint8_t nrnd[12] = {'F', 'O', 'R', 'M', 0, 0, 0, 4, 'N', 'R', 'N', 'D'};
        data.assign(nrnd, nrnd + 12);
        return true;
    }
    inline bool aptLogging() { return false; }
    inline void aptTouch(const char *) {}

    // fake NetworkIdManager
    inline std::map<int64_t, Object *> &idMap()
    {
        static std::map<int64_t, Object *> m;
        return m;
    }

    // Opens the client install and installs everything the object classes read: object templates (crc table), slot / arrangement descriptors, the appearance
    // template list, the Client*ObjectTemplate bindings and a NetworkIdManager.  Returns false when the install is not available.
    inline bool init(int &argc, char **argv)
    {
        Env &e = env();
        e.clientDir = clientDirFromArgs(argc, argv);
        if (!e.install.load(e.clientDir))
        {
            std::printf("cannot load the client config from %s\n", e.clientDir.c_str());
            return false;
        }
        PerThreadData::install();
        Transform::install();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        SetupSharedUtility::install();   // DataTableManager and the data table cell pools
        ObjectTemplateSupport::setFileOpener([](const std::string &n, std::vector<uint8_t> &out) { return env().install.vfs.open(n, out); });
        IffSource::setTreeFile(&e.install.vfs);

        AppearanceTemplateList::FileProvider provider;
        provider.exists = &aptExists;
        provider.readFile = &aptRead;
        provider.isLoggingFiles = &aptLogging;
        provider.touchFile = &aptTouch;
        AppearanceTemplateList::setFileProvider(&provider);

        // SetupSharedObject::install: config, appearance template list, NRND binding, extents, object template list (crc table), Object,
        // slot / arrangement descriptors
        SetupSharedObjectCore::Data data;
        data.slot.setUseSlotIdManager(true);
        data.useTimedTemplates = false;
        data.ensureDefaultAppearanceExists = false;
        SetupSharedObjectCore::install(data, e.install.cfg);
        AppearanceTemplateList::setFileProvider(&provider);   // (install keeps the provider; set again for clarity)

        ClientObjectTemplates::installAll(false);

        ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { idMap()[o->getNetworkId().getValue()] = o; };
        ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o)
        {
            std::map<int64_t, Object *>::iterator i = idMap().find(o->getNetworkId().getValue());
            if (i != idMap().end() && i->second == o)
                idMap().erase(i);
        };
        ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object *
        {
            std::map<int64_t, Object *>::iterator i = idMap().find(id.getValue());
            return i == idMap().end() ? 0 : i->second;
        };
        ClientObjectExternals::hooks().hasScene = []() { return true; };
        e.ok = true;
        return true;
    }

    // ---- an independent raw reader of object template parameters ---------------------------------------------------------------------------------
    inline uint32_t be32(const uint8_t *p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }

    struct RawNode
    {
        std::string name;
        bool isForm;
        size_t dataOff, dataLen;
    };
    inline std::vector<RawNode> rawChildren(const std::vector<uint8_t> &d, size_t off, size_t len)
    {
        std::vector<RawNode> r;
        size_t p = off;
        const size_t end = off + len;
        while (p + 8 <= end)
        {
            const uint32_t sz = be32(&d[p + 4]);
            RawNode n;
            const std::string t(reinterpret_cast<const char *>(&d[p]), 4);
            if (t == "FORM" || t == "CAT " || t == "LIST")
            {
                n.isForm = true;
                n.name.assign(reinterpret_cast<const char *>(&d[p + 8]), 4);
                n.dataOff = p + 12;
                n.dataLen = sz - 4;
            }
            else
            {
                n.isForm = false;
                n.name = t;
                n.dataOff = p + 8;
                n.dataLen = sz;
            }
            r.push_back(n);
            p += 8 + sz;
        }
        return r;
    }

    // root FORM tag and the DERV base template name of a template file
    inline bool rawRootAndDerv(const std::vector<uint8_t> &d, std::string &rootTag, std::string &derv)
    {
        if (d.size() < 12 || std::memcmp(d.data(), "FORM", 4) != 0)
            return false;
        rootTag.assign(reinterpret_cast<const char *>(&d[8]), 4);
        derv.clear();
        const size_t len = be32(&d[4]) - 4;
        const std::vector<RawNode> ch = rawChildren(d, 12, len);
        for (size_t i = 0; i < ch.size(); ++i)
            if (ch[i].isForm && ch[i].name == "DERV")
            {
                const std::vector<RawNode> dc = rawChildren(d, ch[i].dataOff, ch[i].dataLen);
                if (!dc.empty() && !dc[0].isForm)
                    derv.assign(reinterpret_cast<const char *>(&d[dc[0].dataOff]));
            }
        return true;
    }

    // finds the chunk of parameter `param` anywhere below the form [off, off+len) and returns the pointer / size of the payload after the NUL terminated name
    inline bool rawFindParam(const std::vector<uint8_t> &d, size_t off, size_t len, const char *param, const uint8_t *&payload, size_t &payloadSize)
    {
        const std::vector<RawNode> ch = rawChildren(d, off, len);
        for (size_t i = 0; i < ch.size(); ++i)
        {
            if (ch[i].isForm)
            {
                if (ch[i].name == "DERV")
                    continue;
                if (rawFindParam(d, ch[i].dataOff, ch[i].dataLen, param, payload, payloadSize))
                    return true;
            }
            else if (ch[i].name.size() == 4 && ch[i].dataLen > std::strlen(param) &&
                     std::memcmp(&d[ch[i].dataOff], param, std::strlen(param) + 1) == 0 && ch[i].name != "0000")
            {
                payload = &d[ch[i].dataOff + std::strlen(param) + 1];
                payloadSize = ch[i].dataLen - std::strlen(param) - 1;
                return true;
            }
        }
        return false;
    }

    // effective String parameter: the file's own value, or the base template's when the file does not set it (type 0 = not set).  `set` false when nobody does.
    inline bool rawEffectiveString(const std::string &name, const char *param, std::string &value, int depth = 0)
    {
        std::vector<uint8_t> d;
        if (depth > 16 || !env().install.vfs.open(name, d))
            return false;
        std::string root, derv;
        if (!rawRootAndDerv(d, root, derv))
            return false;
        const uint8_t *payload = 0;
        size_t size = 0;
        if (rawFindParam(d, 12, be32(&d[4]) - 4, param, payload, size) && size >= 1 && payload[0] == 1)
        {
            value.assign(reinterpret_cast<const char *>(payload + 1));
            return true;
        }
        if (!derv.empty())
            return rawEffectiveString(lower(derv), param, value, depth + 1);
        return false;
    }

    inline bool rawEffectiveBool(const std::string &name, const char *param, bool &value, int depth = 0)
    {
        std::vector<uint8_t> d;
        if (depth > 16 || !env().install.vfs.open(name, d))
            return false;
        std::string root, derv;
        if (!rawRootAndDerv(d, root, derv))
            return false;
        const uint8_t *payload = 0;
        size_t size = 0;
        if (rawFindParam(d, 12, be32(&d[4]) - 4, param, payload, size) && size >= 2 && payload[0] == 1)
        {
            value = payload[1] != 0;
            return true;
        }
        if (!derv.empty())
            return rawEffectiveBool(lower(derv), param, value, depth + 1);
        return false;
    }

    // name the appearance template of `appearanceFilename` ends up with: a redirector .apt names its target in its NAME chunk, anything else is the file itself
    inline std::string expectedAppearanceName(const std::string &appearanceFilename)
    {
        const std::string f = lower(appearanceFilename);
        if (f.size() > 4 && f.compare(f.size() - 4, 4, ".apt") == 0)
        {
            std::vector<uint8_t> d;
            if (!env().install.vfs.open(f, d))
                return "";
            // FORM APT { FORM 0000 { CHUNK NAME "target\0" } }
            const std::vector<RawNode> top = rawChildren(d, 12, be32(&d[4]) - 4);
            for (size_t i = 0; i < top.size(); ++i)
                if (top[i].isForm)
                {
                    const std::vector<RawNode> in = rawChildren(d, top[i].dataOff, top[i].dataLen);
                    for (size_t j = 0; j < in.size(); ++j)
                        if (!in[j].isForm && in[j].name == "NAME")
                            return lower(reinterpret_cast<const char *>(&d[in[j].dataOff]));
                }
            return "";
        }
        return f;
    }
}
