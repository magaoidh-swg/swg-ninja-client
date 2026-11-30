// Message.h -- MessageDispatch::MessageBase / Message<T>: a typed message carrying a 32-bit type id.
//
#ifndef SWG_SHARED_MESSAGEDISPATCH_MESSAGE_H
#define SWG_SHARED_MESSAGEDISPATCH_MESSAGE_H

namespace MessageDispatch
{
    class MessageBase
    {
    public:
        explicit MessageBase(const char *const typeName);
        explicit MessageBase(const unsigned long int type);
        virtual ~MessageBase();

        static unsigned long int makeMessageTypeFromString(const char *const id);
        unsigned long int getType() const { return type; }
        bool isType(const char *const typeName) const { return makeMessageTypeFromString(typeName) == type; }
        void setType(const unsigned long int newType) { type = newType; }
        void setType(const char *const typeName) { setType(makeMessageTypeFromString(typeName)); }

    private:
        MessageBase();   // not implemented (as in the original)
        unsigned long int type;
    };

    template <class ValueType>
    class Message : public MessageBase
    {
    public:
        explicit Message(const char *const typeName = "") : MessageBase(typeName), value() {}
        explicit Message(const unsigned long int type) : MessageBase(type), value() {}
        Message(const char *const typeName, const ValueType &newValue) : MessageBase(typeName), value(newValue) {}
        Message(const unsigned long int type, const ValueType &newValue) : MessageBase(type), value(newValue) {}
        Message(const Message &source) : MessageBase(source.getType()), value(source.value) {}
        virtual ~Message() {}

        Message &operator=(const Message &rhs)
        {
            if (this != &rhs)
            {
                setType(rhs.getType());
                value = rhs.value;
            }
            return *this;
        }

        const ValueType &getValue() const { return value; }
        void setValue(const ValueType &rhs) { value = rhs; }

    private:
        ValueType value;
    };
}

#endif
