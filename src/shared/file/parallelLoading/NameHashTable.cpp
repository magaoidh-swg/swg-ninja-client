// NameHashTable.cpp -- see NameHashTable.h (improvement, no original counterpart).
#include "NameHashTable.h"

#include <cstring>

uint32_t NameHashTable::hash(const char *name, size_t length)
{
    // FNV-1a, then a final mix so that the low bits (the slot index) depend on every byte
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < length; ++i)
    {
        h ^= static_cast<unsigned char>(name[i]);
        h *= 16777619u;
    }
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    return h;
}

void NameHashTable::clear()
{
    m_entries.clear();
    m_slots.clear();
}

void NameHashTable::reserve(size_t names)
{
    m_entries.reserve(names);
    size_t capacity = 16;
    while (capacity < names * 2)
        capacity *= 2;
    if (capacity > m_slots.size())
    {
        std::vector<Slot> slots(capacity, Slot{ 0, 0 });
        const size_t mask = capacity - 1;
        for (size_t i = 0; i < m_slots.size(); ++i)
        {
            if (m_slots[i].index == 0)
                continue;
            size_t j = m_slots[i].hash & mask;
            while (slots[j].index != 0)
                j = (j + 1) & mask;
            slots[j] = m_slots[i];
        }
        m_slots.swap(slots);
    }
}

void NameHashTable::grow()
{
    reserve(m_slots.empty() ? 8 : m_slots.size());
}

size_t NameHashTable::probe(const char *name, size_t length, uint32_t hashValue) const
{
    const size_t mask = m_slots.size() - 1;
    size_t i = hashValue & mask;
    for (;;)
    {
        const Slot &slot = m_slots[i];
        if (slot.index == 0)
            return i;
        if (slot.hash == hashValue)
        {
            const Entry &entry = m_entries[slot.index - 1];
            if (entry.length == length && std::memcmp(entry.name, name, length) == 0)
                return i;
        }
        i = (i + 1) & mask;
    }
}

bool NameHashTable::insert(const char *name, size_t length, uint32_t source, const void *payload)
{
    if ((m_entries.size() + 1) * 2 > m_slots.size())
        grow();
    const uint32_t h = hash(name, length);
    const size_t i = probe(name, length, h);
    Slot &slot = m_slots[i];
    if (slot.index != 0)
    {
        Entry &entry = m_entries[slot.index - 1];
        if (entry.source != source)
            return false;            // an earlier source (higher in the search order) has the name
        entry.payload = payload;     // the same source: its last entry of the name wins
        entry.name = name;
        return true;
    }
    m_entries.push_back(Entry{ name, static_cast<uint32_t>(length), source, payload });
    slot.hash = h;
    slot.index = static_cast<uint32_t>(m_entries.size());
    return true;
}

const NameHashTable::Entry *NameHashTable::find(const char *name, size_t length) const
{
    if (m_slots.empty())
        return nullptr;
    const Slot &slot = m_slots[probe(name, length, hash(name, length))];
    return slot.index == 0 ? nullptr : &m_entries[slot.index - 1];
}
