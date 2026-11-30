// UIImageStyle.h -- the picture a UIImage draws: either its own fragment (source canvas + rectangle) or a list of animation frames.
#ifndef SWG_CLIENT_UI_UIIMAGESTYLE_H
#define SWG_CLIENT_UI_UIIMAGESTYLE_H

#include "UIStyle.h"

#include <list>

class UICanvas;
class UIImageFrame;
class UIImageFragment;

class UIImageStyle : public UIStyle
{
public:
    static const char *const TypeName;   // "ImageStyle"

    struct PropertyName
    {
        static const UILowerString Loop;
        static const UILowerString Reversing;
        static const UILowerString PlayTime;             // the string "Playtime"
        static const UILowerString OpacityRelativeMin;
    };

    UIImageStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void CopyPropertiesFrom(const UIBaseObject &);
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual bool AddChild(UIBaseObject *);                                    // [16]
    virtual bool RemoveChild(UIBaseObject *);                                 // [17]
    virtual UIBaseObject *GetChild(const char *name) const;                   // [19]
    virtual void GetChildren(UIObjectList &) const;                           // [20]
    virtual unsigned long GetChildCount() const;                              // [21]
    virtual bool CanChildMove(UIBaseObject *, ChildMovementDirection);        // [24]
    virtual bool MoveChild(UIBaseObject *, ChildMovementDirection);           // [25]

    // draw the frame selected for `time` (UIManager animation state) at `location` scaled to `size`, or the style's own fragment
    void Render(UITime time, UICanvas &, const UIPoint &location, const UISize &size) const;
    void Render(UITime time, UICanvas &, const UIPoint &location) const;
    void Render(UIImageFrame &frame, UICanvas &, const UIPoint &location, const UISize &size) const;
    void Render(UIImageFrame &frame, UICanvas &, const UIPoint &location) const;

    const UISize &GetSize() const;
    long GetWidth() const;
    long GetHeight() const;
    float GetPlayTime() const { return mPlayTime; }
    bool GetFrame(UITime time, UIImageFrame *&out) const;
    const UIImageFragment *GetFragmentSelf() const { return mFragmentSelf; }
    // the canvas and source rectangle the style draws from: its own fragment when that is ready, else the first frame's
    UICanvas *GetSourceCanvas() const;
    UIRect GetSourceRect() const;
    float GetOpacityRelativeMin() const { return mOpacityRelativeMin; }

protected:
    virtual ~UIImageStyle();

private:
    UIImageStyle(const UIImageStyle &);
    UIImageStyle &operator=(const UIImageStyle &);

    bool mReversing;
    bool mLooping;
    float mPlayTime;
    std::list<UIImageFrame *> *mFrames;
    UIImageFragment *mFragmentSelf;
    float mOpacityRelativeMin;
};

#endif
