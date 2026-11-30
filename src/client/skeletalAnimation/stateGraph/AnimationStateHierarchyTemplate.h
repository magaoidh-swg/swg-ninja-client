// AnimationStateHierarchyTemplate.h -- interface of the data of one .ash file: the state tree plus the action groups.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATEHIERARCHYTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATEHIERARCHYTEMPLATE_H

#include "CrcStrings.h"
#include "StateGraphCommon.h"

class AnimationActionGroup;
class AnimationState;
class AnimationStatePath;

class AnimationStateHierarchyTemplate
{
public:
    const CrcString &getName() const { return m_name; }
    void             fetch() const { ++m_referenceCount; }
    void             release() const;
    int              getReferenceCount() const { return m_referenceCount; }

    virtual const AnimationState       *getConstRootAnimationState() const = 0;
    virtual int                         getAnimationActionGroupCount() const = 0;
    virtual const AnimationActionGroup &getConstAnimationActionGroup(int index) const = 0;
    virtual bool                        lookupAnimationActionGroupIndex(const CrcLowerString &groupName, int &index) const = 0;
    virtual int                         getLogicalAnimationCount() const = 0;
    virtual const CrcLowerString       &getLogicalAnimationName(int index) const = 0;
    virtual bool                        lookupLogicalAnimationIndex(const CrcLowerString &animationName, int &index) const = 0;
    virtual void                        addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const = 0;

    const AnimationState *getConstAnimationState(const AnimationStatePath &path) const;
    const AnimationState *getConstAnimationState(const AnimationStatePath &path, int partialPathLength) const;

protected:
    explicit AnimationStateHierarchyTemplate(const CrcString &name);
    virtual ~AnimationStateHierarchyTemplate();

private:
    AnimationStateHierarchyTemplate();
    AnimationStateHierarchyTemplate(const AnimationStateHierarchyTemplate &);
    AnimationStateHierarchyTemplate &operator=(const AnimationStateHierarchyTemplate &);

    PersistentCrcString m_name;                 // +4
    mutable int         m_referenceCount;       // +0x14
};

#endif
