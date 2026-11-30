// UIPalette.h -- a named colour table ("palette") that widgets and styles refer to through their Pal* properties, plus the registry of those
// property names per object type.
#ifndef SWG_CLIENT_UI_UIPALETTE_H
#define SWG_CLIENT_UI_UIPALETTE_H

#include "UIBaseObject.h"

#include <map>

class UIPalette : public UIBaseObject
{
public:
    static const char *const TypeName;   // "Palette"

    struct PropertyName
    {
        static const UILowerString Reset, AccentDark, AccentLight, BaseDark, BaseLight, Highlight, TextDark, TextLight, SpaceEnabled;
    };

    UIPalette();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    // the colour called `name`; the table is rebuilt first when a property changed
    bool GetColor(const UILowerString &name, UIColor &out) const;
    bool GetSpaceEnabled() const { return mSpaceEnabled; }
    // pushes the palette colours into every object of the UI tree (only for the default palette) -- the "Reset" property
    void ApplyToUI();

    // The palette the UI root page names in its "palette" property; null when there is none.
    static UIPalette *GetDefaultPalette();
    // The palette registry. A palette property is a property a type declares that holds the NAME of a palette colour; setting it sets the target
    // colour property of the object to that colour.
    static void RegisterProperty(UITypeID type, const UILowerString &paletteProperty, const UILowerString &targetProperty);
    static void AppendPropertyNames(UITypeID type, UIPropertyNameVector &out);
    static bool TrySetProperty(UIBaseObject &object, const UILowerString &name, const UIString &value);
    static void CopyPropertiesFrom(UITypeID type, UIBaseObject &to, const UIBaseObject &from);
    static void ApplyToObject(UIBaseObject &object);

protected:
    virtual ~UIPalette();

private:
    UIPalette(const UIPalette &);
    UIPalette &operator=(const UIPalette &);
    void Rebuild() const;

    mutable std::map<UILowerString, UIColor> mColors;
    mutable bool mDirty;
    bool mSpaceEnabled;
};

#endif
