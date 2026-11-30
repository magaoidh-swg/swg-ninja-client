// UILoaderToken.h -- one lexical token of a .ui/.inc file: <Tag attr='value' ...>, </Tag>, <Tag .../> or a run of data text.
#ifndef SWG_CLIENT_UI_UILOADERTOKEN_H
#define SWG_CLIENT_UI_UILOADERTOKEN_H

#include "UILowerString.h"
#include "UIString.h"

#include <map>

struct UILoaderToken
{
    typedef std::map<UILowerString, UIString> UIStringMap;

    // Parses the next token starting at `i`. Returns false at end of input (ParseError left empty), for a comment / processing instruction
    // (`<!...>`, `<?...>`, also with an empty ParseError) or for a malformed token (ParseError set).
    bool CreateFromXML(const UINarrowString &data, UINarrowString::const_iterator &i, UINarrowString &parseError);
    void WriteToString(UINarrowString &out) const;

    UIString Header;
    UIStringMap Attributes;
    bool IsData;
    bool IsContainer;
    bool IsEndContainer;
    std::string AttributeName;
    UIString AttributeValue;

    UILoaderToken() : IsData(false), IsContainer(false), IsEndContainer(false) {}
};

#endif
