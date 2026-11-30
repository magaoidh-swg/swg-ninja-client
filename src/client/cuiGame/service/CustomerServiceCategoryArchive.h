// CustomerServiceCategoryArchive.h -- the wire form of a customer service category (RequestCategoriesResponseMessage's list), put / get of the original.
//
#ifndef SWG_CLIENT_CUIGAME_SERVICE_CUSTOMERSERVICECATEGORYARCHIVE_H
#define SWG_CLIENT_CUIGAME_SERVICE_CUSTOMERSERVICECATEGORYARCHIVE_H

#include "Archive.h"
#include "CustomerServiceManager.h"

#include <cstdint>
#include <vector>

namespace CustomerServiceCategoryArchive
{
    void put(Archive::ByteStream &target, const CustomerServiceCategory &category);
    void get(Archive::ReadIterator &source, CustomerServiceCategory &category);                // throws Archive::ReadException on a short stream

    void putList(Archive::ByteStream &target, const std::vector<CustomerServiceCategory> &list);   // AutoArray::pack
    void getList(Archive::ReadIterator &source, std::vector<CustomerServiceCategory> &list);       // AutoArray::unpack (appends to `list`)

    // The tail of a RequestCategoriesResponseMessage (everything after the result) as a list.  False (and `list` empty) when the bytes are not a valid list (a read
    // beyond the end, where the original's unpack throws).  Bytes left over after the list are ignored, as the original's unpack ignores them.
    bool decodeList(const std::vector<uint8_t> &bytes, std::vector<CustomerServiceCategory> &list);
}

#endif
