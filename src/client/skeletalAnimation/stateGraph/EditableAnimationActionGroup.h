// EditableAnimationActionGroup.h -- a named group of actions; states grant or deny groups by index.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEANIMATIONACTIONGROUP_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEANIMATIONACTIONGROUP_H

#include "AnimationActionGroup.h"
#include "IffWriter.h"
#include "StateGraphCommon.h"

#include <vector>

class EditableAnimationAction;
class EditableAnimationStateHierarchyTemplate;

class EditableAnimationActionGroup : public AnimationActionGroup
{
public:
    EditableAnimationActionGroup(EditableAnimationStateHierarchyTemplate &hierarchyTemplate, Iff &iff, int versionNumber);
    explicit EditableAnimationActionGroup(EditableAnimationStateHierarchyTemplate &hierarchyTemplate);
    virtual ~EditableAnimationActionGroup();

    virtual const CrcLowerString  &getName() const;
    virtual int                    getActionCount() const;
    virtual const AnimationAction &getConstAction(int index) const;
    virtual const AnimationAction *findConstActionByName(const CrcLowerString &actionName) const;

    void                     setName(const CrcLowerString &name);
    EditableAnimationAction &getAction(int index);
    void                     addAction(EditableAnimationAction *action);
    void                     removeAction(EditableAnimationAction *action);                               // removes, does not delete
    void                     write(IffWriter &iff) const;

private:
    EditableAnimationActionGroup(const EditableAnimationActionGroup &);
    EditableAnimationActionGroup &operator=(const EditableAnimationActionGroup &);

    typedef std::vector<EditableAnimationAction *> EditableAnimationActionVector;

    void load_0000(Iff &iff, int versionNumber);
    void load_0001(Iff &iff, int versionNumber);
    void deleteActions();

    EditableAnimationStateHierarchyTemplate &m_hierarchyTemplate;   // +4
    CrcLowerString                          *m_name;                // +8
    EditableAnimationActionVector           *m_actions;             // +0xc
};

#endif
