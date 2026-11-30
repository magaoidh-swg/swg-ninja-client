// Receiver.cpp -- see Receiver.h.
#include "Receiver.h"

#include "Emitter.h"
#include "Message.h"
#include "MessageManager.h"

#include <atomic>
#include <set>

namespace MessageDispatch
{
    struct Receiver::EmitterTargets
    {
        typedef std::set<const Emitter *> Container;
        Container c;
    };

    namespace
    {
        std::atomic<long> s_liveReceivers(0);   // diagnostics, not in the original
    }

    long Receiver::getLiveCount() { return s_liveReceivers.load(std::memory_order_relaxed); }

    Receiver::Receiver() : emitterTargets(new EmitterTargets), hasTargets(false) { ++s_liveReceivers; }

    Receiver::~Receiver()
    {
        --s_liveReceivers;
        disconnectAll();
        delete emitterTargets;
        emitterTargets = 0;
    }

    void Receiver::setHasTargets(bool targets) { hasTargets = targets; }
    bool Receiver::getHasTargets() const { return hasTargets; }

    void Receiver::connectToEmitter(const Emitter &target, const char *const messageTypeName)
    {
        target.addReceiver(*this, messageTypeName);
        emitterTargets->c.insert(&target);
    }

    void Receiver::connectToEmitter(const Emitter &target, const MessageBase &source)
    {
        target.addReceiver(*this, source);
        emitterTargets->c.insert(&target);
    }

    void Receiver::connectToMessage(const char *const messageTypeName)
    {
        MessageManager::getInstance().addReceiver(*this, messageTypeName);
    }

    void Receiver::connectToMessage(const MessageBase &source)
    {
        MessageManager::getInstance().addReceiver(*this, source);
    }

    void Receiver::disconnectFromEmitter(const Emitter &target, const char *const messageTypeName)
    {
        target.removeReceiver(*this, messageTypeName);
        if (!target.hasReceiver(*this))
            emitterTargets->c.erase(&target);
    }

    void Receiver::disconnectFromMessage(const char *const messageTypeName)
    {
        disconnectFromMessage(MessageBase::makeMessageTypeFromString(messageTypeName));
    }

    void Receiver::disconnectFromMessage(const MessageBase &source)
    {
        disconnectFromMessage(source.getType());
    }

    void Receiver::disconnectFromMessage(const unsigned long int messageType)
    {
        MessageManager::getInstance().removeReceiver(*this, messageType);
    }

    void Receiver::disconnectAll()
    {
        for (EmitterTargets::Container::iterator i = emitterTargets->c.begin(); i != emitterTargets->c.end(); ++i)
        {
            const Emitter *e = *i;
            e->receiverDestroyed(*this);
        }
        emitterTargets->c.clear();
        MessageManager::getInstance().receiverDestroyed(*this);
    }

    // erase every occurrence of the emitter from the connection set
    void Receiver::emitterDestroyed(Emitter &target)
    {
        emitterTargets->c.erase(&target);
    }

    // ctor, deleting dtor -> (resets the vptr, then the Receiver destructor body)
    GlobalFunctionReceiver::GlobalFunctionReceiver(Function function) : Receiver(), m_function(function) {}
    GlobalFunctionReceiver::~GlobalFunctionReceiver() {}

    void GlobalFunctionReceiver::receiveMessage(const Emitter &source, const MessageBase &message)
    {
        m_function(source, message);
    }
}
