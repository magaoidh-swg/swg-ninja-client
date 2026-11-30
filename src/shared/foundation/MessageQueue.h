// MessageQueue.h -- double-buffered message queue (used by Controller).
#ifndef SWG_FOUNDATION_MESSAGEQUEUE_H
#define SWG_FOUNDATION_MESSAGEQUEUE_H

#include <cstdint>
#include <vector>
#include "LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MessageQueue
{
public:
    class Data
    {
    public:
        Data() {}
        virtual ~Data() {}
    };

    class Notification
    {
    public:
        Notification() {}
        virtual ~Notification() {}
        virtual void onChanged() const = 0;
    };

    explicit MessageQueue(int initialSize = 0);
    ~MessageQueue();

    int  getNumberOfMessages() const;
    void getMessage(int index, int *message, float *value, uint32_t *flags = nullptr) const;
    void getMessage(int index, int *message, float *value, Data **data, uint32_t *flags = nullptr) const;
    void setMessageFlags(int index, uint32_t flags);
    void clearMessage(int index);
    void clearMessageData(int index);
    void appendMessage(int message, float value, uint32_t flags = 0);
    void appendMessage(int message, float value, Data *data, uint32_t flags = 0);
    void beginFrame();
    void setNotification(Notification *notification);

    // diagnostics for tests: messages waiting in the write list
    int getNumberOfPendingMessages() const;

private:
    struct Message
    {
        int      m_message;
        float    m_value;
        Data    *m_data;
        uint32_t m_flags;
    };
    typedef std::vector<Message> MessageList;

    MessageQueue(const MessageQueue &);
    MessageQueue &operator=(const MessageQueue &);
    static void clearDataFromMessageList(MessageList &list);

    MessageList  *m_queue1;
    MessageList  *m_queue2;
    MessageList  *m_read;
    MessageList  *m_write;
    Notification *m_notification;
};

SWG_ORIGINAL_LAYOUT(sizeof(MessageQueue) == 0x14, "MessageQueue is 0x14 bytes");

#endif
