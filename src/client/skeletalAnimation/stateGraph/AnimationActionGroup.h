// AnimationActionGroup.h -- interface of a named group of actions that a state can grant or deny.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONACTIONGROUP_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONACTIONGROUP_H

#include "CrcStrings.h"

class AnimationAction;

class AnimationActionGroup
{
public:
    struct LessNameComparator
    {
        bool operator()(const AnimationActionGroup *lhs, const AnimationActionGroup *rhs) const;
        bool operator()(const CrcLowerString &lhs, const AnimationActionGroup *rhs) const;
        bool operator()(const AnimationActionGroup *lhs, const CrcLowerString &rhs) const;
    };

    virtual ~AnimationActionGroup();

    virtual const CrcLowerString  &getName() const = 0;
    virtual int                    getActionCount() const = 0;
    virtual const AnimationAction &getConstAction(int index) const = 0;
    virtual const AnimationAction *findConstActionByName(const CrcLowerString &actionName) const = 0;

protected:
    AnimationActionGroup() {}

private:
    AnimationActionGroup(const AnimationActionGroup &);
    AnimationActionGroup &operator=(const AnimationActionGroup &);
};

#endif
