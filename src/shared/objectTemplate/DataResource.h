// DataResource.h -- reference-counted, named, CRC-keyed resource base (base of ObjectTemplate).
//
// Original class:
//   vtable: slot0 purecall (the pure virtual destructor slot), slot1 addReference (++refCount at +0x14),
//     slot2 releaseReference (if refCount>0 and --refCount==0 -> slot5 release),
//     slot3 preloadAssets (empty), slot4 garbageCollect (empty), slot5 release (pure).
//   Layout: +0 vtable, +4 PersistentCrcString (vtable +4, crc at +8 after set, owned normalised char buffer),
//           +0x14 int refCount.  The name is stored normalised (PersistentCrcString(name, normalize=true)).
#ifndef SWG_SHARED_DATARESOURCE_H
#define SWG_SHARED_DATARESOURCE_H

#include <cstdint>
#include <string>

class DataResource
{
public:
    explicit DataResource(const char *name);
    virtual ~DataResource();
    virtual void addReference() const;
    virtual void releaseReference() const;
    virtual void preloadAssets() const;
    virtual void garbageCollect() const;

    const char *getName() const { return m_name.c_str(); }      // the name of the PersistentCrcString
    uint32_t    getCrc() const { return m_crc; }
    int         getReferenceCount() const { return m_refCount; }

protected:
    virtual void release() const = 0;                           // slot 5

private:
    DataResource(const DataResource &);
    DataResource &operator=(const DataResource &);

    std::string  m_name;       // normalised
    uint32_t     m_crc;
    mutable int  m_refCount;
};

#endif
