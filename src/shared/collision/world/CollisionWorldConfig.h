// CollisionWorldConfig.h -- the debug flags and tuning values of the collision world that live in the original's ConfigSharedCollision data block but
// are not part of the float keys the floor library installs (ConfigSharedCollision::install).
//
#ifndef SWG_SHARED_COLLISION_WORLD_COLLISIONWORLDCONFIG_H
#define SWG_SHARED_COLLISION_WORLD_COLLISIONWORLDCONFIG_H

namespace CollisionWorldConfig
{
    bool getUseTemplateCollisionFlags();
    void setUseTemplateCollisionFlags(bool enable);
    bool getEnableFloorCollision();                 // the floor contacts of a footprint take part in the resolution
    void setEnableFloorCollision(bool enable);
    bool getEnableCreatureCollision();
    void setEnableCreatureCollision(bool enable);
    bool getReportCellMismatch();
    void setReportCellMismatch(bool enable);
    bool getEnableCollisionWarnings();
    void setEnableCollisionWarnings(bool enable);
    bool getReportFloating();
    void setReportFloating(bool enable);
    bool getLogCollisionStatistics();
    void setLogCollisionStatistics(bool enable);
    unsigned getSpatialSweepAndResolveDefaultMask();
    void setSpatialSweepAndResolveDefaultMask(unsigned mask);
    void reset();   // test support: back to the initialised-data defaults
}

#endif
