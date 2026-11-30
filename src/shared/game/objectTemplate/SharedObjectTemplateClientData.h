// SharedObjectTemplateClientData.h -- abstract DataResource base of the client-side per-template data
// (ClientObjectTemplate data blocks, created through the "clientDataFile" template parameter).
//
// The original has the constructor (DataResource(filename), vtable) and the destructor.  Its vtable is
//     [0] pure virtual destructor [1] addReference [2] releaseReference [3] preloadAssets
//     [4] garbageCollect [5] pure virtual release.  No other members: sizeof == sizeof(DataResource).
// This class covers construction only (the contents belong to the client's Client*ObjectTemplate classes).
#ifndef SWG_SHARED_GAME_SHAREDOBJECTTEMPLATECLIENTDATA_H
#define SWG_SHARED_GAME_SHAREDOBJECTTEMPLATECLIENTDATA_H

#include "DataResource.h"

class SharedObjectTemplateClientData : public DataResource
{
public:
    virtual ~SharedObjectTemplateClientData() = 0;
protected:
    explicit SharedObjectTemplateClientData(const char *filename);
private:
    SharedObjectTemplateClientData();
    SharedObjectTemplateClientData(const SharedObjectTemplateClientData &);
    SharedObjectTemplateClientData &operator=(const SharedObjectTemplateClientData &);
};

#endif
