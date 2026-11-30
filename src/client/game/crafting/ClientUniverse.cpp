// ClientUniverse.cpp -- see ClientUniverse.h.
#include "ClientUniverse.h"

#include "ResourceClassObject.h"

ClientUniverse::ClientUniverse() : Universe()
{
}

ClientUniverse::~ClientUniverse()
{
}

void ClientUniverse::resourceClassTreeLoaded(const std::map<int, ResourceClassObject *> &)
{
}

ResourceClassObject *ClientUniverse::makeResourceClassObject()
{
    return new ResourceClassObject;
}

void ClientUniverse::install()
{
    // InstallTimer("ClientUniverse::install") has no observable behavior here.
    Universe::installDerived(new ClientUniverse);
}
