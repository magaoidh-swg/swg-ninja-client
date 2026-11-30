// ControllerPayloadVisitor.h -- one field list per payload drives both pack and unpack.
//
//
// Wire primitives (all VERIFIED against the original pack functions)
//   arithmetic     raw little-endian bytes of sizeof(T)
//   NetworkId  8 bytes
//   std::string    u16 length, or 0xFFFF + u32 length when the length does not fit below 0xFFFF, then the bytes
//   Unicode::String  u32 character count, then count UTF-16LE units
//   list<C,T>      count of type C, then the elements
#ifndef SWG_CONTROLLER_PAYLOAD_VISITOR_H
#define SWG_CONTROLLER_PAYLOAD_VISITOR_H

#include "ObjControllerMessages.h"

#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace ControllerPayloadDetail
{
    template <class T, class V, class = void>
    struct HasVisit : std::false_type
    {
    };
    template <class T, class V>
    struct HasVisit<T, V, std::void_t<decltype(std::declval<T &>().visit(std::declval<V &>()))>> : std::true_type
    {
    };

    struct PackVisitor
    {
        static constexpr bool reading = false;
        Archive::ByteStream &target;
        explicit PackVisitor(Archive::ByteStream &t) : target(t) {}

        template <class T>
        void operator()(const T &x)
        {
            // pack never modifies the payload; visit() is shared with the unpack direction, hence the const_cast
            value(const_cast<T &>(x));
        }
        template <class T>
        void value(T &x)
        {
            if constexpr (HasVisit<T, PackVisitor>::value)
                x.visit(*this);
            else
            {
                using Archive::put;
                put(target, static_cast<const T &>(x));
            }
        }
        template <class C, class T>
        void list(std::vector<T> &items)
        {
            C count = static_cast<C>(items.size());
            value(count);
            for (T &e : items)
                value(e);
        }
        // bytes after the fields that the original's unpack leaves unread (server extras), kept verbatim
        void rest(std::vector<uint8_t> &bytes)
        {
            if (!bytes.empty())
                target.put(bytes.data(), bytes.size());
        }
    };

    struct UnpackVisitor
    {
        static constexpr bool reading = true;
        Archive::ReadIterator &source;
        explicit UnpackVisitor(Archive::ReadIterator &s) : source(s) {}

        template <class T>
        void operator()(T &x)
        {
            value(x);
        }
        template <class T>
        void value(T &x)
        {
            if constexpr (HasVisit<T, UnpackVisitor>::value)
                x.visit(*this);
            else
            {
                using Archive::get;
                get(source, x);
            }
        }
        template <class C, class T>
        void list(std::vector<T> &items)
        {
            C count = 0;
            value(count);
            if (static_cast<size_t>(count) > source.getSize()) // every element is at least one byte on the wire
                throw Archive::ReadException("controller payload list count exceeds stream");
            items.clear();
            items.resize(static_cast<size_t>(count));
            for (T &e : items)
                value(e);
        }
        void rest(std::vector<uint8_t> &bytes)
        {
            const size_t n = source.getSize(); // the payload is the last thing in an ObjControllerMessage
            bytes.assign(source.getBuffer(), source.getBuffer() + n);
            source.advance(n);
        }
    };
}

// Base of the reconstructed payloads: carries the controller message id (several ids share one payload class in the original,
// e.g. ids 0xEB/0xEC share MessageQueueNetworkIdPair).
class ControllerPayloadBase : public ControllerMessageData
{
public:
    explicit ControllerPayloadBase(int32_t id) : m_id(id) {}
    int32_t getMessageId() const override { return m_id; }
    const char *getName() const override;

private:
    int32_t m_id;
};

template <class D>
class ControllerPayload : public ControllerPayloadBase
{
public:
    explicit ControllerPayload(int32_t id = D::kDefaultId) : ControllerPayloadBase(id) {}
    void pack(Archive::ByteStream &target) const override
    {
        ControllerPayloadDetail::PackVisitor v(target);
        const_cast<D &>(static_cast<const D &>(*this)).visit(v);
    }
    void unpack(Archive::ReadIterator &source)
    {
        ControllerPayloadDetail::UnpackVisitor v(source);
        static_cast<D &>(*this).visit(v);
    }
};

#endif
