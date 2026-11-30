// SocialMailText.cpp -- see SocialMailText.h.
#include "SocialMailText.h"

#include <cstdio>
#include <cstring>

const Unicode::String &SocialMailText::getQuotePrefix()
{
    static const Unicode::String prefix(u" > ");
    return prefix;
}

Unicode::String SocialMailText::quoteReplyBody(const Unicode::String &body)
{
    const Unicode::String &prefix = getQuotePrefix();
    Unicode::String dest;
    dest.push_back(u'\n');                                                              // a line feed (10)
    dest.append(body);
    dest.insert(0, prefix);                                                             // inserted at the beginning
    size_t pos = 0;
    while (pos < dest.size())
    {
        const size_t idx = dest.find(u'\n', pos);
        if (idx == Unicode::String::npos)
            break;
        pos = idx + 1;
        dest.insert(pos, prefix);
        pos += prefix.size();
    }
    dest.push_back(u'\n');
    dest.insert(0, 2, u'\n');
    return dest;
}

int SocialMailText::compareRanges(const Unicode::String &a, const Unicode::String &b)
{
    const int la = static_cast<int>(a.size());
    const int lb = static_cast<int>(b.size());
    const int n = la <= lb ? la : lb;
    for (int i = 0; i < n; ++i)
    {
        if (a[static_cast<size_t>(i)] != b[static_cast<size_t>(i)])
            return a[static_cast<size_t>(i)] < b[static_cast<size_t>(i)] ? -1 : 1;
    }
    if (lb <= la)
        return lb < la ? 1 : 0;
    return -1;
}

Unicode::String SocialMailText::replySubject(const Unicode::String &localizedPrefix, const Unicode::String &subject)
{
    return replySubject(localizedPrefix, subject, subject);
}

Unicode::String SocialMailText::replySubject(const Unicode::String &localizedPrefix, const Unicode::String &rawSubject, const Unicode::String &shownSubject)
{
    // the prefix test reads the STORED subject (message + 0x38), the text appended is its StringId::decodeString
    Unicode::String result;
    const size_t n = rawSubject.size() < localizedPrefix.size() ? rawSubject.size() : localizedPrefix.size();
    if (compareRanges(rawSubject.substr(0, n), localizedPrefix) != 0)                   // subject, subject + min, prefix.begin, prefix.end
    {
        result.assign(localizedPrefix);
        result.push_back(u' ');
    }
    result.append(shownSubject);
    return result;
}

bool SocialMailText::isSystemSender(const std::string &senderName)
{
    // _stricmp(name, "system") == 0 || name starts with '@'
    static const char system[] = "system";
    if (senderName.size() == sizeof(system) - 1)
    {
        bool equal = true;
        for (size_t i = 0; i < senderName.size(); ++i)
        {
            char c = senderName[i];
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
            if (c != system[i])
            {
                equal = false;
                break;
            }
        }
        if (equal)
            return true;
    }
    return !senderName.empty() && senderName[0] == '@';
}

std::string SocialMailText::dateSortValue(uint32_t timestamp)
{
    char buffer[0x80];
    std::snprintf(buffer, sizeof(buffer), "%020d", static_cast<int>(timestamp));
    return std::string(buffer);
}

std::string SocialMailText::rowName(uint32_t messageId)
{
    char buffer[0x80];
    std::snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(messageId));
    return std::string(buffer);
}
