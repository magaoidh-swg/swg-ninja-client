// SetupClientObject.cpp -- see SetupClientObject.h.
#include "SetupClientObject.h"

#include "ClientObjectServices.h"
#include "ComponentAppearanceTemplate.h"
#include "DetailAppearance.h"
#include "DetailAppearanceTemplate.h"
#include "ExitChain.h"
#include "InteriorEnvironmentBlockManager.h"
#include "MeshAppearance.h"
#include "MeshAppearanceTemplate.h"
#include "SetupClientObjectSpecial.h"
#include "UtilityDiag.h"

namespace
{
    bool s_installed;

    void unimplementedStep(const char *what)
    {
        UtilityDiag::unimplemented(what);
    }
}

// the special appearance / shadow steps of (src/client/objectSpecial, SetupClientObjectSpecial) run at their places, so
// the steps are the original's again; this file is built into swg_client_object_setup, which links both libraries (the split into swg_client_object and
// swg_client_object_special is this reconstruction's, the original clientObject library has both halves).
void SetupClientObject::install(const Data &data, const ConfigFile &config)
{
    s_installed = true;
    ClientObjectConfig::install(config);
    if (data.applyMouseAcceleration)
        data.applyMouseAcceleration();                                                    // SystemParametersInfo(SPI_GETMOUSE) -> (MouseCursor::setAccelerationFromSystem)
    else
        unimplementedStep("SetupClientObject::install: SystemParametersInfo(SPI_GETMOUSE) -> (no host hook)");
    SetupClientObjectSpecial::installBeforeDetail();                                      // TimerObject, HardpointObject, SpriteAppearance, SpriteAppearanceTemplate
    DetailAppearance::install();
    DetailAppearanceTemplate::install(data.skipL0, config);
    ComponentAppearanceTemplate::install();
    SetupClientObjectSpecial::installBeams();                                             // BeamAppearance(Template), MarkerAppearance(Template)
    MeshAppearanceTemplate::install(config);
    SetupClientObjectSpecial::installShadows();                                           // ShadowManager (LocalMachineOptionManager options), ShadowVolume
    if (data.installGameCamera)
        data.installGameCamera();                                                         // GameCamera::install (at its original place)
    SetupClientObjectSpecial::installTrails();                                            // TrailAppearance, RibbonAppearance, RibbonTrailAppearance
    InteriorEnvironmentBlockManager::install();                                           // datatables/interior/interior.iff
    SetupClientObjectSpecial::installShadowBlobs();                                       // ShadowBlobManager
    // the ClientObjectHost shadow seams of MeshAppearance / the skeletal appearances (the original calls ShadowManager / ShadowVolume / ShadowBlobManager directly)
    SetupClientObjectSpecial::bindClientObjectHost();
    MeshAppearance::install();
    ExitChain::add(&SetupClientObject::remove, "SetupClientObject", 0, false);
}

void SetupClientObject::remove()
{
    s_installed = false;
}

bool SetupClientObject::isInstalled() { return s_installed; }
