// Transceiver.h -- typed message fan-out of the client: MessageDispatch::TransceiverBase, Transceiver<M, I>, OwnedTransceiver<M, O, I>
// and Callback.
//
// A Transceiver<M, I> delivers emitMessage(m) first to the transceivers connected to it, then to every transceiver of the same type
// that called listenForAny().  Connections made or dropped while a delivery runs are queued and applied when it ends.  A Callback owns
// OwnedTransceivers that forward a message to a member function of some object.
//
#ifndef SWG_SHARED_MESSAGEDISPATCH_TRANSCEIVER_H
#define SWG_SHARED_MESSAGEDISPATCH_TRANSCEIVER_H

#include <algorithm>
#include <cstddef>
#include <set>
#include <typeinfo>
#include <vector>

namespace MessageDispatch
{
    namespace TransceiverDetail
    {
        template <typename List, typename Value>
        bool holds(const List &list, const Value &value)
        {
            return std::find(list.begin(), list.end(), value) != list.end();
        }

        // removes the first element equal to value (if any)
        template <typename List, typename Value>
        void dropFirst(List &list, const Value &value)
        {
            const typename List::iterator where = std::find(list.begin(), list.end(), value);
            if (where != list.end())
                list.erase(where);
        }
    }

    class TransceiverBase
    {
    public:
        TransceiverBase();
        virtual ~TransceiverBase();

    protected:
        // the anonymous listeners of one transceiver type
        struct GlobalReceiverInfo
        {
            GlobalReceiverInfo();
            std::vector<TransceiverBase *> members;
            std::vector<TransceiverBase *> toAdd;
            std::vector<TransceiverBase *> toRemove;
            bool busy;
        };

        static GlobalReceiverInfo &getGlobalReceiverInfo(const std::type_info &type);

        mutable bool m_dispatching;
    };

    // ------------------------------------------------------------------

    template <typename MessageType, typename IdentifierType = void *>
    class Transceiver : public TransceiverBase
    {
    public:
        Transceiver();
        ~Transceiver() override;
        Transceiver(const Transceiver &) = delete;
        Transceiver &operator=(const Transceiver &) = delete;

        void emitMessage(MessageType message) const;

    protected:
        friend class Callback;

        void listenForAny();
        virtual void receiveMessage(MessageType) {}

    private:
        using Peer = Transceiver<MessageType, IdentifierType>;

        GlobalReceiverInfo &listeners() const { return getGlobalReceiverInfo(typeid(const_cast<Peer *>(this))); }
        void addReceiver(Peer *target);
        void removeReceiver(Peer *target);

        std::vector<Peer *> m_targets;               // who receives what this one emits
        std::set<Peer *> m_sources;                  // whom this one receives from
        mutable std::vector<Peer *> m_queuedAdds;
        mutable std::vector<Peer *> m_queuedRemoves;
    };

    template <typename MessageType, typename IdentifierType>
    Transceiver<MessageType, IdentifierType>::Transceiver()
    {
        // the per-type record is created before the first transceiver of the type is complete
        static_cast<void>(listeners());
    }

    template <typename MessageType, typename IdentifierType>
    Transceiver<MessageType, IdentifierType>::~Transceiver()
    {
        // the targets no longer have this one as a source ...
        for (Peer *target : m_targets)
            target->m_sources.erase(this);

        // ... and the sources drop it as a target (queued when a source is delivering right now)
        for (Peer *source : m_sources)
            source->removeReceiver(this);

        GlobalReceiverInfo &group = listeners();
        if (group.busy)
            group.toRemove.push_back(this);
        else
            TransceiverDetail::dropFirst(group.members, static_cast<TransceiverBase *>(this));
    }

    template <typename MessageType, typename IdentifierType>
    void Transceiver<MessageType, IdentifierType>::addReceiver(Peer *target)
    {
        if (m_dispatching)
        {
            m_queuedAdds.push_back(target);
            return;
        }
        if (TransceiverDetail::holds(m_targets, target))
            return;
        m_targets.push_back(target);
        target->m_sources.insert(this);
    }

    template <typename MessageType, typename IdentifierType>
    void Transceiver<MessageType, IdentifierType>::removeReceiver(Peer *target)
    {
        if (m_dispatching)
            m_queuedRemoves.push_back(target);
        else
            TransceiverDetail::dropFirst(m_targets, target);
    }

    template <typename MessageType, typename IdentifierType>
    void Transceiver<MessageType, IdentifierType>::listenForAny()
    {
        GlobalReceiverInfo &group = listeners();
        TransceiverBase *const self = this;
        if (group.busy)
            group.toAdd.push_back(self);
        else if (!TransceiverDetail::holds(group.members, self))
            group.members.push_back(self);
    }

    // pattern.  Two details of the original are kept: a connected target that was queued for removal during this
    // delivery is skipped, and the anonymous listeners are only checked against the type's removal queue when THIS transceiver's own
    // removal queue is not empty.
    template <typename MessageType, typename IdentifierType>
    void Transceiver<MessageType, IdentifierType>::emitMessage(MessageType message) const
    {
        m_dispatching = true;
        for (std::size_t index = 0; index < m_targets.size(); ++index)
        {
            Peer *const target = m_targets[index];
            if (m_queuedRemoves.empty() || !TransceiverDetail::holds(m_queuedRemoves, target))
                target->receiveMessage(message);
        }
        m_dispatching = false;

        GlobalReceiverInfo &group = listeners();
        group.busy = true;
        for (std::size_t index = 0; index < group.members.size(); ++index)
        {
            TransceiverBase *const member = group.members[index];
            if (m_queuedRemoves.empty() || !TransceiverDetail::holds(group.toRemove, member))
                static_cast<Peer *>(member)->receiveMessage(message);
        }
        group.busy = false;

        Peer *const self = const_cast<Peer *>(this);
        if (!m_queuedAdds.empty())
        {
            for (Peer *target : m_queuedAdds)
                self->addReceiver(target);
            m_queuedAdds.clear();
        }
        if (!m_queuedRemoves.empty())
        {
            for (Peer *target : m_queuedRemoves)
                self->removeReceiver(target);
            m_queuedRemoves.clear();
        }

        if (!group.toAdd.empty())
        {
            for (TransceiverBase *member : group.toAdd)
                static_cast<Peer *>(member)->listenForAny();
            group.toAdd.clear();
        }
        if (!group.toRemove.empty())
        {
            for (TransceiverBase *member : group.toRemove)
                TransceiverDetail::dropFirst(group.members, member);
            group.toRemove.clear();
        }
    }

    // ------------------------------------------------------------------
    // a receiver that forwards to a member function of an owner object

    template <typename MessageType, typename ObjectType, typename IdentifierType = void *>
    class OwnedTransceiver : public Transceiver<MessageType, IdentifierType>
    {
    public:
        using Handler = void (ObjectType::*)(MessageType);

        OwnedTransceiver(Transceiver<MessageType, IdentifierType> *from, ObjectType &receiverObject)
            : m_from(from), m_object(receiverObject), m_handler(nullptr)
        {
        }
        OwnedTransceiver(const OwnedTransceiver &) = delete;
        OwnedTransceiver &operator=(const OwnedTransceiver &) = delete;

        void receiveMessage(MessageType message) override { (m_object.*m_handler)(message); }
        void setCallback(Handler handler) { m_handler = handler; }

    private:
        friend class Callback;

        bool isFor(const Transceiver<MessageType, IdentifierType> *from, const ObjectType &receiverObject, Handler handler) const
        {
            return &m_object == &receiverObject && m_handler == handler && m_from == from;
        }

        Transceiver<MessageType, IdentifierType> *m_from;
        ObjectType &m_object;
        Handler m_handler;
    };

    // ------------------------------------------------------------------

    class Callback
    {
    public:
        Callback();
        virtual ~Callback();
        Callback(const Callback &) = delete;
        Callback &operator=(const Callback &) = delete;

        // to one transceiver
        template <typename MessageType, typename ObjectType, typename IdentifierType>
        void connect(Transceiver<MessageType, IdentifierType> &from, ObjectType &object, void (ObjectType::*handler)(MessageType))
        {
            OwnedTransceiver<MessageType, ObjectType, IdentifierType> *const forwarder = adopt<MessageType, ObjectType, IdentifierType>(&from, object, handler);
            from.addReceiver(forwarder);
        }

        // to every transceiver of the type (default identifier)
        template <typename MessageType, typename ObjectType>
        void connect(ObjectType &object, void (ObjectType::*handler)(MessageType))
        {
            adopt<MessageType, ObjectType, void *>(nullptr, object, handler)->listenForAny();
        }

        // to every transceiver of the type with the identifier named by the (unused) last argument
        template <typename MessageType, typename ObjectType, typename IdentifierType>
        void connect(ObjectType &object, void (ObjectType::*handler)(MessageType), IdentifierType *)
        {
            adopt<MessageType, ObjectType, IdentifierType>(nullptr, object, handler)->listenForAny();
        }

        template <typename MessageType, typename ObjectType, typename IdentifierType>
        void disconnect(Transceiver<MessageType, IdentifierType> &from, ObjectType &object, void (ObjectType::*handler)(MessageType))
        {
            release<MessageType, ObjectType, IdentifierType>(&from, object, handler);
        }

        template <typename MessageType, typename ObjectType, typename IdentifierType>
        void disconnectByType(Transceiver<MessageType, IdentifierType> &from, ObjectType &object, void (ObjectType::*handler)(MessageType), IdentifierType *)
        {
            release<MessageType, ObjectType, IdentifierType>(&from, object, handler);
        }

        template <typename MessageType, typename ObjectType>
        void disconnect(ObjectType &object, void (ObjectType::*handler)(MessageType))
        {
            release<MessageType, ObjectType, void *>(nullptr, object, handler);
        }

        template <typename MessageType, typename ObjectType, typename IdentifierType>
        void disconnect(ObjectType &object, void (ObjectType::*handler)(MessageType), IdentifierType *)
        {
            release<MessageType, ObjectType, IdentifierType>(nullptr, object, handler);
        }

    private:
        template <typename MessageType, typename ObjectType, typename IdentifierType>
        OwnedTransceiver<MessageType, ObjectType, IdentifierType> *adopt(Transceiver<MessageType, IdentifierType> *from, ObjectType &object,
                                                                         void (ObjectType::*handler)(MessageType))
        {
            auto *const forwarder = new OwnedTransceiver<MessageType, ObjectType, IdentifierType>(from, object);
            m_owned.push_back(forwarder);
            forwarder->setCallback(handler);
            return forwarder;
        }

        // deletes the first owned forwarder of exactly this source / object / handler
        template <typename MessageType, typename ObjectType, typename IdentifierType>
        void release(Transceiver<MessageType, IdentifierType> *from, ObjectType &object, void (ObjectType::*handler)(MessageType))
        {
            using Forwarder = OwnedTransceiver<MessageType, ObjectType, IdentifierType>;
            for (std::size_t index = 0; index < m_owned.size(); ++index)
            {
                Forwarder *const candidate = dynamic_cast<Forwarder *>(m_owned[index]);
                if (candidate != nullptr && candidate->isFor(from, object, handler))
                {
                    delete candidate;
                    m_owned.erase(m_owned.begin() + static_cast<std::ptrdiff_t>(index));
                    return;
                }
            }
        }

        std::vector<TransceiverBase *> m_owned;
    };

    // one process-wide transceiver per message type (the pattern)
    template <typename MessageType>
    void emitMessage(MessageType message)
    {
        static Transceiver<MessageType> broadcaster;
        broadcaster.emitMessage(message);
    }
}

#endif
