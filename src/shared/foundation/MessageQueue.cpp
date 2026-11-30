// MessageQueue.cpp -- see MessageQueue.h for the semantics.
#include "MessageQueue.h"
#include "Fatal.h"

MessageQueue::MessageQueue(int initialSize)
    : m_queue1(new MessageList), m_queue2(new MessageList), m_read(nullptr), m_write(nullptr), m_notification(nullptr)
{
    m_read = m_queue1;
    m_write = m_queue2;
    const size_t reserve = initialSize < 0 ? 0 : static_cast<size_t>(initialSize);
    m_queue1->reserve(reserve);
    m_queue2->reserve(reserve);
}

void MessageQueue::clearDataFromMessageList(MessageList &list)
{
    for (size_t i = 0; i < list.size(); ++i)
    {
        if (list[i].m_data)
        {
            delete list[i].m_data;
            list[i].m_data = nullptr;
        }
    }
}

MessageQueue::~MessageQueue()
{
    clearDataFromMessageList(*m_queue1);
    clearDataFromMessageList(*m_queue2);
    delete m_queue1;
    delete m_queue2;
    m_read = nullptr;
    m_write = nullptr;
    m_notification = nullptr;
}

int MessageQueue::getNumberOfMessages() const
{
    return static_cast<int>(m_read->size());
}

int MessageQueue::getNumberOfPendingMessages() const
{
    return static_cast<int>(m_write->size());
}

void MessageQueue::getMessage(int index, int *message, float *value, uint32_t *flags) const
{
    const Message &m = (*m_read)[static_cast<size_t>(index)];
    *message = m.m_message;
    *value = m.m_value;
    if (flags)
        *flags = m.m_flags;
}

void MessageQueue::getMessage(int index, int *message, float *value, Data **data, uint32_t *flags) const
{
    const Message &m = (*m_read)[static_cast<size_t>(index)];
    *message = m.m_message;
    *value = m.m_value;
    *data = m.m_data;
    if (flags)
        *flags = m.m_flags;
}

void MessageQueue::setMessageFlags(int index, uint32_t flags)
{
    (*m_read)[static_cast<size_t>(index)].m_flags = flags;
}

void MessageQueue::clearMessage(int index)
{
    (*m_read)[static_cast<size_t>(index)].m_message = 0;
}

// releases ownership only; the caller now owns the Data
void MessageQueue::clearMessageData(int index)
{
    (*m_read)[static_cast<size_t>(index)].m_data = nullptr;
}

void MessageQueue::appendMessage(int message, float value, uint32_t flags)
{
    appendMessage(message, value, static_cast<Data *>(nullptr), flags);
}

void MessageQueue::appendMessage(int message, float value, Data *data, uint32_t flags)
{
    if (message == 0)
    {
        WarningStrictFatal("bad message");
        return;
    }
    Message m;
    m.m_message = message;
    m.m_value = value;
    m.m_data = data;
    m.m_flags = flags;
    m_write->push_back(m);
    if (m_notification)
        m_notification->onChanged();
}

void MessageQueue::beginFrame()
{
    MessageList *oldRead = m_read;
    m_read = m_write;
    m_write = oldRead;
    clearDataFromMessageList(*m_write);
    m_write->clear();
}

void MessageQueue::setNotification(Notification *notification)
{
    m_notification = notification;
}
