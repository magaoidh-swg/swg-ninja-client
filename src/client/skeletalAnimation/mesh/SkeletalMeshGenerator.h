// SkeletalMeshGenerator.h -- the per-instance MeshGenerator of a SkeletalMeshGeneratorTemplate: owns the blend values read from CustomizationData.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_MESH_SKELETALMESHGENERATOR_H
#define SWG_CLIENT_SKELETALANIMATION_MESH_SKELETALMESHGENERATOR_H

#include "MeshGeneratorTemplate.h"
#include "SkeletalMeshGeneratorTemplate.h"

#include <vector>

class SkeletalMeshGenerator : public MeshGenerator
{
    friend class SkeletalMeshGeneratorTemplate;
public:
    static void install();
    static void remove();
    static bool isInstalled();

    virtual int  getOcclusionLayer() const;
    virtual void applySkeletonModifications(SkeletonHardpointSink &skeleton) const;
    virtual void addShaderPrimitives(int lodIndex, CustomizationDataAccess *customizationData, const TransformNameMap &transformNameMap,
                                     const OcclusionZoneSet &zonesCurrentlyOccluded, OcclusionZoneSet &zonesOccludedByThisLayer,
                                     MeshShaderPrimitiveSink &sink) const;
    virtual void setCustomizationData(CustomizationDataAccess *customizationData);
    virtual void addCustomizationVariables(CustomizationDataAccess &customizationData) const;
    virtual bool isReadyForUse() const;
    virtual Appearance *createAppearance() const;                                                   // slot 4: a tail call on the template (+4)

    int  getReferencedSkeletonTemplateCount() const;
    const CrcLowerString &getReferencedSkeletonTemplateName(int index) const;
    const std::vector<int> *getBlendValues() const { return m_blendValues; }
    const SkeletalMeshGeneratorTemplate &getSkeletalMeshGeneratorTemplate() const;

    // CustomizationDataAccess::ModificationListener
    static void handleCustomizationModificationStatic(const CustomizationDataAccess &customizationData, const void *context);

private:
    explicit SkeletalMeshGenerator(const SkeletalMeshGeneratorTemplate *meshGeneratorTemplate);
    virtual ~SkeletalMeshGenerator();
    void create();
    void handleCustomizationModification(const CustomizationDataAccess &customizationData);

    SkeletalMeshGenerator();
    SkeletalMeshGenerator(const SkeletalMeshGenerator &);
    SkeletalMeshGenerator &operator=(const SkeletalMeshGenerator &);

    CustomizationDataAccess *m_customizationData;      // +0x10
    std::vector<int>        *m_blendValues;            // +0x14
};

#endif
