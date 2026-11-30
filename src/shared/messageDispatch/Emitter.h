// Emitter.h -- MessageDispatch::Emitter: sends MessageBase objects to the Receivers registered for their type.
//
#ifndef SWG_SHARED_MESSAGEDISPATCH_EMITTER_H
#define SWG_SHARED_MESSAGEDISPATCH_EMITTER_H

namespace MessageDispatch
{
    class MessageBase;
    class Receiver;

    class Emitter
    {
    public:
        Emitter();
        virtual ~Emitter();

        // reconstruction diagnostics, no original counterpart: the emitters alive in the process, for the "[perf]" probe
        static long getLiveCount();

        void addReceiver(Receiver &target, const char *const messageTypeName) const;
        void addReceiver(Receiver &target, const MessageBase &source) const;
        void addReceiver(Receiver &target, const unsigned long int messageType) const;
        void emitMessage(const MessageBase &message) const;

        bool hasReceiver(const Receiver &target, const unsigned long int messageType) const;
        bool hasReceiver(const Receiver &target) const;
        bool hasAnyReceiver(const unsigned long int messageType) const;   // not in the original (diagnostics)

        void receiverDestroyed(const Receiver &target) const;
        void removeReceiver(const Receiver &target, const char *const messageTypeName) const;

    private:
        Emitter(const Emitter &);
        Emitter &operator=(const Emitter &);

        struct ReceiverList;
        ReceiverList *receiverList;
    };
}

#endif
