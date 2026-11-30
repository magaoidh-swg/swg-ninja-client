// GameMessageTypes.cpp -- see GameMessageTypes.h.
#include "GameMessageTypes.h"

void put(Archive::ByteStream &target, const NetTransform &v)
{
    Archive::put(target, v.rotation.x);
    Archive::put(target, v.rotation.y);
    Archive::put(target, v.rotation.z);
    Archive::put(target, v.rotation.w);
    Archive::put(target, v.position.x);
    Archive::put(target, v.position.y);
    Archive::put(target, v.position.z);
}
void get(Archive::ReadIterator &source, NetTransform &v)
{
    Archive::get(source, v.rotation.x);
    Archive::get(source, v.rotation.y);
    Archive::get(source, v.rotation.z);
    Archive::get(source, v.rotation.w);
    Archive::get(source, v.position.x);
    Archive::get(source, v.position.y);
    Archive::get(source, v.position.z);
}

void put(Archive::ByteStream &target, const ChatAvatarId &v)
{
    Archive::put(target, v.game);
    Archive::put(target, v.galaxy);
    Archive::put(target, v.name);
}
void get(Archive::ReadIterator &source, ChatAvatarId &v)
{
    Archive::get(source, v.game);
    Archive::get(source, v.galaxy);
    Archive::get(source, v.name);
}

void put(Archive::ByteStream &target, const ChatRoomData &v)
{
    Archive::put(target, v.roomId);
    Archive::put(target, v.flags);
    Archive::put(target, v.moderated);
    Archive::put(target, v.path);
    put(target, v.owner);
    put(target, v.creator);
    Archive::put(target, v.title);
    putVector(target, v.moderators);
    putVector(target, v.invitees);
}
void get(Archive::ReadIterator &source, ChatRoomData &v)
{
    Archive::get(source, v.roomId);
    Archive::get(source, v.flags);
    Archive::get(source, v.moderated);
    Archive::get(source, v.path);
    get(source, v.owner);
    get(source, v.creator);
    Archive::get(source, v.title);
    getVector(source, v.moderators);
    getVector(source, v.invitees);
}

void put(Archive::ByteStream &target, const PersistentMailData &v)
{
    Archive::put(target, v.senderName);
    Archive::put(target, v.game);
    Archive::put(target, v.galaxy);
    Archive::put(target, v.mailId);
    Archive::put(target, v.headerOnly);
    Archive::put(target, v.body);
    Archive::put(target, v.subject);
    Archive::put(target, v.outOfBand);
    Archive::put(target, v.status);
    Archive::put(target, v.timestamp);
}
void get(Archive::ReadIterator &source, PersistentMailData &v)
{
    Archive::get(source, v.senderName);
    Archive::get(source, v.game);
    Archive::get(source, v.galaxy);
    Archive::get(source, v.mailId);
    Archive::get(source, v.headerOnly);
    Archive::get(source, v.body);
    Archive::get(source, v.subject);
    Archive::get(source, v.outOfBand);
    Archive::get(source, v.status);
    Archive::get(source, v.timestamp);
}

void put(Archive::ByteStream &target, const RawTail &v)
{
    if (!v.bytes.empty())
        target.put(v.bytes.data(), v.bytes.size());
}
void get(Archive::ReadIterator &source, RawTail &v)
{
    const size_t n = source.getSize();
    v.bytes.assign(source.getBuffer(), source.getBuffer() + n);
    source.advance(n);
}
