// PlaybackActionTemplate.cpp -- see PlaybackActionTemplate.h.
#include "PlaybackActionTemplate.h"

PlaybackActionTemplate::PlaybackActionTemplate() : m_referenceCount(0) {}
PlaybackActionTemplate::~PlaybackActionTemplate() {}

// `xor al, al; ret 8`
bool PlaybackActionTemplate::update(float, PlaybackScript &) const { return false; }

void PlaybackActionTemplate::stop(PlaybackScript &) const {}

// the reference count is decremented; below 1 the object is destroyed through the deleting destructor (vtable slot 3).
void PlaybackActionTemplate::release() const
{
    --m_referenceCount;
    if (m_referenceCount < 1)
        delete const_cast<PlaybackActionTemplate *>(this);
}
