// SetupClientObjectSpecial.h -- the install steps of SetupClientObject::install that belong to the special appearances / shadows of this library, and the binding of the
// ClientObjectHost shadow seams (src/client/object/ClientObjectServices.h) to the reconstructed ShadowManager / ShadowVolume / ShadowBlobManager.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_SETUPCLIENTOBJECTSPECIAL_H
#define SWG_CLIENT_OBJECTSPECIAL_SETUPCLIENTOBJECTSPECIAL_H

namespace SetupClientObjectSpecial
{
    void installBeforeDetail();
    void installBeams();
    void installShadows();
    void installTrails();
    void installShadowBlobs();
    void installAll();

    // ClientObjectHost::set(...) with the shadow members pointing at the reconstructed classes (every other member keeps the value it has)
    void bindClientObjectHost();
}

#endif
