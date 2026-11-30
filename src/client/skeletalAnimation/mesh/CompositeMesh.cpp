// CompositeMesh.cpp -- see CompositeMesh.h.
#include "CompositeMesh.h"
#include "ExitChain.h"
#include "Log.h"
#include "MeshConstructionHelper.h"
#include "MeshGeneratorInterfaces.h"
#include "OcclusionZoneSet.h"
#include "SkeletalAnimationCommon.h"

namespace
{
    bool                    s_installed = false;
    MeshConstructionHelper *s_meshConstructionHelper = nullptr;
    int                     s_alwaysOcclusionZoneId = 0;
}

void CompositeMesh::install()
{
    if (s_installed)
        return;
    ExitChain::add(CompositeMesh::remove, "CompositeMesh");
    s_meshConstructionHelper = new MeshConstructionHelper();

    OcclusionZoneSet::CrcLowerStringVector names;
    names.push_back(std::shared_ptr<CrcLowerString>(new CrcLowerString("test_always")));
    OcclusionZoneSet::IntVector ids;
    OcclusionZoneSet::registerOcclusionZones(names, ids);
    s_alwaysOcclusionZoneId = ids.front();
    s_installed = true;
}

void CompositeMesh::remove()
{
    delete s_meshConstructionHelper;
    s_meshConstructionHelper = nullptr;
    s_installed = false;
}

bool CompositeMesh::isInstalled() { return s_installed; }
int  CompositeMesh::getAlwaysOcclusionZoneId() { return s_alwaysOcclusionZoneId; }

CompositeMesh::CompositeMesh() : m_meshGenerators(new std::vector<GeneratorLayer>()) {}

// the container releases every generator it still holds
CompositeMesh::~CompositeMesh()
{
    for (std::vector<GeneratorLayer>::iterator it = m_meshGenerators->begin(); it != m_meshGenerators->end(); ++it)
    {
        it->m_meshGenerator->release();
        it->m_meshGenerator = nullptr;
    }
    delete m_meshGenerators;
}

void CompositeMesh::addMeshGenerator(const MeshGenerator *meshGenerator, CustomizationDataAccess *customizationData)
{
    const int occlusionLayer = meshGenerator->getOcclusionLayer();
    // findFirstAtLayer: first entry whose layer is <= the new layer
    std::vector<GeneratorLayer>::iterator it = m_meshGenerators->begin();
    while (it != m_meshGenerators->end() && occlusionLayer < it->m_layer)
        ++it;
    GeneratorLayer entry;
    entry.m_layer = occlusionLayer;
    entry.m_meshGenerator = meshGenerator;
    entry.m_customizationData = customizationData;
    m_meshGenerators->insert(it, entry);
    meshGenerator->fetch();                                                                          // reference count + 1
}

void CompositeMesh::removeMeshGenerator(const MeshGenerator *meshGenerator)
{
    if (!meshGenerator)
    {
        Log::write("null meshGenerator arg, ignoring");
        return;
    }
    for (std::vector<GeneratorLayer>::iterator it = m_meshGenerators->begin(); it != m_meshGenerators->end(); ++it)
        if (it->m_meshGenerator == meshGenerator)
        {
            m_meshGenerators->erase(it);
            break;
        }
    meshGenerator->release();                                                                        // also when it was not found
}

void CompositeMesh::removeAllMeshGenerators()
{
    for (std::vector<GeneratorLayer>::iterator it = m_meshGenerators->begin(); it != m_meshGenerators->end(); ++it)
        it->m_meshGenerator->release();
    m_meshGenerators->clear();
}

int CompositeMesh::getMeshGeneratorCount() const { return static_cast<int>(m_meshGenerators->size()); }

void CompositeMesh::getMeshGenerator(int index, int *layer, const MeshGenerator **meshGenerator) const
{
    const GeneratorLayer &entry = (*m_meshGenerators)[static_cast<size_t>(index)];
    *layer = entry.m_layer;
    *meshGenerator = entry.m_meshGenerator;
}

void CompositeMesh::applySkeletonModifications(SkeletonHardpointSink &skeleton) const
{
    for (std::vector<GeneratorLayer>::const_iterator it = m_meshGenerators->begin(); it != m_meshGenerators->end(); ++it)
        it->m_meshGenerator->applySkeletonModifications(skeleton);
}

void CompositeMesh::addShaderPrimitives(int lodIndex, const TransformNameMap &transformNameMap, MeshShaderPrimitiveSink &sink) const
{
    if (m_meshGenerators->empty())
        return;
    OcclusionZoneSet zonesCurrentlyOccluded;
    zonesCurrentlyOccluded.addZone(s_alwaysOcclusionZoneId);
    OcclusionZoneSet zonesOccludedByThisLayer;

    std::vector<GeneratorLayer>::const_iterator it = m_meshGenerators->begin();
    while (it != m_meshGenerators->end())
    {
        it->m_meshGenerator->addShaderPrimitives(lodIndex, it->m_customizationData, transformNameMap, zonesCurrentlyOccluded, zonesOccludedByThisLayer, sink);
        const int currentLayer = it->m_layer;
        ++it;
        if (it == m_meshGenerators->end())
            break;
        if (it->m_layer != currentLayer)
        {
            zonesCurrentlyOccluded.insertSet(zonesOccludedByThisLayer);
            zonesOccludedByThisLayer.clear();
        }
    }
}
