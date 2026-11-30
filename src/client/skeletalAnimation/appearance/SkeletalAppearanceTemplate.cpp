// SkeletalAppearanceTemplate.cpp -- see SkeletalAppearanceTemplate.h for the class description.
// Warning / Fatal texts are the original program's own strings; a Fatal throws SkeletalAnimationError here.
#include "SkeletalAppearanceTemplate.h"

#include "AnimationStatePath.h"
#include "AppearanceTemplateList.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "IffWriter.h"
#include "LodDistanceTable.h"
#include "LogicalAnimationTableTemplate.h"
#include "LogicalAnimationTableTemplateList.h"
#include "MeshGeneratorTemplate.h"
#include "SkeletalAnimationCommon.h"
#include "SkeletalAppearance2.h"
#include "SkeletalMeshGeneratorTemplate.h"
#include "Skeleton.h"
#include "SkeletonTemplate.h"
#include "Tag.h"
#include "TransformAnimationController.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <initializer_list>
#include <utility>

namespace
{
    constexpr Tag kFormSmat   = TAG(S, M, A, T);
    constexpr Tag kVersion1   = TAG_STR("0001");
    constexpr Tag kVersion2   = TAG_STR("0002");
    constexpr Tag kVersion3   = TAG_STR("0003");
    constexpr Tag kChunkInfo  = TAG(I, N, F, O);
    constexpr Tag kChunkMeshes = TAG(M, S, G, N);
    constexpr Tag kChunkSkeletons = TAG(S, K, T, I);
    constexpr Tag kChunkLats  = TAG(L, A, T, X);
    constexpr Tag kFormLods   = TAG(L, D, T, B);
    constexpr Tag kChunkSoftSkin = TAG(S, F, S, K);
    constexpr Tag kChunkActionGen = TAG(A, P, A, G);

    bool s_typeBound = false;

    // diagnostics: what the lenient exits of the loaders skipped (the original skips silently; three shipped files carry such trailing data)
    int s_skippedBytes    = 0;
    int s_skippedChildren = 0;

    void leaveChunk(Iff &iff)
    {
        s_skippedBytes += static_cast<int>(iff.getChunkLengthLeft());
        iff.exitChunk();
    }

    void leaveForm(Iff &iff)
    {
        s_skippedChildren += static_cast<int>(iff.getNumberOfBlocksLeft());
        iff.exitForm();
    }

    // the version 0003 loaders turn every '/' of a path into '\'
    std::string withBackslashes(std::string path)
    {
        std::replace(path.begin(), path.end(), '/', '\\');
        return path;
    }

    std::size_t countOrZero(int declared)
    {
        return (declared > 0) ? static_cast<std::size_t>(declared) : 0u;
    }

    // SkeletalMeshGeneratorTemplate::createAppearance from the skeleton template on (the mesh library sits below this one and reaches it
    // through MeshAssetServices::createAppearance): a template of one mesh generator and its first skeleton becomes an appearance that is rebuilt at once
    Appearance *appearanceForMeshGenerator(const SkeletalMeshGeneratorTemplate &generator)
    {
        SkeletalAppearanceTemplate *const scratch = new SkeletalAppearanceTemplate();
        AppearanceTemplateList::fetchNew(scratch);
        scratch->addMeshGenerator(generator.getName().getString());
        scratch->addSkeletonTemplate(generator.getReferencedSkeletonTemplateName(0).getString(), "");
        Appearance *const made = scratch->createAppearance();
        AppearanceTemplateList::release(scratch);
        if (made == nullptr)
            return nullptr;
        if (SkeletalAppearance2 *const skeletal = dynamic_cast<SkeletalAppearance2 *>(made))
            skeletal->rebuildIfDirtyAndAvailable();
        return made;
    }

    Appearance *(*s_chainedCreateAppearance)(const SkeletalMeshGeneratorTemplate &) = nullptr;

    // fetches a mesh generator / skeleton template that exists in the TreeFile and appends it to the preloaded list
    void preloadMeshGenerator(std::vector<const MeshGeneratorTemplate *> &out, const char *path, const CrcLowerString &key)
    {
        if (!AppearanceTemplateList::fileExists(path))
            return;
        if (const MeshGeneratorTemplate *const fetched = MeshGeneratorTemplateList::fetch(key))
            out.push_back(fetched);
    }

    void preloadSkeleton(std::vector<const SkeletonTemplate *> &out, const char *path)
    {
        if (!AppearanceTemplateList::fileExists(path))
            return;
        if (const SkeletonTemplate *const fetched = SkeletonTemplateList::fetch(CrcLowerString(path)))
            out.push_back(fetched);
    }

    template <typename T>
    void releaseEach(std::vector<const T *> &items)
    {
        for (const T *item : items)
        {
            if (item != nullptr)
                item->release();
        }
    }

    template <typename T>
    void discard(T *&owned)
    {
        delete owned;
        owned = nullptr;
    }

    using MeshNameList = std::vector<CrcLowerString>;
    using SkeletonList = std::vector<SkeletalAppearanceTemplate::SkeletonTemplateInfo>;

    enum class Slashes { asStored, toBackslash };

    std::string readPath(Iff &source, Slashes style)
    {
        std::string text = source.read_string();
        return (style == Slashes::toBackslash) ? withBackslashes(std::move(text)) : text;
    }

    // MSGN: one path per mesh generator; with a preload list every generator the TreeFile has is fetched as soon as its path is read
    void readMeshChunk(Iff &source, int declared, Slashes style, MeshNameList &names, std::vector<const MeshGeneratorTemplate *> *preloaded)
    {
        SkelIff::enterChunk(source, kChunkMeshes);
        names.reserve(countOrZero(declared));
        if (preloaded != nullptr)
            preloaded->reserve(countOrZero(declared));
        for (int left = declared; left > 0; --left)
        {
            const std::string file = readPath(source, style);
            const CrcLowerString key(file.c_str());
            names.push_back(key);
            if (preloaded != nullptr)
                preloadMeshGenerator(*preloaded, file.c_str(), key);
        }
        leaveChunk(source);
    }

    // SKTI: (skeleton template path, attachment transform) per skeleton; only the path gets the slash treatment
    void readSkeletonChunk(Iff &source, int declared, Slashes style, SkeletonList &entries, std::vector<const SkeletonTemplate *> *preloaded)
    {
        SkelIff::enterChunk(source, kChunkSkeletons);
        entries.reserve(countOrZero(declared));
        if (preloaded != nullptr)
            preloaded->reserve(countOrZero(declared));
        for (int left = declared; left > 0; --left)
        {
            const std::string file  = readPath(source, style);
            const std::string joint = source.read_string();
            entries.emplace_back(file.c_str(), joint.c_str());
            if (preloaded != nullptr)
                preloadSkeleton(*preloaded, file.c_str());
        }
        leaveChunk(source);
    }

    // the INFO counts of both writers
    void writeCounts(IffWriter &sink, const MeshNameList &meshes, const SkeletonList &skeletons)
    {
        sink.insertChunkData(static_cast<int32_t>(meshes.size()));
        sink.insertChunkData(static_cast<int32_t>(skeletons.size()));
    }

    // the MSGN and SKTI chunks of both writers
    void writeListChunks(IffWriter &sink, const MeshNameList &meshes, const SkeletonList &skeletons)
    {
        sink.insertChunk(kChunkMeshes);
        for (const CrcLowerString &mesh : meshes)
            sink.insertChunkString(mesh.getString());
        sink.exitChunk();

        sink.insertChunk(kChunkSkeletons);
        for (const auto &entry : skeletons)
        {
            sink.insertChunkString(entry.m_skeletonTemplateName.getString());
            sink.insertChunkString(entry.m_attachmentTransformName.getString());
        }
        sink.exitChunk();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// SkeletonTemplateInfo

SkeletalAppearanceTemplate::SkeletonTemplateInfo::SkeletonTemplateInfo(const char *skeleton, const char *attachment)
    : m_skeletonTemplateName(skeleton),
      m_attachmentTransformName(attachment)
{
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// type registration

// ExitChain "SkeletalAppearanceTemplate", the 'SMAT' binding; SkeletalMeshGeneratorTemplate::createAppearance is also routed here
void SkeletalAppearanceTemplate::install()
{
    ExitChain::add(&SkeletalAppearanceTemplate::remove, "SkeletalAppearanceTemplate");
    AppearanceTemplateList::assignBinding(kFormSmat, &SkeletalAppearanceTemplate::load);
    s_chainedCreateAppearance           = MeshAssetServices::createAppearance;
    MeshAssetServices::createAppearance = appearanceForMeshGenerator;
    s_typeBound = true;
}

void SkeletalAppearanceTemplate::remove()
{
    if (!s_typeBound)
        return;
    AppearanceTemplateList::removeBinding(kFormSmat);
    MeshAssetServices::createAppearance = s_chainedCreateAppearance;
    s_typeBound = false;
}

bool SkeletalAppearanceTemplate::isInstalled()
{
    return s_typeBound;
}

int SkeletalAppearanceTemplate::getIgnoredTrailingByteCount()
{
    return s_skippedBytes;
}

int SkeletalAppearanceTemplate::getIgnoredChildCount()
{
    return s_skippedChildren;
}

AppearanceTemplate *SkeletalAppearanceTemplate::load(const char *name, Iff *iff)
{
    return new SkeletalAppearanceTemplate(name, *iff);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// construction / destruction

// the tools constructor: no name, nothing listed
SkeletalAppearanceTemplate::SkeletalAppearanceTemplate()
    : AppearanceTemplate(""),
      m_meshGeneratorNames(new MeshNameList()), m_skeletonTemplateInfo(new SkeletonList()), m_createAnimationController(false),
      m_animationStateGraphTemplateName(nullptr), m_sktToLatMap(nullptr), m_lodDistanceTable(nullptr),
      m_meshGenerators(), m_skeletonTemplates(), m_latVector(),
      m_missingAssets(false), m_mustUseSoftSkinning(false), m_alwaysPlayActionGeneratorAnimations(false)
{
}

// FORM SMAT of version 0001 / 0002 / 0003, then the missing asset check
SkeletalAppearanceTemplate::SkeletalAppearanceTemplate(const char *fileName, Iff &source)
    : AppearanceTemplate(fileName),
      m_meshGeneratorNames(new MeshNameList()), m_skeletonTemplateInfo(new SkeletonList()), m_createAnimationController(false),
      m_animationStateGraphTemplateName(nullptr), m_sktToLatMap(nullptr), m_lodDistanceTable(nullptr),
      m_meshGenerators(), m_skeletonTemplates(), m_latVector(),
      m_missingAssets(false), m_mustUseSoftSkinning(false), m_alwaysPlayActionGeneratorAnimations(false)
{
    SkelIff::enterForm(source, kFormSmat);

    switch (source.getCurrentName())
    {
    case kVersion1:
        load_0001(source);
        break;
    case kVersion2:
        load_0002(source);
        break;
    case kVersion3:
        load_0003(source);
        break;
    default:
        throw SkeletalAnimationError("unsupported SkeletalAppearanceTemplate version [" + tagToString(source.getCurrentName()) + "]");
    }

    leaveForm(source);
    m_missingAssets = hasMissingAssets();
}

// the preloaded references first, then the owned containers
SkeletalAppearanceTemplate::~SkeletalAppearanceTemplate()
{
    releaseEach(m_meshGenerators);
    releaseEach(m_skeletonTemplates);
    releaseEach(m_latVector);

    discard(m_lodDistanceTable);
    discard(m_sktToLatMap);
    discard(m_skeletonTemplateInfo);
    discard(m_meshGeneratorNames);
    discard(m_animationStateGraphTemplateName);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// loading

// INFO { int32 mesh count, int32 skeleton count, string (an old instance file name, unused) }, MSGN, SKTI; nothing is fetched
void SkeletalAppearanceTemplate::load_0001(Iff &source)
{
    m_createAnimationController = false;
    SkelIff::enterForm(source, kVersion1);

    SkelIff::enterChunk(source, kChunkInfo);
    const int meshes    = source.read_int32();
    const int skeletons = source.read_int32();
    static_cast<void>(source.read_string());
    leaveChunk(source);

    readMeshChunk(source, meshes, Slashes::asStored, *m_meshGeneratorNames, nullptr);
    readSkeletonChunk(source, skeletons, Slashes::asStored, *m_skeletonTemplateInfo, nullptr);

    leaveForm(source);
}

// a non-empty INFO string names an animation state graph (and asks for animation controllers); the listed assets that exist are
// fetched while loading
void SkeletalAppearanceTemplate::load_0002(Iff &source)
{
    SkelIff::enterForm(source, kVersion2);

    SkelIff::enterChunk(source, kChunkInfo);
    const int meshes    = source.read_int32();
    const int skeletons = source.read_int32();
    const std::string graph = source.read_string();
    if (!graph.empty())
    {
        const CrcLowerString graphName(graph.c_str());
        if (m_animationStateGraphTemplateName != nullptr)
            *m_animationStateGraphTemplateName = graphName;
        else
            m_animationStateGraphTemplateName = new CrcLowerString(graphName);
        m_createAnimationController = true;
    }
    leaveChunk(source);

    readMeshChunk(source, meshes, Slashes::asStored, *m_meshGeneratorNames, &m_meshGenerators);
    readSkeletonChunk(source, skeletons, Slashes::asStored, *m_skeletonTemplateInfo, &m_skeletonTemplates);

    leaveForm(source);
}

// INFO { int32, int32, int8 create controllers }; paths get backslashes; then the optional LATX { int16 count, count x (skeleton, lat) }
// map, the optional LDTB form, and the optional SFSK / APAG flag chunks
void SkeletalAppearanceTemplate::load_0003(Iff &source)
{
    SkelIff::enterForm(source, kVersion3);

    SkelIff::enterChunk(source, kChunkInfo);
    const int meshes    = source.read_int32();
    const int skeletons = source.read_int32();
    m_createAnimationController = (source.read_int8() != 0);
    leaveChunk(source);

    readMeshChunk(source, meshes, Slashes::toBackslash, *m_meshGeneratorNames, &m_meshGenerators);
    readSkeletonChunk(source, skeletons, Slashes::toBackslash, *m_skeletonTemplateInfo, &m_skeletonTemplates);

    if (SkelIff::enterOptionalChunk(source, kChunkLats))
    {
        const int pairs = source.read_int16();
        if (m_sktToLatMap != nullptr)
            m_sktToLatMap->clear();
        else
            m_sktToLatMap = new NameMap();

        for (int left = pairs; left > 0; --left)
        {
            const std::string skeleton = readPath(source, Slashes::toBackslash);
            const std::string table    = readPath(source, Slashes::toBackslash);
            m_sktToLatMap->emplace(PersistentCrcString(skeleton.c_str(), true), CrcLowerString(table.c_str()));
        }
        leaveChunk(source);
    }

    if (!source.atEndOfForm() && source.getCurrentName() == kFormLods)
        m_lodDistanceTable = new LodDistanceTable(source);

    for (const Tag flagChunk : {kChunkSoftSkin, kChunkActionGen})
    {
        if (!SkelIff::enterOptionalChunk(source, flagChunk))
            continue;
        const bool set = (source.read_uint8() != 0);
        if (flagChunk == kChunkSoftSkin)
            m_mustUseSoftSkinning = set;
        else
            m_alwaysPlayActionGeneratorAnimations = set;
        leaveChunk(source);
    }

    leaveForm(source);
}

// the first skeleton template, then the first mesh generator, that the TreeFile does not have is reported and makes the result true
bool SkeletalAppearanceTemplate::hasMissingAssets() const
{
    for (const SkeletonTemplateInfo &entry : *m_skeletonTemplateInfo)
    {
        const char *const file = entry.m_skeletonTemplateName.getString();
        if (!AppearanceTemplateList::fileExists(file))
        {
            Warning("SkeletalAppearanceTemplate [%s] has non-existing skeleton [%s], will generate default skeletal appearance.", getName(), file);
            return true;
        }
    }
    for (const CrcLowerString &mesh : *m_meshGeneratorNames)
    {
        const char *const file = mesh.getString();
        if (!AppearanceTemplateList::fileExists(file))
        {
            Warning("SkeletalAppearanceTemplate [%s] has non-existing mesh [%s], will generate default skeletal appearance.", getName(), file);
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// accessors

int SkeletalAppearanceTemplate::getMeshGeneratorCount() const
{
    return static_cast<int>(m_meshGeneratorNames->size());
}

const CrcLowerString &SkeletalAppearanceTemplate::getMeshGeneratorName(int index) const
{
    return (*m_meshGeneratorNames)[static_cast<std::size_t>(index)];
}

int SkeletalAppearanceTemplate::getSkeletonTemplateCount() const
{
    return static_cast<int>(m_skeletonTemplateInfo->size());
}

const SkeletalAppearanceTemplate::SkeletonTemplateInfo &SkeletalAppearanceTemplate::getSkeletonTemplateInfo(int index) const
{
    return (*m_skeletonTemplateInfo)[static_cast<std::size_t>(index)];
}

// the release build measures the skeleton template name (the record's first string)
bool SkeletalAppearanceTemplate::skeletonTemplateHasAttachmentTransform(const SkeletonTemplateInfo &info) const
{
    return info.m_skeletonTemplateName.getString()[0] != '\0';
}

const CrcLowerString &SkeletalAppearanceTemplate::getAnimationStateGraphTemplateName() const
{
    if (m_animationStateGraphTemplateName == nullptr)
        return CrcLowerString::getEmpty();
    return *m_animationStateGraphTemplateName;
}

bool SkeletalAppearanceTemplate::hasAsgController() const
{
    return (m_animationStateGraphTemplateName != nullptr) && (m_animationStateGraphTemplateName->getString()[0] != '\0');
}

bool SkeletalAppearanceTemplate::hasAshController() const
{
    return (m_animationStateGraphTemplateName == nullptr) && (m_sktToLatMap != nullptr) && !m_sktToLatMap->empty();
}

std::vector<std::pair<std::string, std::string> > SkeletalAppearanceTemplate::getSktToLatMappings() const
{
    std::vector<std::pair<std::string, std::string> > pairs;
    if (m_sktToLatMap == nullptr)
        return pairs;
    for (const auto &entry : *m_sktToLatMap)
        pairs.emplace_back(entry.first.getString(), entry.second.getString());
    return pairs;
}

// the LOD count of the root skeleton template (fetched and released again; 0 without skeleton templates)
int SkeletalAppearanceTemplate::getRootSkeletonTemplateDetailCount() const
{
    if (m_skeletonTemplateInfo->empty())
        return 0;
    const SkeletonTemplate *const root = SkeletonTemplateList::fetch(m_skeletonTemplateInfo->front().m_skeletonTemplateName);
    const int levels = root->getDetailCount();
    root->release();
    return levels;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// run time

// one Skeleton per LOD of the root template.  For LOD d every listed skeleton template contributes its LOD min(d, its count - 1): the
// first one creates the Skeleton (and opens its modification), the others attach to their attachment transform; the modification closes per LOD.
void SkeletalAppearanceTemplate::createSkeletonLods(SkeletonVector &skeletons, TransformAnimationResolver &resolver) const
{
    if (m_skeletonTemplateInfo->empty())
    {
        skeletons.resize(0);
        return;
    }

    const std::vector<SkeletonTemplateInfo> &infos = *m_skeletonTemplateInfo;
    std::vector<const SkeletonTemplate *> sources;
    sources.reserve(infos.size());
    for (const SkeletonTemplateInfo &info : infos)
        sources.push_back(SkeletonTemplateList::fetch(info.m_skeletonTemplateName));

    const int levels = sources.front()->getDetailCount();
    skeletons.assign(countOrZero(levels), nullptr);

    for (int level = 0; level < levels; ++level)
    {
        Skeleton *&skeleton = skeletons[static_cast<std::size_t>(level)];
        for (std::size_t part = 0; part < sources.size(); ++part)
        {
            const SkeletonTemplate *const source = sources[part];
            const int usedLevel = std::min(level, source->getDetailCount() - 1);
            const BasicSkeletonTemplate *const basic = source->fetchBasicSkeletonTemplate(usedLevel);
            if (part == 0)
            {
                skeleton = basic->createSkeleton(resolver);
                skeleton->beginSkeletonModification();
            }
            else
            {
                skeleton->attachSkeletonSegment(*basic, infos[part].m_attachmentTransformName);
            }
            basic->release();
        }
        skeleton->endSkeletonModification();
    }

    for (const SkeletonTemplate *source : sources)
        source->release();
}

// the .lat named for a skeleton (the empty name when there is none)
const CrcLowerString &SkeletalAppearanceTemplate::lookupLatForSkeleton(CrcString const &skeletonPath) const
{
    if (m_sktToLatMap != nullptr)
    {
        const auto hit = m_sktToLatMap->find(PersistentCrcString(skeletonPath));
        if (hit != m_sktToLatMap->end())
            return hit->second;
    }
    return CrcLowerString::getEmpty();
}

// only for templates without a state graph name: the .lat of the skeleton builds the controller
TransformAnimationController *SkeletalAppearanceTemplate::createAnimationController(CrcString const &skeletonPath, const TransformNameMap *nameMap,
                                                                                    AnimationEnvironment &environment, Appearance *owner, int channel,
                                                                                    AnimationStatePath const &startPath) const
{
    if (m_animationStateGraphTemplateName != nullptr)
        return nullptr;

    const CrcLowerString &latName = lookupLatForSkeleton(skeletonPath);
    const char *const latPath = latName.getString();
    if (latPath == nullptr || latPath[0] == '\0')
        return nullptr;

    const LogicalAnimationTableTemplate *const table = LogicalAnimationTableTemplateList::fetch(latName);
    if (table == nullptr)
    {
        Warning("failed to load .LAT file [%s] specified by .SAT file [%s] for skeleton [%s], no animations will play.", latPath, getName(), skeletonPath.getString());
        return nullptr;
    }

    TransformAnimationController *const controller = table->createAnimationController(environment, *nameMap, owner, channel, startPath);
    if (controller == nullptr)
        Warning(".LAT file [%s] failed to create controller.", latPath);
    table->release();
    return controller;
}

// a template with missing assets yields the default appearance instead
Appearance *SkeletalAppearanceTemplate::createAppearance() const
{
    if (m_missingAssets)
    {
        AppearanceTemplateList::noteDefaultFallback(getName(), "skeletal appearance template with missing assets");   // diagnostics only, no behaviour
        return AppearanceTemplateList::createAppearance(AppearanceTemplateList::getDefaultAppearanceTemplateName());
    }
    return new SkeletalAppearance2(this);
}

// the light preload, then every preloaded mesh generator preloads its own assets
void SkeletalAppearanceTemplate::preloadAssets() const
{
    preloadAssetsLight();
    for (const MeshGeneratorTemplate *generator : m_meshGenerators)
    {
        if (generator != nullptr)
            generator->preloadAssets();
    }
}

// each list is filled only while it is empty: every mesh generator, every skeleton template, every mapped .lat
void SkeletalAppearanceTemplate::preloadAssetsLight() const
{
    if (m_meshGenerators.empty())
    {
        for (const CrcLowerString &meshName : *m_meshGeneratorNames)
            m_meshGenerators.push_back(MeshGeneratorTemplateList::fetch(meshName));
    }

    if (m_skeletonTemplates.empty())
    {
        const int count = getSkeletonTemplateCount();
        for (int index = 0; index < count; ++index)
            m_skeletonTemplates.push_back(SkeletonTemplateList::fetch(getSkeletonTemplateName(getSkeletonTemplateInfo(index))));
    }

    if (m_sktToLatMap != nullptr && m_latVector.empty())
    {
        for (const auto &entry : *m_sktToLatMap)
            m_latVector.push_back(LogicalAnimationTableTemplateList::fetch(entry.second));
    }
}

// mesh generators drop what they generated but stay; skeleton templates and tables are let go
void SkeletalAppearanceTemplate::garbageCollect() const
{
    for (const MeshGeneratorTemplate *generator : m_meshGenerators)
    {
        if (generator != nullptr)
            generator->garbageCollect();
    }

    releaseEach(m_skeletonTemplates);
    m_skeletonTemplates.clear();

    releaseEach(m_latVector);
    m_latVector.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// tools construction interface

// returns the new entry's index; an existing file is preloaded at once
int SkeletalAppearanceTemplate::addMeshGenerator(const char *meshPath)
{
    const int index = static_cast<int>(m_meshGeneratorNames->size());
    m_meshGeneratorNames->emplace_back(meshPath);
    preloadMeshGenerator(m_meshGenerators, meshPath, CrcLowerString(meshPath));
    return index;
}

// the name goes; a preloaded template stays
void SkeletalAppearanceTemplate::removeMeshGenerator(int index)
{
    m_meshGeneratorNames->erase(m_meshGeneratorNames->begin() + index);
}

int SkeletalAppearanceTemplate::addSkeletonTemplate(const char *skeletonPath, const char *attachment)
{
    const int index = static_cast<int>(m_skeletonTemplateInfo->size());
    m_skeletonTemplateInfo->emplace_back(skeletonPath, attachment);
    preloadSkeleton(m_skeletonTemplates, skeletonPath);
    return index;
}

void SkeletalAppearanceTemplate::removeSkeletonTemplate(int index)
{
    m_skeletonTemplateInfo->erase(m_skeletonTemplateInfo->begin() + index);
}

// an empty .lat name removes the skeleton's entry; any call asks for animation controllers
void SkeletalAppearanceTemplate::setSktToLatMapping(const CrcLowerString &skeletonName, const CrcLowerString &latName)
{
    if (m_sktToLatMap == nullptr)
        m_sktToLatMap = new NameMap();

    const bool clearing = (latName.getString()[0] == '\0');
    const auto hit = m_sktToLatMap->find(skeletonName);
    if (hit == m_sktToLatMap->end())
    {
        if (!clearing)
            m_sktToLatMap->emplace(PersistentCrcString(skeletonName), latName);
    }
    else if (clearing)
    {
        m_sktToLatMap->erase(hit);
    }
    else
    {
        hit->second = latName;
    }

    setCreateAnimationController(true);
}

void SkeletalAppearanceTemplate::setAnimationStateGraphTemplateName(const CrcLowerString &graphPath)
{
    if (m_animationStateGraphTemplateName == nullptr)
        m_animationStateGraphTemplateName = new CrcLowerString(graphPath);
    else
        *m_animationStateGraphTemplateName = graphPath;
    setCreateAnimationController(true);
}

// a template with a state graph name is written as 0002, every other one as 0003
void SkeletalAppearanceTemplate::write(IffWriter &sink) const
{
    if (hasAsgController())
        write_0002(sink);
    else
        write_0003(sink);
}

// INFO { counts, state graph name }, MSGN, SKTI
void SkeletalAppearanceTemplate::write_0002(IffWriter &sink) const
{
    sink.insertForm(kFormSmat);
    sink.insertForm(kVersion2);

    sink.insertChunk(kChunkInfo);
    writeCounts(sink, *m_meshGeneratorNames, *m_skeletonTemplateInfo);
    sink.insertChunkString(getAnimationStateGraphTemplateName().getString());
    sink.exitChunk();

    writeListChunks(sink, *m_meshGeneratorNames, *m_skeletonTemplateInfo);

    sink.exitForm();
    sink.exitForm();
}

// INFO { counts, controller flag }, MSGN, SKTI, the LATX chunk only for a non-empty map, the LOD table only when there is one
void SkeletalAppearanceTemplate::write_0003(IffWriter &sink) const
{
    sink.insertForm(kFormSmat);
    sink.insertForm(kVersion3);

    sink.insertChunk(kChunkInfo);
    writeCounts(sink, *m_meshGeneratorNames, *m_skeletonTemplateInfo);
    sink.insertChunkData<uint8_t>(m_createAnimationController ? 1 : 0);
    sink.exitChunk();

    writeListChunks(sink, *m_meshGeneratorNames, *m_skeletonTemplateInfo);

    if (m_sktToLatMap != nullptr && !m_sktToLatMap->empty())
    {
        sink.insertChunk(kChunkLats);
        sink.insertChunkData<uint16_t>(static_cast<uint16_t>(m_sktToLatMap->size()));
        for (const auto &pair : *m_sktToLatMap)
        {
            sink.insertChunkString(pair.first.getString());
            sink.insertChunkString(pair.second.getString());
        }
        sink.exitChunk();
    }

    if (m_lodDistanceTable != nullptr)
        m_lodDistanceTable->write(sink);

    sink.exitForm();
    sink.exitForm();
}
