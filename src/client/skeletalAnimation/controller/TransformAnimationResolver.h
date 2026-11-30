// TransformAnimationResolver.h -- owns the animation controllers of a skeletal appearance (one per skeleton template) and merges their transforms into one list.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_TRANSFORMANIMATIONRESOLVER_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_TRANSFORMANIMATIONRESOLVER_H

#include "AnimationStatePath.h"
#include "CrcStrings.h"
#include "Quaternion.h"
#include "TransformAnimationController.h"
#include "Vector.h"
#include <vector>

class AnimationEnvironment;
class AnimationNotification;
class SkeletalAppearance2;
class SkeletonTemplate;
class BasicSkeletonTemplate;
class TransformNameMap;

class TransformAnimationResolver
{
public:
    typedef TransformAnimationController::AnimationMessageCallback AnimationMessageCallback;
    typedef std::vector<const SkeletonTemplate *> SkeletonTemplateVector;

    // what the resolver needs from the appearance template / appearance that own it (implemented in appearance/SkeletalAppearance2.cpp)
    class Host
    {
    public:
        virtual ~Host() {}
        virtual bool                          shouldCreateAnimationController() const = 0;
        virtual TransformAnimationController *createAnimationController(const CrcString &skeletonTemplateName, const TransformNameMap &transformNameMap,
                                                                        AnimationEnvironment &animationEnvironment, SkeletalAppearance2 *ownerAppearance, int channel,
                                                                        const AnimationStatePath &initialPath) const = 0;
        virtual AnimationEnvironment         &getAnimationEnvironment() = 0;                 // appearance+0x54
        virtual SkeletalAppearance2          *getSkeletalAppearance() = 0;                   // the appearance that owns the resolver
        virtual void                          fetchAppearanceTemplate() const {}              // AppearanceTemplateList::fetch
        virtual void                          releaseAppearanceTemplate() const {}            // AppearanceTemplateList::release
        virtual void                          alterAppearance(float deltaTime) = 0;           // appearance vtable +0x20 (recreateAnimationControllers calls it with 0.05f)
    };

    static const int cms_maxSkeletonTemplateCount = 16;

    explicit TransformAnimationResolver(Host &host);
    ~TransformAnimationResolver();

    void  specifySkeletonTemplates(const SkeletonTemplateVector &skeletonTemplates);
    int   getTransformCount() const { return m_transformCount; }
    bool  findTransformIndex(const CrcString &name, int &transformIndex) const;
    void  getTransformComponents(int transformIndex, Quaternion &rotation, Vector &translation) const;
    void  overrideTransformUntilNextAlter(int transformIndex, const Quaternion &rotation, const Vector &translation);
    void  copyTransformsFrom(const TransformAnimationResolver &sourceResolver);
    void  alter(float deltaTime);
    float getMostRecentAlterElapsedTime() const { return m_mostRecentAlterElapsedTime; }
    void  getObjectLocomotion(Quaternion &rotation, Vector &translation, float elapsedTime) const;
    void  setDestinationState(const AnimationStatePath &destinationStatePath, bool skipTraversal = false, bool skipWithDelay = true);
    void  playAction(const CrcLowerString &actionName, int &primaryControllerAnimationId, bool &primaryControllerAnimationIsAdd, AnimationNotification *notification);
    void  stopPrimaryAction(int animationId, bool animationIsAdd);
    bool  hasActionCompleted(int primaryControllerAnimationId, bool primaryControllerAnimationIsAdd) const;
    void  addAnimationCallback(AnimationMessageCallback callback, void *context);
    bool  isPrimaryPlayOnceTrackActive() const;
    int   getPrimaryLoopTrackLocomotionPriority() const;
    int   getPrimaryPlayOnceTrackLocomotionPriority() const;
    bool  hasAnimationController() const;
    int   getSkeletonTemplateCount() const;
    TransformAnimationController       *getAnimationController(int skeletonTemplateIndex);
    const TransformAnimationController *getAnimationController(int skeletonTemplateIndex) const;
    const TransformNameMap             *getPrimarySkeletonTransformNameMap() const;
    void  recreateAnimationControllers(bool destroyExistingControllerFirst = true);
    const AnimationStatePath &getMostRecentAnimationStatePath() const { return m_mostRecentAnimationStatePath; }
    SkeletalAppearance2 *getSkeletalAppearance() const;                                   // A05: the appearance that owns the resolver (original: the reference at +4)

private:
    class SkeletonTemplateData;
    friend class SkeletonTemplateData;
    struct CallbackInfo
    {
        CallbackInfo(AnimationMessageCallback callback, void *context) : m_callback(callback), m_context(context) {}
        AnimationMessageCallback m_callback;
        void                    *m_context;
    };
    TransformAnimationResolver(const TransformAnimationResolver &);
    TransformAnimationResolver &operator=(const TransformAnimationResolver &);

    SkeletonTemplateData *getSkeletonTemplateData(int globalTransformIndex) const;

    Host                                *m_host;                          // +0 / +4
    int                                  m_transformCount;                // +8
    mutable std::vector<SkeletonTemplateData *> *m_skeletonTemplateDataVector;   // +0xc
    mutable std::vector<Quaternion>     *m_rotations;                     // +0x10
    mutable std::vector<Vector>         *m_translations;                  // +0x14
    mutable signed char                 *m_transformEvaluatedFlags;       // +0x18
    float                                m_mostRecentAlterElapsedTime;    // +0x1c
    AnimationStatePath                   m_mostRecentAnimationStatePath;  // +0x20
    std::vector<CallbackInfo>            m_callbackInfoVector;            // +0x2c
};

#endif
