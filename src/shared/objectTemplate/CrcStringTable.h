// CrcStringTable.h -- sorted CRC -> string table loaded from a CSTB iff (misc/object_template_crc_string_table.iff).
//
// Behaviour of the original class:
//   ctor(filename): zero four words (count, crcs, string offsets, string block) then load(filename)
//   load(const char *filename): Iff iff; if (iff.open(filename, true)) load(iff)
//   load(Iff&): enterForm('CSTB'); if next form == '0000' -> load0000 else (error path, reads a 256 byte
//            diagnostic string); exitForm
//   load0000: FORM 0000 { DATA: int32 count; CRCT: count*uint32; STRT: count*uint32 (offsets into STNG);
//            STNG: raw NUL separated strings (whole chunk) }.  After reading, the original OVERWRITES the CRCT array
//            with the CRC calculated from (STNG + STRT[i]) for every i (the stored CRCT values are not used).
//   lookUp(const char *): crc = the CRC of the string (NOT normalised) -> lookUp(crc)
//   lookUp(uint32 crc): binary search of the CRC array (lo=0, hi=count-1, mid=(hi+lo)/2, signed);
//            hit -> ConstCharCrcString(STNG + STRT[mid], crc); miss -> ConstCharCrcString("", 0).
//   Layout: +0 count, +4 crcs, +8 stringOffsets, +0xc stringBlock.
#ifndef SWG_SHARED_CRCSTRINGTABLE_H
#define SWG_SHARED_CRCSTRINGTABLE_H

#include "Iff.h"
#include "ObjectTemplateSupport.h"
#include <cstdint>
#include <string>
#include <vector>

class CrcStringTable
{
public:
    typedef ObjectTemplateSupport::CrcStringValue ConstCharCrcString;

    CrcStringTable();                                   // empty table (the binary's global ms_crcStringTable is zero-initialised)
    explicit CrcStringTable(const char *fileName);
    void load(const char *fileName);
    void load(Iff &iff);

    ConstCharCrcString lookUp(const char *string) const;
    ConstCharCrcString lookUp(uint32_t crc) const;

    int  getNumberOfEntries() const { return (int)m_crcs.size(); }
    // access for tests / tools
    uint32_t getCrcAt(int i) const { return m_crcs[(size_t)i]; }
    const char *getStringAt(int i) const { return m_stringBlock.data() + m_stringOffsets[(size_t)i]; }
    uint32_t getStoredCrcAt(int i) const { return m_storedCrcs[(size_t)i]; }   // CRCT values as found in the file
    void getAllStrings(std::vector<const char *> &out) const;

private:
    void load0000(Iff &iff);

    std::vector<uint32_t> m_crcs;           // computed from the strings, as in the original
    std::vector<uint32_t> m_storedCrcs;     // diagnostic copy of the CRCT chunk (the original discards it)
    std::vector<uint32_t> m_stringOffsets;
    std::vector<char>     m_stringBlock;
};

#endif
