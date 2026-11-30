// MessageManager.h -- MessageDispatch::MessageManager: the global (emitter independent) receiver / callback registry.
//
#ifndef SWG_SHARED_MESSAGEDISPATCH_MESSAGEMANAGER_H
#define SWG_SHARED_MESSAGEDISPATCH_MESSAGEMANAGER_H

#include <cstddef>
#include <vector>

namespace MessageDispatch
{
    class Emitter;
    class MessageBase;
    class Receiver;

    typedef void (*MessageCallback)(const Emitter &, const MessageBase &);

    void connectToMessage(const char *const messageTypeName, MessageCallback callback);

    class MessageManager
    {
    public:
        MessageManager();
        ~MessageManager();

        void addReceiver(Receiver &target, const char *const messageTypeName);
        void addReceiver(Receiver &target, const MessageBase &source);
        void addReceiver(Receiver &target, const unsigned long int messageType);
        void addStaticCallback(MessageCallback callback, const unsigned long int messageType);
        void emitMessage(const Emitter &emitter, const MessageBase &message) const;
        void receiverDestroyed(const Receiver &target);
        void removeReceiver(const Receiver &target, const char *const messageTypeName);
        void removeReceiver(const Receiver &target, const unsigned long int messageType);

        // not in the original (diagnostics): the receivers connected to a message type (Receiver::connectToMessage) and the number of static callbacks
        // (connectToMessage(name, callback)); what emitMessage would call for the type, apart from the emitter's own receivers
        struct Consumers
        {
            Consumers() : staticCallbacks(0) {}
            std::vector<const Receiver *> receivers;
            size_t staticCallbacks;
        };
        Consumers getConsumers(const unsigned long int messageType) const;
        // not in the original (diagnostics): the receiver connections to message types, summed over the types (a receiver connected to three types counts three times)
        size_t getNumberOfConnections() const;

        static MessageManager &getInstance();

    private:
        MessageManager(const MessageManager &);
        MessageManager &operator=(const MessageManager &);

        struct Data;
        Data *data;
    };
}

#endif
