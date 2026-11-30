// ShipDataHooks.h -- link points from the ship chassis / component data classes to the space managers library (src/shared/game/space).
//
// ShipComponentDescriptor::setName calls and ShipChassis::setName.  Both are
// ShipComponentAttachmentManager::updateComponentCrc / updateChassisCrc (the attachment manager is part of the space managers
// library).  ShipComponentAttachmentManager::install registers its functions here; until then these editor-only paths log
// UNIMPLEMENTED (once) instead of silently skipping the attachment re-keying.
#ifndef SWG_SHARED_GAME_SHIP_SHIPDATAHOOKS_H
#define SWG_SHARED_GAME_SHIP_SHIPDATAHOOKS_H

#include <cstdint>

namespace ShipDataHooks
{
    typedef void (*CrcUpdateFunction)(uint32_t oldCrc, uint32_t newCrc);

    void setComponentCrcUpdateHook(CrcUpdateFunction function);   // ShipComponentAttachmentManager::updateComponentCrc
    void setChassisCrcUpdateHook(CrcUpdateFunction function);     // ShipComponentAttachmentManager::updateChassisCrc

    void updateComponentCrc(uint32_t oldCrc, uint32_t newCrc);    // used by ShipComponentDescriptor::setName
    void updateChassisCrc(uint32_t oldCrc, uint32_t newCrc);      // used by ShipChassis::setName
}

#endif
