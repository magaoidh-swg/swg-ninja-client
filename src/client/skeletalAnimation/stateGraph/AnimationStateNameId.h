// AnimationStateNameId.h -- integer handle for an animation state name ("std", "standing", ...).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATENAMEID_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATENAMEID_H

class AnimationStateNameId
{
    friend class AnimationStateNameIdManager;

public:
    AnimationStateNameId() : m_id(-1) {}

    bool isValid() const { return m_id != -1; }
    int  getId() const { return m_id; }

    bool operator==(const AnimationStateNameId &rhs) const { return m_id == rhs.m_id; }
    bool operator!=(const AnimationStateNameId &rhs) const { return m_id != rhs.m_id; }

private:
    explicit AnimationStateNameId(int id) : m_id(id) {}

    int m_id;
};

static_assert(sizeof(AnimationStateNameId) == 4, "AnimationStateNameId is a 32-bit handle (vector element stride 4)");

#endif
