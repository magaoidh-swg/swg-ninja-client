// MailAttachmentList.cpp -- see MailAttachmentList.h.
#include "MailAttachmentList.h"

#include "OutOfBandPackager.h"
#include "WaypointData.h"

namespace
{
    int s_instanceCount = 0;
}

MailAttachmentList::MailAttachmentList() : m_entries() { ++s_instanceCount; }     // the icon callback belongs to the host

MailAttachmentList::~MailAttachmentList()
{
    clear();
    --s_instanceCount;
}

int MailAttachmentList::getInstanceCount() { return s_instanceCount; }

void MailAttachmentList::clear()
{
    for (std::vector<AttachmentData *>::iterator i = m_entries.begin(); i != m_entries.end(); ++i)
        delete *i;
    m_entries.clear();
}

AttachmentData *MailAttachmentList::add(const AttachmentData &attachment)
{
    AttachmentData *const copy = new AttachmentData(attachment);
    m_entries.push_back(copy);
    return copy;
}

void MailAttachmentList::assign(const std::vector<AttachmentData *> &attachments)
{
    clear();
    for (std::vector<AttachmentData *>::const_iterator i = attachments.begin(); i != attachments.end(); ++i)
        add(**i);
}

AttachmentData *MailAttachmentList::get(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_entries.size()))
        return nullptr;
    return m_entries[static_cast<size_t>(index)];
}

void MailAttachmentList::erase(int index)
{
    if (index < 0 || index >= static_cast<int>(m_entries.size()))
        return;
    delete m_entries[static_cast<size_t>(index)];
    m_entries.erase(m_entries.begin() + index);
}

void MailAttachmentList::packAttachment(const AttachmentData &attachment, int position, Unicode::String &oob)
{
    if (attachment.getType() == AttachmentData::T_waypoint && attachment.getWaypointData())
        OutOfBandPackager::pack(*attachment.getWaypointData(), position, oob);    // position -3 = "the message's own attachments"
}

void MailAttachmentList::appendToOutOfBand(Unicode::String &oob) const
{
    for (std::vector<AttachmentData *>::const_iterator i = m_entries.begin(); i != m_entries.end(); ++i)
        packAttachment(**i, -3, oob);
}
