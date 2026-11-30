// AnimationStatePath.h -- ordered list of state names from the root of the hierarchy to a state ("root", "std", "standing").
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATEPATH_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATEPATH_H

#include "AnimationStateNameId.h"

#include <string>
#include <vector>

class AnimationStatePath
{
public:
    static int getCommonPathLength(const AnimationStatePath &path1, const AnimationStatePath &path2);

    AnimationStatePath() {}
    void clearPath();
    void appendState(const AnimationStateNameId &stateNameId);
    void removeLastState();
    bool hasState(const AnimationStateNameId &stateNameId) const;
    int  getPathLength() const;
    const AnimationStateNameId &getState(int index) const;
    void copyTo(AnimationStatePath &destinationPath) const;
    bool operator==(const AnimationStatePath &rhs) const;
    bool operator!=(const AnimationStatePath &rhs) const { return !(*this == rhs); }
    bool isEqualTo(const AnimationStatePath &rhs, int rhsLength) const;
    std::string getPathString() const;
    std::string getPathString(int partialPathLength) const;

private:
    AnimationStatePath(const AnimationStatePath &);
    AnimationStatePath &operator=(const AnimationStatePath &);

    std::vector<AnimationStateNameId> m_path;
};

#endif
