// SpaceBitArray.h -- the subset of sharedFoundation BitArray that ShipWeaponGroup uses.
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACEBITARRAY_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACEBITARRAY_H

#include <cstdint>
#include <vector>

class SpaceBitArray
{
public:
    explicit SpaceBitArray(int bits) : m_numberOfBits(0) { reserve(bits); }

    void reserve(int bits)
    {
        if (bits < 1)
        {
            if (bits == 0)
            {
                m_numberOfBits = 0;
                m_bytes.clear();
            }
            return;
        }
        m_numberOfBits = bits;
        const size_t needed = static_cast<size_t>(bits >> 3) + 1;
        if (m_bytes.size() < needed)
            m_bytes.resize(needed, 0);
    }

    void setBit(int index)
    {
        if (index < 0)
            return;
        if (m_bytes.empty() || m_numberOfBits < index)
            reserve(index < 2 ? 1 : index);
        if (!m_bytes.empty())
            m_bytes[static_cast<size_t>(index >> 3)] = static_cast<uint8_t>(m_bytes[static_cast<size_t>(index >> 3)] | (1 << (index & 7)));
    }

    void clearBit(int index)
    {
        if (index >= 0 && static_cast<size_t>(index >> 3) < m_bytes.size())
            m_bytes[static_cast<size_t>(index >> 3)] = static_cast<uint8_t>(m_bytes[static_cast<size_t>(index >> 3)] & ~(1 << (index & 7)));
    }

    bool testBit(int index) const
    {
        if (index < 0 || static_cast<size_t>(index >> 3) >= m_bytes.size())
            return false;
        return (m_bytes[static_cast<size_t>(index >> 3)] & (1 << (index & 7))) != 0;
    }

    void clear()
    {
        for (size_t i = 0; i < m_bytes.size(); ++i)
            m_bytes[i] = 0;
    }

    int getNumberOfSetBits() const
    {
        int count = 0;
        const int bits = static_cast<int>(m_bytes.size()) * 8;
        for (int i = 0; i < bits; ++i)
            if (testBit(i))
                ++count;
        return count;
    }

    bool empty() const
    {
        for (size_t i = 0; i < m_bytes.size(); ++i)
            if (m_bytes[i] != 0)
                return false;
        return true;
    }

    int getNumberOfBytes() const { return static_cast<int>(m_bytes.size()); }
    int getNumberOfBits() const { return m_numberOfBits; }

private:
    std::vector<uint8_t> m_bytes;   // +4 / +8
    int m_numberOfBits;             // +0xc
};

#endif
