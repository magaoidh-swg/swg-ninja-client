// UIComposite.h -- a page that lays its visible children out in a row or a column (fill, spread or constant spacing, front/center/back alignment).
#ifndef SWG_CLIENT_UI_UICOMPOSITE_H
#define SWG_CLIENT_UI_UICOMPOSITE_H

#include "UIPage.h"

class UIComposite : public UIPage
{
public:
    static const char *const TypeName;   // "Composite"

    enum Orientation { O_horizontal = 0, O_vertical = 1 };
    enum Alignment { A_front = 0, A_center = 1, A_back = 2 };
    enum SpacingType { ST_fill = 0, ST_spread = 1, ST_constant = 2 };
    enum Padding { P_internal = 0, P_external = 1, P_both = 2 };

    struct PropertyName
    {
        static const UILowerString Orientation, Spacing, SpacingType, Alignment, Padding, FillRemainder;
    };

    UIComposite();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void CopyPropertiesFrom(const UIBaseObject &rhs);
    virtual void Pack();
    virtual bool AddChild(UIBaseObject *);
    virtual bool InsertChildBefore(UIBaseObject *childToAdd, const UIBaseObject *childToPrecede);
    virtual bool InsertChildAfter(UIBaseObject *childToAdd, const UIBaseObject *childToSucceed);
    virtual bool RemoveChild(UIBaseObject *);
    virtual bool MoveChild(UIBaseObject *, ChildMovementDirection);
    virtual void Link();

    int GetOrientation() const { return mOrientation; }
    void SetOrientation(int orientation);
    long GetSpacing() const { return mSpacing; }
    void SetSpacing(long spacing);
    int GetSpacingType() const { return mSpacingType; }
    void SetSpacingType(int type);
    int GetPadding() const { return mPadding; }
    void SetPadding(int padding);
    int GetAlignment() const { return mAlignment; }
    void SetAlignment(int alignment);
    bool GetFillRemainder() const { return mFillRemainder; }

protected:
    virtual ~UIComposite();

private:
    UIComposite(const UIComposite &);
    UIComposite &operator=(const UIComposite &);

    typedef std::vector<UIWidget *> WidgetVector;
    void GetVisibleWidgets(WidgetVector &out) const;
    int CountVisibleWidgets() const;
    UIPoint PackFill();
    UIPoint PackConstant(long spacing);
    void PackAlignment(long diff, int widgetCount);
    void PackSpread(long diff, int widgetCount);

    bool mInPacking;
    int mOrientation;
    long mSpacing;
    int mAlignment;
    int mSpacingType;
    int mPadding;
    bool mFillRemainder;
};

#endif
