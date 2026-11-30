// AsteroidGenerationManager.h -- loads the per scene static asteroid field tables and generates the deterministic asteroid positions of a field.
//
#ifndef SWG_SHARED_GAME_SPACE_ASTEROIDGENERATIONMANAGER_H
#define SWG_SHARED_GAME_SPACE_ASTEROIDGENERATIONMANAGER_H

#include "Sphere.h"
#include "SphereTree.h"
#include "Vector.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class SpatialSubdivisionHandle;
class WaveForm3D;

class AsteroidGenerationManager
{
public:
    struct AsteroidData
    {
        Vector position;
        Vector orientation;
        uint32_t templateCrc;
        float scale;
        Vector rotationVector;
        AsteroidData() : position(0.0f, 0.0f, 0.0f), orientation(0.0f, 0.0f, 0.0f), templateCrc(0), scale(0.0f), rotationVector(0.0f, 0.0f, 0.0f) {}
    };

    struct RadialAsteroidData
    {
        std::string appearance;
        float likelihood;
        float scaleMin;
        float scaleMax;
        float spawnRange;
        float deleteRange;
        std::string hitEffectName;
        RadialAsteroidData() : likelihood(0.0f), scaleMin(0.0f), scaleMax(0.0f), spawnRange(0.0f), deleteRange(0.0f) {}
    };

    struct AsteroidFieldData
    {
        enum FieldType { FT_cube, FT_spline };
        FieldType fieldType;
        Vector centerPosition;
        float radius;
        std::vector<Vector> splineControlPoints;
        int count;
        uint32_t seed;
        float flattenDepth;
        Vector faceTowards;
        float scaleMin;
        float scaleMax;
        float rotationMin;
        float rotationMax;
        std::vector<std::pair<uint32_t, float> > templateCrcsAndLikelihood;
        std::vector<RadialAsteroidData> radialData;
        int radialCount;
        float radialLikelihoodSum;
        float maxViewableDistance;
        float viewAllDistance;
        std::string soundEffect;
        AsteroidFieldData()
            : fieldType(FT_cube), centerPosition(0.0f, 0.0f, 0.0f), radius(0.0f), count(0), seed(0), flattenDepth(0.0f), faceTowards(0.0f, 0.0f, 0.0f), scaleMin(0.0f),
              scaleMax(0.0f), rotationMin(0.0f), rotationMax(0.0f), radialCount(0), radialLikelihoodSum(0.0f), maxViewableDistance(0.0f), viewAllDistance(0.0f)
        {
        }
    };

    typedef float (*GetExtentRadiusFunction)(uint32_t crc);

    static void install();
    static void remove();
    static bool generateField(const AsteroidFieldData &fieldData, std::vector<AsteroidData> &result);
    static void loadStaticFieldDataForScene(const std::string &sceneName, bool server);
    static void clearStaticFieldData();
    static void clearInstantiatedData();
    static bool hasDataForScene(const std::string &sceneName);
    static std::vector<AsteroidFieldData> &getDataForScene(const std::string &sceneName);
    static void registerGetExtentRadiusFunction(GetExtentRadiusFunction function);

    // test support (not in the original): forget the process wide radius cache of generateField
    static void clearRadiusCacheForTest();

private:
    static AsteroidData generateAsteroidDataCube(const Vector &centerPosition, float radius, float scaleMin, float scaleMax, float rotationMin, float rotationMax,
                                                 const std::vector<std::pair<uint32_t, float> > &templateCrcsAndLikelihoodWeighted);
    static AsteroidData generateAsteroidDataSpline(WaveForm3D &waveform, float radius, float flattenDepth, const Vector &faceTowards, float scaleMin, float scaleMax,
                                                   float rotationMin, float rotationMax, const std::vector<std::pair<uint32_t, float> > &templateCrcsAndLikelihoodWeighted);

    AsteroidGenerationManager();
    ~AsteroidGenerationManager();
    AsteroidGenerationManager(const AsteroidGenerationManager &);
    AsteroidGenerationManager &operator=(const AsteroidGenerationManager &);
};

SWG_ORIGINAL_LAYOUT(sizeof(AsteroidGenerationManager::AsteroidData) == 0x2c, "AsteroidData is 0x2c bytes");

#endif
