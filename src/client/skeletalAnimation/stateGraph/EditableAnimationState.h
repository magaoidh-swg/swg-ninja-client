// EditableAnimationState.h -- a node of an .ash state hierarchy: the loaded (and editable) implementation of the AnimationState interface.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEANIMATIONSTATE_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEANIMATIONSTATE_H

#include "AnimationState.h"
#include "AnimationStatePath.h"
#include "IffWriter.h"

#include <vector>

class EditableAnimationAction;
class EditableAnimationStateHierarchyTemplate;
class EditableAnimationStateLink;

class EditableAnimationState : public AnimationState
{
public:
    // ---- construction ---------------------------------------------------------------------------------------------------------------
    EditableAnimationState(EditableAnimationStateHierarchyTemplate &, Iff &, int formatNumber);
    EditableAnimationState(const AnimationStateNameId &, EditableAnimationStateHierarchyTemplate &);
    ~EditableAnimationState() override;

    EditableAnimationState(const EditableAnimationState &)            = delete;
    EditableAnimationState &operator=(const EditableAnimationState &) = delete;

    // the AnimationState interface (slot order of vtable)
    const AnimationStatePath   &getStatePath() const override;
    const AnimationStateNameId  getStateNameId() const override;
    const AnimationState       *getConstParentState() const override;
    int                         getChildStateCount() const override;
    const AnimationState       &getConstChildState(int) const override;
    bool                        lookupChildStateIndex(const AnimationStateNameId &, int &found) const override;
    CrcString const            &getLogicalAnimationName() const override;
    int                         getLinkCount() const override;
    const AnimationStateLink   &getConstLink(int) const override;
    int                         getActionCount() const override;
    const AnimationAction      &getConstAction(int) const override;
    int                         getGrantedActionGroupCount() const override;
    int                         getGrantedActionGroupIndex(int) const override;
    int                         getDeniedActionGroupCount() const override;
    int                         getDeniedActionGroupIndex(int) const override;
    void                        addReferencedLogicalAnimationNames(CrcLowerStringSet &) const override;

    using AnimationState::getConstChildState;
    using AnimationState::getConstLink;

    // ---- editing --------------------------------------------------------------------------------------------------------------------
    EditableAnimationStateHierarchyTemplate &getHierarchyTemplate() { return m_owner; }

    CrcString const &getStateName() const;
    void             setStateNameId(const AnimationStateNameId &);
    void             setLogicalAnimationName(CrcString const &);

    EditableAnimationState *getParentState() { return m_parent; }
    void                    setParentState(EditableAnimationState *);
    EditableAnimationState &getChildState(int);
    void                    addChildState(EditableAnimationState *);
    void                    removeChildState(EditableAnimationState *);
    void                    removeAllChildStates();

    EditableAnimationStateLink &getLink(int);
    void                        addLink(EditableAnimationStateLink *);
    void                        removeLink(EditableAnimationStateLink *);

    EditableAnimationAction &getAction(int);
    void                     addAction(EditableAnimationAction *);
    void                     removeAction(EditableAnimationAction *);

    void addGrantedActionGroupIndex(int groupIndex);
    void deleteGrantedActionGroupIndex(int groupIndex);
    void addDeniedActionGroupIndex(int groupIndex);
    void deleteDeniedActionGroupIndex(int groupIndex);

    void write(IffWriter &) const;

private:
    using GroupIndices = std::vector<int>;
    using ActionList   = std::vector<EditableAnimationAction *>;
    using LinkList     = std::vector<EditableAnimationStateLink *>;
    using ChildList    = std::vector<EditableAnimationState *>;

    // FORM STAT readers shared by the three format loaders
    void        readStateForm(Iff &, int formatNumber);
    void        readStateInfo(Iff &, int formatNumber);
    void        readActionForm(Iff &, int formatNumber);
    static void readGroupChunk(Iff &, GroupIndices *&indices);
    void        readLinkForm(Iff &, int formatNumber);
    void        readChildForm(Iff &, int formatNumber);

    void        appendPathTo(AnimationStatePath &) const;
    static void writeGroupChunk(IffWriter &, const GroupIndices &, Tag chunkName);
    void        releaseContents();

    EditableAnimationStateHierarchyTemplate &m_owner;          // +0x04
    AnimationStateNameId                    *m_name;           // +0x08
    mutable AnimationStatePath               m_pathCache;      // +0x0c
    EditableAnimationState                  *m_parent;         // +0x18
    ChildList                                m_children;       // +0x1c
    PersistentCrcString                      m_animationName;  // +0x28
    LinkList                                 m_links;          // +0x38
    ActionList                              *m_actionList;     // +0x44
    GroupIndices                            *m_granted;        // +0x48
    GroupIndices                            *m_denied;         // +0x4c
};

#endif
