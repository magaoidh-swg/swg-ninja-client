// NameHashTable.h -- an open addressing hash table from a file name to (source, payload) (improvement; no original counterpart).
//
// The client's TreeFile looks a name up in every mounted archive in turn (TreeFile::resolve: one std::map<std::string> search per archive, 63 archives in the
// install).  The improved path asks this table once.  It is filled source by source in the TreeFile's search order, so the first source that has a name keeps
// it (and inside one source the LAST entry of a name wins, as TreeFileArchive's `byName_[name] = index` does).  The names are not copied: the table points at
// the archive's own entry names, which live as long as the archive.
#ifndef SWG_FILE_PARALLELLOADING_NAMEHASHTABLE_H
#define SWG_FILE_PARALLELLOADING_NAMEHASHTABLE_H

#include <cstddef>
#include <cstdint>
#include <vector>

class NameHashTable
{
public:
    struct Entry
    {
        const char *name;          // not owned
        uint32_t length;
        uint32_t source;           // the position of the source in the search order
        const void *payload;       // the archive's entry
    };

    void clear();
    void reserve(size_t names);

    // a name of an earlier source is kept; a name of the same source is replaced (the last entry of the source wins); false: kept the earlier one
    bool insert(const char *name, size_t length, uint32_t source, const void *payload);
    const Entry *find(const char *name, size_t length) const;

    size_t size() const { return m_entries.size(); }
    size_t getMemoryBytes() const { return m_entries.capacity() * sizeof(Entry) + m_slots.capacity() * sizeof(Slot); }

    static uint32_t hash(const char *name, size_t length);

private:
    struct Slot
    {
        uint32_t hash;
        uint32_t index;            // 0 = empty, else the entry index + 1
    };
    void grow();
    size_t probe(const char *name, size_t length, uint32_t hashValue) const;   // the slot of the name or the empty slot where it goes

    std::vector<Entry> m_entries;
    std::vector<Slot> m_slots;     // a power of two, at most half full
};

#endif
