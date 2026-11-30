// CollisionWorldConfig.cpp -- see CollisionWorldConfig.h.
#include "CollisionWorldConfig.h"

namespace
{
    bool s_useTemplateCollisionFlags = false;
    bool s_enableFloorCollision = true;
    bool s_enableCreatureCollision = true;
    bool s_reportCellMismatch = false;
    bool s_enableCollisionWarnings = false;
    bool s_reportFloating = false;
    bool s_logCollisionStatistics = false;
    unsigned s_spatialSweepAndResolveDefaultMask = 1;
}

bool CollisionWorldConfig::getUseTemplateCollisionFlags() { return s_useTemplateCollisionFlags; }
void CollisionWorldConfig::setUseTemplateCollisionFlags(bool enable) { s_useTemplateCollisionFlags = enable; }
bool CollisionWorldConfig::getEnableFloorCollision() { return s_enableFloorCollision; }
void CollisionWorldConfig::setEnableFloorCollision(bool enable) { s_enableFloorCollision = enable; }
bool CollisionWorldConfig::getEnableCreatureCollision() { return s_enableCreatureCollision; }
void CollisionWorldConfig::setEnableCreatureCollision(bool enable) { s_enableCreatureCollision = enable; }
bool CollisionWorldConfig::getReportCellMismatch() { return s_reportCellMismatch; }
void CollisionWorldConfig::setReportCellMismatch(bool enable) { s_reportCellMismatch = enable; }
bool CollisionWorldConfig::getEnableCollisionWarnings() { return s_enableCollisionWarnings; }
void CollisionWorldConfig::setEnableCollisionWarnings(bool enable) { s_enableCollisionWarnings = enable; }
bool CollisionWorldConfig::getReportFloating() { return s_reportFloating; }
void CollisionWorldConfig::setReportFloating(bool enable) { s_reportFloating = enable; }
bool CollisionWorldConfig::getLogCollisionStatistics() { return s_logCollisionStatistics; }
void CollisionWorldConfig::setLogCollisionStatistics(bool enable) { s_logCollisionStatistics = enable; }
unsigned CollisionWorldConfig::getSpatialSweepAndResolveDefaultMask() { return s_spatialSweepAndResolveDefaultMask; }
void CollisionWorldConfig::setSpatialSweepAndResolveDefaultMask(unsigned mask) { s_spatialSweepAndResolveDefaultMask = mask; }

void CollisionWorldConfig::reset()
{
    s_useTemplateCollisionFlags = false;
    s_enableFloorCollision = true;
    s_enableCreatureCollision = true;
    s_reportCellMismatch = false;
    s_enableCollisionWarnings = false;
    s_reportFloating = false;
    s_logCollisionStatistics = false;
    s_spatialSweepAndResolveDefaultMask = 1;
}
