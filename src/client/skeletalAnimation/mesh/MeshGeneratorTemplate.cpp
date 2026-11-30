// MeshGeneratorTemplate.cpp -- see MeshGeneratorTemplate.h.
#include "MeshGeneratorTemplate.h"
#include "ConfigFile.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Log.h"
#include "MeshGeneratorInterfaces.h"
#include "SkeletalAnimationCommon.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <mutex>

namespace
{
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_NAME = TAG(N, A, M, E);
    const Tag TAG_MLOD = TAG(M, L, O, D);
    const Tag TAG_0000 = TAG_STR("0000");

    struct LessCrcStringPointer { bool operator()(const CrcString *l, const CrcString *r) const { return *l < *r; } };   // LessPointerComparator

    // MeshGeneratorTemplateListNamespace::BindData (operator new(0x18)): +0 creation function, +4 bool supportsAsynchronousLoading
    // +8 PersistentCrcString file extension
    struct BindData
    {
        BindData(MeshGeneratorTemplateList::CreationFunction f, bool a, const CrcString &e) : m_creationFunction(f), m_supportsAsynchronousLoading(a), m_fileExtension(e) {}
        MeshGeneratorTemplateList::CreationFunction m_creationFunction;
        bool                                        m_supportsAsynchronousLoading;
        PersistentCrcString                         m_fileExtension;
    };

    typedef std::map<const CrcString *, MeshGeneratorTemplate *, LessCrcStringPointer> MeshGeneratorTemplateMap;
    typedef std::map<Tag, BindData *>                                                  TagBindDataMap;
    typedef std::map<const CrcString *, const BindData *, LessCrcStringPointer>        ExtensionBindDataMap;

    bool                      s_installed = false;
    MeshGeneratorTemplateMap *s_templates = nullptr;
    TagBindDataMap           *s_bindDataMap = nullptr;
    ExtensionBindDataMap     *s_fileExtensionMap = nullptr;
    // a CRITICAL_SECTION: recursive.  Never destroyed: a template released by a static destructor after this file's statics are gone still
    // finds the section, as the original's static CRITICAL_SECTION is never deleted either.
    std::recursive_mutex &criticalSection()
    {
        static std::recursive_mutex *const section = new std::recursive_mutex();
        return *section;
    }

    // LodMeshGeneratorTemplate statics
    bool s_lodInstalled = false;
    bool s_skipL0 = false;

    bool defaultFalse() { return false; }
}

bool (*MeshAsynchronousLoader::isInstalled)() = defaultFalse;
bool (*MeshAsynchronousLoader::isEnabled)() = defaultFalse;
void (*MeshAsynchronousLoader::add)(const char *, MeshAsynchronousLoader::Callback, void *) = nullptr;
void (*MeshAsynchronousLoader::remove)(MeshAsynchronousLoader::Callback, void *) = nullptr;
void (*MeshAsynchronousLoader::bindFetchReleaseFunctions)(const char *, MeshAsynchronousLoader::FetchNoCreate, MeshAsynchronousLoader::Release) = nullptr;

// ======================================================================================================================
// MeshGeneratorTemplate
// ======================================================================================================================

MeshGeneratorTemplate::MeshGeneratorTemplate(const CrcString &name) : m_name(name), m_referenceCount(0) {}

MeshGeneratorTemplate::~MeshGeneratorTemplate() {}

bool MeshGeneratorTemplate::hasOnlyNonCollidableShaderTemplates() const { return false; }

// count; if (count < 1) { MeshGeneratorTemplateList::stopTracking(this); delete this (vtable slot 5) }.  Deliberate deviation: the decrement and the
// stopTracking happen under the list's critical section (MeshGeneratorTemplateList::releaseReference), so the asynchronous loader's worker -- which looks the template
// up and counts its reference under the same section -- can neither lose an update against the decrement nor pin a template whose last reference is being released
// (see MeshGeneratorTemplate.h).  The deletion stays outside the section, after stopTracking, as in the original.
void MeshGeneratorTemplate::release() const
{
    if (MeshGeneratorTemplateList::releaseReference(*this))
        delete this;                                             // vtable slot 5 (deleting destructor)
}

// ======================================================================================================================
// BasicMeshGeneratorTemplate
// ======================================================================================================================

BasicMeshGeneratorTemplate::BasicMeshGeneratorTemplate(const CrcString &name) : MeshGeneratorTemplate(name) {}

int BasicMeshGeneratorTemplate::getDetailCount() const { return 1; }

const BasicMeshGeneratorTemplate *BasicMeshGeneratorTemplate::fetchBasicMeshGeneratorTemplate(int detailIndex) const
{
    (void)detailIndex;      // VALIDATE_RANGE_INCLUSIVE_EXCLUSIVE(0, detailIndex, 1) is a debug-only check
    fetch();
    return this;
}

// ======================================================================================================================
// MeshGenerator
// ======================================================================================================================

// ctor (the SkeletalMeshGenerator ctor): stores the template and fetches it
MeshGenerator::MeshGenerator(const MeshGeneratorTemplate *meshGeneratorTemplate)
    : m_meshGeneratorTemplate(meshGeneratorTemplate), m_referenceCount(0), m_modificationHandlers(nullptr)
{
    m_meshGeneratorTemplate->fetch();
}

// releases the template, deletes the handler vector
MeshGenerator::~MeshGenerator()
{
    m_meshGeneratorTemplate->release();
    delete m_modificationHandlers;
}

bool MeshGenerator::isReadyForUse() const { return true; }

Appearance *MeshGenerator::createAppearance() const { return nullptr; }

void MeshGenerator::release() const
{
    --m_referenceCount;
    if (m_referenceCount < 1)
        delete this;
}

void MeshGenerator::registerModificationHandler(ModificationHandler handler, const void *context)
{
    if (!m_modificationHandlers)
        m_modificationHandlers = new std::vector<ModificationHandlerInfo>();
    ModificationHandlerInfo info;
    info.m_handler = handler;
    info.m_context = context;
    m_modificationHandlers->push_back(info);
}

void MeshGenerator::deregisterModificationHandler(ModificationHandler handler, const void *context)
{
    if (!m_modificationHandlers)
        return;                                                  // DEBUG_WARNING("no ModificationHandler entries have been made.")
    for (std::vector<ModificationHandlerInfo>::iterator it = m_modificationHandlers->begin(); it != m_modificationHandlers->end(); ++it)
        if (it->m_handler == handler && it->m_context == context)
        {
            m_modificationHandlers->erase(it);
            return;
        }
}

void MeshGenerator::signalModified()
{
    if (m_modificationHandlers)
    {
        // the original walks begin..end of the live vector; copy so a handler may (de)register without invalidating the walk
        const std::vector<ModificationHandlerInfo> handlers(*m_modificationHandlers);
        for (size_t i = 0; i < handlers.size(); ++i)
            (*handlers[i].m_handler)(handlers[i].m_context, *this);
    }
}

// ======================================================================================================================
// MeshGeneratorTemplateList
// ======================================================================================================================

// the registry maps live from install until the ExitChain callback
void MeshGeneratorTemplateList::install()
{
    if (s_installed)
        return;
    s_installed = true;
    s_templates = new MeshGeneratorTemplateMap();
    s_bindDataMap = new TagBindDataMap();
    s_fileExtensionMap = new ExtensionBindDataMap();
    ExitChain::add(MeshGeneratorTemplateList::remove, "MeshGeneratorTemplateList");
}

void MeshGeneratorTemplateList::remove()
{
    if (!s_installed)
        return;
    s_installed = false;
    if (s_bindDataMap)
        for (TagBindDataMap::iterator it = s_bindDataMap->begin(); it != s_bindDataMap->end(); ++it)
            delete it->second;
    delete s_bindDataMap;
    s_bindDataMap = nullptr;
    delete s_fileExtensionMap;
    s_fileExtensionMap = nullptr;
    delete s_templates;
    s_templates = nullptr;
}

bool MeshGeneratorTemplateList::isInstalled() { return s_installed; }

int MeshGeneratorTemplateList::getTrackedTemplateCount() { return s_templates ? static_cast<int>(s_templates->size()) : 0; }

bool MeshGeneratorTemplateList::registerMeshGeneratorTemplate(Tag meshGeneratorTag, CreationFunction creationFunction, bool supportsAsynchronousLoading,
                                                              const CrcString &fileExtension)
{
    if (s_bindDataMap->find(meshGeneratorTag) != s_bindDataMap->end())
        return false;            // DEBUG_FATAL "tried to register multiple classes with tag" is compiled out of the release build
    BindData *const bindData = new BindData(creationFunction, supportsAsynchronousLoading, fileExtension);
    s_bindDataMap->insert(std::make_pair(meshGeneratorTag, bindData));
    const char *const extension = fileExtension.getString();
    if (supportsAsynchronousLoading && extension && std::strlen(extension) != 0)
        s_fileExtensionMap->insert(std::make_pair(static_cast<const CrcString *>(&bindData->m_fileExtension), static_cast<const BindData *>(bindData)));
    return true;
}

bool MeshGeneratorTemplateList::deregisterMeshGeneratorTemplate(Tag meshGeneratorTag)
{
    TagBindDataMap::iterator it = s_bindDataMap->find(meshGeneratorTag);
    if (it == s_bindDataMap->end())
        return false;
    BindData *const bindData = it->second;
    ExtensionBindDataMap::iterator ext = s_fileExtensionMap->find(&bindData->m_fileExtension);
    if (ext != s_fileExtensionMap->end())
        s_fileExtensionMap->erase(ext);
    s_bindDataMap->erase(it);
    delete bindData;
    return true;
}

const MeshGeneratorTemplate *MeshGeneratorTemplateList::fetch(const CrcString &filename) { return fetch(filename, true); }

const MeshGeneratorTemplate *MeshGeneratorTemplateList::fetchNoCreate(const char *fileName)
{
    return static_cast<const MeshGeneratorTemplate *>(asynchronousLoaderFetchNoCreate(fileName));
}

const MeshGeneratorTemplate *MeshGeneratorTemplateList::fetch(Iff &iff)
{
    const Tag meshGeneratorTag = iff.getCurrentName();
    if (meshGeneratorTag == TAG_NAME)
    {
        // a NAME chunk references a stand-alone file
        iff.enterChunk(TAG_NAME);
        const std::string pathName = iff.read_string();
        iff.exitChunk();
        const TemporaryCrcString crcName(pathName.c_str(), true);
        return fetch(crcName);
    }
    TagBindDataMap::const_iterator it = s_bindDataMap->find(meshGeneratorTag);
    if (it == s_bindDataMap->end())
        throw SkeletalAnimationError("failed to find creation function for mesh generator [" + SkelIff::describe(meshGeneratorTag) + "]");
    const TemporaryCrcString emptyName("", false);
    MeshGeneratorTemplate *const meshGeneratorTemplate = (*it->second->m_creationFunction)(&iff, emptyName);
    meshGeneratorTemplate->fetch();
    return meshGeneratorTemplate;
}

void MeshGeneratorTemplateList::assignAsynchronousLoaderFunctions()
{
    if (MeshAsynchronousLoader::isInstalled && MeshAsynchronousLoader::isInstalled() && MeshAsynchronousLoader::bindFetchReleaseFunctions)
        MeshAsynchronousLoader::bindFetchReleaseFunctions("mgn", &MeshGeneratorTemplateList::asynchronousLoaderFetchNoCreate,
                                                          &MeshGeneratorTemplateList::asynchronousLoaderRelease);
}

// The first half, under the section: the decrement, and stopTracking when it was the last reference
bool MeshGeneratorTemplateList::releaseReference(const MeshGeneratorTemplate &meshGeneratorTemplate)
{
    std::lock_guard<std::recursive_mutex> lock(criticalSection());
    if (meshGeneratorTemplate.m_referenceCount.fetch_sub(1) - 1 >= 1)   // cmp eax, 1; jge (still referenced)
        return false;
    stopTracking(meshGeneratorTemplate);
    return true;
}

void MeshGeneratorTemplateList::stopTracking(const MeshGeneratorTemplate &meshGeneratorTemplate)
{
    if (!s_templates)
        return;
    std::lock_guard<std::recursive_mutex> lock(criticalSection());
    const CrcString &name = meshGeneratorTemplate.getName();
    const char *const text = name.getString();
    if (!text || !*text)
        return;
    MeshGeneratorTemplateMap::iterator it = s_templates->find(&name);
    if (it != s_templates->end())
        s_templates->erase(it);
}

const void *MeshGeneratorTemplateList::asynchronousLoaderFetchNoCreate(const char *fileName)
{
    const TemporaryCrcString crcName(fileName, true);
    return fetch(crcName, false);
}

void MeshGeneratorTemplateList::asynchronousLoaderRelease(const void *meshGeneratorTemplate)
{
    static_cast<const MeshGeneratorTemplate *>(meshGeneratorTemplate)->release();
}

const MeshGeneratorTemplate *MeshGeneratorTemplateList::fetch(const CrcString &filename, bool create)
{
    if (!s_installed)
        throw SkeletalAnimationError("MeshGeneratorTemplateList not installed");
    std::lock_guard<std::recursive_mutex> lock(criticalSection());

    MeshGeneratorTemplate *meshGeneratorTemplate = nullptr;
    MeshGeneratorTemplateMap::iterator found = s_templates->find(&filename);
    if (found != s_templates->end())
        meshGeneratorTemplate = found->second;
    else
    {
        if (!create)
            return nullptr;

        const BindData *asyncBindData = nullptr;
        const char *extension = std::strrchr(filename.getString(), '.');
        if (extension && extension + 1 != nullptr)
        {
            const TemporaryCrcString crcExtension(extension + 1, false);
            ExtensionBindDataMap::const_iterator ext = s_fileExtensionMap->find(&crcExtension);
            if (ext != s_fileExtensionMap->end())
                asyncBindData = ext->second;
        }

        if (MeshAsynchronousLoader::isEnabled && MeshAsynchronousLoader::isEnabled() && asyncBindData && asyncBindData->m_supportsAsynchronousLoading)
        {
            // create the template without data; the asynchronous loader fills it in later
            meshGeneratorTemplate = (*asyncBindData->m_creationFunction)(nullptr, filename);
        }
        else
        {
            std::vector<uint8_t> bytes;
            try
            {
                bytes = SkelIff::readFile(filename.getString());
            }
            catch (const SkeletalAnimationError &)
            {
                Warning("Failed to load MeshGeneratorTemplate file [%s].", filename.getString());
                return nullptr;
            }
            Iff iff(bytes);
            const Tag meshGeneratorTag = iff.getCurrentName();
            TagBindDataMap::const_iterator it = s_bindDataMap->find(meshGeneratorTag);
            if (it == s_bindDataMap->end() || !it->second || !it->second->m_creationFunction)
                return nullptr;      // release build: the lookup result is not dereferenced further
            meshGeneratorTemplate = (*it->second->m_creationFunction)(&iff, filename);
        }
        s_templates->insert(std::make_pair(static_cast<const CrcString *>(&meshGeneratorTemplate->getName()), meshGeneratorTemplate));
    }
    meshGeneratorTemplate->fetch();
    return meshGeneratorTemplate;
}

// ======================================================================================================================
// LodMeshGeneratorTemplate
// ======================================================================================================================

void LodMeshGeneratorTemplate::install(bool allowLod0Skipping, const ConfigFile *config)
{
    if (allowLod0Skipping)
        s_skipL0 = config ? config->getKeyBool("ClientSkeletalAnimation", "skipL0", 0, false) : false;
    if (s_skipL0)
        Log::write("LodMeshGeneratorTemplate: skipping L0");
    const TemporaryCrcString extension("lmg", false);
    MeshGeneratorTemplateList::registerMeshGeneratorTemplate(TAG_MLOD, create, false, extension);
    s_lodInstalled = true;
    ExitChain::add(LodMeshGeneratorTemplate::remove, "LodMeshGeneratorTemplate");
}

void LodMeshGeneratorTemplate::remove()
{
    if (!s_lodInstalled)
        return;
    s_lodInstalled = false;
    if (MeshGeneratorTemplateList::isInstalled())
        MeshGeneratorTemplateList::deregisterMeshGeneratorTemplate(TAG_MLOD);
}

bool LodMeshGeneratorTemplate::isInstalled() { return s_lodInstalled; }
bool LodMeshGeneratorTemplate::getSkipL0() { return s_skipL0; }
void LodMeshGeneratorTemplate::setSkipL0ForTesting(bool skip) { s_skipL0 = skip; }

MeshGeneratorTemplate *LodMeshGeneratorTemplate::create(Iff *iff, const CrcString &filename)
{
    return new LodMeshGeneratorTemplate(*iff, filename);
}

LodMeshGeneratorTemplate::LodMeshGeneratorTemplate(Iff &iff, const CrcString &filename) : MeshGeneratorTemplate(filename)
{
    SkelIff::enterForm(iff, TAG_MLOD);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        throw SkeletalAnimationError("unsupported LodMeshGeneratorTemplate version [" + SkelIff::describe(version) + "]");
    SkelIff::exitForm(iff);
}

LodMeshGeneratorTemplate::~LodMeshGeneratorTemplate()
{
    for (size_t i = 0; i < m_meshGeneratorTemplates.size(); ++i)
        if (m_meshGeneratorTemplates[i])
            m_meshGeneratorTemplates[i]->release();
}

void LodMeshGeneratorTemplate::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);
    SkelIff::enterChunk(iff, TAG_INFO);
    int lodCount = static_cast<int>(iff.read_int16());
    if (lodCount < 0)
        lodCount = 0;
    SkelIff::exitChunk(iff);
    m_pathNames.reserve(static_cast<size_t>(lodCount));
    m_meshGeneratorTemplates.assign(static_cast<size_t>(lodCount), nullptr);
    for (int i = 0; i < lodCount; ++i)
    {
        if (i == 0 && lodCount > 1 && s_skipL0)
        {
            // Iff::goForward(): skip the next child without reading it
            if (iff.isCurrentForm())
            {
                iff.enterForm();
                iff.exitForm();
            }
            else
            {
                iff.enterChunk();
                iff.exitChunk();
            }
        }
        else
        {
            SkelIff::enterChunk(iff, TAG_NAME);
            const std::string pathName = iff.read_string();
            m_pathNames.push_back(std::unique_ptr<CrcLowerString>(new CrcLowerString(pathName.c_str())));
            SkelIff::exitChunk(iff);
        }
    }
    SkelIff::exitForm(iff);
}

int LodMeshGeneratorTemplate::getDetailCount() const
{
    const int count = static_cast<int>(m_pathNames.size());
    return count < 4 ? count : 4;
}

const BasicMeshGeneratorTemplate *LodMeshGeneratorTemplate::fetchBasicMeshGeneratorTemplate(int detailIndex) const
{
    if (!m_meshGeneratorTemplates[static_cast<size_t>(detailIndex)])
    {
        const MeshGeneratorTemplate *const meshGeneratorTemplate = MeshGeneratorTemplateList::fetch(*m_pathNames[static_cast<size_t>(detailIndex)]);
        const BasicMeshGeneratorTemplate *const basic = dynamic_cast<const BasicMeshGeneratorTemplate *>(meshGeneratorTemplate);
        if (!basic)
            throw SkeletalAnimationError(std::string("LOD Mesh [") + getName().getString() + "]'s detail mesh at index " + std::to_string(detailIndex) +
                                         " is not a BasicMeshGeneratorTemplate (or could not be loaded)");
        m_meshGeneratorTemplates[static_cast<size_t>(detailIndex)] = basic;
    }
    const BasicMeshGeneratorTemplate *const result = m_meshGeneratorTemplates[static_cast<size_t>(detailIndex)];
    result->fetch();
    return result;
}

void LodMeshGeneratorTemplate::preloadAssets() const
{
    const int detailCount = getDetailCount();
    for (int i = 0; i < detailCount; ++i)
    {
        const BasicMeshGeneratorTemplate *const basic = fetchBasicMeshGeneratorTemplate(i);
        if (basic)
        {
            basic->preloadAssets();
            basic->release();
        }
    }
}

void LodMeshGeneratorTemplate::garbageCollect() const
{
    for (size_t i = 0; i < m_meshGeneratorTemplates.size(); ++i)
        if (m_meshGeneratorTemplates[i])
        {
            m_meshGeneratorTemplates[i]->release();
            m_meshGeneratorTemplates[i] = nullptr;
        }
}
