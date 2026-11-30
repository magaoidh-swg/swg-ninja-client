// SoundId.cpp -- see AudioTypes.h.
#include "AudioTypes.h"

#include "Audio.h"

SoundId::SoundId() : m_id(0), m_path() {}
SoundId::SoundId(int id) : m_id(id), m_path() {}
SoundId::SoundId(int id, const char *path) : m_id(id), m_path(path, true) {}

// the path is copied through set(string, crc) so the stored crc is not recomputed
SoundId::SoundId(const SoundId &rhs) : m_id(rhs.m_id), m_path()
{
    m_path.set(rhs.m_path.getString(), rhs.m_path.getCrc());
}

SoundId &SoundId::operator=(const SoundId &rhs)
{
    if (this != &rhs)
    {
        m_id = rhs.m_id;
        m_path.set(rhs.m_path.getString(), rhs.m_path.getCrc());
    }
    return *this;
}

bool SoundId::isValid() const
{
    return Audio::isSoundValid(*this);
}
