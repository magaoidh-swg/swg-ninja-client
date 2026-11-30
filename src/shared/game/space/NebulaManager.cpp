// NebulaManager.cpp -- see NebulaManager.h.
#include "NebulaManager.h"

#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "Nebula.h"
#include "SphereTree.h"
#include "UtilityDiag.h"
#include "X87Precision.h"

#include <cstring>
#include <map>

namespace
{
    typedef NebulaManager::NebulaVector NebulaVector;
    typedef std::map<int, const Nebula *> NebulaMap;
    typedef std::map<std::string, NebulaVector> NebulasByScene;

    // NebulaManagerNamespace::NebulaSphereAccessor (RTTI): getExtent returns the sphere of the nebula
    class NebulaSphereAccessor : public BaseSphereTreeAccessor<const Nebula *, NebulaSphereAccessor>
    {
    public:
        static Sphere getExtent(const Nebula *nebula) { return nebula->getSphere(); }
    };
    typedef SphereTree<const Nebula *, NebulaSphereAccessor> NebulaSphereTree;

    NebulasByScene s_nebulasByScene;                              // the vectors OWN the nebulas
    NebulaMap s_nebulaMap;
    NebulaSphereTree *s_collisionSphereTree = nullptr;
    std::string s_currentSceneId;
    NebulaManager::ImplementationClearFunction s_clearFunction = nullptr;

    // nebula data table columns (datatables/space/nebula/<scene>.iff)
    enum DatatableColumns
    {
        DC_name,
        DC_x,
        DC_y,
        DC_z,
        DC_radius,
        DC_density,
        DC_facingPercent,
        DC_facingA,
        DC_facingR,
        DC_facingG,
        DC_facingB,
        DC_facingRampA,
        DC_facingRampR,
        DC_facingRampG,
        DC_facingRampB,
        DC_orientedA,
        DC_orientedR,
        DC_orientedG,
        DC_orientedB,
        DC_orientedRampA,
        DC_orientedRampR,
        DC_orientedRampG,
        DC_orientedRampB,
        DC_ambientSound,
        DC_ambientSoundVolume,
        DC_cameraJitterAngle,
        DC_effectReactor,
        DC_effectEngine,
        DC_effectShields,
        DC_lightningFrequency,
        DC_lightningDurationMax,
        DC_lightningDamageMin,
        DC_lightningDamageMax,
        DC_lightningAppearance,
        DC_lightningA,
        DC_lightningR,
        DC_lightningG,
        DC_lightningB,
        DC_lightningRampA,
        DC_lightningRampR,
        DC_lightningRampG,
        DC_lightningRampB,
        DC_lightningSound,
        DC_lightningSoundLoop,
        DC_lightningHitEffectClient,
        DC_lightningHitEffectServer,
        DC_environmentalDamageFrequency,
        DC_environmentalDamage,
        DC_environmentalDamageEffect,
        DC_shaderIndex
    };

    void deleteNebulas(NebulaVector &nebulaVector)   // the PointerDeleter loops of remove / clear
    {
        for (NebulaVector::iterator i = nebulaVector.begin(); i != nebulaVector.end(); ++i)
            delete *i;
        nebulaVector.clear();
    }

    // (float)(degrees * 3.1415927 * 0.0055555557) evaluated on the x87 (fld / fmul pi / fmul 1/180 / fstp)
    float degreesToRadians(float degrees)
    {
        const X87::Rounder r;
        return static_cast<float>(r(r(static_cast<double>(degrees) * 3.1415927f) * 0.0055555557f));
    }
}

void NebulaManager::install()
{
    ExitChain::add(NebulaManager::remove, "NebulaManager::remove");
}

void NebulaManager::remove()
{
    clear();
    for (NebulasByScene::iterator i = s_nebulasByScene.begin(); i != s_nebulasByScene.end(); ++i)
        deleteNebulas(i->second);
    s_nebulasByScene.clear();
}

void NebulaManager::setClearFunction(ImplementationClearFunction func)
{
    s_clearFunction = func;
}

void NebulaManager::clear()
{
    // remove the nebulas from the collision sphere tree and delete the tree
    if (s_collisionSphereTree)
    {
        for (NebulaMap::iterator i = s_nebulaMap.begin(); i != s_nebulaMap.end(); ++i)
            s_collisionSphereTree->removeObject(i->second->getSpatialSubdivisionHandle());
    }
    s_nebulaMap.clear();
    delete s_collisionSphereTree;
    s_collisionSphereTree = nullptr;

    // delete the nebulas of the current scene
    NebulasByScene::iterator it = s_nebulasByScene.find(s_currentSceneId);
    if (it != s_nebulasByScene.end())
        deleteNebulas(it->second);

    s_currentSceneId.clear();

    if (s_clearFunction)
        s_clearFunction();
}

void NebulaManager::loadSceneData(const std::string &sceneId)
{
    if (sceneId.empty() || std::strncmp(sceneId.c_str(), "space_", 6) != 0 || hasSceneData(sceneId))
        return;

    const std::string filename = "datatables/space/nebula/" + sceneId + ".iff";
    DataTable *const dt = DataTableManager::getTable(filename, true);
    if (!dt)
    {
        UtilityDiag::warning("NebulaManager no such datatable [%s]", filename.c_str());
        return;
    }

    float styleWeightings[Nebula::ms_numStyleWeightings];
    std::memset(styleWeightings, 0, sizeof(styleWeightings));

    const int numRows = dt->getNumRows();
    for (int row = 0; row < numRows; ++row)
    {
        Nebula *const nebula = new Nebula(row + 1, dt->getStringValue(DC_name, row));
        const float x = dt->getFloatValue(DC_x, row);
        const float y = dt->getFloatValue(DC_y, row);
        const float z = dt->getFloatValue(DC_z, row);
        nebula->setExtent(Vector(x, y, z), dt->getFloatValue(DC_radius, row));
        nebula->setDensity(dt->getFloatValue(DC_density, row));

        const VectorArgb colorFacing(dt->getFloatValue(DC_facingA, row), dt->getFloatValue(DC_facingR, row), dt->getFloatValue(DC_facingG, row), dt->getFloatValue(DC_facingB, row));
        const VectorArgb colorRampFacing(dt->getFloatValue(DC_facingRampA, row), dt->getFloatValue(DC_facingRampR, row), dt->getFloatValue(DC_facingRampG, row), dt->getFloatValue(DC_facingRampB, row));
        const VectorArgb colorOriented(dt->getFloatValue(DC_orientedA, row), dt->getFloatValue(DC_orientedR, row), dt->getFloatValue(DC_orientedG, row), dt->getFloatValue(DC_orientedB, row));
        const VectorArgb colorRampOriented(dt->getFloatValue(DC_orientedRampA, row), dt->getFloatValue(DC_orientedRampR, row), dt->getFloatValue(DC_orientedRampG, row), dt->getFloatValue(DC_orientedRampB, row));
        nebula->setColor(colorFacing, colorRampFacing, colorOriented, colorRampOriented);

        const std::string &ambientSound = dt->getStringValue(DC_ambientSound, row);
        nebula->setAmbientSound(ambientSound, dt->getFloatValue(DC_ambientSoundVolume, row));
        nebula->setCameraJitterAngle(degreesToRadians(dt->getFloatValue(DC_cameraJitterAngle, row)));
        const float effectReactor = dt->getFloatValue(DC_effectReactor, row);
        const float effectEngine = dt->getFloatValue(DC_effectEngine, row);
        const float effectShields = dt->getFloatValue(DC_effectShields, row);
        nebula->setShipEffects(effectReactor, effectEngine, effectShields);

        const VectorArgb colorLightning(dt->getFloatValue(DC_lightningA, row), dt->getFloatValue(DC_lightningR, row), dt->getFloatValue(DC_lightningG, row), dt->getFloatValue(DC_lightningB, row));
        const VectorArgb colorRampLightning(dt->getFloatValue(DC_lightningRampA, row), dt->getFloatValue(DC_lightningRampR, row), dt->getFloatValue(DC_lightningRampG, row), dt->getFloatValue(DC_lightningRampB, row));
        const float lightningFrequency = dt->getFloatValue(DC_lightningFrequency, row);
        const float lightningDurationMax = dt->getFloatValue(DC_lightningDurationMax, row);
        nebula->setLightningEffects(lightningFrequency, lightningDurationMax, dt->getStringValue(DC_lightningAppearance, row), colorLightning, colorRampLightning,
                                    dt->getStringValue(DC_lightningSound, row), dt->getStringValue(DC_lightningSoundLoop, row),
                                    dt->getStringValue(DC_lightningHitEffectClient, row), dt->getStringValue(DC_lightningHitEffectServer, row));
        const float lightningDamageMin = dt->getFloatValue(DC_lightningDamageMin, row);
        const float lightningDamageMax = dt->getFloatValue(DC_lightningDamageMax, row);
        nebula->setLightningDamage(lightningDamageMin, lightningDamageMax);
        const float environmentalDamageFrequency = dt->getFloatValue(DC_environmentalDamageFrequency, row);
        const float environmentalDamage = dt->getFloatValue(DC_environmentalDamage, row);
        nebula->setEnvironmentalDamage(environmentalDamageFrequency, environmentalDamage, dt->getStringValue(DC_environmentalDamageEffect, row));

        const int shaderIndex = dt->getIntValue(DC_shaderIndex, row);
        const float facingPercent = dt->getFloatValue(DC_facingPercent, row);
        nebula->setShaderInfo(shaderIndex, styleWeightings, facingPercent);

        s_nebulasByScene[sceneId].push_back(nebula);
    }

    DataTableManager::close(filename);
}

bool NebulaManager::hasSceneData(const std::string &sceneId)
{
    NebulasByScene::const_iterator i = s_nebulasByScene.find(sceneId);
    if (i != s_nebulasByScene.end())
        return !i->second.empty();
    return false;
}

void NebulaManager::loadScene(const std::string &sceneId)
{
    clear();
    s_collisionSphereTree = new NebulaSphereTree;
    loadSceneData(sceneId);

    NebulasByScene::iterator i = s_nebulasByScene.find(sceneId);
    if (i != s_nebulasByScene.end())
    {
        s_currentSceneId = sceneId;
        NebulaVector &current = i->second;
        for (NebulaVector::iterator j = current.begin(); j != current.end(); ++j)
            addNebula(**j);
    }
}

void NebulaManager::addNebula(const Nebula &nebula)
{
    s_nebulaMap.insert(std::make_pair(nebula.getId(), &nebula));
    nebula.setSpatialSubdivisionHandle(s_collisionSphereTree->addObject(&nebula));
}

void NebulaManager::getNebulasAtPosition(const Vector &pos, NebulaVector &nebulaVector)
{
    s_collisionSphereTree->findAtPoint(pos, nebulaVector);
}

void NebulaManager::getNebulasInSphere(const Vector &pos, float radius, NebulaVector &nebulaVector)
{
    s_collisionSphereTree->findInRange(pos, radius, nebulaVector);
}

const Nebula *NebulaManager::getClosestNebula(const Vector &pos, float maxDistance, float &outMinDistance, float &outMaxDistance)
{
    const Nebula *nebula = nullptr;
    if (s_collisionSphereTree->findClosest(pos, maxDistance, nebula, outMinDistance, outMaxDistance))
        return nebula;
    return nullptr;
}

const Nebula *NebulaManager::getNebulaById(int id)
{
    NebulaMap::const_iterator it = s_nebulaMap.find(id);
    if (it != s_nebulaMap.end())
        return it->second;
    return nullptr;
}

NebulaManager::NebulaVector &NebulaManager::getNebulaVector(const std::string &sceneId)
{
    return s_nebulasByScene[sceneId];
}

NebulaManager::NebulaVector &NebulaManager::getNebulaVector()
{
    return s_nebulasByScene[s_currentSceneId];
}
