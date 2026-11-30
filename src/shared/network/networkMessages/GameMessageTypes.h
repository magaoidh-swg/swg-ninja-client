// GameMessageTypes.h -- value types shared by the game-layer (in-world) network messages, with their Archive::put/get.
//
#ifndef SWG_NETWORKMESSAGES_GAMEMESSAGETYPES_H
#define SWG_NETWORKMESSAGES_GAMEMESSAGETYPES_H

#include "ClientLoginMessages.h" // NetworkVector
#include "GameNetworkMessage.h"

#include <cstdint>
#include <string>
#include <vector>

struct NetQuaternion
{
    float x = 0, y = 0, z = 0, w = 1;
};
struct NetTransform
{
    NetQuaternion rotation;
    NetworkVector position;
};
void put(Archive::ByteStream &target, const NetTransform &v);
void get(Archive::ReadIterator &source, NetTransform &v);

struct ChatAvatarId
{
    std::string game = "SWG";
    std::string galaxy;
    std::string name;
};
void put(Archive::ByteStream &target, const ChatAvatarId &v);
void get(Archive::ReadIterator &source, ChatAvatarId &v);

struct ChatRoomData
{
    uint32_t roomId = 0;
    uint32_t flags = 0;
    uint8_t moderated = 0;
    std::string path;
    ChatAvatarId owner;
    ChatAvatarId creator;
    std::u16string title;
    std::vector<ChatAvatarId> moderators;
    std::vector<ChatAvatarId> invitees;
};
void put(Archive::ByteStream &target, const ChatRoomData &v);
void get(Archive::ReadIterator &source, ChatRoomData &v);

struct PersistentMailData
{
    std::string senderName; // wire order: sender name (may be an @stf reference), game, galaxy -- NOT the ChatAvatarId order
    std::string game = "SWG";
    std::string galaxy;
    uint32_t mailId = 0;
    uint8_t headerOnly = 0;
    std::u16string body;
    std::u16string subject;
    std::u16string outOfBand;
    uint8_t status = 'N';
    uint32_t timestamp = 0;
};
void put(Archive::ByteStream &target, const PersistentMailData &v);
void get(Archive::ReadIterator &source, PersistentMailData &v);

// All bytes that remain in the stream (used where the element layout of a trailing list is not known, e.g. the
// CustomerService category list). get() consumes the rest of the buffer; put() writes it back unchanged.
struct RawTail
{
    std::vector<uint8_t> bytes;
};
void put(Archive::ByteStream &target, const RawTail &v);
void get(Archive::ReadIterator &source, RawTail &v);

// Read a std::vector<T> as u32 count + elements (AutoArray without the AutoVariable wrapper).
template <typename T>
void putVector(Archive::ByteStream &target, const std::vector<T> &v)
{
    Archive::put(target, static_cast<uint32_t>(v.size()));
    for (const T &e : v)
    {
        using Archive::put;
        put(target, e);
    }
}
template <typename T>
void getVector(Archive::ReadIterator &source, std::vector<T> &v)
{
    uint32_t count = 0;
    Archive::get(source, count);
    if (count > source.getSize())
        throw Archive::ReadException("getVector - element count exceeds stream");
    v.clear();
    v.reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        T e = T();
        using Archive::get;
        get(source, e);
        v.push_back(e);
    }
}

#endif
