// AnimationHeldItemMapper.cpp -- see AnimationHeldItemMapper.h.
#include "AnimationHeldItemMapper.h"
#include "AnimationStateNameIdManager.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "SkeletalAnimationCommon.h"
#include <vector>

namespace
{
    struct MapEntry
    {
        std::string          m_startAppearanceTemplateName;     // +0
        AnimationStateNameId m_animationStateNameId;            // +0xc
    };

    const Tag TAG_AHIM = 0x4148494d;      // 'AHIM'
    const Tag TAG_0000_ = 0x30303030;     // '0000'
    const Tag TAG_INFO_ = 0x494e464f;     // 'INFO'

    bool                  s_installed = false;
    std::vector<MapEntry> s_entries;
}

void AnimationHeldItemMapper::install(const char *heldItemMapperFileName)
{
    if (heldItemMapperFileName)
    {
        std::vector<uint8_t> bytes;
        const SkelIff::FileReader reader = SkelIff::getFileReader();
        if (reader && reader(heldItemMapperFileName, bytes))
        {
            Iff iff(std::move(bytes));
            load(iff);
        }
    }
    s_installed = true;
    ExitChain::add(AnimationHeldItemMapper::remove, "AnimationHeldItemMapper");
}

void AnimationHeldItemMapper::remove()
{
    s_entries.clear();
    s_installed = false;
}

bool AnimationHeldItemMapper::isInstalled() { return s_installed; }
int  AnimationHeldItemMapper::getEntryCount() { return static_cast<int>(s_entries.size()); }

bool AnimationHeldItemMapper::mapHeldItem(const std::string &heldItemAppearanceTemplateName, AnimationStateNameId &heldItemStateId)
{
    for (size_t i = 0; i < s_entries.size(); ++i)
    {
        if (heldItemAppearanceTemplateName.find(s_entries[i].m_startAppearanceTemplateName) != std::string::npos)
        {
            heldItemStateId = s_entries[i].m_animationStateNameId;
            return true;
        }
    }
    return false;
}

void AnimationHeldItemMapper::load(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_AHIM);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000_)
    {
        load_0000(iff);
        SkelIff::exitForm(iff);
        return;
    }
    WarningStrictFatal("unsupported AnimationHeldItemMapper file format [%s].", SkelIff::describe(version).c_str());
    iff.exitForm();
}

void AnimationHeldItemMapper::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000_);
    SkelIff::enterChunk(iff, TAG_INFO_);
    while (iff.getChunkLengthLeft() > 0)
    {
        const std::string appearanceNamePrefix = iff.read_string();
        const std::string animationStateName = iff.read_string();
        if (!appearanceNamePrefix.empty() && !animationStateName.empty())
        {
            MapEntry entry;
            entry.m_startAppearanceTemplateName = appearanceNamePrefix;
            entry.m_animationStateNameId = AnimationStateNameIdManager::createId(CrcLowerString(animationStateName.c_str()));
            s_entries.push_back(entry);
        }
    }
    SkelIff::exitChunk(iff);
    SkelIff::exitForm(iff);
}
