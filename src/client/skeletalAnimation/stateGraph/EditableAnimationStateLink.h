// EditableAnimationStateLink.h -- a transition from a state to a destination state path, with an optional transition logical animation.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEANIMATIONSTATELINK_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEANIMATIONSTATELINK_H

#include "AnimationStateLink.h"
#include "IffWriter.h"

class EditableAnimationStateHierarchyTemplate;

class EditableAnimationStateLink : public AnimationStateLink
{
public:
    EditableAnimationStateLink(EditableAnimationStateHierarchyTemplate &hierarchyTemplate, Iff &iff, int versionNumber);
    explicit EditableAnimationStateLink(EditableAnimationStateHierarchyTemplate &hierarchyTemplate);
    virtual ~EditableAnimationStateLink();

    virtual const AnimationStatePath &getDestinationPath() const;
    virtual bool                      hasTransitionLogicalAnimation() const;
    virtual const CrcLowerString     &getTransitionLogicalAnimationName() const;
    virtual void                      addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const;

    void setDestinationPath(const AnimationStatePath &path);
    void setTransitionLogicalAnimationName(const CrcLowerString &name);
    void write(IffWriter &iff) const;

private:
    EditableAnimationStateLink(const EditableAnimationStateLink &);
    EditableAnimationStateLink &operator=(const EditableAnimationStateLink &);

    void load_0000(Iff &iff);
    void load_0002(Iff &iff);

    EditableAnimationStateHierarchyTemplate &m_hierarchyTemplate;               // +4
    AnimationStatePath                      *m_destinationPath;                 // +8
    CrcLowerString                          *m_transitionLogicalAnimationName;  // +0xc
};

#endif
