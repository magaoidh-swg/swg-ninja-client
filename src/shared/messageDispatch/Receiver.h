// Receiver.h -- MessageDispatch::Receiver (abstract), GlobalFunctionReceiver, MemberFunctionReceiver<T>.
//
#ifndef SWG_SHARED_MESSAGEDISPATCH_RECEIVER_H
#define SWG_SHARED_MESSAGEDISPATCH_RECEIVER_H

namespace MessageDispatch
{
    class MessageBase;
    class Emitter;

    class Receiver
    {
    public:
        Receiver();
        virtual ~Receiver();

        void connectToEmitter(const Emitter &target, const char *const messageTypeName);
        void connectToEmitter(const Emitter &target, const MessageBase &source);
        void connectToMessage(const char *const messageTypeName);
        void connectToMessage(const MessageBase &source);
        void disconnectFromEmitter(const Emitter &target, const char *const messageTypeName);
        void disconnectFromMessage(const char *const messageTypeName);
        void disconnectFromMessage(const MessageBase &source);
        void disconnectFromMessage(const unsigned long int messageType);
        void disconnectAll();
        void emitterDestroyed(Emitter &target);
        void setHasTargets(bool targets);
        bool getHasTargets() const;

        virtual void receiveMessage(const Emitter &source, const MessageBase &message) = 0;

        // reconstruction diagnostics, no original counterpart: the receivers alive in the process, for the "[perf]" probe
        static long getLiveCount();

    private:
        Receiver(const Receiver &);
        Receiver &operator=(const Receiver &);

        struct EmitterTargets;
        EmitterTargets *emitterTargets;
        bool hasTargets;
    };

    class GlobalFunctionReceiver : public Receiver
    {
    public:
        typedef void (*Function)(const Emitter &, const MessageBase &);

        explicit GlobalFunctionReceiver(Function function);
        virtual ~GlobalFunctionReceiver();
        virtual void receiveMessage(const Emitter &source, const MessageBase &message);

    private:
        Function m_function;
    };

    template <typename T>
    class MemberFunctionReceiver : public Receiver
    {
    public:
        typedef void (T::*TMemberFunction)(const Emitter &, const MessageBase &);

        MemberFunctionReceiver(T &object, TMemberFunction memberFunction) : Receiver(), m_object(&object), m_memberFunction(memberFunction) {}
        virtual ~MemberFunctionReceiver() {}
        virtual void receiveMessage(const Emitter &source, const MessageBase &message) { (m_object->*m_memberFunction)(source, message); }

    private:
        T *m_object;
        TMemberFunction m_memberFunction;
    };
}

#endif
