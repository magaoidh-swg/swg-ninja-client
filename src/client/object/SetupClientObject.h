// SetupClientObject.h -- SetupClientObject::install: the "ClientObject" configuration and the installs of the clientObject classes in the original
// order: the static-object appearances of this directory (DetailAppearance, 'DTLA', 'CMPA', 'MESH', MeshAppearance, HardpointObject, InteriorEnvironmentBlockManager)
// and the special appearances / objects / shadows of src/client/objectSpecial (SetupClientObjectSpecial: TimerObject, sprites,
// beams, markers, trails, ribbons, ShadowManager / ShadowVolume / ShadowBlobManager and their ClientObjectHost seams).  Built into swg_client_object_setup
// (src/client/objectSpecial/CMakeLists.txt), which links both libraries.  SystemParametersInfo(SPI_GETMOUSE) -> goes through Data::applyMouseAcceleration (the host passes
// MouseCursor::setAccelerationFromSystem; logged UNIMPLEMENTED when a host has none); GameCamera::install runs at its place through Data::installGameCamera.
//
#ifndef SWG_CLIENT_OBJECT_SETUPCLIENTOBJECT_H
#define SWG_CLIENT_OBJECT_SETUPCLIENTOBJECT_H

class ConfigFile;

class SetupClientObject
{
public:
    struct Data
    {
        Data() : skipL0(false), applyMouseAcceleration(nullptr), installGameCamera(nullptr) {}
        bool skipL0;   // DetailAppearanceTemplate::install argument: never skip the most detailed level on request
        // The SystemParametersInfo(SPI_GETMOUSE) read of feeding MouseCursor::setAcceleration.  The mouse cursor lives in the userInterface library, which
        // this one does not link, so the host hands the existing MouseCursor::setAccelerationFromSystem in; hosts without one (the tests) log UNIMPLEMENTED.
        void (*applyMouseAcceleration)();
        // The GameCamera::install step between ShadowVolume::install and TrailAppearance::install.  GameCamera lives in the clientGame camera library, which
        // this one does not link, so the host hands GameCamera::install in; hosts without one (the tests) skip the step, as they skip the cameras.
        void (*installGameCamera)();
    };

    // Registers the reconstructed appearance templates with AppearanceTemplateList (which must be installed) and reads the configuration.
    static void install(const Data &data, const ConfigFile &config);
    static void remove();                                                      // the individual classes remove themselves through the ExitChain
    static bool isInstalled();
};

#endif
