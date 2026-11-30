// CrcString.h -- abstract name key: a 32-bit CRC plus a string, with the original's comparison semantics.
//
// normalize, exactly: iterate the input; '\\' and '/' both mean "separator" -- emit '/' only if the previous
// emitted char was not a separator and something was emitted (leading separators vanish, runs collapse); '.' is dropped
// whenever it begins a path component (previous emitted char is a separator or output is empty); every other
// character is lower-cased (tolower, "C" locale -> A-Z only) and emitted. Output is NUL terminated.
#ifndef SWG_FOUNDATION_CRCSTRING_H
#define SWG_FOUNDATION_CRCSTRING_H

#include <cstddef>
#include <cstdint>

class CrcString
{
public:
    static void normalize(char *dest, const char *src);
    static uint32_t rawCrc(const char *nullTerminatedOrNull);
    static uint32_t rawCrc(const unsigned char *bytes, int length);
    static uint32_t normalizeAndCalculate(const char *string);

    virtual ~CrcString();

    bool     isEmpty() const;
    uint32_t getCrc() const { return m_crc; }

    bool operator==(const CrcString &rhs) const;
    bool operator!=(const CrcString &rhs) const;
    bool operator<(const CrcString &rhs) const;
    bool operator<=(const CrcString &rhs) const;
    bool operator>(const CrcString &rhs) const;
    bool operator>=(const CrcString &rhs) const;

    virtual const char *getString() const = 0;
    virtual void clear() = 0;
    virtual void set(const char *string, uint32_t crc) = 0;
    virtual void set(const char *string, bool applyNormalize) = 0;
    void set(const CrcString &rhs);

protected:
    CrcString();
    explicit CrcString(uint32_t crc);
    void calculateCrc();

    uint32_t m_crc;

private:
    CrcString(const CrcString &);
    CrcString &operator=(const CrcString &);
    int compare(const CrcString &rhs) const;   // ordering helper shared by <, <=, >, >=
};

#endif
