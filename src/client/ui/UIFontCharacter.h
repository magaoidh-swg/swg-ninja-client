// UIFontCharacter.h -- one glyph of a UITextStyle: the rectangle of a font texture plus the horizontal advances.
#ifndef SWG_CLIENT_UI_UIFONTCHARACTER_H
#define SWG_CLIENT_UI_UIFONTCHARACTER_H

#include "UIBaseObject.h"

class UICanvas;

class UIFontCharacter : public UIBaseObject
{
public:
    static const char *const TypeName;   // "FontCharacter"

    struct PropertyName
    {
        static const UILowerString Code;
        static const UILowerString Advance;
        static const UILowerString AdvancePre;
        static const UILowerString SourceFile;
        static const UILowerString SourceRect;
    };

    UIFontCharacter();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    UICanvas *GetSourceCanvas() const { return mSourceCanvas; }
    void SetSourceCanvas(UICanvas *canvas);
    const UIPoint &GetSourcePoint() const { return mSourcePoint; }
    void SetSourcePoint(const UIPoint &p) { mSourcePoint = p; }
    const UISize &GetSize() const { return mSize; }
    void SetSize(const UISize &s) { mSize = s; }
    long GetAdvance() const { return mAdvance; }
    void SetAdvance(long a) { mAdvance = a; }
    long GetAdvancePre() const { return mAdvancePre; }
    unsigned short GetIndex() const { return mIndex; }
    void SetIndex(unsigned short i) { mIndex = i; }

protected:
    virtual ~UIFontCharacter();

private:
    UIFontCharacter(const UIFontCharacter &);
    UIFontCharacter &operator=(const UIFontCharacter &);

    UICanvas *mSourceCanvas;
    UIPoint mSourcePoint;
    UISize mSize;
    long mAdvance;
    long mAdvancePre;
    unsigned short mIndex;
};

#endif
