// UILoader.h -- the .ui/.inc loader: tokenises the text, creates one object per tag through the registered factories (unknown tags become
// UIUnknown), nests objects by <Tag>...</Tag> containers and resolves <include> files.
//
// Reconstruction notes:
//  * LoadStringFromResource reads the file with stdio exactly like (fopen "rb", the text is truncated at the first NUL); the shipping
//    client routes it through its VFS by overriding it -- do the same (see tests/ui) with a derived class.
//  * The UITemplate special case of LoadFromString: while the object on top of the container stack is a UITemplate (IsA 9) the tokens are not loaded but
//    stored raw in the template (UITemplate::AddToken) until the end tag </Template>, which pops the container.  UITemplate lives in the menu library, so
//    the store goes through a hook that library installs (UIMenuSetup::install); without it no UITemplate exists and the case cannot occur.
//  * Data text inside a container is accepted only by the text widgets (UIText / UITextbox / UIButton / UICheckbox: SetText); every other
//    container reports "Encountered data in tag ...".
#ifndef SWG_CLIENT_UI_UILOADER_H
#define SWG_CLIENT_UI_UILOADER_H

#include "UIBaseObject.h"
#include "UILoaderExtension.h"
#include "UILoaderToken.h"

#include <functional>
#include <list>
#include <map>
#include <set>
#include <stack>
#include <string>
#include <vector>

class UIPage;

class UILoader
{
public:
    typedef std::list<UIBaseObject *> UIObjectList;

    UILoader();
    virtual ~UILoader();

    void AddToken(const char *name, const UILoaderExtension *constructor);           // replaces an existing registration
    UIBaseObject *CreateObject(const char *name);
    bool HasToken(const char *name) const;

    virtual bool LoadFromResource(const UINarrowString &, UIObjectList &, bool setSourceFileProperty = false);
    virtual bool LoadFromString(const UINarrowString &, UIObjectList &, bool setSourceFileProperty = false);
    virtual bool LoadFromToken(const UILoaderToken &, UIBaseObject *&, bool setSourceFileProperty = false);
    virtual bool LoadStringFromResource(const UINarrowString &, UINarrowString &);
    UIPage *LoadRootPage(const UINarrowString &);
    void Lint() const {}                                                             // empty in the release build

    // Tick source for the " :: UI_LOAD_TIME" log lines (the original calls timeGetTime, 0x1184... UISystemDependancies). Default: std::chrono.
    static void SetTickSource(std::function<unsigned long()> source);

    // The raw-token store of a <Template> container (UITemplate::AddToken): called with the template object on top of the container stack and the token.
    typedef void (*TemplateTokenHook)(UIBaseObject &templateObject, const UILoaderToken &token);
    static void SetTemplateTokenHook(TemplateTokenHook hook);

private:
    virtual bool AddToCurrentContainer(const UILoaderToken &, UIBaseObject *newObject);

    struct NoCaseLess { bool operator()(const std::string &a, const std::string &b) const; };
    typedef std::map<std::string, const UILoaderExtension *, NoCaseLess> UIConstructorMap;
    UIConstructorMap mConstructorMap;
    std::vector<std::string> mIncludes;
    std::set<std::string> mIncludeHistory;
    std::vector<UIBaseObject *> mContainerStack;
    std::stack<std::string, std::vector<std::string> > mContainerTypeStack;
    std::stack<std::string, std::vector<std::string> > mContainerNameStack;
};

#endif
