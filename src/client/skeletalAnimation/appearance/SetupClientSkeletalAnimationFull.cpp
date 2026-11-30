// SetupClientSkeletalAnimationFull.cpp -- see SetupClientSkeletalAnimationFull.h.
#include "SetupClientSkeletalAnimationFull.h"

#include "CharacterLodManager.h"
#include "CompositeMesh.h"
#include "ConfigClientSkeletalAnimation.h"
#include "FullGeometrySkeletalAppearanceBatchRenderer.h"
#include "MeshGeneratorTemplate.h"
#include "OcclusionZoneSet.h"
#include "OwnerProxyShader.h"
#include "SetupAnimationControllers.h"
#include "SetupClientSkeletalAnimation.h"
#include "SetupStateGraph.h"
#include "SkeletalAppearance2.h"
#include "SkeletalAppearanceTemplate.h"
#include "SkeletalMeshGenerator.h"
#include "SkeletalMeshGeneratorTemplate.h"
#include "Skeleton.h"
#include "SoftwareBlendSkeletalShaderPrimitive.h"

namespace
{
    bool s_installed = false;
}

void SetupClientSkeletalAnimationFull::install(const Data &data)
{
    // the configuration first: the data layer reads the animation reference limit from it
    ConfigClientSkeletalAnimation::install(data.config, data.memoryClass);

    // the state graph before the controllers: the held item / posture mappers of the controller layer create state name ids
    SetupStateGraph::install();

    SetupClientSkeletalAnimation::Data skeletalData;                                    // the skeleton / animation templates and the animation variants
    skeletalData.allowLod0Skipping = data.allowLod0Skipping;
    skeletalData.config = data.config;
    SetupClientSkeletalAnimation::install(skeletalData);
    Skeleton::install();

    SetupAnimationControllers::Data controllerData;
    controllerData.config = data.config;
    controllerData.memoryClass = data.memoryClass;
    controllerData.installConfiguration = false;                                        // done above
    SetupAnimationControllers::install(controllerData);

    OcclusionZoneSet::install();
    CompositeMesh::install();
    SkeletalAppearanceTemplate::install();
    SkeletalAppearance2::install();
    SoftwareBlendSkeletalShaderPrimitive::install();
    SoftwareBlendSkeletalShaderPrimitive::configureGpuSkinning(data.config);            // improvement: [ClientImprovements] gpuSkinning
    SkeletalAppearance2::configureFastAppearances(data.config);                         // improvement: [ClientImprovements] fastAppearances
    MeshGeneratorTemplateList::install();
    SkeletalMeshGenerator::install();
    SkeletalMeshGeneratorTemplate::install();
    LodMeshGeneratorTemplate::install(data.allowLod0Skipping, data.config);
    OwnerProxyShaderTemplate::install();
    OwnerProxyShader::install(data.ownerProxyStitchedSkinInheritsFromSelf);
    FullGeometrySkeletalAppearanceBatchRenderer::install();                             // used when disableBatcher is off
    FullGeometrySkeletalAppearanceBatchRenderer::configureGpuBatchSkinning(data.config); // improvement: [ClientImprovements] gpuBatchSkinning
    CharacterLodManager::install();
    s_installed = true;
}

bool SetupClientSkeletalAnimationFull::isInstalled() { return s_installed; }
