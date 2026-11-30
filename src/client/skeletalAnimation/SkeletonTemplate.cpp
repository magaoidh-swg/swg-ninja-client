// SkeletonTemplate.cpp -- see SkeletonTemplate.h.
#include "SkeletonTemplate.h"
#include "LessPointerComparator.h"
#include "ConfigFile.h"
#include "ExitChain.h"
#include "Log.h"

#include <algorithm>

namespace
{
    const Tag TAG_BPMJ = TAG(B, P, M, J);
    const Tag TAG_BPRO = TAG(B, P, R, O);
    const Tag TAG_BPTR = TAG(B, P, T, R);
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_JROR = TAG(J, R, O, R);
    const Tag TAG_NAME = TAG(N, A, M, E);
    const Tag TAG_PRNT = TAG(P, R, N, T);
    const Tag TAG_RPRE = TAG(R, P, R, E);
    const Tag TAG_RPST = TAG(R, P, S, T);
    const Tag TAG_SKTM = TAG(S, K, T, M);
    const Tag TAG_SLOD = TAG(S, L, O, D);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");

    bool s_basicInstalled = false;     // BasicSkeletonTemplate::ms_installed
    bool s_lodInstalled = false;
    bool s_skipL0 = false;

    typedef LessPointerComparator LessCrcStringPointer;   // compares the pointees with CrcString::operator< (src/shared/foundation/LessPointerComparator.h)
    typedef std::map<Tag, SkeletonTemplateList::CreateFunction> CreateFunctionMap;
    typedef std::map<const CrcString *, SkeletonTemplate *, LessCrcStringPointer> TemplateMap;
    bool                s_listInstalled = false;
    CreateFunctionMap  *s_createFunctionMap = nullptr;
    TemplateMap        *s_templateMap = nullptr;

    // The 4 bytes of a tag as characters, '?' for non-printable ones (the isprint loops in every version Fatal)
    std::string describe(Tag t) { return SkelIff::describe(t); }
}

// ======================================================================================================================
// SkeletonTemplate
// ======================================================================================================================

SkeletonTemplate::SkeletonTemplate(CrcString const &name) : m_referenceCount(0), m_name(name) {}
SkeletonTemplate::~SkeletonTemplate() {}

void SkeletonTemplate::release() const
{
    --m_referenceCount;
    if (m_referenceCount < 1)
    {
        SkeletonTemplateList::stopTracking(*this);
        delete this;
    }
}

// ======================================================================================================================
// BasicSkeletonTemplate
// ======================================================================================================================

void BasicSkeletonTemplate::install()
{
    if (s_basicInstalled)
        throw SkeletalAnimationError("BasicSkeletonTemplate already installed");
    SkeletonTemplateList::registerCreateFunction(TAG_SKTM, createSkeletonTemplate);
    s_basicInstalled = true;
    ExitChain::add(BasicSkeletonTemplate::remove, "BasicSkeletonTemplate");
}

void BasicSkeletonTemplate::remove()
{
    if (!s_basicInstalled)
        return;
    SkeletonTemplateList::deregisterCreateFunction(TAG_SKTM);
    s_basicInstalled = false;
}

bool BasicSkeletonTemplate::isInstalled() { return s_basicInstalled; }

SkeletonTemplate *BasicSkeletonTemplate::createSkeletonTemplate(Iff &iff, CrcString const &name)
{
    return new BasicSkeletonTemplate(&iff, name);
}

BasicSkeletonTemplate::BasicSkeletonTemplate(Iff *iff, CrcString const &name) : SkeletonTemplate(name), m_jointCount(0), m_loadedVersion(0)
{
    SkelIff::enterForm(*iff, TAG_SKTM);
    const Tag version = iff->getCurrentName();
    if (version == TAG_0001)
    {
        m_loadedVersion = 1;
        load_0001(iff);
    }
    else if (version == TAG_0002)
    {
        m_loadedVersion = 2;
        load_0002(iff);
    }
    else
        throw SkeletalAnimationError("unknown SkeletalTemplate version [" + describe(version) + "]");
    SkelIff::exitForm(*iff);
}

BasicSkeletonTemplate::~BasicSkeletonTemplate() {}

// Version 0001 carries the bind-pose model-to-joint transforms (BPMJ), which are read and ignored; version 0002 has none.
void BasicSkeletonTemplate::load_0001(Iff *iff) { loadCommon(iff, true); }
void BasicSkeletonTemplate::load_0002(Iff *iff) { loadCommon(iff, false); }

void BasicSkeletonTemplate::loadCommon(Iff *iff, bool hasBindPoseModelToJoint)
{
    SkelIff::enterForm(*iff, hasBindPoseModelToJoint ? TAG_0001 : TAG_0002);

    SkelIff::enterChunk(*iff, TAG_INFO);
    m_jointCount = iff->read_int32();
    SkelIff::exitChunk(*iff);
    if (m_jointCount < 0)
        throw SkeletalAnimationError("negative joint count");
    const size_t count = static_cast<size_t>(m_jointCount);

    // NAME: jointCount strings; the lookup map keeps the first entry of duplicate names (map::insert)
    SkelIff::enterChunk(*iff, TAG_NAME);
    m_jointNames.reserve(count);
    for (int i = 0; i < m_jointCount; ++i)
    {
        const std::string jointName = SkelIff::readString(*iff);
        std::unique_ptr<PersistentCrcString> crcJointName(new PersistentCrcString(jointName.c_str(), true));
        m_jointNameIndexMap.insert(JointNameIndexMap::value_type(crcJointName.get(), i));
        m_jointNames.push_back(std::move(crcJointName));
    }
    SkelIff::exitChunk(*iff);

    SkelIff::enterChunk(*iff, TAG_PRNT);
    m_jointParentIndices.reserve(count);
    for (int i = 0; i < m_jointCount; ++i)
        m_jointParentIndices.push_back(iff->read_int32());
    SkelIff::exitChunk(*iff);

    SkelIff::enterChunk(*iff, TAG_RPRE);
    for (int i = 0; i < m_jointCount; ++i)
        m_preMultiplyRotations.push_back(SkelIff::readQuaternion(*iff));
    SkelIff::exitChunk(*iff);

    SkelIff::enterChunk(*iff, TAG_RPST);
    for (int i = 0; i < m_jointCount; ++i)
        m_postMultiplyRotations.push_back(SkelIff::readQuaternion(*iff));
    SkelIff::exitChunk(*iff);

    SkelIff::enterChunk(*iff, TAG_BPTR);
    for (int i = 0; i < m_jointCount; ++i)
        m_bindPoseTranslations.push_back(SkelIff::readVector(*iff));
    SkelIff::exitChunk(*iff);

    SkelIff::enterChunk(*iff, TAG_BPRO);
    for (int i = 0; i < m_jointCount; ++i)
        m_bindPoseRotations.push_back(SkelIff::readQuaternion(*iff));
    SkelIff::exitChunk(*iff);

    if (hasBindPoseModelToJoint)
    {
        // bind-pose model-to-joint transforms: ignored, built on the fly (per joint)
        SkelIff::enterChunk(*iff, TAG_BPMJ);
        for (int i = 0; i < m_jointCount; ++i)
            SkelIff::readTransform(*iff);
        SkelIff::exitChunk(*iff);
    }

    SkelIff::enterChunk(*iff, TAG_JROR);
    m_jointRotationOrder.reserve(count);
    for (int i = 0; i < m_jointCount; ++i)
        m_jointRotationOrder.push_back(static_cast<JointRotationOrder>(iff->read_uint32()));
    SkelIff::exitChunk(*iff);

    SkelIff::exitForm(*iff);
}

int BasicSkeletonTemplate::getDetailCount() const { return 1; }

// the original asserts 0 <= detailIndex < 1 only in debug builds; the template is returned with an extra reference
const BasicSkeletonTemplate *BasicSkeletonTemplate::fetchBasicSkeletonTemplate(int detailIndex) const
{
    if (detailIndex != 0)
        throw SkeletalAnimationError("BasicSkeletonTemplate detail index out of range");
    fetch();
    return this;
}

void BasicSkeletonTemplate::findJointIndex(CrcString const &jointName, int *jointIndex, bool *found) const
{
    JointNameIndexMap::const_iterator it = m_jointNameIndexMap.find(&jointName);
    const bool foundIt = it != m_jointNameIndexMap.end();
    if (foundIt && jointIndex)
        *jointIndex = it->second;
    *found = foundIt;
}

int BasicSkeletonTemplate::getJointIndex(CrcString const &jointName) const
{
    bool found = false;
    int jointIndex = 0;
    findJointIndex(jointName, &jointIndex, &found);
    return jointIndex;
}

CrcString const &BasicSkeletonTemplate::getJointName(int jointIndex) const
{
    return *m_jointNames.at(static_cast<size_t>(jointIndex));
}

const TransformNameMap &BasicSkeletonTemplate::getTransformNameMap() const
{
    if (!m_transformNameMap)
        m_transformNameMap.reset(new SkeletonTemplateTransformNameMap(*this));
    return *m_transformNameMap;
}

int BasicSkeletonTemplate::pointerJointCountAccumulator(int currentCount, const BasicSkeletonTemplate *skeletonTemplate)
{
    return skeletonTemplate ? currentCount + skeletonTemplate->m_jointCount : currentCount;
}

int BasicSkeletonTemplate::referenceJointCountAccumulator(int currentCount, const BasicSkeletonTemplate &skeletonTemplate)
{
    return currentCount + skeletonTemplate.m_jointCount;
}

// BasicSkeletonTemplate::createSkeleton(TransformAnimationResolver &) is defined in appearance/Skeleton.cpp, next to the Skeleton class.

// for each joint, localToParent = (post * bindRotation * pre) with the bind translation; modelToJoint = invert(localToParent) * parent's modelToJoint
void BasicSkeletonTemplate::buildModelToJointTransforms(const Transform &inheritedModelToRootTransform, TransformVector &modelToJointTransforms) const
{
    modelToJointTransforms.resize(static_cast<size_t>(m_jointCount));
    Transform localToParent(Transform::IF_none);
    Transform parentToLocal(Transform::IF_none);
    for (size_t i = 0; i < static_cast<size_t>(m_jointCount); ++i)
    {
        const Quaternion rotation = (m_postMultiplyRotations[i] * m_bindPoseRotations[i]) * m_preMultiplyRotations[i];
        rotation.getTransformPreserveTranslation(&localToParent);
        localToParent.setPosition_p(m_bindPoseTranslations[i]);
        parentToLocal.invert(localToParent);

        const int parentIndex = m_jointParentIndices[i];
        if (parentIndex < 0)
            modelToJointTransforms[i].multiply(parentToLocal, inheritedModelToRootTransform);
        else
        {
            if (static_cast<size_t>(parentIndex) >= i)
                throw SkeletalAnimationError("invalid joint parent index");
            modelToJointTransforms[i].multiply(parentToLocal, modelToJointTransforms[static_cast<size_t>(parentIndex)]);
        }
    }
}

// the infos are kept ordered by attachment chain (lexicographic pair comparison); an existing chain is shared
const BasicSkeletonTemplate::ModelToJointInfo *BasicSkeletonTemplate::fetchBindPoseModelToJointTransforms(
    const AttachmentChain &attachmentChain, const Transform &parentModelToJointTransform, const TransformVector **bindPoseModelToJointTransforms) const
{
    std::vector<std::unique_ptr<ModelToJointInfo> >::iterator it = m_modelToJointInfo.begin();
    {
        size_t n = m_modelToJointInfo.size();
        while (n > 0)
        {
            const size_t half = n >> 1;
            if ((*(it + static_cast<std::ptrdiff_t>(half)))->m_attachmentChain < attachmentChain)
            {
                it += static_cast<std::ptrdiff_t>(half) + 1;
                n -= half + 1;
            }
            else
                n = half;
        }
    }
    ModelToJointInfo *info;
    if (it != m_modelToJointInfo.end() && !(attachmentChain < (*it)->m_attachmentChain))
        info = it->get();
    else
    {
        std::unique_ptr<ModelToJointInfo> created(new ModelToJointInfo(attachmentChain));
        buildModelToJointTransforms(parentModelToJointTransform, created->m_transforms);
        info = created.get();
        m_modelToJointInfo.insert(it, std::move(created));
    }
    *bindPoseModelToJointTransforms = &info->m_transforms;
    ++info->m_referenceCount;
    return info;
}

void BasicSkeletonTemplate::releaseBindPoseModelToJointTransforms(const ModelToJointInfo *modelToJointInfo) const
{
    ModelToJointInfo *const info = const_cast<ModelToJointInfo *>(modelToJointInfo);
    --info->m_referenceCount;
    if (info->m_referenceCount > 0)
        return;
    for (std::vector<std::unique_ptr<ModelToJointInfo> >::iterator it = m_modelToJointInfo.begin(); it != m_modelToJointInfo.end(); ++it)
        if (it->get() == info)
        {
            m_modelToJointInfo.erase(it);
            return;
        }
}

// ======================================================================================================================
// LodSkeletonTemplate
// ======================================================================================================================

void LodSkeletonTemplate::install(bool allowLod0Skipping, const ConfigFile *config)
{
    if (s_lodInstalled)
        throw SkeletalAnimationError("LodSkeletonTemplate already installed.");
    SkeletonTemplateList::registerCreateFunction(TAG_SLOD, create);
    if (allowLod0Skipping)
        s_skipL0 = config ? config->getKeyBool("ClientSkeletalAnimation", "skipL0", 0, false) : false;
    if (s_skipL0)
        Log::write("LodSkeletonTemplate: skipping L0");
    s_lodInstalled = true;
    ExitChain::add(LodSkeletonTemplate::remove, "LodSkeletonTemplate");
}

void LodSkeletonTemplate::remove()
{
    if (!s_lodInstalled)
        return;
    SkeletonTemplateList::deregisterCreateFunction(TAG_SLOD);
    s_lodInstalled = false;
}

bool LodSkeletonTemplate::isInstalled() { return s_lodInstalled; }
bool LodSkeletonTemplate::getSkipL0() { return s_skipL0; }
void LodSkeletonTemplate::setSkipL0ForTesting(bool skip) { s_skipL0 = skip; }

SkeletonTemplate *LodSkeletonTemplate::create(Iff &iff, CrcString const &filename) { return new LodSkeletonTemplate(iff, filename); }

// DEVIATION: an unsupported version is not an error in the release build (the version string is built and dropped, the template stays
// empty and the FORM is left unread); this code reports it instead
LodSkeletonTemplate::LodSkeletonTemplate(Iff &iff, CrcString const &filename) : SkeletonTemplate(filename)
{
    SkelIff::enterForm(iff, TAG_SLOD);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        throw SkeletalAnimationError("unsupported LodSkeletonTemplate version [" + describe(version) + "]");
    SkelIff::exitForm(iff);
}

LodSkeletonTemplate::~LodSkeletonTemplate()
{
    for (std::vector<const BasicSkeletonTemplate *>::iterator it = m_skeletonTemplates.begin(); it != m_skeletonTemplates.end(); ++it)
        (*it)->release();
}

int LodSkeletonTemplate::getDetailCount() const { return std::min(4, static_cast<int>(m_skeletonTemplates.size())); }

const BasicSkeletonTemplate *LodSkeletonTemplate::fetchBasicSkeletonTemplate(int detailIndex) const
{
    const BasicSkeletonTemplate *const t = m_skeletonTemplates.at(static_cast<size_t>(detailIndex));
    t->fetch();
    return t;
}

// SLOD 0000 { INFO { int16 lodCount }; lodCount x skeleton template (NAME reference or inline SKTM) }
void LodSkeletonTemplate::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);
    SkelIff::enterChunk(iff, TAG_INFO);
    int lodCount = static_cast<int>(iff.read_int16());
    SkelIff::exitChunk(iff);
    if (lodCount < 0)
        lodCount = 0;
    m_skeletonTemplates.reserve(static_cast<size_t>(lodCount));
    for (int i = 0; i < lodCount; ++i)
    {
        if (i == 0 && lodCount > 1 && s_skipL0)
        {
            // Iff::goForward(): skip the next child (chunk or form) without reading it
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
            const SkeletonTemplate *const skeletonTemplate = SkeletonTemplateList::fetch(iff);
            const BasicSkeletonTemplate *const basic = dynamic_cast<const BasicSkeletonTemplate *>(skeletonTemplate);
            if (!basic)
                throw SkeletalAnimationError("LOD skeleton detail is not a BasicSkeletonTemplate");
            m_skeletonTemplates.push_back(basic);
        }
    }
    SkelIff::exitForm(iff);
}

// ======================================================================================================================
// SkeletonTemplateList
// ======================================================================================================================

void SkeletonTemplateList::install()
{
    s_createFunctionMap = new CreateFunctionMap();
    s_templateMap = new TemplateMap();
    s_listInstalled = true;
    ExitChain::add(SkeletonTemplateList::remove, "SkeletonTemplateList");
}

bool SkeletonTemplateList::isInstalled() { return s_listInstalled; }

// ExitChain: the maps are dropped (still tracked templates are intentionally not deleted)
void SkeletonTemplateList::remove()
{
    if (!s_listInstalled)
        return;
    delete s_templateMap;
    s_templateMap = nullptr;
    delete s_createFunctionMap;
    s_createFunctionMap = nullptr;
    s_listInstalled = false;
}

// a tag that is already registered is silently ignored (the release build only formats the tag name)
void SkeletonTemplateList::registerCreateFunction(Tag tag, CreateFunction function)
{
    if (!s_listInstalled)
        throw SkeletalAnimationError("SkeletonTemplateList not installed");
    s_createFunctionMap->insert(CreateFunctionMap::value_type(tag, function));
}

void SkeletonTemplateList::deregisterCreateFunction(Tag tag)
{
    if (!s_listInstalled)
        throw SkeletalAnimationError("SkeletonTemplateList not installed");
    s_createFunctionMap->erase(tag);
}

const SkeletonTemplate *SkeletonTemplateList::fetch(CrcString const &pathName)
{
    if (!s_listInstalled)
        throw SkeletalAnimationError("SkeletonTemplateList not installed");
    TemplateMap::const_iterator found = s_templateMap->find(&pathName);
    SkeletonTemplate *skeletonTemplate = nullptr;
    if (found != s_templateMap->end())
        skeletonTemplate = found->second;
    else
    {
        Iff iff(SkelIff::readFile(pathName.getString()));
        const Tag currentName = iff.getCurrentName();
        CreateFunctionMap::const_iterator creator = s_createFunctionMap->find(currentName);
        if (creator == s_createFunctionMap->end())
            return nullptr;                    // "no SkeletonTemplate registered for handling [%s]" is compiled out of the release build
        skeletonTemplate = (*creator->second)(iff, pathName);
        s_templateMap->insert(TemplateMap::value_type(&skeletonTemplate->getName(), skeletonTemplate));
    }
    skeletonTemplate->fetch();
    return skeletonTemplate;
}

const SkeletonTemplate *SkeletonTemplateList::fetch(Iff &iff)
{
    if (!s_listInstalled)
        throw SkeletalAnimationError("SkeletonTemplateList not installed");
    const Tag currentName = iff.getCurrentName();
    if (currentName == TAG_NAME)
    {
        SkelIff::enterChunk(iff, TAG_NAME);
        const std::string pathName = SkelIff::readString(iff);
        SkelIff::exitChunk(iff);
        const PersistentCrcString persistentName(pathName.c_str(), true);     // normalising constructor
        return fetch(persistentName);
    }
    CreateFunctionMap::const_iterator creator = s_createFunctionMap->find(currentName);
    if (creator == s_createFunctionMap->end())
        return nullptr;
    SkeletonTemplate *const skeletonTemplate = (*creator->second)(iff, CrcLowerString::getEmpty());
    skeletonTemplate->fetch();
    return skeletonTemplate;
}

// unnamed templates are not tracked
void SkeletonTemplateList::stopTracking(const SkeletonTemplate &skeletonTemplate)
{
    if (!s_listInstalled)
        return;
    const CrcString &name = skeletonTemplate.getName();
    const char *const text = name.getString();
    if (!text || !*text)
        return;
    TemplateMap::iterator it = s_templateMap->find(&name);
    if (it != s_templateMap->end())
        s_templateMap->erase(it);
}

size_t SkeletonTemplateList::getNamedTemplateCount() { return s_templateMap ? s_templateMap->size() : 0; }
