// Controller.cpp -- see Controller.h.
#include "Controller.h"

#include "AlterResult.h"
#include "Fatal.h"
#include "Object.h"

#include <cstddef>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

Controller::Controller(Object *owner)
: m_messageQueue(new MessageQueue(16)),
  m_owner(owner)
{
    SWG_ORIGINAL_LAYOUT(offsetof(Controller, m_messageQueue) == 0x04 && offsetof(Controller, m_owner) == 0x08, "Controller layout recovered");
}

Controller::~Controller()
{
    delete m_messageQueue;
    m_owner = nullptr;
}

float Controller::alter(float time)
{
    m_messageQueue->beginFrame();
    return realAlter(time);
}

void Controller::conclude() {}

TangibleController *Controller::asTangibleController() { return nullptr; }
const TangibleController *Controller::asTangibleController() const { return nullptr; }

void Controller::setOwner(Object *newOwner) { m_owner = newOwner; }

float Controller::realAlter(float) { return AlterResult::cms_keepNoAlter; }

// the tail shared by both appendMessage overloads
void Controller::notifyOwnerOfMessage()
{
    if (m_owner && m_owner->isInitialized())   // vtable +4
        m_owner->scheduleForAlter();
}

void Controller::appendMessage(int message, float value, uint32_t flags)
{
    m_messageQueue->appendMessage(message, value, flags);
    if (message == 0)
        Warning("trying to append message 0");               // string
    notifyOwnerOfMessage();
}

void Controller::appendMessage(int message, float value, MessageQueue::Data *data, uint32_t flags)
{
    m_messageQueue->appendMessage(message, value, data, flags);
    notifyOwnerOfMessage();
}

int Controller::getNumberOfMessages() const { return m_messageQueue->getNumberOfMessages(); }

void Controller::getMessage(int index, int *message, float *value, uint32_t *flags) const
{
    m_messageQueue->getMessage(index, message, value, flags);
}

void Controller::getMessage(int index, int *message, float *value, MessageQueue::Data **data, uint32_t *flags) const
{
    m_messageQueue->getMessage(index, message, value, data, flags);
}

void Controller::clearMessageAndData(int index)
{
    m_messageQueue->clearMessageData(index);
    m_messageQueue->clearMessage(index);
}

void Controller::setMessageQueueNotification(MessageQueue::Notification *notification)
{
    m_messageQueue->setNotification(notification);
}
