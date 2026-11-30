// ClientUniverse.h -- clientGame's concrete Universe: builds plain ResourceClassObjects, needs no post-load hook.
//
#ifndef SWG_CLIENT_GAME_CRAFTING_CLIENTUNIVERSE_H
#define SWG_CLIENT_GAME_CRAFTING_CLIENTUNIVERSE_H

#include "Universe.h"

class ClientUniverse : public Universe
{
public:
    static void install();

    ClientUniverse();
    virtual void resourceClassTreeLoaded(const std::map<int, ResourceClassObject *> &resourceClasses);
    virtual ResourceClassObject *makeResourceClassObject();
    virtual ~ClientUniverse();
};

#endif
