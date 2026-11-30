// UITextStyleManager.h -- resolves the font names widgets use ("default_14", "bold_16", "/Fonts.verdana_14") to UITextStyle objects.
#ifndef SWG_CLIENT_UI_UITEXTSTYLEMANAGER_H
#define SWG_CLIENT_UI_UITEXTSTYLEMANAGER_H

#include "UIBaseObject.h"
#include "UILoaderExtension.h"

#include <map>
#include <vector>

class UILoader;
class UIPage;
class UITextStyle;

class UITextStyleManager : public UIBaseObject
{
public:
    static const char *const TypeName;   // "TextStyleManager"

    struct PropertyName
    {
        static const UILowerString FontLocale;
        static const UILowerString FontFaces;
    };

    static UITextStyleManager &GetInstance();    // creates the singleton on first use
    static UITextStyleManager *GetInstanceIfCreated() { return s_instance; }
    static void SetFontLocale(const UINarrowString &locale) { s_fontLocale = locale; }   // the global at (empty until set)

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;         // a manager cannot be cloned: null

    // Builds the "Fonts" namespace under `root` from the Fonts_<locale> include list and fills the face table.
    void LoadFonts(UIPage &root, UILoader &loader);
    bool IsLoaded() const { return mLoaded; }

    // the text style for a font name; the style remembers the name it was requested by. Null when nothing matches.
    UITextStyle *GetTextStyle(const UIString &name);
    UITextStyle *GetTextStyle(const UINarrowString &name);

    UITextStyleManager();
    virtual ~UITextStyleManager();

private:
    UITextStyleManager(const UITextStyleManager &);
    UITextStyleManager &operator=(const UITextStyleManager &);
    UITextStyle *Lookup(const UILowerString &name);

    std::map<UILowerString, UILowerString> mFaces;
    std::vector<UILowerString> mFaceNames;
    bool mLoaded;
    static UITextStyleManager *s_instance;
    static UINarrowString s_fontLocale;
};

// the loader factory of the "TextStyleManager" tag: it creates nothing, it hands out the singleton
class UITextStyleManagerLoader : public UILoaderExtension
{
public:
    virtual UIBaseObject *Create() const;
};

#endif
