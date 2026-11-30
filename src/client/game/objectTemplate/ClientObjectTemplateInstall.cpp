// ClientObjectTemplateInstall.cpp -- generated code (see ClientObjectTemplateInstall.h); the installs are in the original's call order.
#include "ClientObjectTemplateInstall.h"

#include "ClientObjectTemplate.h"
#include "ClientCellObjectTemplate.h"
#include "ClientBattlefieldMarkerObjectTemplate.h"
#include "ClientBuildingObjectTemplate.h"
#include "ClientConstructionContractObjectTemplate.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientFactoryObjectTemplate.h"
#include "ClientGroupObjectTemplate.h"
#include "ClientGuildObjectTemplate.h"
#include "ClientInstallationObjectTemplate.h"
#include "ClientMissionObjectTemplate.h"
#include "ClientPlayerObjectTemplate.h"
#include "ClientResourceContainerObjectTemplate.h"
#include "ClientShipObjectTemplate.h"
#include "ClientStaticObjectTemplate.h"
#include "ClientTangibleObjectTemplate.h"
#include "ClientUniverseObjectTemplate.h"
#include "ClientVehicleObjectTemplate.h"
#include "ClientWaypointObjectTemplate.h"
#include "ClientWeaponObjectTemplate.h"
#include "ClientIntangibleObjectTemplate.h"
#include "ClientManufactureSchematicObjectTemplate.h"
#include "SharedDraftSchematicObjectTemplate.h"
#include "SharedTerrainSurfaceObjectTemplate.h"

void ClientObjectTemplates::installAll(bool viewer)
{
    ClientObjectTemplate::install(true);
    ClientCellObjectTemplate::install(false);
    if (viewer)
        return;
    ClientBattlefieldMarkerObjectTemplate::install();
    ClientBuildingObjectTemplate::install(false);
    ClientConstructionContractObjectTemplate::install();
    ClientCreatureObjectTemplate::install(false);
    ClientFactoryObjectTemplate::install(false);
    ClientGroupObjectTemplate::install();
    ClientGuildObjectTemplate::install();
    ClientInstallationObjectTemplate::install(false);
    ClientMissionObjectTemplate::install();
    ClientPlayerObjectTemplate::install(true);
    ClientResourceContainerObjectTemplate::install(false);
    ClientShipObjectTemplate::install();
    ClientStaticObjectTemplate::install(false);
    ClientTangibleObjectTemplate::install(true);
    ClientUniverseObjectTemplate::install(false);
    ClientVehicleObjectTemplate::install(false);
    ClientWaypointObjectTemplate::install();
    ClientWeaponObjectTemplate::install(false);
    ClientIntangibleObjectTemplate::install(true);
    ClientManufactureSchematicObjectTemplate::install(true);
    // live2 fixes 3: continues with the shared templates that have no client class (the skill trees showed "unknown draft schematic": every
    // object/draft_schematic/*.iff failed to load for want of the SDSC binding)
    SharedDraftSchematicObjectTemplate::install();
    SharedDraftSchematicObjectTemplate::_IngredientSlot::install();
    SharedDraftSchematicObjectTemplate::_SchematicAttribute::install();
    SharedTerrainSurfaceObjectTemplate::install();
}

const std::vector<ClientObjectTemplates::Registration> &ClientObjectTemplates::registrations()
{
    static const std::vector<Registration> s_registrations = {
        {"ClientObjectTemplate", "SHOT", 0x650e90, 0x650f60, 0x554240},
        {"ClientCellObjectTemplate", "CCLT", 0x650d00, 0x650dd0, 0x6e58a0},
        {"ClientBattlefieldMarkerObjectTemplate", "SBMK", 0x613470, 0x6133b0, 0x70e140},
        {"ClientBuildingObjectTemplate", "SBOT", 0x612f00, 0x6130b0, 0x70dbb0},
        {"ClientConstructionContractObjectTemplate", "SCNC", 0x6127a0, 0x612870, 0},
        {"ClientCreatureObjectTemplate", "SCOT", 0x612600, 0x6126d0, 0x42ecf0},
        {"ClientFactoryObjectTemplate", "SFOT", 0x612470, 0x612540, 0x70d940},
        {"ClientGroupObjectTemplate", "SGRP", 0x6123a0, 0x612340, 0x67afc0},
        {"ClientGuildObjectTemplate", "SGLD", 0x612210, 0x6121b0, 0x70b5f0},
        {"ClientInstallationObjectTemplate", "SIOT", 0x611f50, 0x612020, 0x70ad70},
        {"ClientMissionObjectTemplate", "SMSO", 0x611e80, 0x611e20, 0x6c34b0},
        {"ClientPlayerObjectTemplate", "SPLY", 0x611c30, 0x611d00, 0x65b800},
        {"ClientResourceContainerObjectTemplate", "RCCT", 0x611aa0, 0x611b70, 0x70a230},
        {"ClientShipObjectTemplate", "SSHP", 0x611660, 0x611810, 0x536670},
        {"ClientStaticObjectTemplate", "STAT", 0x6112e0, 0x6113b0, 0x709fe0},
        {"ClientTangibleObjectTemplate", "STOT", 0x610360, 0x6105b0, 0x63ee10},
        {"ClientUniverseObjectTemplate", "SUNI", 0x610230, 0x610300, 0x709f70},
        {"ClientVehicleObjectTemplate", "SVOT", 0x6100a0, 0x610170, 0x709ee0},
        {"ClientWaypointObjectTemplate", "SWAY", 0x60ffd0, 0x60ff70, 0x5252b0},
        {"ClientWeaponObjectTemplate", "SWOT", 0x60f240, 0x60f7d0, 0x709d00},
        {"ClientIntangibleObjectTemplate", "SITN", 0x60f110, 0x60f1e0, 0x6e4800},
        {"ClientManufactureSchematicObjectTemplate", "SMSC", 0x60ef80, 0x60f050, 0x701500},
    };
    return s_registrations;
}
