// LogicalAnimationTableTemplate.h -- the data of one .lat file: maps logical animation names to animation templates and names its state hierarchy (.ash).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_LOGICALANIMATIONTABLETEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_LOGICALANIMATIONTABLETEMPLATE_H

#include "AnimationStateHierarchyTemplate.h"
#include "CrcStrings.h"
#include "IffWriter.h"
#include "StateGraphCommon.h"

#include <string>
#include <vector>

class AnimationEnvironment;
class AnimationStatePath;
class Appearance;
class SkeletalAnimationTemplate;
class TransformAnimationController;
class TransformNameMap;

class LogicalAnimationTableTemplate
{
    friend class LogicalAnimationTableTemplateList;

public:
    class AnimationEntry;

    static void install();
    static bool isInstalled();
    // behind the private constructor: allocates the table template from a .lat IFF (used by LogicalAnimationTableTemplateList::fetch)
    static LogicalAnimationTableTemplate *create(const CrcString &name, Iff &iff);

    void fetch() const { ++m_referenceCount; }
    void release() const;
    int  getReferenceCount() const { return m_referenceCount; }
    const CrcString &getName() const { return m_name; }

    // The returned template (when any) has its reference count incremented; the caller releases it.
    SkeletalAnimationTemplate const        *fetchConstAnimationTemplate(CrcString const &logicalAnimationName) const;
    // hierarchy fetch of the original: the hierarchy template with its reference count incremented, or null
    const AnimationStateHierarchyTemplate *fetchConstHierarchyTemplate() const;
    // needs the state hierarchy animation controller (controller package)
    // the original does `new StateHierarchyAnimationController(env, nameMap, hierarchyTemplate, this, channel, initialPath)`.  That class belongs to the
    // library swg_client_animation_controller (which registers the factory below from SetupAnimationControllers::install; without a registered
    // factory the call is UNIMPLEMENTED.
    typedef TransformAnimationController *(*CreateAnimationControllerFunction)(const LogicalAnimationTableTemplate &latTemplate, AnimationEnvironment &animationEnvironment,
                                                                               const TransformNameMap &transformNameMap, int channel, AnimationStatePath const &initialPath);
    static CreateAnimationControllerFunction setCreateAnimationControllerFunction(CreateAnimationControllerFunction function);
    TransformAnimationController *createAnimationController(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap, Appearance *ownerAppearance, int channel,
                                                            AnimationStatePath const &initialPath) const;

    explicit LogicalAnimationTableTemplate(const AnimationStateHierarchyTemplate &hierarchyTemplate);
    void createUnspecifiedEntries();
    void removeEntriesNotSpecifiedInAsh();
    int  getAnimationCount() const;
    const CrcLowerString &getLogicalAnimationName(int index) const;
    SkeletalAnimationTemplate *fetchAnimationTemplateByIndex(int index);                         // no reference count change
    bool hasLogicalAnimationName(const CrcLowerString &logicalAnimationName) const;
    void setAnimationTemplate(const CrcLowerString &logicalAnimationName, const SkeletalAnimationTemplate *animationTemplate);
    void garbageCollect();
    void write(IffWriter &iff) const;
    int  getDefaultAnimationEntryIndex() const { return m_defaultAnimationEntryIndex; }
    const AnimationStateHierarchyTemplate *getHierarchyTemplate() const { return m_hierarchyTemplate; }
    std::string getProperAshReferenceName() const;

private:
    LogicalAnimationTableTemplate(const CrcString &name, Iff &iff);
    ~LogicalAnimationTableTemplate();
    LogicalAnimationTableTemplate();
    LogicalAnimationTableTemplate(const LogicalAnimationTableTemplate &);
    LogicalAnimationTableTemplate &operator=(const LogicalAnimationTableTemplate &);

    int  countWritableAnimationEntries() const;
    void load_0000(Iff &iff);

    typedef std::vector<AnimationEntry *> AnimationEntryVector;

    const AnimationStateHierarchyTemplate *m_hierarchyTemplate;        // +0
    AnimationEntryVector                   m_animationEntries;         // +4
    int                                    m_defaultAnimationEntryIndex;   // +0x10
    mutable int                            m_referenceCount;           // +0x14
    PersistentCrcString                    m_name;                     // +0x18
};

#endif
