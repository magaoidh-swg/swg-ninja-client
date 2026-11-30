// MatchMakingId.cpp -- see MatchMakingId.h for the verified behaviour.
#include "MatchMakingId.h"

#include "Unicode.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <cstdio>

namespace
{
    const int s_bitCount = 0x80;
}

MatchMakingId::MatchMakingId()
{
    reset();
}

void MatchMakingId::reset()
{
    m_words[0] = m_words[1] = m_words[2] = m_words[3] = 0;
}

void MatchMakingId::setBit(Bit bit)
{
    const int index = static_cast<int>(bit);
    if (index >= 0 && index < s_bitCount)
        m_words[index >> 5] |= 1u << (index & 0x1f);
}

void MatchMakingId::resetBit(Bit bit)
{
    const int index = static_cast<int>(bit);
    if (index >= 0 && index < s_bitCount)
        m_words[index >> 5] &= ~(1u << (index & 0x1f));
}

bool MatchMakingId::isBitSet(Bit bit) const
{
    const int index = static_cast<int>(bit);
    if (index >= 0 && index < s_bitCount)
        return (m_words[index >> 5] & (1u << (index & 0x1f))) != 0;
    return false;
}

void MatchMakingId::toggleBit(Bit bit)
{
    if (isBitSet(bit))
        resetBit(bit);
    else
        setBit(bit);
}

int MatchMakingId::getBitCount() const
{
    return s_bitCount;
}

// the bits 0..125 that are set
int MatchMakingId::getSetBitCount() const
{
    int result = 0;
    for (int i = 0; i < static_cast<int>(B_maxLoadedBits); ++i)
        if (isBitSet(static_cast<Bit>(i)))
            ++result;
    return result;
}

MatchMakingId::IntVector MatchMakingId::getInts() const
{
    IntVector ints;
    ints.push_back(0);

    int counter = 0;
    for (int i = 0; i < s_bitCount; ++i)
    {
        if (counter >= 32)
        {
            counter = 0;
            ints.push_back(0);
        }
        if (isBitSet(static_cast<Bit>(i)))
            ints[ints.size() - 1] |= static_cast<int>(1u << counter);
        ++counter;
    }
    return ints;
}

void MatchMakingId::setBits(const IntVector &ints)
{
    reset();

    const int bitCount = static_cast<int>(ints.size()) * 32;
    int counter = 0;
    size_t intsIndex = 0;
    for (int i = 0; i < bitCount; ++i)
    {
        if (counter >= 32)
        {
            counter = 0;
            ++intsIndex;
        }
        if (static_cast<uint32_t>(ints[intsIndex]) & (1u << counter))
            setBit(static_cast<Bit>(i));
        ++counter;
    }
}

// `fld 0.0f`, then for usedBits > 0 `fstp st(0); fild matchBits; fidiv usedBits`: the quotient is returned in st(0), rounded only to the
// precision control (24 bits in the retail client, 53 bits in the tests).  Callers that store it (fst / fstp dword) get getMatchPercent; findMatches
// compares the sensitivity with the unrounded st(0) before the store.
double MatchMakingId::getMatchRatio(const MatchMakingId &id) const
{
    int usedBits = 0;
    int matchBits = 0;

    if (!id.isBitSet(B_anonymous))
    {
        for (int i = 0; i < static_cast<int>(B_maxLoadedBits); ++i)
        {
            if (isBitSet(static_cast<Bit>(i)))
            {
                ++usedBits;
                if (id.isBitSet(static_cast<Bit>(i)))
                    ++matchBits;
            }
        }
    }

    if (usedBits > 0)
    {
        const X87::Rounder r;
        return r(static_cast<double>(matchBits) / static_cast<double>(usedBits));
    }
    return 0.0;
}

// as a float: the st(0) quotient stored by the caller (one double rounding of a quotient of two integers below 2^7 equals the single rounding)
float MatchMakingId::getMatchPercent(const MatchMakingId &id) const
{
    return static_cast<float>(getMatchRatio(id));
}

// the indices of the set bits, each followed by a blank
std::string MatchMakingId::getDebugIntString() const
{
    std::string result;
    for (int bit = 0; bit < getBitCount(); ++bit)
    {
        if (isBitSet(static_cast<Bit>(bit)))
        {
            char text[34];
            std::snprintf(text, sizeof(text), "%d", bit);
            result += text;
            result += " ";
        }
    }
    return result;
}

// a string of exactly 128 characters; every '1' sets the bit (the bits already set stay); any other length resets the id
void MatchMakingId::unPackBitString(const std::string &value)
{
    if (value.empty())
    {
        reset();
        return;
    }
    if (value.size() != static_cast<size_t>(getBitCount()))
    {
        reset();
        return;
    }
    for (size_t i = 0; i < value.size(); ++i)
        if (value[i] == '1')
            setBit(static_cast<Bit>(i));
}

// 128 characters '0' / '1'
void MatchMakingId::packBitString(std::string &value) const
{
    value.clear();
    value.reserve(static_cast<size_t>(getBitCount()));
    for (int i = 0; i < getBitCount(); ++i)
        value.push_back(isBitSet(static_cast<Bit>(i)) ? '1' : '0');
}

void MatchMakingId::unPackIntString(const std::string &value)
{
    const Unicode::String wide(Unicode::narrowToWide(value));
    Unicode::UnicodeStringVector tokens;
    Unicode::tokenize(wide, tokens, nullptr, nullptr);

    if (tokens.size() > 1)
    {
        const unsigned int count = static_cast<unsigned int>(Unicode::toInt(tokens[0]));
        if (count == static_cast<unsigned int>(getBitCount() / 32))
        {
            IntVector ints;
            for (unsigned int i = 0; i < count; ++i)
                ints.push_back(i + 1 < tokens.size() ? Unicode::toInt(tokens[i + 1]) : 0);
            setBits(ints);
        }
        else
        {
            reset();
        }
    }
}

// "<number of ints> <int0> <int1> ..."
void MatchMakingId::packIntString(std::string &value) const
{
    const IntVector ints(getInts());
    char text[256];
    std::string result;

    std::snprintf(text, sizeof(text), "%d ", static_cast<int>(ints.size()));
    result += text;

    const int count = static_cast<int>(ints.size());
    for (int i = 0; i < count; ++i)
    {
        std::snprintf(text, sizeof(text), "%d", ints[static_cast<size_t>(i)]);
        result += text;
        if (i < count - 1)
            result += " ";
    }
    value = result;
}

bool MatchMakingId::operator==(const MatchMakingId &rhs) const
{
    for (int i = 0; i < 4; ++i)
        if (m_words[i] != rhs.m_words[i])
            return false;
    return true;
}

bool MatchMakingId::operator!=(const MatchMakingId &rhs) const
{
    return !(*this == rhs);
}

MatchMakingId &MatchMakingId::operator=(const MatchMakingId &rhs)
{
    if (this != &rhs)
    {
        m_words[0] = rhs.m_words[0];
        m_words[1] = rhs.m_words[1];
        m_words[2] = rhs.m_words[2];
        m_words[3] = rhs.m_words[3];
    }
    return *this;
}
