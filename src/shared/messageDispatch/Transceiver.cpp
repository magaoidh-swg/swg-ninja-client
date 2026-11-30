// Transceiver.cpp -- the non-template parts of the message fan-out; see Transceiver.h.
#include "Transceiver.h"

#include <map>
#include <string>

namespace MessageDispatch
{
    TransceiverBase::GlobalReceiverInfo::GlobalReceiverInfo() : busy(false)
    {
    }

    TransceiverBase::TransceiverBase() : m_dispatching(false)
    {
    }

    TransceiverBase::~TransceiverBase() = default;

    // one record per transceiver type, created on first request.  The original keys its function-local map by the
    // type_info name pointer; the name text is used here, which identifies the same type and does not depend on the module.
    TransceiverBase::GlobalReceiverInfo &TransceiverBase::getGlobalReceiverInfo(const std::type_info &type)
    {
        static std::map<std::string, GlobalReceiverInfo> s_byType;
        return s_byType[type.name()];
    }

    Callback::Callback() = default;

    Callback::~Callback()   // the owned forwarders go through their virtual destructors
    {
        for (TransceiverBase *forwarder : m_owned)
            delete forwarder;
    }
}
