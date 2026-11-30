// CompositeMesh.h -- the layered list of MeshGenerators of one SkeletalAppearance2 (outermost layer first).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_MESH_COMPOSITEMESH_H
#define SWG_CLIENT_SKELETALANIMATION_MESH_COMPOSITEMESH_H

#include "MeshGeneratorTemplate.h"

class CompositeMesh
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static int  getAlwaysOcclusionZoneId();

    CompositeMesh();
    ~CompositeMesh();

    // The generator is fetched (reference count + 1); layers are ordered highest to lowest, a new generator goes BEFORE the first one at or below its layer.
    void addMeshGenerator(const MeshGenerator *meshGenerator, CustomizationDataAccess *customizationData);
    // Erases the first entry of this generator (when found) and releases it; a null generator logs and returns (release build).
    void removeMeshGenerator(const MeshGenerator *meshGenerator);
    void removeAllMeshGenerators();
    int  getMeshGeneratorCount() const;
    void getMeshGenerator(int index, int *layer, const MeshGenerator **meshGenerator) const;

    void applySkeletonModifications(SkeletonHardpointSink &skeleton) const;
    // Walks outside in; the zones fully occluded by one layer are merged into the "currently occluded" set when the next entry has a different layer.
    void addShaderPrimitives(int lodIndex, const TransformNameMap &transformNameMap, MeshShaderPrimitiveSink &sink) const;

private:
    struct GeneratorLayer
    {
        int                      m_layer;
        const MeshGenerator     *m_meshGenerator;
        CustomizationDataAccess *m_customizationData;
    };
    CompositeMesh(const CompositeMesh &);
    CompositeMesh &operator=(const CompositeMesh &);

    std::vector<GeneratorLayer> *m_meshGenerators;     // +0
};

#endif
