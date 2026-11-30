// Emitter.cpp -- see Emitter.h.
#include "Emitter.h"

#include "Message.h"
#include "MessageManager.h"
#include "Receiver.h"

#include <atomic>
#include <map>
#include <set>

namespace MessageDispatch
{
    struct Emitter::ReceiverList
    {
        typedef std::set<Receiver *> ReceiverSet;
        typedef std::map<unsigned long int, ReceiverSet> Container;
        mutable Container c;
    };

    namespace
    {
        std::atomic<long> s_liveEmitters(0);   // diagnostics, not in the original
    }

    long Emitter::getLiveCount() { return s_liveEmitters.load(std::memory_order_relaxed); }

    Emitter::Emitter() : receiverList(new ReceiverList) { ++s_liveEmitters; }

    // every registered receiver forgets this emitter, then the list goes away
    Emitter::~Emitter()
    {
        --s_liveEmitters;
        for (ReceiverList::Container::iterator i = receiverList->c.begin(); i != receiverList->c.end(); ++i)
        {
            ReceiverList::ReceiverSet &targets = i->second;
            for (ReceiverList::ReceiverSet::iterator j = targets.begin(); j != targets.end(); ++j)
            {
                Receiver *r = *j;
                r->emitterDestroyed(*this);
            }
        }
        delete receiverList;
        receiverList = 0;
    }

    void Emitter::addReceiver(Receiver &target, const char *const messageTypeName) const
    {
        addReceiver(target, MessageBase::makeMessageTypeFromString(messageTypeName));
    }

    void Emitter::addReceiver(Receiver &target, const MessageBase &source) const
    {
        addReceiver(target, source.getType());
    }

    // find or create the type's set, insert the receiver
    void Emitter::addReceiver(Receiver &target, const unsigned long int messageType) const
    {
        receiverList->c[messageType].insert(&target);
    }

    void Emitter::emitMessage(const MessageBase &message) const
    {
        ReceiverList::Container::iterator i = receiverList->c.find(message.getType());
        if (i != receiverList->c.end())
        {
            // a copy: receivers may connect / disconnect while the message is delivered
            const ReceiverList::ReceiverSet targets = i->second;
            for (ReceiverList::ReceiverSet::const_iterator j = targets.begin(); j != targets.end(); ++j)
            {
                Receiver *r = *j;
                r->receiveMessage(*this, message);
            }
        }
        MessageManager::getInstance().emitMessage(*this, message);
    }

    bool Emitter::hasReceiver(const Receiver &target, const unsigned long int messageType) const
    {
        ReceiverList::Container::const_iterator i = receiverList->c.find(messageType);
        if (i == receiverList->c.end())
            return false;
        return i->second.find(const_cast<Receiver *>(&target)) != i->second.end();
    }

    bool Emitter::hasAnyReceiver(const unsigned long int messageType) const
    {
        ReceiverList::Container::const_iterator i = receiverList->c.find(messageType);
        return i != receiverList->c.end() && !i->second.empty();
    }

    bool Emitter::hasReceiver(const Receiver &target) const
    {
        for (ReceiverList::Container::const_iterator i = receiverList->c.begin(); i != receiverList->c.end(); ++i)
            if (i->second.find(const_cast<Receiver *>(&target)) != i->second.end())
                return true;
        return false;
    }

    void Emitter::receiverDestroyed(const Receiver &target) const
    {
        for (ReceiverList::Container::iterator i = receiverList->c.begin(); i != receiverList->c.end(); ++i)
            i->second.erase(const_cast<Receiver *>(&target));
    }

    void Emitter::removeReceiver(const Receiver &target, const char *const messageTypeName) const
    {
        const unsigned long int messageType = MessageBase::makeMessageTypeFromString(messageTypeName);
        ReceiverList::Container::iterator i = receiverList->c.find(messageType);
        if (i != receiverList->c.end())
            i->second.erase(const_cast<Receiver *>(&target));
    }
}
