// UIRectangleStyle.h -- the nine-patch frame style: eight edge/corner image styles and a centre image style, each tiled or stretched.
#ifndef SWG_CLIENT_UI_UIRECTANGLESTYLE_H
#define SWG_CLIENT_UI_UIRECTANGLESTYLE_H

#include "UIStyle.h"

class UICanvas;
class UIImageStyle;

class UIRectangleStyle : public UIStyle
{
public:
    static const char *const TypeName;   // "RectangleStyle"

    enum Fragment { F_North = 0, F_South, F_East, F_West, F_Center, F_NorthEast, F_NorthWest, F_SouthEast, F_SouthWest, F_Count };
    enum Remainder { R_None = 0, R_Front = 1, R_Back = 2 };

    struct PropertyName
    {
        static const UILowerString North, NorthStretch, NorthShrink, NorthEast, NorthWest, South, SouthStretch, SouthShrink, SouthEast, SouthWest,
            East, EastStretch, EastShrink, West, WestStretch, WestShrink, Center, CenterStretchH, CenterStretchV, CenterShrinkH, CenterShrinkV,
            Color, Opacity, RemainderVertical, RemainderHorizontal, OpacityRelativeMin;
    };

    UIRectangleStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    UIImageStyle *GetFragment(int index) const { return mFragments[index]; }
    void SetFragment(int index, UIImageStyle *fragment);
    bool GetStretch(int index) const { return (mStretch & (1u << index)) != 0; }
    bool GetShrink(int index) const { return (mShrink & (1u << index)) != 0; }
    const UIColor &GetColor() const { return mColor; }
    float GetOpacity() const { return mOpacity; }
    float GetOpacityRelativeMin() const { return mOpacityRelativeMin; }
    int GetRemainderHorizontal() const { return mRemainderHorizontal; }

    // draw the frame filling `size` at the canvas origin (callers translate first)
    void Render(UITime time, UICanvas &canvas, const UISize &size) const;

protected:
    virtual ~UIRectangleStyle();

private:
    UIRectangleStyle(const UIRectangleStyle &);
    UIRectangleStyle &operator=(const UIRectangleStyle &);

    UIImageStyle *mFragments[F_Count];
    unsigned int mStretch;
    unsigned int mShrink;
    UIColor mColor;
    float mOpacity;
    int mRemainderHorizontal;
    int mRemainderVertical;
    float mOpacityRelativeMin;
};

#endif
