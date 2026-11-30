// LocalizedString.h -- one translated string of a .stf table: id, text, CRCs and the start offsets of its lines.
//
#ifndef SWG_SHARED_LOCALIZATION_LOCALIZEDSTRING_H
#define SWG_SHARED_LOCALIZATION_LOCALIZEDSTRING_H

#include "Unicode.h"

#include <cstddef>

class AbstractFile;

class LocalizedString
{
public:
    typedef unsigned long id_type;
    typedef unsigned long crc_type;

    LocalizedString(id_type id, crc_type sourceCrc, const Unicode::String &str);
    LocalizedString(id_type id, const Unicode::String &str);
    LocalizedString(const LocalizedString &rhs);
    LocalizedString &operator=(const LocalizedString &rhs);
    LocalizedString();
    ~LocalizedString();

    bool operator==(const LocalizedString &rhs) const;

    id_type getId() const { return m_id; }
    crc_type getCrc() const { return m_crc; }
    const Unicode::String &getString() const { return m_str; }
    size_t getNumLines() const { return m_numLines; }
    const Unicode::String getStringLine(size_t num) const;
    void setSourceCrc(crc_type crc) { m_sourceCrc = crc; }
    crc_type getSourceCrc() const { return m_sourceCrc; }

    static LocalizedString *load_0000(AbstractFile &fl);
    static LocalizedString *load_0001(AbstractFile &fl);

    void buildCrc();
    static crc_type generateCrc(const void *data, size_t bytes);

    static const crc_type nullCrc;   // 0xFFFFFFFF

private:
    void resetLineCounts();

    Unicode::String m_str;
    id_type m_id;
    crc_type m_crc;
    crc_type m_sourceCrc;
    size_t m_numLines;
    size_t *m_lineStarts;
};

#endif
