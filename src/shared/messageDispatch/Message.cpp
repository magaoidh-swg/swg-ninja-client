// Message.cpp -- see Message.h.
#include "Message.h"

#include "Crc.h"

namespace MessageDispatch
{
    // raw CRC-32 (MSB first, poly 0x04C11DB7, init/xorout 0xFFFFFFFF) of the string; null -> 0
    unsigned long int MessageBase::makeMessageTypeFromString(const char *const id)
    {
        if (!id)
            return 0;
        return static_cast<unsigned long int>(Crc::calculate(id));
    }

    MessageBase::MessageBase(const char *const typeName) : type(0)
    {
        type = makeMessageTypeFromString(typeName);
    }

    MessageBase::MessageBase(const unsigned long int newType) : type(newType) {}

    MessageBase::~MessageBase() {}
}
