// ShipComponentDataManager.cpp -- see ShipComponentDataManager.h.
#include "ShipComponentDataManager.h"

#include "NetworkId.h"
#include "ShipComponentDataArmor.h"
#include "ShipComponentDataBooster.h"
#include "ShipComponentDataBridge.h"
#include "ShipComponentDataCapacitor.h"
#include "ShipComponentDataDroidInterface.h"
#include "ShipComponentDataEngine.h"
#include "ShipComponentDataHangar.h"
#include "ShipComponentDataReactor.h"
#include "ShipComponentDataShield.h"
#include "ShipComponentDataTargetingStation.h"
#include "ShipComponentDataWeapon.h"
#include "ShipComponentDescriptor.h"
#include "ShipComponentType.h"
#include "UtilityDiag.h"

ShipComponentData *ShipComponentDataManager::create(uint32_t objectTemplateCrc, const NetworkId &objectId, const TangibleObject &component)
{
    const ShipComponentDescriptor *descriptor = ShipComponentDescriptor::findShipComponentDescriptorByObjectTemplate(objectTemplateCrc);
    if (!descriptor)
    {
        UtilityDiag::warning("ShipComponentDataManager [%s] is not a component", objectId.getValueString().c_str());
        return 0;
    }

    ShipComponentData *shipComponent = create(*descriptor);
    if (!shipComponent)
        return 0;

    shipComponent->readDataFromComponent(component);
    return shipComponent;
}

ShipComponentData *ShipComponentDataManager::create(const ShipComponentDescriptor &shipComponentDescriptor)
{
    switch (shipComponentDescriptor.getComponentType())
    {
    case ShipComponentType::SCT_reactor:
        return new ShipComponentDataReactor(shipComponentDescriptor);
    case ShipComponentType::SCT_engine:
        return new ShipComponentDataEngine(shipComponentDescriptor);
    case ShipComponentType::SCT_shield:
        return new ShipComponentDataShield(shipComponentDescriptor);
    case ShipComponentType::SCT_armor:
        return new ShipComponentDataArmor(shipComponentDescriptor);
    case ShipComponentType::SCT_weapon:
        return new ShipComponentDataWeapon(shipComponentDescriptor);
    case ShipComponentType::SCT_capacitor:
        return new ShipComponentDataCapacitor(shipComponentDescriptor);
    case ShipComponentType::SCT_booster:
        return new ShipComponentDataBooster(shipComponentDescriptor);
    case ShipComponentType::SCT_droid_interface:
        return new ShipComponentDataDroidInterface(shipComponentDescriptor);
    case ShipComponentType::SCT_bridge:
        return new ShipComponentDataBridge(shipComponentDescriptor);
    case ShipComponentType::SCT_hangar:
        return new ShipComponentDataHangar(shipComponentDescriptor);
    case ShipComponentType::SCT_targeting_station:
        return new ShipComponentDataTargetingStation(shipComponentDescriptor);
    default:
        UtilityDiag::warning("ShipComponentDataManager::create descriptor has type [%d] invalid", static_cast<int>(shipComponentDescriptor.getComponentType()));
        return 0;
    }
}
