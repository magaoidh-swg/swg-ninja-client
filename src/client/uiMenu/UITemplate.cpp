// UITemplate.cpp -- see UITemplate.h.
#include "UITemplate.h"

#include "UILoader.h"
#include "UIOutputStream.h"
#include "UIUtils.h"
#include "UIWidget.h"

char UITemplate::TokenDelimitor = '$';
const char *const UITemplate::TypeName = "Template";   // string

const UILowerString UITemplate::PropertyName::Template("Template");
const UILowerString UITemplate::PropertyName::Size("Size");

UITemplate::UITemplate() : mSize(0, 0) {}

UITemplate::~UITemplate() {}

bool UITemplate::IsA(const UITypeID type) const { return type == TUITemplate || UIBaseObject::IsA(type); }

const char *UITemplate::GetTypeName() const { return TypeName; }

UIBaseObject *UITemplate::Clone() const { return new UITemplate; }

void UITemplate::AddToken(const UILoaderToken &token) { mTemplateTokens.push_back(token); }

void UITemplate::GetTokens(UILoaderTokenList &out) const
{
    for (UILoaderTokenList::const_iterator i = mTemplateTokens.begin(); i != mTemplateTokens.end(); ++i)
        out.push_back(*i);
}

void UITemplate::Instanciate(UILoader &loader, const UIBaseObject &valueSource, UIWidgetVector *topLevelObjects) const
{
    for (UILoaderTokenList::const_iterator i = mTemplateTokens.begin(); i != mTemplateTokens.end(); ++i)
    {
        UILoaderToken completed;
        completed.IsContainer = i->IsContainer;
        completed.IsData = i->IsData;
        completed.IsEndContainer = i->IsEndContainer;

        UIString header;
        FillOutTemplate(valueSource, i->Header, header);
        completed.Header = header;

        for (UILoaderToken::UIStringMap::const_iterator j = i->Attributes.begin(); j != i->Attributes.end(); ++j)
        {
            UIString value;
            FillOutTemplate(valueSource, j->second, value);
            completed.Attributes[j->first] = value;
        }

        UIBaseObject *object = nullptr;
        loader.LoadFromToken(completed, object);
        if (object)
        {
            object->Attach(nullptr);
            if (topLevelObjects && object->IsA(TUIWidget))
                topLevelObjects->push_back(static_cast<UIWidget *>(object));
            else
                object->Detach(nullptr);
        }
    }
}

// "$name$" is replaced by the property `name` of the value source (an unknown property gives the empty string); an unterminated placeholder ends the text
void UITemplate::FillOutTemplate(const UIBaseObject &valueSource, const UIString &in, UIString &out) const
{
    UIString::const_iterator i = in.begin();
    while (i != in.end())
    {
        if (*i != static_cast<UIChar>(TokenDelimitor))
            out += *i;
        else
        {
            UIString name;
            ++i;
            for (; i != in.end() && *i != static_cast<UIChar>(TokenDelimitor); ++i)
                name += *i;

            UIString value;
            valueSource.GetProperty(UILowerString(UIUnicode::wideToNarrow(name)), value);
            out += value;

            if (i == in.end())
                return;
        }
        ++i;
    }
}

void UITemplate::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PropertyName::Template);
    UIBaseObject::GetLinkPropertyNames(out);
}

void UITemplate::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    out.push_back(PropertyName::Size);
    out.push_back(PropertyName::Template);
    UIBaseObject::GetPropertyNames(out, forCopy);
}

bool UITemplate::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Size)
        return UIUtils::ParsePoint(value, mSize);
    if (name == PropertyName::Template)
    {
        SetTemplate(value);
        return true;
    }
    return UIBaseObject::SetProperty(name, value);
}

bool UITemplate::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Size)
        return UIUtils::FormatPoint(value, mSize);
    if (name == PropertyName::Template)
    {
        GetTemplate(value);
        return true;
    }
    return UIBaseObject::GetProperty(name, value);
}

// the tokens written one per line ("\r\n" between them unless the text already ends in a newline)
void UITemplate::GetTemplate(UIString &out) const
{
    for (UILoaderTokenList::const_iterator current = mTemplateTokens.begin(); current != mTemplateTokens.end(); ++current)
    {
        if (current != mTemplateTokens.begin())
        {
            if (out.length() >= 2)
            {
                if (out[out.length() - 1] != u'\n')
                    out.append(u"\r\n");
            }
            else
                out.append(u"\r\n");
        }
        UINarrowString text;
        current->WriteToString(text);
        out += UIUnicode::narrowToWide(text);
    }
}

// parses the markup into tokens; a parse error is written to ui.log and aborts (the tokens read so far stay, no notification is sent)
void UITemplate::SetTemplate(const UIString &newTemplate)
{
    mTemplateTokens.clear();

    const UINarrowString narrow = UIUnicode::wideToNarrow(newTemplate);
    UINarrowString::const_iterator p = narrow.begin();
    while (p != narrow.end())
    {
        UILoaderToken next;
        UINarrowString parseError;
        if (!next.CreateFromXML(narrow, p, parseError))
        {
            if (parseError.empty())
                continue;
            *GetUIOutputStream() << parseError << '\n';
            return;
        }
        AddToken(next);
    }
    SendNotification(UINotification::ObjectChanged, this);
}
