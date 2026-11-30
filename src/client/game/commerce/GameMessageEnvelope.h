// GameMessageEnvelope.h -- a packed GameNetworkMessage as a MessageDispatch::MessageBase.
//
// In the original GameNetworkMessage derives from MessageDispatch::Message<Archive::ByteStream> (MessageBase at +0x10), so the receivers of
// ClientSecureTradeManager and AuctionManagerClientListener safe_cast the MessageBase they get to the GameNetworkMessage and read its byte
// stream (getByteStream, +8).  The reconstructed GameNetworkMessage (src/shared/network/networkMessages) is not a MessageBase, so
// whoever dispatches a received application message to MessageDispatch receivers wraps the packed form in this envelope: the type is the
// message's Crc type (MessageBase::getType), the payload the packed bytes (u16 member count, u32 type, members).  Like the original it IS a
// MessageDispatch::Message<Archive::ByteStream>, so a receiver that reads the payload of a Message<ByteStream> (CuiLoginManager's Listener
// SwgCuiCharacterSheet, the toolbar ...) gets the same object as one that casts to GameMessageEnvelope.
#ifndef SWG_CLIENT_GAME_COMMERCE_GAMEMESSAGEENVELOPE_H
#define SWG_CLIENT_GAME_COMMERCE_GAMEMESSAGEENVELOPE_H

#include "ByteStream.h"
#include "GameNetworkMessage.h"
#include "Message.h"

class GameMessageEnvelope : public MessageDispatch::Message<Archive::ByteStream>
{
public:
    explicit GameMessageEnvelope(const GameNetworkMessage &message)
        : MessageDispatch::Message<Archive::ByteStream>(static_cast<unsigned long>(message.getType()), message.pack())
    {
    }
    GameMessageEnvelope(unsigned long type, const Archive::ByteStream &packed) : MessageDispatch::Message<Archive::ByteStream>(type, packed) {}

    // GameNetworkMessage::getByteStream().begin()
    Archive::ReadIterator getReadIterator() const { return getValue().begin(); }
    // the packed message (u16 member count, u32 type, members)
    const Archive::ByteStream &getBytes() const { return getValue(); }
};

#endif
