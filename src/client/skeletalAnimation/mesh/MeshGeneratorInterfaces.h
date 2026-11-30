// MeshGeneratorInterfaces.h -- seams between the mesh generators and the classes of other libraries.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_MESH_MESHGENERATORINTERFACES_H
#define SWG_CLIENT_SKELETALANIMATION_MESH_MESHGENERATORINTERFACES_H

#include "CrcStrings.h"
#include "Transform.h"

#include <string>

class MeshConstructionHelper;

// Skeleton::addHardpoint (the only Skeleton member SkeletalMeshGeneratorTemplate::applySkeletonModifications uses).
class SkeletonHardpointSink
{
public:
    virtual ~SkeletonHardpointSink() {}
    virtual void addHardpoint(const CrcLowerString &hardpointName, const CrcLowerString &parentName, const Transform &hardpointToParent) = 0;
};

// The slice of CustomizationData used by SkeletalMeshGenerator (handleCustomizationModification, setCustomizationData) and by
// SkeletalMeshGeneratorTemplate::addCustomizationVariables.
class CustomizationDataAccess
{
public:
    typedef void (*ModificationListener)(const CustomizationDataAccess &customizationData, const void *context);

    virtual ~CustomizationDataAccess() {}
    // CustomizationData::findConstVariable(name) cast to RangedIntCustomizationVariable: true and the current value when it exists.
    virtual bool findRangedIntVariable(const std::string &variablePathName, int *value) const = 0;
    // customizationData.addVariableTakeOwnership(name, new BasicRangedIntCustomizationVariable(value, minimum, maximumExclusive))
    virtual void addRangedIntVariable(const std::string &variablePathName, int value, int minimumValue, int maximumValueExclusive) = 0;
    virtual bool hasVariable(const std::string &variablePathName) const = 0;
    virtual void registerModificationListener(ModificationListener listener, const void *context) = 0;
    virtual void deregisterModificationListener(ModificationListener listener, const void *context) = 0;
    virtual void fetch() = 0;                                                                              // ++reference count
    virtual void release() = 0;
};

// Receives the geometry of one generator for one LOD (SkeletalMeshGeneratorTemplate::addShaderPrimitives).  `mesh` is the shared
// MeshConstructionHelper, valid only for the duration of the call (it is cleared afterwards): the owner builds one SoftwareBlendSkeletalShaderPrimitive per
// shader index (SoftwareBlendMesh::build below) and wires the texture renderers (mesh.getTextureRendererCount() ...).
class MeshShaderPrimitiveSink
{
public:
    virtual ~MeshShaderPrimitiveSink() {}
    virtual void addShaderPrimitives(int lodIndex, CustomizationDataAccess *customizationData, const MeshConstructionHelper &mesh) = 0;
};

#endif
