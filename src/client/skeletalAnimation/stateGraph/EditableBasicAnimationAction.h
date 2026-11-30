// EditableBasicAnimationAction.h -- the plain action: a name, a logical animation to play, a hide-held-item flag and an add/replace track flag.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEBASICANIMATIONACTION_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEBASICANIMATIONACTION_H

#include "EditableAnimationAction.h"

class EditableAnimationStateHierarchyTemplate;

class EditableBasicAnimationAction : public EditableAnimationAction
{
public:
    static void install();

    EditableBasicAnimationAction(EditableAnimationStateHierarchyTemplate &hierarchyTemplate, Iff &iff, int versionNumber);
    EditableBasicAnimationAction(const CrcLowerString &actionName, EditableAnimationStateHierarchyTemplate &hierarchyTemplate);

    virtual const CrcLowerString &getName() const;
    virtual const CrcLowerString &getLogicalAnimationName(const AnimationEnvironment &animationEnvironment) const;
    virtual bool                  shouldHideHeldItem(const AnimationEnvironment &animationEnvironment) const;
    virtual bool                  shouldApplyAnimationAsAdd(const AnimationEnvironment &animationEnvironment) const;
    virtual void                  addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const;
    virtual void                  setName(const CrcLowerString &actionName);
    virtual void                  write(IffWriter &iff) const;

    void setLogicalAnimationName(const CrcLowerString &animationName);
    void setShouldHideHeldItem(bool shouldHide);
    void setShouldApplyAnimationAsAdd(bool applyAsAdd);

private:
    EditableBasicAnimationAction();
    EditableBasicAnimationAction(const EditableBasicAnimationAction &);
    EditableBasicAnimationAction &operator=(const EditableBasicAnimationAction &);

    void load_0000(Iff &iff);
    void load_0002(Iff &iff);

    EditableAnimationStateHierarchyTemplate &m_hierarchyTemplate;     // +4
    CrcLowerString                           m_actionName;            // +8
    CrcLowerString                           m_logicalAnimationName;  // +0x18
    bool                                     m_hideHeldItem;          // +0x28
    bool                                     m_applyAnimationAsAdd;   // +0x29
};

#endif
