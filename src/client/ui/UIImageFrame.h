// UIImageFrame.h -- one animation frame of a UIImageStyle: a UIImageFragment that may own further fragments, plus the frame duration.
#ifndef SWG_CLIENT_UI_UIIMAGEFRAME_H
#define SWG_CLIENT_UI_UIIMAGEFRAME_H

#include "UIImageFragment.h"

#include <vector>

class UIImageFrame : public UIImageFragment
{
public:
    static const char *const TypeName;   // "ImageFrame"

    struct PropertyName
    {
        static const UILowerString Duration;
    };

    UIImageFrame();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual bool AddChild(UIBaseObject *);                                    // [16]
    virtual bool RemoveChild(UIBaseObject *);                                 // [17]
    virtual void GetChildren(UIObjectList &) const;                           // [20]
    virtual unsigned long GetChildCount() const;                              // [21]
    virtual void Render(UICanvas &) const;                                    // [29]
    virtual void Render(UICanvas &, const UISize &size) const;                // [30]

    UITime GetDuration() const { return mDuration; }

protected:
    virtual ~UIImageFrame();

private:
    UIImageFrame(const UIImageFrame &);
    UIImageFrame &operator=(const UIImageFrame &);

    std::vector<UIImageFragment *> *mFragments;
    UITime mDuration;
};

#endif
