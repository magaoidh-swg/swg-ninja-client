// TerrainAppearance.cpp -- see TerrainAppearance.h.
#include "TerrainAppearance.h"

#include "ObjectList.h"

// Appearance(template), m_referenceObjectList = new ObjectList(10)
TerrainAppearance::TerrainAppearance(const AppearanceTemplate *newAppearanceTemplate)
    : Appearance(newAppearanceTemplate), m_referenceObjectList(new ObjectList(10))
{
}

// deletes the list (ObjectList dtor), then ~Appearance
TerrainAppearance::~TerrainAppearance() { delete m_referenceObjectList; }

bool TerrainAppearance::collide(const Vector &, const Vector &, const void *, void *) const { return false; }
bool TerrainAppearance::collideObjects(const Vector &, const Vector &, void *) const { return false; }
bool TerrainAppearance::approximateCollideObjects(const Vector &, const Vector &, void *) const { return false; }
bool TerrainAppearance::getPauseEnvironment() const { return false; }
void TerrainAppearance::setPauseEnvironment(bool) {}
float TerrainAppearance::getEnvironmentCycleTime() const { return 0.0f; }
swg::terrain::PackedRgb TerrainAppearance::getClearColor() const
{
    swg::terrain::PackedRgb black = { 0, 0, 0 };
    return black;
}
swg::terrain::PackedRgb TerrainAppearance::getFogColor() const
{
    swg::terrain::PackedRgb black = { 0, 0, 0 };
    return black;
}
float TerrainAppearance::getFogDensity() const { return 0.0f; }
void TerrainAppearance::getTime(int &, int &) const {}
float TerrainAppearance::getTime() const { return 0.0f; }
void TerrainAppearance::setTime(float, bool) {}
bool TerrainAppearance::isDay() const { return true; }
bool TerrainAppearance::getHeight(const Vector &, float &) const { return false; }
bool TerrainAppearance::getHeight(const Vector &, float &, Vector &) const { return false; }
bool TerrainAppearance::getHeightForceChunkCreation(const Vector &, float &) const { return false; }
const ObjectTemplate *TerrainAppearance::getSurfaceProperties(const Vector &) const { return nullptr; }
int TerrainAppearance::getTerrainType(const Vector &) const { return 0; }
bool TerrainAppearance::getWaterHeight(const Vector &, float &) const { return false; }
bool TerrainAppearance::getWater(const Rectangle2d &) const { return false; }
bool TerrainAppearance::getSlope(const Rectangle2d &) const { return false; }
bool TerrainAppearance::isPassable(const Vector &) const { return true; }
bool TerrainAppearance::isPassableForceChunkCreation(const Vector &) const { return true; }
bool TerrainAppearance::getWater(int, int) const { return false; }
bool TerrainAppearance::getSlope(int, int) const { return false; }
float TerrainAppearance::getMapWidthInMeters() const { return 0.0f; }
float TerrainAppearance::getChunkWidthInMeters() const { return 0.0f; }
int TerrainAppearance::getNumberOfChunks() const { return 0; }
bool TerrainAppearance::hasHighLevelOfDetailTerrain(const Vector &) const { return true; }
int TerrainAppearance::calculateChunkX(float) const { return 0; }
int TerrainAppearance::calculateChunkZ(float) const { return 0; }
float TerrainAppearance::getChunkHeight(int, int) const { return 0.0f; }
const BoxExtent *TerrainAppearance::getChunkExtent(const Vector &) const { return nullptr; }
const BoxExtent *TerrainAppearance::getChunkExtentForceChunkCreation(const Vector &) const { return nullptr; }
bool TerrainAppearance::collideForceChunkCreation(const Vector &, const Vector &, void *) { return false; }
void TerrainAppearance::preRender(const Camera *) const {}
void TerrainAppearance::postRender() const {}
void TerrainAppearance::addClearCollidableFloraObject(const Object *, const Vector &, float) {}
void TerrainAppearance::removeClearCollidableFloraObject(const Object *) {}
void TerrainAppearance::addClearNonCollidableFloraObject(const Object *, const ClearFloraEntryList &) {}
void TerrainAppearance::removeClearNonCollidableFloraObject(const Object *) {}
float TerrainAppearance::getHighLevelOfDetailThreshold() const { return 1.0f; }
void TerrainAppearance::setHighLevelOfDetailThreshold(float) {}
float TerrainAppearance::getLevelOfDetailThreshold() const { return 1.0f; }
void TerrainAppearance::setLevelOfDetailThreshold(float) {}
void TerrainAppearance::getPolygonSoup(const Rectangle2d &, IndexedTriangleList &) const {}
void TerrainAppearance::invalidateRegion(const Rectangle2d &) {}
void TerrainAppearance::drawExtents(const Vector &) const {}
void TerrainAppearance::debugDump() const {}
void TerrainAppearance::purgeChunks() {}

void TerrainAppearance::addReferenceObject(const Object *object) { m_referenceObjectList->addObject(const_cast<Object *>(object)); }
void TerrainAppearance::removeReferenceObject(const Object *object) { m_referenceObjectList->removeObject(object); }
void TerrainAppearance::removeAllReferenceObjects() { m_referenceObjectList->removeAll(false); }
bool TerrainAppearance::isReferenceObject(const Object *object) const { return m_referenceObjectList->find(object, nullptr); }
int TerrainAppearance::getNumberOfReferenceObjects() const { return m_referenceObjectList->getNumberOfObjects(); }
const Object *TerrainAppearance::getReferenceObject(int index) const { return m_referenceObjectList->getObject(index); }
