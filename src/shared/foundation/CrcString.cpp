// CrcString.cpp -- CrcString base class, TemporaryCrcString, PersistentCrcString, CrcLowerString, ConstCharCrcString,
// ConstCharCrcLowerString. See CrcString.h / CrcStrings.h.
#include "CrcStrings.h"
#include "Crc.h"
#include "ExitChain.h"
#include "Fatal.h"

#include <cstring>
#include <new>
#include <vector>

// ======================================================================================================================
// CrcString
// ======================================================================================================================

void CrcString::normalize(char *dest, const char *src)
{
    bool atComponentStart = true;
    char c = *src;
    if (c == '\0')
    {
        *dest = '\0';
        return;
    }
    do
    {
        if (c == '\\' || c == '/')
        {
            if (!atComponentStart)
            {
                *dest++ = '/';
                atComponentStart = true;
            }
        }
        else if (c == '.')
        {
            if (!atComponentStart)
                *dest++ = '.';
        }
        else
        {
            *dest++ = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;   // tolower, "C" locale
            atComponentStart = false;
        }
        c = *++src;
    } while (c != '\0');
    *dest = '\0';
}

uint32_t CrcString::rawCrc(const char *s)
{
    if (!s)
        return 0;
    return Crc::calculate(s, std::strlen(s));
}

uint32_t CrcString::rawCrc(const unsigned char *bytes, int length)
{
    return Crc::calculate(bytes, static_cast<size_t>(length));
}

uint32_t CrcString::normalizeAndCalculate(const char *string)
{
    TemporaryCrcString temporary(string, true);
    return temporary.getCrc();
}

// crc, which initialises to rawCrc("") == 0
CrcString::CrcString() : m_crc(0) {}
CrcString::CrcString(uint32_t crc) : m_crc(crc) {}
CrcString::~CrcString() {}

void CrcString::calculateCrc()
{
    m_crc = rawCrc(getString());
}

bool CrcString::isEmpty() const
{
    const char *s = getString();
    return !(s && *s != '\0');
}

void CrcString::set(const CrcString &rhs)
{
    if (this != &rhs)
    {
        if (rhs.isEmpty())
            clear();
        else
            set(rhs.getString(), rhs.getCrc());
    }
}

namespace
{
    // unsigned byte-wise strcmp as written in the 2-bytes-per-iteration loops
    int compareBytes(const char *a, const char *b)
    {
        const unsigned char *x = reinterpret_cast<const unsigned char *>(a);
        const unsigned char *y = reinterpret_cast<const unsigned char *>(b);
        for (;; ++x, ++y)
        {
            if (*x != *y)
                return *x < *y ? -1 : 1;
            if (*x == 0)
                return 0;
        }
    }
}

// shared by the ordering operators: crc first, then the string
int CrcString::compare(const CrcString &rhs) const
{
    if (m_crc < rhs.m_crc)
        return -1;
    if (rhs.m_crc < m_crc)
        return 1;
    return compareBytes(getString(), rhs.getString());
}

// returns 0 when crc and string both match
bool CrcString::operator!=(const CrcString &rhs) const
{
    if (m_crc == rhs.m_crc)
        return compareBytes(rhs.getString(), getString()) != 0;
    return true;
}
bool CrcString::operator==(const CrcString &rhs) const { return !(*this != rhs); }
bool CrcString::operator<(const CrcString &rhs) const { return compare(rhs) < 0; }
bool CrcString::operator>(const CrcString &rhs) const { return compare(rhs) > 0; }
bool CrcString::operator<=(const CrcString &rhs) const { return !(*this > rhs); }
bool CrcString::operator>=(const CrcString &rhs) const { return !(*this < rhs); }

// ======================================================================================================================
// TemporaryCrcString
// ======================================================================================================================

TemporaryCrcString::TemporaryCrcString()
{
    m_buffer[0] = '\0';
}

TemporaryCrcString::TemporaryCrcString(const char *string, bool applyNormalize)
{
    set(string, applyNormalize);
}

TemporaryCrcString::TemporaryCrcString(const char *string, uint32_t crc)
{
    set(string, crc);
}

TemporaryCrcString::TemporaryCrcString(const CrcString &rhs)
{
    set(rhs.getString(), rhs.getCrc());
}

TemporaryCrcString::~TemporaryCrcString() {}

const char *TemporaryCrcString::getString() const { return m_buffer; }

void TemporaryCrcString::clear()
{
    m_buffer[0] = '\0';
    m_crc = 0;
}

// The original writes straight into the 512 byte buffer with no bounds check; a result that does not fit (strlen >= 512
// AFTER normalisation when applyNormalize is set -- normalisation only ever shrinks the string) is a Fatal() here.
void TemporaryCrcString::copyIn(const char *string, bool applyNormalize)
{
    const size_t inputLength = std::strlen(string);
    if (applyNormalize)
    {
        if (inputLength < static_cast<size_t>(cms_bufferSize))
        {
            normalize(m_buffer, string);
            return;
        }
        std::vector<char> scratch(inputLength + 1);
        normalize(&scratch[0], string);
        const size_t outputLength = std::strlen(&scratch[0]);
        if (outputLength < static_cast<size_t>(cms_bufferSize))
        {
            std::memcpy(m_buffer, &scratch[0], outputLength + 1);
            return;
        }
    }
    else if (inputLength < static_cast<size_t>(cms_bufferSize))
    {
        std::memcpy(m_buffer, string, inputLength + 1);
        return;
    }
    Fatal("TemporaryCrcString: string of %d characters does not fit the %d byte buffer", static_cast<int>(inputLength),
          cms_bufferSize);
    m_buffer[0] = '\0';   // only reached if the Fatal hook returned
}

void TemporaryCrcString::set(const char *string, bool applyNormalize)
{
    copyIn(string, applyNormalize);
    calculateCrc();
}

void TemporaryCrcString::set(const char *string, uint32_t crc)
{
    copyIn(string, false);
    m_crc = crc;
}

// ======================================================================================================================
// PersistentCrcString
// ======================================================================================================================

namespace
{
    // 1: "borrowed static string" marker stored in the manager slot
    MemoryBlockManager *staticMarker() { return reinterpret_cast<MemoryBlockManager *>(static_cast<uintptr_t>(1)); }

    MemoryBlockManager *s_pool8 = nullptr;
    MemoryBlockManager *s_pool16 = nullptr;
    MemoryBlockManager *s_pool32 = nullptr;
    MemoryBlockManager *s_pool48 = nullptr;
    MemoryBlockManager *s_pool64 = nullptr;
    MemoryBlockManager *s_lowerPool = nullptr;

    const char *const kEmptyString = "";
}

void PersistentCrcString::install()
{
    s_pool8 = new MemoryBlockManager("PersistentCrcString8", true, 8, 0, 0, 0);
    s_pool16 = new MemoryBlockManager("PersistentCrcString16", true, 16, 0, 0, 0);
    s_pool32 = new MemoryBlockManager("PersistentCrcString32", true, 32, 0, 0, 0);
    s_pool48 = new MemoryBlockManager("PersistentCrcString48", true, 48, 0, 0, 0);
    s_pool64 = new MemoryBlockManager("PersistentCrcString64", true, 64, 0, 0, 0);
    ExitChain::add(&PersistentCrcString::remove, "PersistentCrcStringNamespace::remove", 0, false);
}

void PersistentCrcString::remove()
{
    delete s_pool8;
    s_pool8 = nullptr;
    delete s_pool16;
    s_pool16 = nullptr;
    delete s_pool32;
    s_pool32 = nullptr;
    delete s_pool48;
    s_pool48 = nullptr;
    delete s_pool64;
    s_pool64 = nullptr;
}

const PersistentCrcString &PersistentCrcString::getEmpty()
{
    static const PersistentCrcString *instance = new PersistentCrcString(StaticString, kEmptyString);
    return *instance;
}

PersistentCrcString::PersistentCrcString() : m_manager(nullptr), m_string(nullptr) {}

PersistentCrcString::PersistentCrcString(const CrcString &rhs) : m_manager(nullptr), m_string(nullptr)
{
    if (!rhs.isEmpty())
        set(rhs.getString(), rhs.getCrc());
}

PersistentCrcString::PersistentCrcString(const PersistentCrcString &rhs) : CrcString(), m_manager(nullptr), m_string(nullptr)
{
    if (!rhs.isEmpty())
        set(rhs.getString(), rhs.getCrc());
}

PersistentCrcString::PersistentCrcString(const char *string, bool applyNormalize) : m_manager(nullptr), m_string(nullptr)
{
    if (string)
        set(string, applyNormalize);
}

PersistentCrcString::PersistentCrcString(const char *string, uint32_t crc) : m_manager(nullptr), m_string(nullptr)
{
    set(string, crc);
}

// borrows `staticString` (never freed); crc = raw CRC of it
PersistentCrcString::PersistentCrcString(StaticStringTag, const char *staticString)
    : m_manager(staticMarker()), m_string(const_cast<char *>(staticString))
{
    calculateCrc();
}

PersistentCrcString::~PersistentCrcString()
{
    freeStorage();
}

const char *PersistentCrcString::getString() const
{
    return m_string ? m_string : kEmptyString;
}

void PersistentCrcString::freeStorage()
{
    if (!m_string)
        return;
    if (m_manager)
    {
        if (m_manager == staticMarker())
        {
            m_manager = nullptr;
            m_string = nullptr;
            return;
        }
        m_manager->free(m_string);
        m_manager = nullptr;
        m_string = nullptr;
        return;
    }
    delete[] m_string;
    m_string = nullptr;
}

void PersistentCrcString::clear()
{
    freeStorage();
    m_crc = 0;
}

// pick a pool by (strlen+1), allocate, copy raw or normalised
void PersistentCrcString::setStorage(const char *string, bool applyNormalize)
{
    freeStorage();
    const int size = static_cast<int>(std::strlen(string)) + 1;

    MemoryBlockManager *pool = s_pool8;   // size <= 8
    if (size > 8)
    {
        if (size <= 16)
            pool = s_pool16;
        else
        {
            pool = s_pool32;
            if (size > 32)
            {
                if (size <= 48)
                    pool = s_pool48;
                else
                {
                    pool = s_pool64;
                    if (size > 64)
                        pool = nullptr;
                }
            }
        }
    }
    m_manager = pool;
    m_string = pool ? static_cast<char *>(pool->allocate(false)) : new char[static_cast<size_t>(size)];
    if (!m_string)
    {
        m_manager = nullptr;
        m_string = new char[static_cast<size_t>(size)];   // pool full (cannot happen: pools have no maximum)
    }

    if (applyNormalize)
        normalize(m_string, string);
    else
        std::memcpy(m_string, string, static_cast<size_t>(size));
}

void PersistentCrcString::set(const char *string, bool applyNormalize)
{
    setStorage(string, applyNormalize);
    calculateCrc();
}

void PersistentCrcString::set(const char *string, uint32_t crc)
{
    setStorage(string, false);
    m_crc = crc;
}

PersistentCrcString &PersistentCrcString::operator=(const CrcString &rhs)
{
    if (this != &rhs)
        CrcString::set(rhs);
    return *this;
}

PersistentCrcString &PersistentCrcString::operator=(const PersistentCrcString &rhs)
{
    return operator=(static_cast<const CrcString &>(rhs));
}

// ======================================================================================================================
// CrcLowerString
// ======================================================================================================================

void CrcLowerString::install()
{
    s_lowerPool = new MemoryBlockManager("CrcLowerString memoryBlockManager", true, memoryBlockElementSize<CrcLowerString>(0x10), 0, 0, 0);
    ExitChain::add(&CrcLowerString::remove, "CrcLowerString::remove", 0, false);
}

void CrcLowerString::remove()
{
    delete s_lowerPool;
    s_lowerPool = nullptr;
}

void *CrcLowerString::operator new(size_t size)
{
    if (s_lowerPool)
        return s_lowerPool->allocate(false);
    return ::operator new(size);   // pool not installed (original would crash)
}

void CrcLowerString::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (s_lowerPool)
        s_lowerPool->free(pointer);
    else
        ::operator delete(pointer);
}

uint32_t CrcLowerString::calculateCrc(const char *string)
{
    TemporaryCrcString temporary(string, true);
    return temporary.getCrc();
}

const CrcLowerString &CrcLowerString::getEmpty()
{
    static const CrcLowerString *instance = new CrcLowerString(StaticString, kEmptyString);
    return *instance;
}

CrcLowerString::CrcLowerString() : PersistentCrcString() {}
CrcLowerString::CrcLowerString(const char *string) : PersistentCrcString(string, true) {}
CrcLowerString::CrcLowerString(const char *string, uint32_t crc) : PersistentCrcString(string, crc) {}
CrcLowerString::CrcLowerString(const CrcString &rhs) : PersistentCrcString(rhs) {}
CrcLowerString::CrcLowerString(StaticStringTag tag, const char *staticString) : PersistentCrcString(tag, staticString) {}
CrcLowerString::~CrcLowerString() {}

int CrcLowerString::compare(const char *other, uint32_t otherCrc) const
{
    if (m_crc < otherCrc)
        return -1;
    if (otherCrc < m_crc)
        return 1;
    const char *mine = getString();
    for (;; ++mine, ++other)
    {
        const int a = static_cast<signed char>(*mine);
        const char oc = *other;
        const int b = static_cast<signed char>((oc >= 'A' && oc <= 'Z') ? static_cast<char>(oc - 'A' + 'a') : oc);
        if (a == 0 || b == 0 || a != b)
        {
            if (a < b)
                return -1;
            if (b < a)
                return 1;
            if (a == b)
                return 0;
        }
    }
}

// ======================================================================================================================
// ConstCharCrcString / ConstCharCrcLowerString
// ======================================================================================================================

ConstCharCrcString::ConstCharCrcString(const char *string) : m_string(string)
{
    calculateCrc();
}
ConstCharCrcString::ConstCharCrcString(const char *string, uint32_t crc) : CrcString(crc), m_string(string) {}
ConstCharCrcString::ConstCharCrcString(const ConstCharCrcString &rhs) : CrcString(rhs.m_crc), m_string(rhs.m_string) {}
ConstCharCrcString::~ConstCharCrcString() {}
const char *ConstCharCrcString::getString() const { return m_string; }
// the three virtuals are single `ret` instructions
void ConstCharCrcString::clear() {}
void ConstCharCrcString::set(const char *, uint32_t) {}
void ConstCharCrcString::set(const char *, bool) {}

ConstCharCrcLowerString::ConstCharCrcLowerString(const char *staticString) : CrcLowerString(StaticString, staticString) {}
ConstCharCrcLowerString::~ConstCharCrcLowerString() {}
