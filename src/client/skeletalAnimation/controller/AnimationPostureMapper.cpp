// AnimationPostureMapper.cpp -- see AnimationPostureMapper.h.
#include "AnimationPostureMapper.h"
#include "AnimationStateNameIdManager.h"
#include "ExitChain.h"
#include "Iff.h"
#include "SkeletalAnimationCommon.h"
#include <vector>

namespace
{
    struct MapEntry
    {
        MapEntry() : m_hasAssociatedState(false), m_animationStateNameId() {}
        bool                 m_hasAssociatedState;       // +0
        AnimationStateNameId m_animationStateNameId;     // +4
    };

    const Tag TAG_ANPM = 0x414e504d;      // 'ANPM'
    const Tag TAG_0000_ = 0x30303030;     // '0000'
    const Tag TAG_INFO_ = 0x494e464f;     // 'INFO'

    bool                  s_installed = false;
    std::vector<MapEntry> s_entries;
}

void AnimationPostureMapper::install(const char *postureMapperFile)
{
    if (postureMapperFile)
    {
        std::vector<uint8_t> bytes;
        const SkelIff::FileReader reader = SkelIff::getFileReader();
        if (reader && reader(postureMapperFile, bytes))
        {
            Iff iff(std::move(bytes));
            load(iff);
        }
    }
    s_installed = true;
    ExitChain::add(AnimationPostureMapper::remove, "AnimationPostureMapper");
}

void AnimationPostureMapper::remove()
{
    std::vector<MapEntry>().swap(s_entries);
    s_installed = false;
}

bool AnimationPostureMapper::isInstalled() { return s_installed; }
int  AnimationPostureMapper::getPostureCount() { return static_cast<int>(s_entries.size()); }

bool AnimationPostureMapper::mapPosture(int postureEnumValue, AnimationStateNameId &postureStateId)
{
    if (postureEnumValue < 0 || postureEnumValue >= static_cast<int>(s_entries.size()))
        return false;
    const MapEntry &entry = s_entries[static_cast<size_t>(postureEnumValue)];
    if (!entry.m_hasAssociatedState)
        return false;
    postureStateId = entry.m_animationStateNameId;
    return true;
}

void AnimationPostureMapper::load(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_ANPM);
    const Tag version = iff.getCurrentName();
    if (version != TAG_0000_)
    {
        // the release build formats the version tag for a compiled-out DEBUG_FATAL and leaves the form (Iff::exitForm(true)
        // unread children skipped): the table keeps its previous contents and install goes on
        iff.exitForm();
        return;
    }
    load_0000(iff);
    SkelIff::exitForm(iff);
}

void AnimationPostureMapper::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000_);
    SkelIff::enterChunk(iff, TAG_INFO_);
    const int gamePostureCount = static_cast<int>(iff.read_int16());
    s_entries.resize(static_cast<size_t>(gamePostureCount < 0 ? 0 : gamePostureCount), MapEntry());
    while (iff.getChunkLengthLeft() > 0)
    {
        const int gamePostureIndex = static_cast<int>(iff.read_int16());
        const std::string name = iff.read_string();
        if (!name.empty())
        {
            if (gamePostureIndex < 0 || gamePostureIndex >= static_cast<int>(s_entries.size()))
                throw SkeletalAnimationError("AnimationPostureMapper: posture index outside the posture table");
            MapEntry &entry = s_entries[static_cast<size_t>(gamePostureIndex)];
            entry.m_hasAssociatedState = true;
            entry.m_animationStateNameId = AnimationStateNameIdManager::createId(CrcLowerString(name.c_str()));
        }
    }
    SkelIff::exitChunk(iff);
    SkelIff::exitForm(iff);
}
