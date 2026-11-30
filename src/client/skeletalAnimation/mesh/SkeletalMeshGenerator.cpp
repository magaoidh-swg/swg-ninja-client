// SkeletalMeshGenerator.cpp -- see SkeletalMeshGenerator.h.
#include "SkeletalMeshGenerator.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "clientGraphics/ConfigClientGraphics.h"

namespace
{
    bool s_installed = false;
}

void SkeletalMeshGenerator::install()
{
    if (s_installed)
        return;
    s_installed = true;
    ExitChain::add(SkeletalMeshGenerator::remove, "SkeletalMeshGenerator");
}

void SkeletalMeshGenerator::remove() { s_installed = false; }
bool SkeletalMeshGenerator::isInstalled() { return s_installed; }

const SkeletalMeshGeneratorTemplate &SkeletalMeshGenerator::getSkeletalMeshGeneratorTemplate() const
{
    return static_cast<const SkeletalMeshGeneratorTemplate &>(getMeshGeneratorTemplate());
}

// fetches the template (MeshGenerator ctor); creates the blend value storage when the template is already loaded
SkeletalMeshGenerator::SkeletalMeshGenerator(const SkeletalMeshGeneratorTemplate *meshGeneratorTemplate)
    : MeshGenerator(meshGeneratorTemplate), m_customizationData(nullptr), m_blendValues(nullptr)
{
    if (meshGeneratorTemplate->isLoaded())
        create();
}

SkeletalMeshGenerator::~SkeletalMeshGenerator()
{
    const SkeletalMeshGeneratorTemplate &mgTemplate = getSkeletalMeshGeneratorTemplate();
    if (!mgTemplate.isLoaded())
        mgTemplate.removeAsynchronouslyLoadedMeshGenerator(this);
    delete m_blendValues;
    if (m_customizationData)
    {
        m_customizationData->deregisterModificationListener(handleCustomizationModificationStatic, this);
        m_customizationData->release();
        m_customizationData = nullptr;
    }
}

// blendValues = vector<int>(blendVariableCount) (zero filled), then reads the current customization values
void SkeletalMeshGenerator::create()
{
    const int blendVariableCount = getSkeletalMeshGeneratorTemplate().getBlendVariableCount();
    if (blendVariableCount > 0)
        m_blendValues = new std::vector<int>(static_cast<size_t>(blendVariableCount), 0);
    if (m_customizationData)
        handleCustomizationModification(*m_customizationData);
}

int SkeletalMeshGenerator::getOcclusionLayer() const { return getSkeletalMeshGeneratorTemplate().getOcclusionLayer(); }

void SkeletalMeshGenerator::applySkeletonModifications(SkeletonHardpointSink &skeleton) const
{
    getSkeletalMeshGeneratorTemplate().applySkeletonModifications(m_blendValues, skeleton);
}

void SkeletalMeshGenerator::addShaderPrimitives(int lodIndex, CustomizationDataAccess *customizationData, const TransformNameMap &transformNameMap,
                                                const OcclusionZoneSet &zonesCurrentlyOccluded, OcclusionZoneSet &zonesOccludedByThisLayer,
                                                MeshShaderPrimitiveSink &sink) const
{
    getSkeletalMeshGeneratorTemplate().addShaderPrimitives(lodIndex, customizationData, m_blendValues, transformNameMap, zonesCurrentlyOccluded, zonesOccludedByThisLayer, sink);
}

void SkeletalMeshGenerator::setCustomizationData(CustomizationDataAccess *customizationData)
{
    if (customizationData == m_customizationData)
        return;
    if (m_customizationData)
    {
        m_customizationData->deregisterModificationListener(handleCustomizationModificationStatic, this);
        m_customizationData->release();
    }
    m_customizationData = customizationData;
    if (m_customizationData)
    {
        m_customizationData->registerModificationListener(handleCustomizationModificationStatic, this);
        handleCustomizationModification(*m_customizationData);
        m_customizationData->fetch();
    }
}

void SkeletalMeshGenerator::addCustomizationVariables(CustomizationDataAccess &customizationData) const
{
    getSkeletalMeshGeneratorTemplate().addCustomizationVariables(customizationData);
}

bool SkeletalMeshGenerator::isReadyForUse() const { return getSkeletalMeshGeneratorTemplate().isLoaded(); }

Appearance *SkeletalMeshGenerator::createAppearance() const { return getSkeletalMeshGeneratorTemplate().createAppearance(); }

int SkeletalMeshGenerator::getReferencedSkeletonTemplateCount() const { return getSkeletalMeshGeneratorTemplate().getReferencedSkeletonTemplateCount(); }

const CrcLowerString &SkeletalMeshGenerator::getReferencedSkeletonTemplateName(int index) const
{
    return getSkeletalMeshGeneratorTemplate().getReferencedSkeletonTemplateName(index);
}

void SkeletalMeshGenerator::handleCustomizationModificationStatic(const CustomizationDataAccess &customizationData, const void *context)
{
    const_cast<SkeletalMeshGenerator *>(static_cast<const SkeletalMeshGenerator *>(context))->handleCustomizationModification(customizationData);
}

void SkeletalMeshGenerator::handleCustomizationModification(const CustomizationDataAccess &customizationData)
{
    if (!m_blendValues)
        return;
    const SkeletalMeshGeneratorTemplate &mgTemplate = getSkeletalMeshGeneratorTemplate();
    bool modified = false;
    const int variableCount = mgTemplate.getBlendVariableCount();
    for (int i = 0; i < variableCount; ++i)
    {
        const std::string &variableName = mgTemplate.getBlendVariableName(i);
        int newValue = 0;
        if (!customizationData.findRangedIntVariable(variableName, &newValue))
        {
            if (ConfigClientGraphics::getLogBadCustomizationData())
                Warning("SkeletalMeshGenerator [%s]: no customization data variable for mesh blend variable [%s].", mgTemplate.getName().getString(), variableName.c_str());
            continue;
        }
        int &localVariable = (*m_blendValues)[static_cast<size_t>(i)];
        if (localVariable != newValue)
        {
            localVariable = newValue;
            modified = true;
        }
    }
    if (modified)
        signalModified();
}
