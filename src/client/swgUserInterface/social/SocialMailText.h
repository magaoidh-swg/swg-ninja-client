// SocialMailText.h -- the pure text rules of the mail windows (no widgets): the quoted reply body, the reply / forward subject, the "system sender" test, the sort
// value of the date column and the recipient string of a reply.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SOCIALMAILTEXT_H
#define SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SOCIALMAILTEXT_H

#include "Unicode.h"

#include <cstdint>
#include <string>

namespace SocialMailText
{
    // "\n\n" + prefix + "\n" + for every line of `body` prefix + line + "\n" -- built exactly like the original: destination = "\n" + body, the
    // prefix inserted at the start and after every '\n' found, a final '\n' appended and "\n\n" inserted at the start.
    Unicode::String quoteReplyBody(const Unicode::String &body);

    // the quote prefix (" ")
    const Unicode::String &getQuotePrefix();

    // as: compare(subject[0 .. min(len(subject), len(prefix))), prefix) == 0 -- the STLport basic_string range compare (0 equal)
    int compareRanges(const Unicode::String &a, const Unicode::String &b);

    // the subject of a reply / forward -- `prefix` + ' ' when the subject does not already start with the prefix, then the subject
    Unicode::String replySubject(const Unicode::String &localizedPrefix, const Unicode::String &subject);
    // the browser's form: the prefix test reads the stored subject (`rawSubject`, message + 0x38), the text appended is its decoded form
    Unicode::String replySubject(const Unicode::String &localizedPrefix, const Unicode::String &rawSubject, const Unicode::String &shownSubject);

    // a reply is refused when the sender is "system" (case insensitive) or an @stf reference
    bool isSystemSender(const std::string &senderName);

    // _snprintf(buffer, 0x80, "%020d", timestamp) -- the sort value of the date column
    std::string dateSortValue(uint32_t timestamp);

    // _itoa(id, buffer, 10) -- the row name of a message (the id is printed as a signed int)
    std::string rowName(uint32_t messageId);
}

#endif
