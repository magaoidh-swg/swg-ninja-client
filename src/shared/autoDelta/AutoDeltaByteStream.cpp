// AutoDeltaByteStream.cpp -- see AutoDeltaByteStream.h.
#include "AutoDeltaByteStream.h"

namespace Archive
{
    OnDirtyCallbackBase::OnDirtyCallbackBase() {}
    OnDirtyCallbackBase::~OnDirtyCallbackBase() {}

    AutoDeltaByteStream::AutoDeltaByteStream() : AutoByteStream(), dirtyList(), onDirtyCallback(0), m_variables() {}

    // the callback pointer is dropped (not owned) and the dirty set emptied
    AutoDeltaByteStream::~AutoDeltaByteStream()
    {
        onDirtyCallback = 0;
        dirtyList.clear();
    }

    void AutoDeltaByteStream::addOnDirtyCallback(OnDirtyCallbackBase *newCallback)
    {
        onDirtyCallback = newCallback;
    }

    void AutoDeltaByteStream::removeOnDirtyCallback()
    {
        onDirtyCallback = 0;
    }

    // set insert, then the callback (virtual slot 1 of OnDirtyCallbackBase)
    void AutoDeltaByteStream::addToDirtyList(AutoDeltaVariableBase *var)
    {
        dirtyList.insert(var);
        if (onDirtyCallback)
            onDirtyCallback->onDirty();
    }

    // index = current member count, owner = this, then AutoByteStream::addVariable
    void AutoDeltaByteStream::addVariable(AutoDeltaVariableBase &var)
    {
        var.setIndex(static_cast<unsigned short>(m_variables.size()));
        var.setOwner(this);
        m_variables.push_back(&var);
        AutoByteStream::addVariable(var);
    }

    // the number of dirty variables (the dirty list may also hold variables that were touched but are back to
    // their old value: those are not counted)
    unsigned int AutoDeltaByteStream::getItemCount() const
    {
        unsigned short count = 0;
        if (!dirtyList.empty())
        {
            for (std::set<AutoDeltaVariableBase *>::const_iterator i = dirtyList.begin(); i != dirtyList.end(); ++i)
                if ((*i)->isDirty())
                    ++count;
        }
        return count;
    }

    void AutoDeltaByteStream::packDeltas(ByteStream &target) const
    {
        const unsigned short count = static_cast<unsigned short>(getItemCount());
        Archive::put(target, count);
        if (count > 0)
        {
            for (std::set<AutoDeltaVariableBase *>::const_iterator i = dirtyList.begin(); i != dirtyList.end(); ++i)
            {
                AutoDeltaVariableBase *const v = *i;
                if (v->isDirty())
                {
                    const unsigned short index = v->getIndex();
                    Archive::put(target, index);
                    v->packDelta(target);
                }
            }
        }
        dirtyList.clear();
    }

    void AutoDeltaByteStream::unpackDeltas(ReadIterator &source)
    {
        unsigned short count = 0;
        Archive::get(source, count);
        while (source.getSize() != 0)
        {
            unsigned short index = 0;
            Archive::get(source, index);
            if (index >= m_variables.size())
                throw ReadException("Archive::AutoDeltaByteStream::unpackDeltas - variable index out of range");   // the original indexes the vector unchecked
            m_variables[index]->unpackDelta(source);
        }
    }

    void AutoDeltaByteStream::clearDeltas() const
    {
        if (!dirtyList.empty())
        {
            for (std::set<AutoDeltaVariableBase *>::const_iterator i = dirtyList.begin(); i != dirtyList.end(); ++i)
                (*i)->clearDelta();
            dirtyList.clear();
        }
    }

    AutoDeltaVariableBase::AutoDeltaVariableBase() : AutoVariableBase(), index(0), owner(0) {}
    AutoDeltaVariableBase::~AutoDeltaVariableBase()
    {
        owner = 0;
    }
}
