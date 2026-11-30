// AnimationTrackId.h -- integer handle for a controller animation track.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONTRACKID_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONTRACKID_H
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class AnimationTrackId
{
    friend class TrackAnimationController;

public:
    static const AnimationTrackId cms_invalid;

    AnimationTrackId() : m_trackIdValue(-1) {}

    bool operator==(const AnimationTrackId &rhs) const { return m_trackIdValue == rhs.m_trackIdValue; }
    bool operator!=(const AnimationTrackId &rhs) const { return m_trackIdValue != rhs.m_trackIdValue; }
    int  getTrackIdValue() const { return m_trackIdValue; }

private:
    explicit AnimationTrackId(int trackIdValue) : m_trackIdValue(trackIdValue) {}

    int m_trackIdValue;
};

SWG_ORIGINAL_LAYOUT(sizeof(AnimationTrackId) == 4, "AnimationTrackId is a 32-bit handle");

#endif
