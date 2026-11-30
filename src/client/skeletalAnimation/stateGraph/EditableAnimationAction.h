// EditableAnimationAction.h -- an AnimationAction whose name can be changed (the base of both runtime action kinds).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEANIMATIONACTION_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEANIMATIONACTION_H

#include "AnimationAction.h"
#include "IffWriter.h"

class EditableAnimationAction : public AnimationAction
{
public:
    virtual void setName(const CrcLowerString &actionName) = 0;
    virtual void write(IffWriter &iff) const = 0;      // vtable slot 8

protected:
    EditableAnimationAction() {}

private:
    EditableAnimationAction(const EditableAnimationAction &);
    EditableAnimationAction &operator=(const EditableAnimationAction &);
};

#endif
