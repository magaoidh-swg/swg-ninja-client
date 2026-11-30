// TransformAnimationController.h -- abstract base of the animation controllers (TrackAnimationController, StateHierarchyAnimationController): evaluates the
// rotation / translation of every transform (joint) of a skeleton and keeps the list of animation message listeners.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_TRANSFORMANIMATIONCONTROLLER_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_TRANSFORMANIMATIONCONTROLLER_H

#include "CrcStrings.h"
#include "Quaternion.h"
#include "Vector.h"
#include <vector>

class AnimationEnvironment;
class StateHierarchyAnimationController;
class TrackAnimationController;
class TransformNameMap;

class TransformAnimationController
{
public:
    class Bookmark
    {
    public:
        virtual ~Bookmark() = 0;
    protected:
        Bookmark();
    private:
        Bookmark(const Bookmark &);
        Bookmark &operator=(const Bookmark &);
    };

    typedef void (*AnimationMessageCallback)(void *context, const CrcLowerString &animationMessageName, const TransformAnimationController *controller);

    virtual ~TransformAnimationController() = 0;
    virtual void alter(float time) = 0;
    virtual void evaluateTransformComponents(int localTransformIndex, Quaternion &rotation, Vector &translation) = 0;
    virtual void getObjectLocomotion(Quaternion &rotation, Vector &translation) const = 0;
    virtual Bookmark *createBookmark() const;
    virtual void applyBookmark(const Bookmark *bookmark);
    virtual int  addAnimationMessageListener(AnimationMessageCallback callback, void *context);
    virtual void removeAnimationMessageListener(int id);
    virtual const StateHierarchyAnimationController *asStateHierarchyAnimationController() const;
    virtual StateHierarchyAnimationController       *asStateHierarchyAnimationController();
    virtual TrackAnimationController                *asTrackAnimationController();

    AnimationEnvironment       &getAnimationEnvironment() { return m_animationEnvironment; }
    const AnimationEnvironment &getAnimationEnvironment() const { return m_animationEnvironment; }
    const TransformNameMap     &getTransformNameMap() const { return *m_transformNameMap; }
    bool                        isObjectLevelDebuggingEnabled() const;

    // An implementation of Bookmark that stores the name, rotation and translation of each transform.
    class TransformBookmark : public Bookmark
    {
    public:
        explicit TransformBookmark(int transformCountHint);
        virtual ~TransformBookmark();
        void                  addTransform(const CrcLowerString &transformName, const Quaternion &rotation, const Vector &translation);
        int                   getTransformCount() const;
        const CrcLowerString &getTransformName(int index) const;
        const Quaternion     &getRotation(int index) const;
        const Vector         &getTranslation(int index) const;
    private:
        struct TransformData
        {
            TransformData(const CrcLowerString &name, const Quaternion &r, const Vector &t) : transformName(name), rotation(r), translation(t) {}
            CrcLowerString transformName;      // +0
            Quaternion     rotation;           // +0x10
            Vector         translation;        // +0x20
        };
        TransformBookmark(const TransformBookmark &);
        TransformBookmark &operator=(const TransformBookmark &);
        std::vector<TransformData *> *m_transformDataVector;      // +4
    };

protected:
    TransformAnimationController(AnimationEnvironment &animationEnvironment, const TransformNameMap *transformNameMap);
    int  getAnimationMessageCallbackCount() const;
    void getAnimationMessageCallbackInfo(int index, AnimationMessageCallback &callback, void *&context) const;

private:
    struct MessageCallbackInfo
    {
        MessageCallbackInfo(int i, AnimationMessageCallback cb, void *ctx) : id(i), callback(cb), context(ctx) {}
        int                      id;
        AnimationMessageCallback callback;
        void                    *context;
    };
    TransformAnimationController(const TransformAnimationController &);
    TransformAnimationController &operator=(const TransformAnimationController &);

    AnimationEnvironment             &m_animationEnvironment;     // +4
    const TransformNameMap           *m_transformNameMap;         // +8
    int                               m_nextMessageCallbackId;    // +0xc
    std::vector<MessageCallbackInfo *> *m_messageCallbackInfo;    // +0x10
};

#endif
