#include "AsteroidGenerationManager.h"

#include "Crc.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "IffSource.h"
#include "RandomGenerator.h"
#include "UtilityDiag.h"
#include "WaveForm.h"
#include "X87Precision.h"

#include <cstdio>
#include <map>
#include <set>

namespace
{
    // AsteroidGenerationManager::AsteroidDataSphereExtentAccessor (RTTI): the extent of a tree entry is the sphere itself
    class AsteroidDataSphereExtentAccessor : public BaseSphereTreeAccessor<Sphere *, AsteroidDataSphereExtentAccessor>
    {
    public:
        static Sphere getExtent(const Sphere *sphere) { return *sphere; }
    };
    typedef SphereTree<Sphere *, AsteroidDataSphereExtentAccessor> AsteroidSphereTree;

    typedef std::map<std::string, std::vector<AsteroidGenerationManager::AsteroidFieldData> > StaticFieldData;
    typedef std::vector<std::pair<uint32_t, float> > TemplateWeights;

    StaticFieldData s_staticFieldData;
    AsteroidSphereTree s_collisionSphereTree;
    std::vector<SpatialSubdivisionHandle *> s_objectsInSphereTree;
    AsteroidGenerationManager::GetExtentRadiusFunction s_getRadiusFunction = nullptr;
    bool s_installed = false;
    const std::string s_baseDir("datatables/space/asteroidfield/");
    const std::string s_filenameExt(".iff");
    RandomGenerator s_randomGenerator(0);                                                    // reseeded before use
    std::map<uint32_t, float> s_radiusMap;                                                   // function static of generateField

    // 2 * (float)PI, written by the static initialiser (the float PI at added to itself)
    const float PI_TIMES_2 = 2.0f * 3.1415927f;
    const double kTwoPowMinus30 = 9.313225746154785e-10;
    const double kTwoPowMinus31 = 4.656612873077393e-10;

    float f(double v) { return static_cast<float>(v); }

    // the next random number, converted to a double
    double nextRandom() { return static_cast<double>(s_randomGenerator.random()); }

    // (float)(r * 2^-31)
    float randomUnit()
    {
        const X87::Rounder r;
        return f(r(nextRandom() * kTwoPowMinus31));
    }

    // the three orientation angles, 0 .. 2 pi.  The random numbers are consumed in the order y, x, z
    Vector randomOrientation()
    {
        const X87::Rounder r;
        const double pi2 = PI_TIMES_2;
        const float y = f(r(r(nextRandom() * pi2) * kTwoPowMinus31));
        const float x = f(r(r(nextRandom() * pi2) * kTwoPowMinus31));
        const float z = f(r(r(nextRandom() * pi2) * kTwoPowMinus31));
        return Vector(x, y, z);
    }

    // the rotation speeds, rotationMin .. rotationMax; the random numbers are consumed in the order y, x, z.  The range is stored as a float.
    Vector randomRotation(float rotationMin, float rotationMax)
    {
        const X87::Rounder r;
        const float range = f(r(static_cast<double>(rotationMax) - rotationMin));
        const float y = f(r(r(r(nextRandom() * range) * kTwoPowMinus31) + rotationMin));
        const float x = f(r(r(r(nextRandom() * range) * kTwoPowMinus31) + rotationMin));
        const float z = f(r(r(r(nextRandom() * range) * kTwoPowMinus31) + rotationMin));
        return Vector(x, y, z);
    }

    // scale = ((r * (scaleMax - scaleMin)) * 2^-31) + scaleMin ; the difference stays in a register
    float randomScale(float scaleMin, float scaleMax)
    {
        const X87::Rounder r;
        const double n = nextRandom();
        const double range = r(static_cast<double>(scaleMax) - scaleMin);
        return f(r(r(r(n * range) * kTwoPowMinus31) + scaleMin));
    }

    // template selection: walk the weights while the running sum (kept in a register) is below the random number
    uint32_t selectTemplate(const TemplateWeights &weights)
    {
        const X87::Rounder r;
        const float randomNum = randomUnit();
        if (weights.empty())
            return 0;   // the original reads an empty vector here
        size_t i = 0;
        double sum = weights[0].second;
        while (sum < randomNum)
        {
            if (i == weights.size())
                break;
            if (i + 1 == weights.size())
            {
                // the original adds the likelihood of the element behind the last one (out of bounds) and then stops on the end iterator;
                // the crc it returns is that of the end element (unspecified).  The last real element is used.
                return weights[i].first;
            }
            sum = r(sum + weights[i + 1].second);
            ++i;
        }
        return weights[i].first;
    }

    // cross product with the products / difference rounded like the x87 code, stored as floats
    Vector crossF(const Vector &a, const Vector &b)
    {
        const X87::Rounder r;
        auto m = [&r](float p, float q) { return r(static_cast<double>(p) * q); };
        return Vector(f(r(m(a.y, b.z) - m(a.z, b.y))), f(r(m(a.z, b.x) - m(a.x, b.z))), f(r(m(a.x, b.y) - m(a.y, b.x))));
    }

    void scaleVector(Vector &v, double s)
    {
        const X87::Rounder r;
        v.x = f(r(static_cast<double>(v.x) * s));
        v.y = f(r(static_cast<double>(v.y) * s));
        v.z = f(r(static_cast<double>(v.z) * s));
    }

    Vector addF(const Vector &a, const Vector &b)
    {
        const X87::Rounder r;
        return Vector(f(r(static_cast<double>(a.x) + b.x)), f(r(static_cast<double>(a.y) + b.y)), f(r(static_cast<double>(a.z) + b.z)));
    }

    Vector subF(const Vector &a, const Vector &b)
    {
        const X87::Rounder r;
        return Vector(f(r(static_cast<double>(a.x) - b.x)), f(r(static_cast<double>(a.y) - b.y)), f(r(static_cast<double>(a.z) - b.z)));
    }
}

void AsteroidGenerationManager::install()
{
    s_installed = true;
    s_getRadiusFunction = nullptr;
    ExitChain::add(AsteroidGenerationManager::remove, "AsteroidGenerationManager::remove");
}

void AsteroidGenerationManager::remove()
{
    s_getRadiusFunction = nullptr;
    clearStaticFieldData();
    clearInstantiatedData();
    s_installed = false;
}

void AsteroidGenerationManager::registerGetExtentRadiusFunction(GetExtentRadiusFunction function)
{
    s_getRadiusFunction = function;
}

void AsteroidGenerationManager::clearRadiusCacheForTest()
{
    s_radiusMap.clear();
}

void AsteroidGenerationManager::loadStaticFieldDataForScene(const std::string &sceneName, bool server)
{
    if (!s_installed || hasDataForScene(sceneName))
        return;

    const std::string tableName = s_baseDir + sceneName + s_filenameExt;
    if (!IffSource::exists(tableName))
        return;

    std::set<uint32_t> seeds;
    DataTable *const table = DataTableManager::getTable(tableName, true);
    if (!table)
        return;

    // the field type is the first member of the AsteroidFieldData local that the loop re-constructs per row; its constructor does not
    // initialise it, so a "Type" other than 1 and 2 keeps the type of the previous row (for the first row an indeterminate stack value: cube here)
    AsteroidFieldData::FieldType fieldType = AsteroidFieldData::FT_cube;
    const int numRows = table->getNumRows();
    for (int row = 0; row < numRows; ++row)
    {
        AsteroidFieldData newData;
        const int type = table->getIntValue(std::string("Type"), row);
        if (type == 1)
            fieldType = AsteroidFieldData::FT_cube;
        else if (type == 2)
            fieldType = AsteroidFieldData::FT_spline;
        newData.fieldType = fieldType;

        newData.centerPosition.x = table->getFloatValue(std::string("CenterLocationX"), row);
        newData.centerPosition.y = table->getFloatValue(std::string("CenterLocationY"), row);
        newData.centerPosition.z = table->getFloatValue(std::string("CenterLocationZ"), row);
        newData.radius = table->getFloatValue(std::string("Radius"), row);
        newData.flattenDepth = table->getFloatValue(std::string("FlattenDepth"), row);
        newData.count = table->getIntValue(std::string("NumAsteroids"), row);
        newData.seed = static_cast<uint32_t>(table->getIntValue(std::string("RandomSeed"), row));
        newData.scaleMin = table->getFloatValue(std::string("ScaleMin"), row);
        newData.scaleMax = table->getFloatValue(std::string("ScaleMax"), row);
        newData.rotationMin = table->getFloatValue(std::string("RotationMin"), row);
        newData.rotationMax = table->getFloatValue(std::string("RotationMax"), row);
        const std::string fieldStyleTableName = table->getStringValue(std::string("FieldStyleTable"), row);
        const std::string radialStyleTableName = table->getStringValue(std::string("RadialStyleTable"), row);
        newData.radialCount = table->getIntValue(std::string("NumRadialAsteroids"), row);
        newData.radialLikelihoodSum = 0.0f;
        newData.maxViewableDistance = table->getFloatValue(std::string("MaxViewableDistance"), row);
        newData.viewAllDistance = table->getFloatValue(std::string("ViewAllDistance"), row);
        newData.soundEffect = table->getStringValue(std::string("SoundEffect"), row);

        newData.splineControlPoints.clear();
        if (newData.fieldType == AsteroidFieldData::FT_spline)
        {
            std::string pointsAsString(table->getStringValue(std::string("SplineControlPoints"), row));
            pointsAsString += ':';
            size_t pos = 0;
            while (pos < pointsAsString.size())
            {
                const size_t nextColon = pointsAsString.find(':', pos);
                if (nextColon == std::string::npos)
                    break;
                Vector onePoint(0.0f, 0.0f, 0.0f);
                const std::string onePointAsString(pointsAsString, pos, nextColon - pos);
                std::sscanf(onePointAsString.c_str(), "%f,%f,%f", &onePoint.x, &onePoint.y, &onePoint.z);
                newData.splineControlPoints.push_back(onePoint);
                pos = nextColon + 1;
            }
            const std::string facingAsString(table->getStringValue(std::string("FaceTowards"), row));
            std::sscanf(facingAsString.c_str(), "%f,%f,%f", &newData.faceTowards.x, &newData.faceTowards.y, &newData.faceTowards.z);
        }

        // each static field of a scene needs its own seed: a field repeating one is dropped
        if (seeds.find(newData.seed) != seeds.end())
            continue;
        seeds.insert(newData.seed);

        // a field without its style table is dropped
        if (!IffSource::exists(fieldStyleTableName))
            continue;

        DataTable *const fieldStyleTable = DataTableManager::getTable(fieldStyleTableName, true);
        if (fieldStyleTable)
        {
            const int fieldStyleNumRows = fieldStyleTable->getNumRows();
            for (int j = 0; j < fieldStyleNumRows; ++j)
            {
                uint32_t crc;
                if (!server)
                    crc = Crc::calculate(fieldStyleTable->getStringValue(std::string("SharedTemplate"), j).c_str());
                else
                    crc = Crc::calculate(fieldStyleTable->getStringValue(std::string("ServerTemplate"), j).c_str());
                const float likelihood = fieldStyleTable->getFloatValue(std::string("Likelihood"), j);
                if (likelihood > 0.0f)
                    newData.templateCrcsAndLikelihood.push_back(std::make_pair(crc, likelihood));
            }
        }

        if (!server)
        {
            DataTable *const radialStyleTable = DataTableManager::getTable(radialStyleTableName, true);
            if (radialStyleTable)
            {
                const int radialStyleNumRows = radialStyleTable->getNumRows();
                for (int j = 0; j < radialStyleNumRows; ++j)
                {
                    RadialAsteroidData rad;
                    rad.appearance = radialStyleTable->getStringValue(std::string("Appearance"), j);
                    rad.likelihood = radialStyleTable->getFloatValue(std::string("Likelihood"), j);
                    rad.scaleMin = radialStyleTable->getFloatValue(std::string("ScaleMin"), j);
                    rad.scaleMax = radialStyleTable->getFloatValue(std::string("ScaleMax"), j);
                    rad.spawnRange = radialStyleTable->getFloatValue(std::string("SpawnRange"), j);
                    rad.deleteRange = radialStyleTable->getFloatValue(std::string("DeleteRange"), j);
                    rad.hitEffectName = radialStyleTable->getStringValue(std::string("HitEffect"), j);
                    newData.radialLikelihoodSum += rad.likelihood;
                    newData.radialData.push_back(rad);
                }
            }
        }

        s_staticFieldData[sceneName].push_back(newData);
    }
}

void AsteroidGenerationManager::clearStaticFieldData()
{
    for (StaticFieldData::iterator i = s_staticFieldData.begin(); i != s_staticFieldData.end(); ++i)
        i->second.clear();
}

void AsteroidGenerationManager::clearInstantiatedData()
{
    if (!s_installed)
        return;

    std::vector<Sphere *> spheres;
    s_collisionSphereTree.dumpSphereTreeObjects(spheres);
    for (size_t i = 0; i < spheres.size(); ++i)
        delete spheres[i];

    for (size_t i = 0; i < s_objectsInSphereTree.size(); ++i)
    {
        SpatialSubdivisionHandle *handle = s_objectsInSphereTree[i];
        if (handle)
            s_collisionSphereTree.removeObject(handle);
    }
    s_objectsInSphereTree.clear();
}

std::vector<AsteroidGenerationManager::AsteroidFieldData> &AsteroidGenerationManager::getDataForScene(const std::string &sceneName)
{
    return s_staticFieldData[sceneName];
}

bool AsteroidGenerationManager::hasDataForScene(const std::string &sceneName)
{
    return s_staticFieldData.find(sceneName) != s_staticFieldData.end();
}

bool AsteroidGenerationManager::generateField(const AsteroidFieldData &fieldData, std::vector<AsteroidData> &result)
{
    if (!s_installed)
        return false;
    if (fieldData.rotationMin > fieldData.rotationMax)
        return false;
    if (fieldData.scaleMin > fieldData.scaleMax)
        return false;

    clearInstantiatedData();

    // normalise the likelihoods: sum kept in a register, reciprocal stored as a float, each weight float(reciprocal * likelihood)
    const X87::Rounder r;
    TemplateWeights weighted;
    double sum = 0.0;
    for (size_t i = 0; i < fieldData.templateCrcsAndLikelihood.size(); ++i)
        sum = r(sum + fieldData.templateCrcsAndLikelihood[i].second);
    if (!fieldData.templateCrcsAndLikelihood.empty())
    {
        if (sum <= 0.0)   // an unordered (NaN) sum is kept, as in the original's x87 compare
            sum = 1.0;
        const float reciprocal = f(r(1.0 / sum));
        for (size_t i = 0; i < fieldData.templateCrcsAndLikelihood.size(); ++i)
            weighted.push_back(std::make_pair(fieldData.templateCrcsAndLikelihood[i].first, f(r(static_cast<double>(reciprocal) * fieldData.templateCrcsAndLikelihood[i].second))));
    }

    s_randomGenerator.setSeed(fieldData.seed);   // idnum = -seed, iy = 0

    WaveForm3D *splineWaveform = nullptr;
    if (fieldData.fieldType == AsteroidFieldData::FT_spline)
    {
        splineWaveform = new WaveForm3D;
        const size_t numPoints = fieldData.splineControlPoints.size();
        // float(index) / float(numPoints - 1)
        const float denominator = static_cast<float>(static_cast<int>(numPoints) - 1);
        for (size_t i = 0; i < numPoints; ++i)
            splineWaveform->insert(f(r(static_cast<double>(static_cast<uint32_t>(i)) / denominator)), fieldData.splineControlPoints[i]);
    }

    result.clear();

    for (int i2 = 0; i2 < fieldData.count; ++i2)
    {
        AsteroidData newAsteroid;
        Sphere *s = nullptr;
        std::vector<Sphere *> collisionResult;
        for (;;)
        {
            collisionResult.clear();
            if (fieldData.fieldType == AsteroidFieldData::FT_cube)
                newAsteroid = generateAsteroidDataCube(fieldData.centerPosition, fieldData.radius, fieldData.scaleMin, fieldData.scaleMax, fieldData.rotationMin, fieldData.rotationMax, weighted);
            else if (fieldData.fieldType == AsteroidFieldData::FT_spline)
                newAsteroid = generateAsteroidDataSpline(*splineWaveform, fieldData.radius, fieldData.flattenDepth, fieldData.faceTowards, fieldData.scaleMin, fieldData.scaleMax,
                                                         fieldData.rotationMin, fieldData.rotationMax, weighted);

            s = new Sphere;
            s->setCenter(newAsteroid.position);
            s->setRadius(1.0f);
            if (s_getRadiusFunction)
            {
                std::map<uint32_t, float>::const_iterator it = s_radiusMap.find(newAsteroid.templateCrc);
                if (it == s_radiusMap.end())
                    it = s_radiusMap.insert(std::make_pair(newAsteroid.templateCrc, s_getRadiusFunction(newAsteroid.templateCrc))).first;
                s->setRadius(f(r(static_cast<double>(newAsteroid.scale) * it->second)));
            }
            s_collisionSphereTree.findInRange(newAsteroid.position, s->getRadius(), collisionResult);
            if (collisionResult.empty())
                break;
            delete s;
            s = nullptr;
        }

        SpatialSubdivisionHandle *handle = s_collisionSphereTree.addObject(s);
        if (handle)
            s_objectsInSphereTree.push_back(handle);
        result.push_back(newAsteroid);
    }

    delete splineWaveform;
    return true;
}

AsteroidGenerationManager::AsteroidData AsteroidGenerationManager::generateAsteroidDataCube(const Vector &centerPosition, float radius, float scaleMin, float scaleMax,
                                                                                            float rotationMin, float rotationMax, const TemplateWeights &weighted)
{
    const X87::Rounder r;
    AsteroidData a;
    // position: ((r * 2^-30) - 1) * radius + center
    a.position.x = f(r(r(r(r(nextRandom() * kTwoPowMinus30) - 1.0) * radius) + centerPosition.x));
    a.position.y = f(r(r(r(r(nextRandom() * kTwoPowMinus30) - 1.0) * radius) + centerPosition.y));
    a.position.z = f(r(r(r(r(nextRandom() * kTwoPowMinus30) - 1.0) * radius) + centerPosition.z));
    a.orientation = randomOrientation();
    a.rotationVector = randomRotation(rotationMin, rotationMax);
    a.scale = randomScale(scaleMin, scaleMax);
    a.templateCrc = selectTemplate(weighted);
    return a;
}

AsteroidGenerationManager::AsteroidData AsteroidGenerationManager::generateAsteroidDataSpline(WaveForm3D &waveform, float radius, float flattenDepth, const Vector &faceTowards,
                                                                                              float scaleMin, float scaleMax, float rotationMin, float rotationMax,
                                                                                              const TemplateWeights &weighted)
{
    const X87::Rounder r;
    const double tReg = r(nextRandom() * kTwoPowMinus31);
    const float t = f(tReg);
    const float t2 = (tReg < 0.8999999761581421) ? f(r(static_cast<double>(t) + 0.10000000149011612)) : f(r(static_cast<double>(t) - 0.10000000149011612));

    Vector wavePoint(0.0f, 0.0f, 0.0f);
    waveform.getValue(t, wavePoint, true);
    Vector wavePoint2(0.0f, 0.0f, 0.0f);
    waveform.getValue(t2, wavePoint2, true);
    const Vector alongSpline = subF(wavePoint2, wavePoint);

    AsteroidData a;
    if (flattenDepth < 0.0f)
    {
        // standard field: the cross section is a square
        Vector planeX = Vector::perpendicular(alongSpline);
        Vector planeY = crossF(planeX, alongSpline);
        planeX.normalize();
        planeY.normalize();
        const float lo = -radius;
        scaleVector(planeX, r(r(r(nextRandom() * r(static_cast<double>(radius) - lo)) * kTwoPowMinus31) + lo));
        scaleVector(planeY, r(r(r(nextRandom() * r(static_cast<double>(radius) - lo)) * kTwoPowMinus31) + lo));
        a.position = addF(addF(planeX, wavePoint), planeY);
    }
    else
    {
        // ribbon shaped field: the cross section is a rectangle
        Vector planeX = subF(wavePoint, faceTowards);
        if (!planeX.normalize())
            UtilityDiag::fatal("Data bug:  Asteroid field specified facing towards point (%f,%f,%f), which is in (or very close to) the field itself.",
                               static_cast<double>(faceTowards.x), static_cast<double>(faceTowards.y), static_cast<double>(faceTowards.z));
        Vector planeY = crossF(planeX, alongSpline);
        planeY.normalize();
        const float loDepth = -flattenDepth;
        scaleVector(planeX, r(r(r(nextRandom() * r(static_cast<double>(flattenDepth) - loDepth)) * kTwoPowMinus31) + loDepth));
        const float loRadius = -radius;
        scaleVector(planeY, r(r(r(nextRandom() * r(static_cast<double>(radius) - loRadius)) * kTwoPowMinus31) + loRadius));
        a.position = addF(addF(planeX, wavePoint), planeY);
    }

    a.orientation = randomOrientation();
    a.rotationVector = randomRotation(rotationMin, rotationMax);
    a.scale = randomScale(scaleMin, scaleMax);
    a.templateCrc = selectTemplate(weighted);
    return a;
}
