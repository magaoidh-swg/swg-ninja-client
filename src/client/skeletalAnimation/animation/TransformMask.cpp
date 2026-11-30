// TransformMask.cpp -- see TransformMask.h.
#include "TransformMask.h"
#include "ExitChain.h"
#include "IffWriter.h"
#include <map>

namespace
{
    const Tag TAG_XFMS = TAG(X, F, M, S);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INGR = TAG(I, N, G, R);

    struct NamePointerLess
    {
        bool operator()(const CrcString *a, const CrcString *b) const { return *a < *b; }
    };
    typedef std::map<const CrcString *, TransformMask *, NamePointerLess> NamedMaskMap;

    bool s_installed = false;
    NamedMaskMap *s_namedMasks = nullptr;
    TransformMask *s_defaultMask = nullptr;
}

// ======================================================================================================================
// TransformMask
// ======================================================================================================================

TransformMask::TransformMask()
    : m_referenceCount(0), m_name(new CrcLowerString(CrcLowerString::getEmpty())), m_inGroupTransformNames(new NameSet())
{
}

TransformMask::TransformMask(const char *name, Iff &iff)
    : m_referenceCount(0), m_name(new CrcLowerString(name)), m_inGroupTransformNames(new NameSet())
{
    SkelIff::enterForm(iff, TAG_XFMS);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        throw SkeletalAnimationError("unknown or unsupported TransformMask version [" + SkelIff::describe(version) + "]");
    SkelIff::exitForm(iff);
}

TransformMask::~TransformMask()
{
    delete m_name;
    delete m_inGroupTransformNames;
}

void TransformMask::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);
    SkelIff::enterChunk(iff, TAG_INGR);
    int count = static_cast<int>(iff.read_int16());
    for (; count > 0; --count)
    {
        const std::string transformName = SkelIff::readString(iff);
        m_inGroupTransformNames->insert(PersistentCrcString(transformName.c_str(), true));
    }
    SkelIff::exitChunk(iff);
    SkelIff::exitForm(iff);
}

// FORM XFMS { FORM 0000 { INGR { int16 count; count x string transformName } } } -- the names in set (CRC) order
void TransformMask::write(IffWriter &iff) const
{
    iff.insertForm(TAG_XFMS);
    iff.insertForm(TAG_0000);
    iff.insertChunk(TAG_INGR);
    iff.insertChunkData<int16_t>(static_cast<int16_t>(m_inGroupTransformNames->size()));
    for (NameSet::const_iterator it = m_inGroupTransformNames->begin(); it != m_inGroupTransformNames->end(); ++it)
        iff.insertChunkString(it->getString());
    iff.exitChunk();
    iff.exitForm();
    iff.exitForm();
}

void TransformMask::release() const
{
    --m_referenceCount;
    if (m_referenceCount < 1)
    {
        TransformMaskList::stopTracking(*this);
        delete this;
    }
}

// the index-th name in set order
const CrcString &TransformMask::getInGroupTransformName(int index) const
{
    NameSet::const_iterator it = m_inGroupTransformNames->begin();
    std::advance(it, index);
    return *it;
}

bool TransformMask::isTransformWithinInGroup(const CrcString &transformName) const
{
    const PersistentCrcString key(transformName);
    return m_inGroupTransformNames->find(key) != m_inGroupTransformNames->end();
}

void TransformMask::addInGroupTransformName(const CrcString &transformName)
{
    m_inGroupTransformNames->insert(PersistentCrcString(transformName));
}

void TransformMask::fillTransformPriorityVector(const TransformNameMap &transformNameMap, int inGroupPriority, int outGroupPriority, std::vector<int> &priorityLookupVector) const
{
    const int transformCount = transformNameMap.getTransformCount();
    priorityLookupVector.resize(static_cast<size_t>(transformCount), 0);
    for (int i = 0; i < transformCount; ++i)
        priorityLookupVector[static_cast<size_t>(i)] = isTransformWithinInGroup(transformNameMap.getTransformName(i)) ? inGroupPriority : outGroupPriority;
}

// ======================================================================================================================
// TransformMaskList
// ======================================================================================================================

void TransformMaskList::install()
{
    if (s_installed)
        throw SkeletalAnimationError("TransformMaskList already installed.");
    s_namedMasks = new NamedMaskMap();
    s_defaultMask = new TransformMask();
    s_defaultMask->fetch();
    s_installed = true;
    ExitChain::add(TransformMaskList::remove, "TransformMaskList");
}

// ExitChain
void TransformMaskList::remove()
{
    if (!s_installed)
        return;
    TransformMask *const defaultMask = s_defaultMask;
    s_defaultMask = nullptr;
    s_installed = false;                  // the default mask's final release must not look at the list
    if (defaultMask)
        defaultMask->release();
    delete s_namedMasks;
    s_namedMasks = nullptr;
}

bool TransformMaskList::isInstalled() { return s_installed; }
size_t TransformMaskList::getNamedMaskCount() { return s_namedMasks ? s_namedMasks->size() : 0; }

const TransformMask *TransformMaskList::fetch(const CrcString &pathName)
{
    if (!s_installed)
        throw SkeletalAnimationError("TransformMaskList not installed.");

    TransformMask *mask = nullptr;
    NamedMaskMap::iterator found = s_namedMasks->find(&pathName);
    if (found != s_namedMasks->end())
        mask = found->second;
    else if (AnimationVariants::fileExists(pathName.getString()))
    {
        Iff iff(SkelIff::readFile(pathName.getString()));
        mask = new TransformMask(pathName.getString(), iff);
        s_namedMasks->insert(NamedMaskMap::value_type(&mask->getName(), mask));
    }
    else
        mask = s_defaultMask;                // missing file: the shared empty mask
    mask->fetch();
    return mask;
}

// anonymous masks are not tracked
void TransformMaskList::stopTracking(const TransformMask &mask)
{
    if (!s_installed)
        return;
    const CrcString &name = mask.getName();
    const char *const text = name.getString();
    if (!text || !text[0])
        return;
    NamedMaskMap::iterator found = s_namedMasks->find(&name);
    if (found != s_namedMasks->end())
        s_namedMasks->erase(found);
}
