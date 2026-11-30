// AnimationPriorityMap.cpp -- see AnimationPriorityMap.h.
#include "AnimationPriorityMap.h"
#include "ExitChain.h"
#include <iterator>
#include <map>

namespace
{
    const Tag TAG_APRM = TAG(A, P, R, M);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INFO = TAG(I, N, F, O);

    typedef std::map<CrcLowerString, int, AnimationVariants::CrcStringLess> PriorityMap;
    PriorityMap *s_priorityGroupMap = nullptr;
    bool s_installed = false;
}

void AnimationPriorityMap::install(const char *priorityMapFileName)
{
    if (s_installed)
        throw SkeletalAnimationError("AnimationPriorityMap already installed.");
    s_priorityGroupMap = new PriorityMap();

    SkelIff::FileReader reader = SkelIff::getFileReader();
    std::vector<uint8_t> bytes;
    if (reader && reader(priorityMapFileName, bytes))
    {
        Iff iff(bytes);
        installFromIff(iff);
    }
    // a missing file leaves the map empty
    s_installed = true;
    ExitChain::add(AnimationPriorityMap::remove, "AnimationPriorityMap");
}

void AnimationPriorityMap::installFromIff(Iff &iff)
{
    if (!s_priorityGroupMap)
        s_priorityGroupMap = new PriorityMap();
    SkelIff::enterForm(iff, TAG_APRM);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        // only formats the version tag (isprint, '?') for a DEBUG_FATAL compiled out of the 2005 release build, which then leaves the map
        // empty; the reconstruction fails loudly like the KFAT/CKAT and the other template loaders (documented deviation)
        throw SkeletalAnimationError("unsupported AnimationPriorityMap file version [" + SkelIff::describe(version) + "].");
    SkelIff::exitForm(iff);
}

void AnimationPriorityMap::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);
    SkelIff::enterChunk(iff, TAG_INFO);
    while (iff.getChunkLengthLeft() > 0)
    {
        const std::string name = SkelIff::readString(iff);
        const int priority = static_cast<int>(iff.read_int16());
        s_priorityGroupMap->insert(PriorityMap::value_type(CrcLowerString(name.c_str()), priority));       // the first entry of a name wins
    }
    SkelIff::exitChunk(iff);
    SkelIff::exitForm(iff);
}

// ExitChain
void AnimationPriorityMap::remove()
{
    delete s_priorityGroupMap;
    s_priorityGroupMap = nullptr;
    s_installed = false;
}

bool AnimationPriorityMap::isInstalled() { return s_installed; }

int AnimationPriorityMap::getPriorityValue(const CrcString &priorityGroupName)
{
    if (!s_priorityGroupMap)
        return cms_defaultPriority;
    PriorityMap::const_iterator found = s_priorityGroupMap->find(priorityGroupName);
    return found != s_priorityGroupMap->end() ? found->second : cms_defaultPriority;
}

int AnimationPriorityMap::getPriorityGroupCount() { return s_priorityGroupMap ? static_cast<int>(s_priorityGroupMap->size()) : 0; }

const CrcString &AnimationPriorityMap::getPriorityGroupName(int index)
{
    PriorityMap::const_iterator it = s_priorityGroupMap->begin();
    std::advance(it, index);
    return it->first;
}

int AnimationPriorityMap::getPriorityGroupPriority(int index)
{
    PriorityMap::const_iterator it = s_priorityGroupMap->begin();
    std::advance(it, index);
    return it->second;
}
