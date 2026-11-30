// CrcStrings.h -- the concrete CrcString family.
//
// TemporaryCrcString  vtable -- sizeof 0x208 (stack temp, declares char[520]); +8 char[512] buffer
//   default ctor (buffer[0]=0, crc 0) ctor(CrcString const&) ctor(char const*, bool) [EXPORT]
//   ctor(char const*, uint32 crc) dtor [EXPORT] scalar-deleting dtor
//   getString (this+8) clear internal copy/normalise set(str,bool) set(str,crc)
//   NOTE: the original copies the string into the 512-byte buffer WITHOUT a bounds check; here an overlong string is a
//   Fatal() (and the copy is truncated if the Fatal hook returns).
//
// PersistentCrcString  vtable -- sizeof 0x10: +8 MemoryBlockManager *m_manager (nullptr = heap, (void*)1 = borrowed
//   static string, never freed), +0xc char *m_string.
//   default ctor ctor(CrcString const&) [EXPORT] ctor(PersistentCrcString const&)
//   ctor(char const*, bool normalize) ctor(char const*, uint32 crc) ctor(StaticString, char const*)
//   dtor [EXPORT] scalar-deleting dtor getString ("" when null) free storage
//   clear internal set set(str,bool) set(str,crc) operator=(CrcString const&)
//   PersistentCrcString::install : five shared MemoryBlockManagers named "PersistentCrcString8/16/32/48/64" with
//             element sizes 8/16/32/48/64 (storage for strlen+1 <= 8, <=16, <=32, <=48, <=64; longer -> heap).
//   registered on ExitChain as "PersistentCrcStringNamespace::remove" deletes the five managers.
//
// CrcLowerString  vtable -- a PersistentCrcString whose deleting dtor / operator new use a dedicated
//   MemoryBlockManager "CrcLowerString memoryBlockManager" (element 0x10, shared).  Constructors always normalise (lower-case).
//   default (char const*) (char const*, uint32 crc) (CrcString const&) static ctor
//   dtor scalar-deleting dtor CrcLowerString::install operator new operator delete
//   CrcLowerString::calculateCrc(char const*)  (identical body)
//   case-insensitive compare helpers (CrcLowerString::compare(char const*, uint32 crc)).
//
// ConstCharCrcString  vtable -- sizeof 0x0c: +8 char const *m_string (borrowed). clear/set are empty (ret).
//   ctor(char const*) (raw CRC) ctor(char const*, uint32 crc) copy ctor dtor
//   scalar-deleting dtor getString.
//
// ConstCharCrcLowerString vtable -- a CrcLowerString built over a borrowed static string (crc = raw CRC, no copy
//   no normalisation): ctor(char const*) dtor scalar-deleting dtor.
#ifndef SWG_FOUNDATION_CRCSTRINGS_H
#define SWG_FOUNDATION_CRCSTRINGS_H

#include "CrcString.h"
#include "MemoryBlockManager.h"

// ---------------------------------------------------------------------------------------------------------------------
class TemporaryCrcString : public CrcString
{
public:
    static const int cms_bufferSize = 512;

    TemporaryCrcString();
    TemporaryCrcString(const char *string, bool applyNormalize);        // export
    TemporaryCrcString(const char *string, uint32_t crc);
    explicit TemporaryCrcString(const CrcString &rhs);
    virtual ~TemporaryCrcString();                                      // export

    virtual const char *getString() const;
    virtual void clear();
    virtual void set(const char *string, uint32_t crc);
    virtual void set(const char *string, bool applyNormalize);
    using CrcString::set;

private:
    void copyIn(const char *string, bool applyNormalize);
    char m_buffer[cms_bufferSize];
};

// ---------------------------------------------------------------------------------------------------------------------
class PersistentCrcString : public CrcString
{
public:
    enum StaticStringTag { StaticString };

    static void install();
    static void remove();
    static const PersistentCrcString &getEmpty();   // static object built by from the static string ""

    PersistentCrcString();
    PersistentCrcString(const CrcString &rhs);
    PersistentCrcString(const PersistentCrcString &rhs);
    PersistentCrcString(const char *string, bool applyNormalize);
    PersistentCrcString(const char *string, uint32_t crc);
    PersistentCrcString(StaticStringTag, const char *staticString);
    virtual ~PersistentCrcString();

    PersistentCrcString &operator=(const CrcString &rhs);
    PersistentCrcString &operator=(const PersistentCrcString &rhs);

    virtual const char *getString() const;
    virtual void clear();
    virtual void set(const char *string, uint32_t crc);
    virtual void set(const char *string, bool applyNormalize);
    using CrcString::set;

    // test/diagnostic access to the storage discipline
    MemoryBlockManager *getManagerForTesting() const { return m_manager; }
    bool ownsHeapStorage() const { return m_string && !m_manager; }

private:
    void freeStorage();
    void setStorage(const char *string, bool applyNormalize);

    MemoryBlockManager *m_manager;   // +8
    char               *m_string;    // +0xc
};

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(PersistentCrcString) == 0x10, "PersistentCrcString is 0x10 bytes");
static_assert(sizeof(TemporaryCrcString) == 0x208, "TemporaryCrcString is 0x208 bytes (char[520])");
#endif

// ---------------------------------------------------------------------------------------------------------------------
class CrcLowerString : public PersistentCrcString
{
public:
    static void install();
    static void remove();
    static const CrcLowerString &getEmpty();        // static object built by from the static string ""
    static uint32_t calculateCrc(const char *string);

    CrcLowerString();
    explicit CrcLowerString(const char *string);
    CrcLowerString(const char *string, uint32_t crc);
    explicit CrcLowerString(const CrcString &rhs);
    CrcLowerString(StaticStringTag tag, const char *staticString);
    virtual ~CrcLowerString();

    // compares this string against `other` lower-casing each character of `other`; returns -1/0/1
    int compare(const char *other, uint32_t otherCrc) const;

    static void *operator new(size_t size);
    static void operator delete(void *pointer);
};

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(CrcLowerString) == 0x10, "CrcLowerString is 0x10 bytes (pool element size)");
#endif

// ---------------------------------------------------------------------------------------------------------------------
class ConstCharCrcString : public CrcString
{
public:
    explicit ConstCharCrcString(const char *string);
    ConstCharCrcString(const char *string, uint32_t crc);
    ConstCharCrcString(const ConstCharCrcString &rhs);
    virtual ~ConstCharCrcString();

    virtual const char *getString() const;
    virtual void clear();                                                // empty in the original
    virtual void set(const char *string, uint32_t crc);                  // empty in the original
    virtual void set(const char *string, bool applyNormalize);           // empty in the original
    using CrcString::set;

private:
    ConstCharCrcString &operator=(const ConstCharCrcString &);
    const char *m_string;   // +8
};

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(ConstCharCrcString) == 0x0c, "ConstCharCrcString is 0xc bytes");
#endif

// ---------------------------------------------------------------------------------------------------------------------
class ConstCharCrcLowerString : public CrcLowerString
{
public:
    explicit ConstCharCrcLowerString(const char *staticString);
    virtual ~ConstCharCrcLowerString();
};

#endif
