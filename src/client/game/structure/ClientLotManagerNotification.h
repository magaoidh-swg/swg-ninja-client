// ClientLotManagerNotification.h -- the LotManagerNotification of the client: an installation / building template that names a structure footprint puts that
// footprint into the LotManager while the object is in the world.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_CLIENTLOTMANAGERNOTIFICATION_H
#define SWG_CLIENT_GAME_STRUCTURE_CLIENTLOTMANAGERNOTIFICATION_H

#include "LotManagerNotification.h"

class StructureFootprint;
class ObjectTemplate;

namespace StructureFootprints
{
    // the footprint of a (tangible) object template: NULL when the template is not a SharedTangibleObjectTemplate or names no footprint file
    const StructureFootprint *get(const ObjectTemplate *objectTemplate);
    // frees every footprint created by get() (the templates own them in the original)
    void clear();
}

class ClientLotManagerNotification : public LotManagerNotification
{
public:
    static ClientLotManagerNotification &getInstance();

    ClientLotManagerNotification();
    virtual ~ClientLotManagerNotification();

    virtual void addToWorld(Object &object) const;

private:
    ClientLotManagerNotification(const ClientLotManagerNotification &);
    ClientLotManagerNotification &operator=(const ClientLotManagerNotification &);
};

#endif
