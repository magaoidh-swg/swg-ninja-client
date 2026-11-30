// EditableAnimationStateHierarchyTemplate.h -- the concrete AnimationStateHierarchyTemplate: the data of one .ash file.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEANIMATIONSTATEHIERARCHYTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_EDITABLEANIMATIONSTATEHIERARCHYTEMPLATE_H

#include "AnimationStateHierarchyTemplate.h"
#include "IffWriter.h"

#include <vector>

class EditableAnimationActionGroup;
class EditableAnimationState;

class EditableAnimationStateHierarchyTemplate : public AnimationStateHierarchyTemplate
{
public:
    static void install();
    static AnimationStateHierarchyTemplate *create(const CrcString &pathName, Iff &iff);
    static AnimationStateHierarchyTemplate *xmlCreate(const CrcString &pathName, const std::vector<uint8_t> &xmlBytes);

    EditableAnimationStateHierarchyTemplate();
    EditableAnimationStateHierarchyTemplate(const CrcString &name, Iff &iff);
    virtual ~EditableAnimationStateHierarchyTemplate();

    virtual const AnimationState       *getConstRootAnimationState() const;
    virtual int                         getAnimationActionGroupCount() const;
    virtual const AnimationActionGroup &getConstAnimationActionGroup(int index) const;
    virtual bool                        lookupAnimationActionGroupIndex(const CrcLowerString &groupName, int &index) const;
    virtual int                         getLogicalAnimationCount() const;
    virtual const CrcLowerString       &getLogicalAnimationName(int index) const;
    virtual bool                        lookupLogicalAnimationIndex(const CrcLowerString &animationName, int &index) const;
    virtual void                        addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const;

    EditableAnimationActionGroup &getAnimationActionGroup(int index);
    void                          addAnimationActionGroup(EditableAnimationActionGroup *group);
    void                          deleteAnimationActionGroup(const CrcLowerString &groupName);
    void                          write(IffWriter &iff) const;                          // body of (everything but the file write)
    bool                          write(const char *outputPathName) const;
    EditableAnimationState       *getRootState() { return m_rootState; }

private:
    EditableAnimationStateHierarchyTemplate(const EditableAnimationStateHierarchyTemplate &);
    EditableAnimationStateHierarchyTemplate &operator=(const EditableAnimationStateHierarchyTemplate &);

    typedef std::vector<EditableAnimationActionGroup *> EditableAnimationActionGroupVector;
    typedef std::vector<CrcLowerString>                  CrcLowerStringVector;

    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    void loadLogicalAnimationNames(Iff &iff);
    void loadActionGroups(Iff &iff, int versionNumber);
    void destroyContents();

    EditableAnimationState             *m_rootState;               // +0x18
    EditableAnimationActionGroupVector *m_actionGroups;            // +0x1c
    CrcLowerStringVector               *m_logicalAnimationNames;   // +0x20
};

#endif
