// MailAttachmentList.h -- the attachments a mail window shows: owned copies of the AttachmentData of a message (browser) or of what the player dragged onto the
// composer.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_MAILATTACHMENTLIST_H
#define SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_MAILATTACHMENTLIST_H

#include "AttachmentData.h"
#include "Unicode.h"

#include <vector>

class MailAttachmentList
{
public:
    MailAttachmentList();
    ~MailAttachmentList();

    void clear();
    void assign(const std::vector<AttachmentData *> &attachments);
    AttachmentData *add(const AttachmentData &attachment);
    AttachmentData *get(int index) const;
    bool empty() const { return m_entries.empty(); }
    int size() const { return static_cast<int>(m_entries.size()); }
    void erase(int index);
    void appendToOutOfBand(Unicode::String &oob) const;                    // position -3 for every attachment

    // for one attachment: only a waypoint attachment (type 1) packs anything
    static void packAttachment(const AttachmentData &attachment, int position, Unicode::String &oob);

    // the number of live lists
    static int getInstanceCount();

private:
    MailAttachmentList(const MailAttachmentList &);
    MailAttachmentList &operator=(const MailAttachmentList &);

    std::vector<AttachmentData *> m_entries;
};

#endif
