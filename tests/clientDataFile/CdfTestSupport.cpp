// CdfTestSupport.cpp -- see CdfTestSupport.h.
#include "CdfTestSupport.h"

#include "Object.h"

namespace cdftest
{
    Object *TestObjectTemplate::createObject() const { return new Object(); }

    Recorder &recorder()
    {
        static Recorder r;
        return r;
    }

    namespace
    {
        uintptr_t s_tokenCounter = 0x1000;
        std::map<std::string, uintptr_t> s_tokens;
        uintptr_t tokenFor(const char *kind, const char *name)
        {
            const std::string key = std::string(kind) + ":" + name;
            std::map<std::string, uintptr_t>::const_iterator i = s_tokens.find(key);
            if (i != s_tokens.end())
                return i->second;
            s_tokens[key] = s_tokenCounter;
            s_tokenCounter += 0x10;
            return s_tokenCounter - 0x10;
        }
        std::string nameOf(const char *kind, uintptr_t token)
        {
            for (std::map<std::string, uintptr_t>::const_iterator i = s_tokens.begin(); i != s_tokens.end(); ++i)
                if (i->second == token && i->first.compare(0, std::strlen(kind) + 1, std::string(kind) + ":") == 0)
                    return i->first.substr(std::strlen(kind) + 1);
            return "?";
        }

        bool s_realAppearance = true;

        const AppearanceTemplate *fetchApp(const char *name)
        {
            recorder().log.push_back(std::string("fetchApp ") + name);
            if (!s_realAppearance)
                return reinterpret_cast<const AppearanceTemplate *>(tokenFor("app", name));
            AppearanceTemplate *&t = recorder().appearanceTemplates[name];
            if (!t)
            {
                t = new AppearanceTemplate(name);
                t->incrementReference();                // the fake list keeps one reference of its own
            }
            t->incrementReference();
            return t;
        }
        void releaseApp(const AppearanceTemplate *t)
        {
            if (!s_realAppearance)
            {
                recorder().log.push_back("releaseApp " + nameOf("app", reinterpret_cast<uintptr_t>(t)));
                return;
            }
            recorder().log.push_back(std::string("releaseApp ") + t->getName());
            t->decrementReference();
        }
        Appearance *createAppearanceFromFile(const char *name)
        {
            const AppearanceTemplate *t = fetchApp(name);
            Appearance *a = t->createAppearance();
            releaseApp(t);
            return a;
        }
        const ObjectTemplate *fetchObj(const char *name)
        {
            recorder().log.push_back(std::string("fetchObj ") + name);
            for (size_t i = 0; i < recorder().missingObjectTemplates.size(); ++i)
                if (recorder().missingObjectTemplates[i] == name)
                    return nullptr;
            TestObjectTemplate *&t = recorder().objectTemplates[name];
            if (!t)
                t = new TestObjectTemplate(name);
            t->addReference();
            return t;
        }
        void releaseObj(const ObjectTemplate *t)
        {
            recorder().log.push_back(std::string("releaseObj ") + t->getName());
            t->releaseReference();
        }
        const SoundTemplate *fetchSnd(const char *name)
        {
            recorder().log.push_back(std::string("fetchSnd ") + name);
            return reinterpret_cast<const SoundTemplate *>(tokenFor("snd", name));
        }
        void releaseSnd(const SoundTemplate *t) { recorder().log.push_back("releaseSnd " + nameOf("snd", reinterpret_cast<uintptr_t>(t))); }
        const ClientEffectTemplate *fetchEffect(const char *name)
        {
            recorder().log.push_back(std::string("fetchEffect ") + name);
            return reinterpret_cast<const ClientEffectTemplate *>(tokenFor("effect", name));
        }
        void releaseEffect(const ClientEffectTemplate *t) { recorder().log.push_back("releaseEffect " + nameOf("effect", reinterpret_cast<uintptr_t>(t))); }
        const ShaderTemplate *fetchShader(const char *name)
        {
            recorder().log.push_back(std::string("fetchShader ") + name);
            return reinterpret_cast<const ShaderTemplate *>(tokenFor("shader", name));
        }
        void releaseShader(const ShaderTemplate *t) { recorder().log.push_back("releaseShader " + nameOf("shader", reinterpret_cast<uintptr_t>(t))); }
        bool fileExists(const char *name)
        {
            for (size_t i = 0; i < recorder().existingFiles.size(); ++i)
                if (recorder().existingFiles[i] == name)
                    return true;
            return false;
        }
    }

    void installFakeHooks(bool realAppearanceTemplates)
    {
        s_realAppearance = realAppearanceTemplates;
        ClientDataFileExternals::resetHooks();
        ClientDataFileExternals::Hooks &h = ClientDataFileExternals::hooks();
        h.fileExists = &fileExists;
        h.fetchAppearanceTemplate = &fetchApp;
        h.releaseAppearanceTemplate = &releaseApp;
        h.createAppearanceFromFile = &createAppearanceFromFile;
        h.fetchObjectTemplate = &fetchObj;
        h.releaseObjectTemplate = &releaseObj;
        h.fetchSoundTemplate = &fetchSnd;
        h.releaseSoundTemplate = &releaseSnd;
        h.fetchClientEffectTemplate = &fetchEffect;
        h.releaseClientEffectTemplate = &releaseEffect;
        h.fetchShaderTemplate = &fetchShader;
        h.releaseShaderTemplate = &releaseShader;
    }

    void uninstallFakeHooks()
    {
        ClientDataFileExternals::resetHooks();
    }

    std::vector<std::string> fetched(const char *kind)
    {
        std::vector<std::string> out;
        const std::string prefix = std::string(kind) + " ";
        for (size_t i = 0; i < recorder().log.size(); ++i)
            if (recorder().log[i].compare(0, prefix.size(), prefix) == 0)
                out.push_back(recorder().log[i].substr(prefix.size()));
        return out;
    }
}
