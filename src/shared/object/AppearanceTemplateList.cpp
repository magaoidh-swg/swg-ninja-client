// AppearanceTemplateList.cpp -- the process-wide cache of appearance templates; the globals and the file adapter are described in
// AppearanceTemplateList.h.
//
// A template is either named (found again by its file name) or anonymous (built from an Iff by the caller).  Named templates whose
// last reference goes may be parked in a timed list for keepTime + a random part of keepEpsilon seconds; fetching the name again in
// that time revives the parked template instead of loading it again.  Files that end in ".apt" are redirectors naming the real file.
#include "AppearanceTemplateList.h"
#include "LessPointerComparator.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "ConfigSharedObject.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "FrameStutter.h"
#include "Iff.h"
#include "ObjectExternals.h"
#include "Random.h"
#include "RandomGenerator.h"
#include "TreeFile.h"

#include <cstring>
#include <map>
#include <set>
#include <string>

namespace
{
    using CreateFunction = AppearanceTemplateList::CreateFunction;
    using ByName = LessPointerComparator;   // CrcString::operator< on the pointed-to names

    struct Parked
    {
        float secondsLeft;                  // map node +0x14
        AppearanceTemplate *parkedTemplate;  // map node +0x18
    };

    const Tag TAG_APT = TAG_STR("APT ");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_NAME = TAG_STR("NAME");
    const Tag TAG_MESH = TAG_STR("MESH");
    const char *const kDefaultTemplate = "appearance/defaultappearance.apt";
    const char *const kRedirectorExtension = ".apt";

    struct Cache
    {
        std::map<Tag, CreateFunction> creators;
        std::map<const CrcString *, const CrcString *, ByName> redirects;                 // both strings owned
        std::set<AppearanceTemplate *> anonymous;
        std::map<const CrcString *, AppearanceTemplate *, ByName> named;
        std::map<const CrcString *, Parked, ByName> parked;
        float keepTime = 0.0f;
        float keepEpsilon = 0.0f;
        bool installed = false;
        bool useTimedTemplates = false;
        bool allowTimedTemplates = false;
        CreateFunction unboundCreator = nullptr;                                          // reconstruction hook
    };
    Cache g_cache;

    // reconstruction diagnostics (see the header): the requests the default appearance answered
    struct Fallbacks
    {
        std::map<std::string, int> byName;                                   // "<reason>: <name>" -> requests
        int total = 0;
        AppearanceTemplateList::DefaultFallbackObserver observer = nullptr;
    };
    Fallbacks g_fallbacks;

    // ------------------------------------------------------------------
    // file access adapter (see the header)

    AppearanceTemplateList::FileProvider g_files = { nullptr, nullptr, nullptr, nullptr };
    const TreeFile *g_treeFile = nullptr;

    bool treeExists(const char *path)
    {
        return g_treeFile != nullptr && g_treeFile->exists(path);
    }

    bool treeRead(const char *path, std::vector<uint8_t> &bytes)
    {
        return g_treeFile != nullptr && g_treeFile->open(path, bytes);
    }

    bool treeNotLogging()
    {
        return false;
    }

    void treeTouchNothing(const char *)
    {
    }

    bool readWholeFile(const char *path, std::vector<uint8_t> &bytes)
    {
        return g_files.readFile != nullptr && g_files.readFile(path, bytes);
    }

    bool hasName(const AppearanceTemplate &appearanceTemplate)
    {
        const char *const name = appearanceTemplate.getCrcName().getString();
        return name != nullptr && name[0] != '\0';
    }

    void keepAnonymous(AppearanceTemplate *appearanceTemplate)
    {
        g_cache.anonymous.insert(appearanceTemplate);
    }

    void keepNamed(AppearanceTemplate *appearanceTemplate)   // an entry of the same name stays
    {
        g_cache.named.insert(std::make_pair(&appearanceTemplate->getCrcName(), appearanceTemplate));
    }

    // parked for keepTime + random / 2^31 * keepEpsilon seconds (an entry of the same name stays)
    void park(AppearanceTemplate *appearanceTemplate)
    {
        const int32_t draw = Random::generator() != nullptr ? Random::generator()->random() : 0;   // RandomGenerator::random on the global generator
        const double spread = static_cast<double>(draw) * static_cast<double>(g_cache.keepEpsilon) * 4.656613e-10f;
        const Parked entry = { static_cast<float>(spread + static_cast<double>(g_cache.keepTime)), appearanceTemplate };
        g_cache.parked.insert(std::make_pair(&appearanceTemplate->getCrcName(), entry));
    }

    void forget(AppearanceTemplate *appearanceTemplate)
    {
        if (hasName(*appearanceTemplate))
            g_cache.named.erase(&appearanceTemplate->getCrcName());
        else
            g_cache.anonymous.erase(appearanceTemplate);
    }

    // the name a redirector file (".apt") points to; read once and remembered
    const CrcString &redirectTarget(const char *redirectorFile, const TemporaryCrcString &key)
    {
        const auto known = g_cache.redirects.find(&key);
        if (known != g_cache.redirects.end())
            return *known->second;

        std::vector<uint8_t> bytes;
        if (!readWholeFile(redirectorFile, bytes))
            Fatal("Could not open appearance file %s", redirectorFile);
        Iff iff(bytes);
        iff.enterForm(TAG_APT);
        iff.enterForm(TAG_0000);
        iff.enterChunk(TAG_NAME);
        std::string target = iff.read_string();
        if (target.size() > 511)
            target.resize(511);   // the original reads into a 512-byte buffer
        if (std::strstr(target.c_str(), kRedirectorExtension) != nullptr)
            Fatal("multiple levels of indirection found for appearance template redirector files %s(%s)", redirectorFile, target.c_str());

        const CrcString *const value = new PersistentCrcString(target.c_str(), true);
        const CrcString *const name = new PersistentCrcString(key);
        return *g_cache.redirects.insert(std::make_pair(name, value)).first->second;
    }

    // a template loaded through the creator bound to its form tag (or, for meshes with the asynchronous loader, the MESH creator)
    AppearanceTemplate *load(const char *name)
    {
        if (ObjectExternals::hooks().asynchronousLoaderIsEnabled() && (std::strstr(name, ".MSH") != nullptr || std::strstr(name, ".msh") != nullptr))
        {
            const auto mesh = g_cache.creators.find(TAG_MESH);
            if (mesh != g_cache.creators.end())
                if (AppearanceTemplate *const asynchronous = mesh->second(name, nullptr))
                    return asynchronous;
        }

        std::vector<uint8_t> bytes;
        if (!readWholeFile(name, bytes))
            Fatal("Could not open appearance file %s", name);
        Iff iff(bytes);
        const Tag form = iff.getCurrentName();
        const auto creator = g_cache.creators.find(form);
        if (creator != g_cache.creators.end())
            return creator->second(name, &iff);

        // the original goes on with an invalid template here; a host that wants to keep running installs a stand-in creator
        if (g_cache.unboundCreator == nullptr)
            Fatal("AppearanceTemplate binding %s not found", tagToString(form).c_str());
        return g_cache.unboundCreator(name, &iff);
    }

    // redirect, then the named cache, then the parked templates, then a load
    AppearanceTemplate *create(const char *fileName)
    {
        const TemporaryCrcString key(fileName, true);

        if (std::strstr(fileName, kRedirectorExtension) != nullptr)
            return create(redirectTarget(fileName, key).getString());

        const auto cached = g_cache.named.find(&key);
        if (cached != g_cache.named.end())
            return cached->second;

        AppearanceTemplate *result = nullptr;
        if (g_cache.useTimedTemplates)
        {
            const auto waiting = g_cache.parked.find(&key);
            if (waiting != g_cache.parked.end())
            {
                result = waiting->second.parkedTemplate;
                g_cache.parked.erase(waiting);
            }
        }
        if (result == nullptr)
        {
            FrameStutter::Scope stutterScope("appearanceTemplate");     // diagnostics: a template loaded in a long frame
            result = load(key.getString());
        }

        if (result != nullptr)
            keepNamed(result);
        return result;
    }
}

// ======================================================================
// file access adapter

void AppearanceTemplateList::setFileProvider(const FileProvider *provider)
{
    if (provider != nullptr)
        g_files = *provider;
    else
        g_files = FileProvider{ nullptr, nullptr, nullptr, nullptr };
}

void AppearanceTemplateList::setTreeFile(const TreeFile *treeFile)
{
    g_treeFile = treeFile;
    g_files = FileProvider{ &treeExists, &treeRead, &treeNotLogging, &treeTouchNothing };
}

bool AppearanceTemplateList::fileExists(const char *path)
{
    return g_files.exists != nullptr && g_files.exists(path);
}

// ======================================================================

// The six debug flags it registers (SharedObject/AppearanceTemplateList: debugReport, reportTimedTemplates
// debugReportVerbose, useTimedTemplates, logCreate, logFetch) are not reconstructed.
void AppearanceTemplateList::install(bool useTimedTemplates, bool ensureDefaultAppearanceExists)
{
    g_cache.installed = true;
    g_cache.useTimedTemplates = useTimedTemplates;
    g_cache.keepTime = ConfigSharedObject::getAppearanceTemplateListKeepTime();
    g_cache.keepEpsilon = ConfigSharedObject::getAppearanceTemplateListKeepEpsilon();

    if (ensureDefaultAppearanceExists && !fileExists(getDefaultAppearanceTemplateName()))
        Fatal("%s could not be found. Are your paths set up correctly?", getDefaultAppearanceTemplateName());

    // while TreeFile logs file accesses, the default appearance is opened once so that it shows up in the log
    if (g_files.isLoggingFiles != nullptr && g_files.isLoggingFiles() && g_files.touchFile != nullptr)
        g_files.touchFile(getDefaultAppearanceTemplateName());

    ExitChain::add(&AppearanceTemplateList::remove, "AppearanceTemplateList::remove", 0, false);
}

bool AppearanceTemplateList::isInstalled()
{
    return g_cache.installed;
}

// the redirector strings are deleted.  The original leaves the map nodes behind; here the map is emptied so that the
// list can be installed again.
void AppearanceTemplateList::remove()
{
    g_cache.installed = false;
    for (const auto &entry : g_cache.redirects)
    {
        delete entry.first;
        delete entry.second;
    }
    g_cache.redirects.clear();
}

// reconstruction hook: the creator for form tags that have no binding (default: Fatal, see load())
void AppearanceTemplateList::setUnboundBindingFunction(CreateFunction createFunction)
{
    g_cache.unboundCreator = createFunction;
}

void AppearanceTemplateList::assignBinding(Tag tag, CreateFunction createFunction)
{
    g_cache.creators[tag] = createFunction;
}

void AppearanceTemplateList::removeBinding(Tag tag)
{
    g_cache.creators.erase(tag);
}

bool AppearanceTemplateList::hasBinding(Tag tag)
{
    return g_cache.creators.count(tag) != 0;
}

// parked templates whose time ran out are deleted.  The original keeps an entry while (left < 0) == (left == 0), which is
// true for a positive (or unordered) time only.
void AppearanceTemplateList::update(float elapsedTime)
{
    auto entry = g_cache.parked.begin();
    while (entry != g_cache.parked.end())
    {
        float &left = entry->second.secondsLeft;
        left -= elapsedTime;
        if ((left < 0.0f) == (left == 0.0f))
        {
            ++entry;
            continue;
        }
        delete entry->second.parkedTemplate;
        entry = g_cache.parked.erase(entry);
    }
}

// forbidding timed templates lets every parked one expire at once
void AppearanceTemplateList::setAllowTimedTemplates(bool allow)
{
    g_cache.allowTimedTemplates = allow;
    if (!allow)
        update(g_cache.keepEpsilon + g_cache.keepTime);
}

void AppearanceTemplateList::garbageCollect()
{
    if (g_cache.allowTimedTemplates)
    {
        setAllowTimedTemplates(false);
        setAllowTimedTemplates(true);
    }
    for (const auto &entry : g_cache.named)
        entry.second->garbageCollect();
}

const char *AppearanceTemplateList::getDefaultAppearanceTemplateName()
{
    return kDefaultTemplate;
}

// a missing or empty name falls back to the default appearance
const AppearanceTemplate *AppearanceTemplateList::fetch(const char *fileName)
{
    const bool named = fileName != nullptr && fileName[0] != '\0';
    const bool usable = named && fileExists(fileName);
    if (!usable)
        noteDefaultFallback(named ? fileName : "", named ? "file not found" : "no name");   // diagnostics, no behaviour
    return fetch(create(usable ? fileName : getDefaultAppearanceTemplateName()));
}

const AppearanceTemplate *AppearanceTemplateList::fetch(const AppearanceTemplate *appearanceTemplate)
{
    if (appearanceTemplate != nullptr)
        appearanceTemplate->incrementReference();
    return appearanceTemplate;
}

// an anonymous template from the creator of the Iff's current form (none for an unbound form)
const AppearanceTemplate *AppearanceTemplateList::fetch(Iff *iff)
{
    const auto creator = g_cache.creators.find(iff->getCurrentName());
    if (creator == g_cache.creators.end())
        return nullptr;
    AppearanceTemplate *const made = creator->second(nullptr, iff);
    keepAnonymous(made);
    return fetch(made);
}

const AppearanceTemplate *AppearanceTemplateList::fetchNew(AppearanceTemplate *appearanceTemplate)
{
    if (hasName(*appearanceTemplate))
        keepNamed(appearanceTemplate);
    else
        keepAnonymous(appearanceTemplate);
    return fetch(appearanceTemplate);
}

// the last release parks a named template (when timed templates are used and allowed) or deletes it
void AppearanceTemplateList::release(const AppearanceTemplate *appearanceTemplate)
{
    if (appearanceTemplate == nullptr || appearanceTemplate->decrementReference() > 0)
        return;
    AppearanceTemplate *const owned = const_cast<AppearanceTemplate *>(appearanceTemplate);
    forget(owned);
    if (g_cache.useTimedTemplates && g_cache.allowTimedTemplates && hasName(*owned))
        park(owned);
    else
        delete owned;
}

Appearance *AppearanceTemplateList::createAppearance(const char *fileName)
{
    const AppearanceTemplate *const source = fetch(fileName);
    Appearance *const made = source->createAppearance();
    release(source);
    return made;
}

// ----------------------------------------------------------------------
// inspection (tests)

size_t AppearanceTemplateList::getBindingCount()
{
    return g_cache.creators.size();
}

size_t AppearanceTemplateList::getNamedTemplateCount()
{
    return g_cache.named.size();
}

size_t AppearanceTemplateList::getAnonymousTemplateCount()
{
    return g_cache.anonymous.size();
}

size_t AppearanceTemplateList::getTimedTemplateCount()
{
    return g_cache.parked.size();
}

size_t AppearanceTemplateList::getRedirectorCount()
{
    return g_cache.redirects.size();
}

const char *AppearanceTemplateList::getRedirectTarget(const char *redirectorFileName)
{
    const TemporaryCrcString key(redirectorFileName, true);
    const auto found = g_cache.redirects.find(&key);
    return found != g_cache.redirects.end() ? found->second->getString() : nullptr;
}

// ----------------------------------------------------------------------
// reconstruction diagnostics (no counterpart in the original)

void AppearanceTemplateList::setDefaultFallbackObserver(DefaultFallbackObserver observer)
{
    g_fallbacks.observer = observer;
}

void AppearanceTemplateList::noteDefaultFallback(const char *requestedName, const char *reason)
{
    const std::string key = std::string(reason != nullptr ? reason : "?") + ": " + (requestedName != nullptr ? requestedName : "");
    ++g_fallbacks.total;
    if (++g_fallbacks.byName[key] == 1 && g_fallbacks.observer != nullptr)
        g_fallbacks.observer(requestedName != nullptr ? requestedName : "", reason != nullptr ? reason : "?");
}

int AppearanceTemplateList::getDefaultFallbackCount()
{
    return g_fallbacks.total;
}

const std::map<std::string, int> &AppearanceTemplateList::getDefaultFallbacks()
{
    return g_fallbacks.byName;
}

void AppearanceTemplateList::clearDefaultFallbacks()
{
    g_fallbacks.byName.clear();
    g_fallbacks.total = 0;
}

bool AppearanceTemplateList::isDefaultAppearanceTemplate(const AppearanceTemplate *appearanceTemplate)
{
    if (appearanceTemplate == nullptr)
        return false;
    const char *const name = appearanceTemplate->getCrcName().getString();
    if (name == nullptr || name[0] == '\0')
        return false;
    const char *const target = getRedirectTarget(getDefaultAppearanceTemplateName());
    const TemporaryCrcString actual(name, true);
    if (target != nullptr && actual == TemporaryCrcString(target, true))
        return true;
    return actual == TemporaryCrcString(getDefaultAppearanceTemplateName(), true);
}
