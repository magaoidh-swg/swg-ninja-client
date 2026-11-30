// VehicleHoverBinding.h -- binds the hover vehicle seams: the terrain probes and the customization data access of the shared
// VehicleHoverDynamics, and the creation of the VehicleHoverDynamicsClient for the saddle of a hover vehicle (SaddleManager::addRiderSaddleToMount calls
// VehicleHoverDynamicsClient::VehicleHoverDynamicsClient directly in the original).
#ifndef SWG_CLIENT_GAME_VEHICLE_VEHICLEHOVERBINDING_H
#define SWG_CLIENT_GAME_VEHICLE_VEHICLEHOVERBINDING_H

namespace VehicleHoverBinding
{
    void install();
}

#endif
