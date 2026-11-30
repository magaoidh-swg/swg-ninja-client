// EditableMovementAnimationAction.h -- an action that plays one logical animation while the object stands still and another while it moves.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEMOVEMENTANIMATIONACTION_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEMOVEMENTANIMATIONACTION_H

#include "EditableAnimationAction.h"

class EditableAnimationStateHierarchyTemplate;
class EditableBasicAnimationAction;

class EditableMovementAnimationAction : public EditableAnimationAction
{
public:
    typedef bool (*IsMovingFunction)(const AnimationEnvironment &animationEnvironment);

    static void install();
    // Registers the query (environment "loco_vel" vector non-zero).  Returns the previously registered function.
    static IsMovingFunction setIsMovingFunction(IsMovingFunction function);

    EditableMovementAnimationAction(EditableAnimationStateHierarchyTemplate &hierarchyTemplate, Iff &iff, int versionNumber);
    EditableMovementAnimationAction(const CrcLowerString &actionName, EditableAnimationStateHierarchyTemplate &hierarchyTemplate);
    virtual ~EditableMovementAnimationAction();

    virtual const CrcLowerString &getName() const;
    virtual const CrcLowerString &getLogicalAnimationName(const AnimationEnvironment &animationEnvironment) const;
    virtual bool                  shouldHideHeldItem(const AnimationEnvironment &animationEnvironment) const;
    virtual bool                  shouldApplyAnimationAsAdd(const AnimationEnvironment &animationEnvironment) const;
    virtual void                  addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const;
    virtual void                  setName(const CrcLowerString &actionName);
    virtual void                  write(IffWriter &iff) const;

    EditableBasicAnimationAction       &getZeroSpeedAction() { return *m_zeroSpeedAction; }
    EditableBasicAnimationAction       &getSpeedAction() { return *m_speedAction; }
    EditableBasicAnimationAction const &getZeroSpeedAction() const { return *m_zeroSpeedAction; }
    EditableBasicAnimationAction const &getSpeedAction() const { return *m_speedAction; }

private:
    EditableMovementAnimationAction();
    EditableMovementAnimationAction(const EditableMovementAnimationAction &);
    EditableMovementAnimationAction &operator=(const EditableMovementAnimationAction &);

    static bool isMoving(const AnimationEnvironment &animationEnvironment);
    void        load_0001(Iff &iff, EditableAnimationStateHierarchyTemplate &hierarchyTemplate);
    void        load_0002(Iff &iff, EditableAnimationStateHierarchyTemplate &hierarchyTemplate);

    EditableBasicAnimationAction *m_zeroSpeedAction;    // +4
    EditableBasicAnimationAction *m_speedAction;        // +8
};

#endif
