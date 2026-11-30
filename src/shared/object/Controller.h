// Controller.h -- base class of the per-object message driven controllers (NetworkController etc. derive from it, NOT in this package).
//
#ifndef SWG_SHARED_OBJECT_CONTROLLER_H
#define SWG_SHARED_OBJECT_CONTROLLER_H

#include "MessageQueue.h"

#include <cstdint>

class Object;
class TangibleController;

class Controller
{
public:
    explicit Controller(Object *owner);
    virtual ~Controller();

    float alter(float time);
    virtual void conclude();
    virtual TangibleController *asTangibleController();
    virtual const TangibleController *asTangibleController() const;
    virtual void setOwner(Object *newOwner);

    Object *getOwner() { return m_owner; }
    const Object *getOwner() const { return m_owner; }

    void appendMessage(int message, float value, uint32_t flags = 0);
    void appendMessage(int message, float value, MessageQueue::Data *data, uint32_t flags = 0);
    int  getNumberOfMessages() const;
    void getMessage(int index, int *message, float *value, uint32_t *flags = nullptr) const;
    void getMessage(int index, int *message, float *value, MessageQueue::Data **data, uint32_t *flags = nullptr) const;
    void clearMessageAndData(int index);
    void setMessageQueueNotification(MessageQueue::Notification *notification);
    MessageQueue *getMessageQueue() { return m_messageQueue; }

protected:
    virtual float realAlter(float time);

private:
    Controller();
    Controller(const Controller &);
    Controller &operator=(const Controller &);

    void notifyOwnerOfMessage();

    MessageQueue *m_messageQueue;   // +4
    Object       *m_owner;          // +8
};

#if defined(_M_IX86)
static_assert(sizeof(Controller) == 0xc, "Controller is 0xc bytes (vptr, message queue, owner)");
#endif

#endif
