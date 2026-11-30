// SharedObjectTemplateInstall.cpp -- generated code (see SharedObjectTemplateInstall.h).
#include "SharedObjectTemplate.h"
#include "SharedTangibleObjectTemplate.h"
#include "SharedCreatureObjectTemplate.h"
#include "SharedWeaponObjectTemplate.h"
#include "SharedShipObjectTemplate.h"
#include "SharedDraftSchematicObjectTemplate.h"
#include "SharedVehicleObjectTemplate.h"
#include "SharedBuildingObjectTemplate.h"
#include "SharedBattlefieldMarkerObjectTemplate.h"
#include "SharedTerrainSurfaceObjectTemplate.h"
#include "SharedIntangibleObjectTemplate.h"
#include "SharedStaticObjectTemplate.h"
#include "SharedUniverseObjectTemplate.h"
#include "SharedCellObjectTemplate.h"
#include "SharedInstallationObjectTemplate.h"
#include "SharedFactoryObjectTemplate.h"
#include "SharedConstructionContractObjectTemplate.h"
#include "SharedResourceContainerObjectTemplate.h"
#include "SharedPlayerObjectTemplate.h"
#include "SharedMissionObjectTemplate.h"
#include "SharedGroupObjectTemplate.h"
#include "SharedGuildObjectTemplate.h"
#include "SharedWaypointObjectTemplate.h"
#include "SharedManufactureSchematicObjectTemplate.h"
#include "SharedObjectTemplateInstall.h"

namespace SharedObjectTemplates
{
    void installAll()
    {
        SharedObjectTemplate::install();
        SharedTangibleObjectTemplate::install();
        SharedTangibleObjectTemplate::_ConstStringCustomizationVariable::install();
        SharedTangibleObjectTemplate::_CustomizationVariableMapping::install();
        SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable::install();
        SharedTangibleObjectTemplate::_RangedIntCustomizationVariable::install();
        SharedCreatureObjectTemplate::install();
        SharedWeaponObjectTemplate::install();
        SharedShipObjectTemplate::install();
        SharedDraftSchematicObjectTemplate::install();
        SharedDraftSchematicObjectTemplate::_IngredientSlot::install();
        SharedDraftSchematicObjectTemplate::_SchematicAttribute::install();
        SharedVehicleObjectTemplate::install();
        SharedBuildingObjectTemplate::install();
        SharedBattlefieldMarkerObjectTemplate::install();
        SharedTerrainSurfaceObjectTemplate::install();
        SharedIntangibleObjectTemplate::install();
        SharedStaticObjectTemplate::install();
        SharedUniverseObjectTemplate::install();
        SharedCellObjectTemplate::install();
        SharedInstallationObjectTemplate::install();
        SharedFactoryObjectTemplate::install();
        SharedConstructionContractObjectTemplate::install();
        SharedResourceContainerObjectTemplate::install();
        SharedPlayerObjectTemplate::install();
        SharedMissionObjectTemplate::install();
        SharedGroupObjectTemplate::install();
        SharedGuildObjectTemplate::install();
        SharedWaypointObjectTemplate::install();
        SharedManufactureSchematicObjectTemplate::install();
    }

    const std::vector<Registration> &registrations()
    {
        static const std::vector<Registration> r = {
            { "SharedObjectTemplate", "SHOT", 0x11a5ad0, 0x358 },
            { "SharedTangibleObjectTemplate", "STOT", 0x1225ed0, 0x408 },
            { "SharedTangibleObjectTemplate::_ConstStringCustomizationVariable", "CSCV", 0x12291c0, 0x54 },
            { "SharedTangibleObjectTemplate::_CustomizationVariableMapping", "CVMM", 0x1229650, 0x54 },
            { "SharedTangibleObjectTemplate::_PaletteColorCustomizationVariable", "PCCV", 0x1229b00, 0x6c },
            { "SharedTangibleObjectTemplate::_RangedIntCustomizationVariable", "RICV", 0x122a400, 0x80 },
            { "SharedCreatureObjectTemplate", "SCOT", 0x11ad200, 0x788 },
            { "SharedWeaponObjectTemplate", "SWOT", 0x11b8c90, 0x45c },
            { "SharedShipObjectTemplate", "SSHP", 0x11cf680, 0x470 },
            { "SharedDraftSchematicObjectTemplate", "SDSC", 0x11a1810, 0x3a4 },
            { "SharedDraftSchematicObjectTemplate::_IngredientSlot", "SISS", 0x11a3240, 0x80 },
            { "SharedDraftSchematicObjectTemplate::_SchematicAttribute", "DSSA", 0x11a37c0, 0xc4 },
            { "SharedVehicleObjectTemplate", "SVOT", 0x122c0b0, 0x518 },
            { "SharedBuildingObjectTemplate", "SBOT", 0x1231800, 0x448 },
            { "SharedBattlefieldMarkerObjectTemplate", "SBMK", 0x12320f0, 0x440 },
            { "SharedTerrainSurfaceObjectTemplate", "STER", 0x11a0a70, 0x58 },
            { "SharedIntangibleObjectTemplate", "SITN", 0x1225500, 0x360 },
            { "SharedStaticObjectTemplate", "STAT", 0x122e670, 0x360 },
            { "SharedUniverseObjectTemplate", "SUNI", 0x122e100, 0x360 },
            { "SharedCellObjectTemplate", "CCLT", 0x1232fb0, 0x360 },
            { "SharedInstallationObjectTemplate", "SIOT", 0x122fc30, 0x410 },
            { "SharedFactoryObjectTemplate", "SFOT", 0x1230c80, 0x410 },
            { "SharedConstructionContractObjectTemplate", "SCNC", 0x12311f0, 0x368 },
            { "SharedResourceContainerObjectTemplate", "RCCT", 0x122ebe0, 0x410 },
            { "SharedPlayerObjectTemplate", "SPLY", 0x122f150, 0x368 },
            { "SharedMissionObjectTemplate", "SMSO", 0x122f6c0, 0x368 },
            { "SharedGroupObjectTemplate", "SGRP", 0x1230710, 0x368 },
            { "SharedGuildObjectTemplate", "SGLD", 0x12301a0, 0x368 },
            { "SharedWaypointObjectTemplate", "SWAY", 0x122b9f0, 0x368 },
            { "SharedManufactureSchematicObjectTemplate", "SMSC", 0x1224f90, 0x368 },
        };
        return r;
    }
}
