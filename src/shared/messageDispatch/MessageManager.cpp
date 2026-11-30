// MessageManager.cpp -- see MessageManager.h.
#include "MessageManager.h"

#include "Emitter.h"
#include "Message.h"
#include "Receiver.h"

#include <set>
#include <unordered_map>

namespace MessageDispatch
{
    struct MessageManager::Data
    {
        std::unordered_map<unsigned long int, std::set<Receiver *> > receivers;
        std::unordered_map<unsigned long int, std::set<MessageCallback> > staticCallbacks;
    };

    MessageManager::MessageManager() : data(new Data) {}

    MessageManager::~MessageManager()
    {
        delete data;
        data = 0;
    }

    // The original keeps the singleton in an image global built by a static initialiser; a function-local
    // static gives the same single instance without depending on initialisation order.
    MessageManager &MessageManager::getInstance()
    {
        static MessageManager instance;
        return instance;
    }

    void MessageManager::addReceiver(Receiver &target, const char *const messageTypeName)
    {
        addReceiver(target, MessageBase::makeMessageTypeFromString(messageTypeName));
    }

    void MessageManager::addReceiver(Receiver &target, const MessageBase &source)
    {
        addReceiver(target, source.getType());
    }

    void MessageManager::addReceiver(Receiver &target, const unsigned long int messageType)
    {
        target.setHasTargets(true);
        data->receivers[messageType].insert(&target);
    }

    void MessageManager::addStaticCallback(MessageCallback callback, const unsigned long int messageType)
    {
        data->staticCallbacks[messageType].insert(callback);
    }

    void MessageManager::emitMessage(const Emitter &emitter, const MessageBase &message) const
    {
        const unsigned long int messageType = message.getType();

        std::unordered_map<unsigned long int, std::set<Receiver *> >::const_iterator i = data->receivers.find(messageType);
        if (i != data->receivers.end())
        {
            const std::set<Receiver *> targets = i->second;   // copy: receivers may change while delivering
            for (std::set<Receiver *>::const_iterator j = targets.begin(); j != targets.end(); ++j)
            {
                Receiver *r = *j;
                if (!emitter.hasReceiver(*r, messageType))
                    r->receiveMessage(emitter, message);
            }
        }

        std::unordered_map<unsigned long int, std::set<MessageCallback> >::const_iterator f = data->staticCallbacks.find(messageType);
        if (f != data->staticCallbacks.end())
        {
            const std::set<MessageCallback> targets = f->second;
            for (std::set<MessageCallback>::const_iterator c = targets.begin(); c != targets.end(); ++c)
                (*c)(emitter, message);
        }
    }

    MessageManager::Consumers MessageManager::getConsumers(const unsigned long int messageType) const
    {
        Consumers result;
        const std::unordered_map<unsigned long int, std::set<Receiver *> >::const_iterator i = data->receivers.find(messageType);
        if (i != data->receivers.end())
            result.receivers.assign(i->second.begin(), i->second.end());
        const std::unordered_map<unsigned long int, std::set<MessageCallback> >::const_iterator f = data->staticCallbacks.find(messageType);
        if (f != data->staticCallbacks.end())
            result.staticCallbacks = f->second.size();
        return result;
    }

    size_t MessageManager::getNumberOfConnections() const
    {
        size_t total = 0;
        for (std::unordered_map<unsigned long int, std::set<Receiver *> >::const_iterator i = data->receivers.begin(); i != data->receivers.end(); ++i)
            total += i->second.size();
        return total;
    }

    // only receivers that ever connected through the manager (hasTargets) are searched for
    void MessageManager::receiverDestroyed(const Receiver &target)
    {
        if (!target.getHasTargets())
            return;
        for (std::unordered_map<unsigned long int, std::set<Receiver *> >::iterator i = data->receivers.begin(); i != data->receivers.end(); ++i)
            i->second.erase(const_cast<Receiver *>(&target));
    }

    void MessageManager::removeReceiver(const Receiver &target, const char *const messageTypeName)
    {
        removeReceiver(target, MessageBase::makeMessageTypeFromString(messageTypeName));
    }

    void MessageManager::removeReceiver(const Receiver &target, const unsigned long int messageType)
    {
        std::unordered_map<unsigned long int, std::set<Receiver *> >::iterator i = data->receivers.find(messageType);
        if (i != data->receivers.end())
            i->second.erase(const_cast<Receiver *>(&target));
    }

    void connectToMessage(const char *const messageTypeName, MessageCallback callback)
    {
        MessageManager::getInstance().addStaticCallback(callback, MessageBase::makeMessageTypeFromString(messageTypeName));
    }
}
