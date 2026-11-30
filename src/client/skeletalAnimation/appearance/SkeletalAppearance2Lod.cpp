// SkeletalAppearance2Lod.cpp -- level of detail selection, the per lod mesh rebuild, extents, resource unloading and the fade of SkeletalAppearance2.
// See SkeletalAppearance2.h for the class description.
#include "SkeletalAppearance2.h"

#include "AnimationEnvironment.h"
#include "CharacterLodManager.h"
#include "ClientObjectServices.h"
#include "CompositeMesh.h"
#include "ConfigClientSkeletalAnimation.h"
#include "CustomizationDataAdapter.h"
#include "Fatal.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/RenderCpuStatistics.h"   // the breakdown (measurement only)
#include "MeshGeneratorTemplate.h"
#include "Object.h"
#include "Os.h"
#include "Random.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "SkeletalAppearance2Internal.h"
#include "SkeletalAppearanceTemplate.h"
#include "Skeleton.h"
#include "SkeletonTemplate.h"
#include "TransformAnimationResolver.h"
#include "TransformModifier.h"

#include <algorithm>
#include <cfloat>

using namespace SkeletalAppearance2Internal;

// ======================================================================================================================
// SkeletalAppearance2::SkeletonSegmentDescriptor (a skeleton template name with its attachment transform; compared by CrcString::operator<)
// ======================================================================================================================

class SkeletalAppearance2::SkeletonSegmentDescriptor
{
public:
    SkeletonSegmentDescriptor(const CrcLowerString &skeletonTemplateName, const CrcLowerString &attachmentTransformName)
        : m_skeletonTemplateName(&skeletonTemplateName), m_attachmentTransformName(&attachmentTransformName) {}
    const CrcLowerString &getSkeletonTemplateName() const { return *m_skeletonTemplateName; }
    const CrcLowerString &getAttachmentTransformName() const { return *m_attachmentTransformName; }
    bool operator<(const SkeletonSegmentDescriptor &rhs) const
    {
        if (*m_skeletonTemplateName < *rhs.m_skeletonTemplateName)
            return true;
        if (*rhs.m_skeletonTemplateName < *m_skeletonTemplateName)
            return false;
        return *m_attachmentTransformName < *rhs.m_attachmentTransformName;
    }
private:
    const CrcLowerString *m_skeletonTemplateName;
    const CrcLowerString *m_attachmentTransformName;
};

// ======================================================================================================================
// the draw side services
// ======================================================================================================================

bool SkeletalAppearance2Internal::calculatePrimitiveBoundingBox(const ShaderPrimitive &primitive, Vector &minimum, Vector &maximum)
{
    if (s_services.calculatePrimitiveBoundingBox)
        return s_services.calculatePrimitiveBoundingBox(primitive, minimum, maximum);
    reportUnimplementedService("calculatePrimitiveBoundingBox (SoftwareBlendSkeletalShaderPrimitive::calculateBoundingBox)");
    return false;
}

void SkeletalAppearance2Internal::destroyShaderPrimitive(ShaderPrimitive *primitive)
{
    if (!primitive)
        return;
    if (s_services.destroyShaderPrimitive)
        s_services.destroyShaderPrimitive(primitive);
    else
        delete primitive;   // virtual deleting destructor, slot 0
}

void SkeletalAppearance2Internal::setPrimitiveEveryOtherFrameSkinningEnabled(ShaderPrimitive &primitive, bool enabled)
{
    if (s_services.setEveryOtherFrameSkinningEnabled)
        s_services.setEveryOtherFrameSkinningEnabled(primitive, enabled);
    else
        reportUnimplementedService("setEveryOtherFrameSkinningEnabled (SoftwareBlendSkeletalShaderPrimitive)");
}

void SkeletalAppearance2Internal::addToBatchRenderer(const SkeletalAppearance2 &appearance)
{
    if (s_services.addToBatchRenderer)
        s_services.addToBatchRenderer(appearance);
    else
        reportUnimplementedService("addToBatchRenderer (FullGeometrySkeletalAppearanceBatchRenderer)");
}

int SkeletalAppearance2Internal::getRenderTargetWidth() { return Graphics::getCurrentRenderTargetWidth(); }
int SkeletalAppearance2Internal::getRenderTargetHeight() { return Graphics::getCurrentRenderTargetHeight(); }

float SkeletalAppearance2Internal::nextUnloadTimeLimit()
{
    const double value = static_cast<double>(static_cast<float>(Random::random())) * 4.656612873077393e-10 + 1.0;   // the int is converted with fild: exact
    return static_cast<float>(value);
}

// ======================================================================================================================
// the sink that receives the geometry of one mesh generator (SkeletalMeshGeneratorTemplate::addShaderPrimitives -> SoftwareBlendSkeletalShaderPrimitive)
// ======================================================================================================================

namespace
{
    class PrimitiveSink : public MeshShaderPrimitiveSink
    {
    public:
        PrimitiveSink(SkeletalAppearance2 &appearance, SkeletalAppearance2::ShaderPrimitiveVector &primitives) : m_appearance(appearance), m_primitives(primitives) {}
        virtual void addShaderPrimitives(int lodIndex, CustomizationDataAccess *customizationData, const MeshConstructionHelper &mesh)
        {
            if (s_services.createShaderPrimitives)
                s_services.createShaderPrimitives(m_appearance, lodIndex, customizationData, mesh, m_primitives);
            else
                reportUnimplementedService("createShaderPrimitives (SoftwareBlendSkeletalShaderPrimitive creation)");
        }
    private:
        SkeletalAppearance2 &m_appearance;
        SkeletalAppearance2::ShaderPrimitiveVector &m_primitives;
    };

    // adapts Skeleton::addHardpoint to the seam used by the mesh generators (SkeletalMeshGeneratorTemplate::applySkeletonModifications)
    class SkeletonHardpointAdapter : public SkeletonHardpointSink
    {
    public:
        explicit SkeletonHardpointAdapter(Skeleton &skeleton) : m_skeleton(skeleton) {}
        virtual void addHardpoint(const CrcLowerString &hardpointName, const CrcLowerString &parentName, const Transform &hardpointToParent)
        {
            m_skeleton.addHardpoint(hardpointName, parentName, hardpointToParent);
        }
    private:
        Skeleton &m_skeleton;
    };

    // the box extent: min / max components sorted (the sphere is not touched)
    void fixBoxExtentMinMax(BoxExtent &boxExtent)
    {
        const Vector originalMin = boxExtent.getMin();
        const Vector originalMax = boxExtent.getMax();
        AxialBox box;
        box.setMin(Vector(std::min(originalMin.x, originalMax.x), std::min(originalMin.y, originalMax.y), std::min(originalMin.z, originalMax.z)));
        box.setMax(Vector(std::max(originalMin.x, originalMax.x), std::max(originalMin.y, originalMax.y), std::max(originalMin.z, originalMax.z)));
        boxExtent.setBoxKeepSphere(box);
    }
}

// ======================================================================================================================
// mesh generators / shader primitives per lod
// ======================================================================================================================

// calls markAsDirty on the appearance passed as context
void SkeletalAppearance2::meshGeneratorModifiedCallback(const void *context, MeshGenerator &)
{
    const_cast<SkeletalAppearance2 *>(static_cast<const SkeletalAppearance2 *>(context))->markAsDirty();
}

// every lod needs a rebuild
void SkeletalAppearance2::markAsDirty()
{
    for (size_t i = 0; i < m_lodNeedsRebuild->size(); ++i)
        (*m_lodNeedsRebuild)[i] = true;
}

bool SkeletalAppearance2::isLodDirty(int lodIndex) const { return (*m_lodNeedsRebuild)[static_cast<size_t>(lodIndex)]; }

const SkeletalAppearance2::ShaderPrimitiveVector &SkeletalAppearance2::getDisplayLodShaderPrimitives() const { return (*m_lodPrimitives)[static_cast<size_t>(m_shownLod)]; }
SkeletalAppearance2::ShaderPrimitiveVector &SkeletalAppearance2::getDisplayLodShaderPrimitives() { return (*m_lodPrimitives)[static_cast<size_t>(m_shownLod)]; }

// create one generator per mesh generator template of the appearance template that has this lod
void SkeletalAppearance2::collectLodGenerators(const SkeletalAppearanceTemplate &appearanceTemplate, int lodIndex, MeshGeneratorVector &meshGenerators)
{
    const int meshGeneratorCount = appearanceTemplate.getMeshGeneratorCount();
    for (int i = 0; i < meshGeneratorCount; ++i)
    {
        const MeshGeneratorTemplate *const meshGeneratorTemplate = MeshGeneratorTemplateList::fetch(appearanceTemplate.getMeshGeneratorName(i));
        if (!meshGeneratorTemplate)
            continue;
        if (lodIndex < meshGeneratorTemplate->getDetailCount())
        {
            const BasicMeshGeneratorTemplate *const basicTemplate = meshGeneratorTemplate->fetchBasicMeshGeneratorTemplate(lodIndex);
            if (basicTemplate)
            {
                MeshGenerator *const meshGenerator = basicTemplate->createMeshGenerator();
                if (meshGenerator)
                {
                    if (m_customizationView)
                        meshGenerator->setCustomizationData(m_customizationView);
                    meshGenerator->registerModificationHandler(SkeletalAppearance2::meshGeneratorModifiedCallback, this);
                    meshGenerators.push_back(meshGenerator);
                }
                basicTemplate->release();
            }
        }
        meshGeneratorTemplate->release();
    }
}

// the generators are created on first use
const SkeletalAppearance2::MeshGeneratorVector &SkeletalAppearance2::getOwnedMeshGeneratorsForDetailLevel(int lodIndex) const
{
    MeshGeneratorVector &generators = (*m_lodGenerators)[static_cast<size_t>(lodIndex)];
    if (generators.empty() && getAppearanceTemplate())
        const_cast<SkeletalAppearance2 *>(this)->collectLodGenerators(getSkeletalAppearanceTemplate(), lodIndex, generators);
    return generators;
}

// the generators of this lod (and of the worn wearables) are ready for use
bool SkeletalAppearance2::areAllMeshGeneratorsReadyForDetailLevel(int lodIndex) const
{
    if (lodIndex < 0 || lodIndex >= static_cast<int>(m_lodGenerators->size()))
        return true;

    const MeshGeneratorVector &generators = getOwnedMeshGeneratorsForDetailLevel(lodIndex);
    for (size_t i = 0; i < generators.size(); ++i)
        if (generators[i] && !generators[i]->isReadyForUse())
            return false;

    if (m_wornObjects)
    {
        std::vector<Watcher<Object> *> &worn = *m_wornObjects;
        size_t i = 0;
        while (i < worn.size())
        {
            Object *const object = worn[i]->getPointer();
            if (!object)
            {
                delete worn[i];   // a destroyed wearable is dropped here (the vector is erased in place)
                worn.erase(worn.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
            Appearance *const appearance = object->getAppearance();
            const SkeletalAppearance2 *const wearable = appearance ? static_cast<const SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : nullptr;
            if (wearable && !wearable->areAllMeshGeneratorsReadyForDetailLevel(lodIndex))
                return false;
            ++i;
        }
    }
    return true;
}

bool SkeletalAppearance2::areShaderPrimitivesReadyForDetailLevel(int lodIndex) const
{
    if (lodIndex < 0 || lodIndex >= static_cast<int>(m_lodPrimitives->size()))
        return false;   // the original indexes the vector without a check
    const ShaderPrimitiveVector &primitives = (*m_lodPrimitives)[static_cast<size_t>(lodIndex)];
    for (size_t i = 0; i < primitives.size(); ++i)
        if (primitives[i] && !primitives[i]->isReady())
            return false;
    return true;
}

// ======================================================================================================================
// the skeleton and the mesh of one lod
// ======================================================================================================================

// every distinct (skeleton template, attachment transform) pair of the template, in template order
void SkeletalAppearance2::getAppearanceTemplateSkeletons(const SkeletalAppearanceTemplate &appearanceTemplate, std::set<SkeletonSegmentDescriptor> &descriptorSet,
                                                         std::vector<SkeletonSegmentDescriptor> &descriptorVector)
{
    const int count = appearanceTemplate.getSkeletonTemplateCount();
    for (int i = 0; i < count; ++i)
    {
        const SkeletalAppearanceTemplate::SkeletonTemplateInfo &info = appearanceTemplate.getSkeletonTemplateInfo(i);
        const CrcLowerString &name = appearanceTemplate.getSkeletonTemplateName(info);
        const CrcLowerString &attachment = appearanceTemplate.skeletonTemplateHasAttachmentTransform(info) ? appearanceTemplate.getSkeletonTemplateAttachmentTransformName(info)
                                                                                                           : CrcLowerString::getEmpty();
        const SkeletonSegmentDescriptor descriptor(name, attachment);
        if (descriptorSet.insert(descriptor).second)
            descriptorVector.push_back(descriptor);
    }
}

// the skeleton template list of this appearance and its wearables is handed to the resolver, then every lod skeleton gets the segments
void SkeletalAppearance2::appendSkeletonSegments(Skeleton &skeleton, int lodIndex)
{
    std::set<SkeletonSegmentDescriptor> descriptorSet;
    std::vector<SkeletonSegmentDescriptor> descriptorVector;

    if (getAppearanceTemplate())
    {
        getAppearanceTemplateSkeletons(getSkeletalAppearanceTemplate(), descriptorSet, descriptorVector);

        if (m_wornObjects)
        {
            std::vector<Watcher<Object> *> &worn = *m_wornObjects;
            size_t i = 0;
            while (i < worn.size())
            {
                Object *const object = worn[i]->getPointer();
                if (!object)
                {
                    delete worn[i];
                    worn.erase(worn.begin() + static_cast<std::ptrdiff_t>(i));
                    continue;
                }
                Appearance *const appearance = object->getAppearance();
                SkeletalAppearance2 *const wearable = appearance ? static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : nullptr;
                if (wearable && wearable->getAppearanceTemplate())
                    getAppearanceTemplateSkeletons(wearable->getSkeletalAppearanceTemplate(), descriptorSet, descriptorVector);
                ++i;
            }
        }

        // ClientSkeletalAnimation/skeletonSegmentSanityCheckerEnabled runs, a Fatal for a skeleton template listed twice
        if (ConfigClientSkeletalAnimation::getSkeletonSegmentSanityCheckerEnabled())
        {
            std::set<std::string> listedNames;
            for (size_t i = 0; i < descriptorVector.size(); ++i)
            {
                const char *const skeletonTemplateName = descriptorVector[i].getSkeletonTemplateName().getString();
                if (!listedNames.insert(skeletonTemplateName).second)
                {
                    const Object *const owner = getOwner();
                    const std::string objectId = owner ? owner->getNetworkId().getValueString() : std::string("<null_object>");
                    const char *const objectTemplateName = owner ? owner->getObjectTemplateName() : "<null_object>";
                    Fatal("SkeletonTemplate [%s] was listed to be added multiple times to appearance from template [%s] (object id=[%s], object template=[%s]).",
                          skeletonTemplateName, getAppearanceTemplateName(), objectId.c_str(), objectTemplateName);
                }
            }
        }

        std::vector<const SkeletonTemplate *> skeletonTemplates;
        for (size_t i = 0; i < descriptorVector.size(); ++i)
            skeletonTemplates.push_back(SkeletonTemplateList::fetch(descriptorVector[i].getSkeletonTemplateName()));

        m_resolver->specifySkeletonTemplates(skeletonTemplates);
        skeleton.removeAllSegments();

        for (size_t i = 0; i < skeletonTemplates.size(); ++i)
        {
            const SkeletonTemplate *const skeletonTemplate = skeletonTemplates[i];
            if (lodIndex < skeletonTemplate->getDetailCount())
            {
                const BasicSkeletonTemplate *const basicTemplate = skeletonTemplate->fetchBasicSkeletonTemplate(lodIndex);
                skeleton.attachSkeletonSegment(*basicTemplate, descriptorVector[i].getAttachmentTransformName());
                basicTemplate->release();
            }
        }
        for (size_t i = 0; i < skeletonTemplates.size(); ++i)
            skeletonTemplates[i]->release();
    }
}

// the mesh generators of this lod and of the worn wearables, outermost layer ordering is the composite mesh's business
void SkeletalAppearance2::assembleLodMesh(CompositeMesh &compositeMesh, int lodIndex) const
{
    if (!m_lodGenerators->empty() && lodIndex < static_cast<int>(m_lodGenerators->size()))
    {
        const MeshGeneratorVector &generators = getOwnedMeshGeneratorsForDetailLevel(lodIndex);
        for (size_t i = 0; i < generators.size(); ++i)
            compositeMesh.addMeshGenerator(generators[i], m_customizationView);
    }

    if (m_wornObjects)
    {
        std::vector<Watcher<Object> *> &worn = *m_wornObjects;
        size_t i = 0;
        while (i < worn.size())
        {
            Object *const object = worn[i]->getPointer();
            if (!object)
            {
                delete worn[i];
                worn.erase(worn.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
            Appearance *const appearance = object->getAppearance();
            const SkeletalAppearance2 *const wearable = appearance ? static_cast<const SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : nullptr;
            if (wearable)
                wearable->assembleLodMesh(compositeMesh, lodIndex);
            ++i;
        }
    }
}

// the transform index of every attachment in this lod's skeleton; an attachment whose transform no longer exists is dropped
void SkeletalAppearance2::resolveAttachmentJoints(int detailLevel)
{
    if (!m_attachments)
        return;

    bool changed = false;
    size_t i = 0;
    while (i < m_attachments->size())
    {
        AttachedAppearance *const attached = (*m_attachments)[i];
        if (!attached->lookupTransformIndex(detailLevel, *(*m_lodSkeletons)[static_cast<size_t>(detailLevel)]))
        {
            WarningStrictFatal("appearance (0x%08x) attached to no-longer-existing transform [%s]\n", static_cast<unsigned>(reinterpret_cast<uintptr_t>(attached->getAppearance())),
                               attached->getTransformName().getString());
            delete attached;
            m_attachments->erase(m_attachments->begin() + static_cast<std::ptrdiff_t>(i));
            changed = true;
            continue;
        }
        ++i;
    }
    if (changed && s_destroyedAttachmentWearableCallback && getOwner())
        s_destroyedAttachmentWearableCallback(*getOwner());
}

void SkeletalAppearance2::rebuildMesh(int lodIndex)
{
    const RenderCpuStatistics::PartScope rebuildPart("sa2.rebuildMesh");
    removeDeletedWearables();

    if (m_lodSkeletons->empty())
        return;

    CompositeMesh &compositeMesh = *s_compositeMesh;
    {
        const RenderCpuStatistics::PartScope part("sa2.rebuild.assemble");
        assembleLodMesh(compositeMesh, lodIndex);
    }
    RenderCpuStatistics::PartScope skeletonPart("sa2.rebuild.skeleton");

    const int skeletonIndex = std::min(lodIndex, static_cast<int>(m_lodSkeletons->size()) - 1);
    Skeleton *const skeleton = (*m_lodSkeletons)[static_cast<size_t>(skeletonIndex)];
    skeleton->beginSkeletonModification();
    appendSkeletonSegments(*skeleton, skeletonIndex);
    SkeletonHardpointAdapter hardpointSink(*skeleton);
    compositeMesh.applySkeletonModifications(hardpointSink);
    skeleton->endSkeletonModification();

    resolveAttachmentJoints(lodIndex);
    skeletonPart.finish();

    if (!m_lodPrimitives->empty())
    {
        ShaderPrimitiveVector created;
        PrimitiveSink sink(*this, created);
        {
            const RenderCpuStatistics::PartScope part("sa2.rebuild.addShaderPrimitives");
            compositeMesh.addShaderPrimitives(lodIndex, skeleton->getTransformNameMap(), sink);
        }
        const RenderCpuStatistics::PartScope destroyPart("sa2.rebuild.destroyOld");

        ShaderPrimitiveVector &slot = (*m_lodPrimitives)[static_cast<size_t>(lodIndex)];
        slot.swap(created);
        for (size_t i = 0; i < created.size(); ++i)   // the previous primitives of this lod
            destroyShaderPrimitive(created[i]);
    }

    (*m_lodNeedsRebuild)[static_cast<size_t>(lodIndex)] = false;
    (*m_lodLastUsedFrame)[static_cast<size_t>(lodIndex)] = getLodFrameNumber();      // (Os::getNumberOfUpdates unless fastAppearances is on)

    compositeMesh.removeAllMeshGenerators();

    if (m_modifiers)
    {
        for (size_t i = 0; i < m_modifiers->size(); ++i)
        {
            AttachedTransformModifier *const attachedModifier = (*m_modifiers)[i];
            if (attachedModifier)
            {
                bool found = false;
                int transformIndex = -1;
                skeleton->findTransformIndex(attachedModifier->getTransformName(), &transformIndex, &found);
                if (found)
                    skeleton->attachTransformModifier(transformIndex, attachedModifier->getTransformModifier());
            }
        }
    }

    {
        const RenderCpuStatistics::PartScope part("sa2.rebuild.extentDeltas");
        calculateExtentDeltas(lodIndex, (*m_lodExtentLowDelta)[static_cast<size_t>(lodIndex)], (*m_lodExtentHighDelta)[static_cast<size_t>(lodIndex)]);
    }
    updateExtentWithLod(m_boxExtent, lodIndex);
}

bool SkeletalAppearance2::rebuildLodIfReady(int lodIndex)
{
    if (lodIndex >= 0 && m_highestLoadedLod >= 0)
    {
        if ((*m_lodNeedsRebuild)[static_cast<size_t>(lodIndex)])
        {
            if (!areAllMeshGeneratorsReadyForDetailLevel(lodIndex))
                return false;
            rebuildMesh(lodIndex);
        }
    }
    return true;
}

// the display lod, then alternately the next lower and next higher detail lods, until one has its shader primitives ready
bool SkeletalAppearance2::refreshShownLodChoice()
{
    int candidate = m_shownLod;
    int higherLod = candidate + 1;
    int lowerLod = candidate - 1;
    bool preferLower = false;

    for (;;)
    {
        bool checkPrimitives = true;
        if (candidate >= 0 && candidate <= m_highestLoadedLod && (*m_lodNeedsRebuild)[static_cast<size_t>(candidate)])
        {
            areAllMeshGeneratorsReadyForDetailLevel(candidate);   // starts the loads; the result is not used
            checkPrimitives = false;
        }
        if (checkPrimitives && areShaderPrimitivesReadyForDetailLevel(candidate))
        {
            m_shownLod = candidate;
            return true;
        }

        if ((lowerLod >= 0 && preferLower) || m_highestLoadedLod < higherLod)
        {
            candidate = lowerLod;
            --lowerLod;
        }
        else
        {
            candidate = higherLod;
            ++higherLod;
        }
        preferLower = !preferLower;
        if (candidate < 0 || m_highestLoadedLod < candidate)
            return false;
    }
}

// wearables whose objects were destroyed are dropped (and the lods rebuilt)
void SkeletalAppearance2::removeDeletedWearables()
{
    if (!m_wornObjects)
        return;

    bool removed = false;
    std::vector<Watcher<Object> *> &worn = *m_wornObjects;
    size_t i = 0;
    while (i < worn.size())
    {
        if (!worn[i]->getPointer())
        {
            delete worn[i];
            worn.erase(worn.begin() + static_cast<std::ptrdiff_t>(i));
            removed = true;
            continue;
        }
        ++i;
    }
    if (removed)
    {
        markAsDirty();
        if (s_destroyedAttachmentWearableCallback && getOwner())
            s_destroyedAttachmentWearableCallback(*getOwner());
    }
}

// ======================================================================================================================
// level of detail selection
// ======================================================================================================================

int SkeletalAppearance2::calculateDisplayLodIndex(float diameterScreenFraction, int previousLodIndex) const
{
    const int maxAvailable = m_highestLoadedLod;
    if (maxAvailable < 0)
        return maxAvailable;

    if (m_lodPinnedByUser)
        return m_shownLod;

    if (s_lodBias > 0.0f)
        diameterScreenFraction = static_cast<float>(static_cast<double>(s_lodBias) * static_cast<double>(diameterScreenFraction));

    int tryLod = (previousLodIndex >= 0 && previousLodIndex <= maxAvailable) ? previousLodIndex : maxAvailable;
    if (tryLod < 0)
        return 0;

    const int maxLod = maxAvailable > 2 ? 3 : maxAvailable;   // min(cs_maxLodCount - 1, max available)
    tryLod = tryLod < maxLod ? tryLod : maxLod;

    // the screen fraction must lie in [min, max] of the lod: above the max moves to a higher detail lod, below the min to a lower detail lod
    while (tryLod >= 0 && tryLod <= maxLod)
    {
        const float maxFraction = s_lodInfoArray[tryLod].maxScreenFraction;
        const float minFraction = s_lodInfoArray[tryLod].minScreenFraction;
        if (diameterScreenFraction <= maxFraction && diameterScreenFraction >= minFraction)
            break;
        // the lod index goes down when the fraction is greater than the minimum OR unordered (a NaN fraction walks to lod 0), and up when it is less or equal
        if (!(diameterScreenFraction <= minFraction))
            --tryLod;
        else
            ++tryLod;
    }

    if (s_maximumDesiredDetailLevelEnabled && s_maximumDesiredDetailLevelIndex < tryLod)
        tryLod = s_maximumDesiredDetailLevelIndex;

    const int sizeBasedLodIndex = tryLod < 0 ? 0 : (tryLod > maxLod ? maxLod : tryLod);

    if (!s_uiContextEnabled && CharacterLodManager::isEnabled())
    {
        Object *const owner = const_cast<SkeletalAppearance2 *>(this)->getOwner();
        if (owner)
            CharacterLodManager::addCharacter(owner);
        if (Os::getNumberOfUpdates() <= m_plannedLodFrame + 2)
            return m_plannedLod < sizeBasedLodIndex ? sizeBasedLodIndex : m_plannedLod;
    }
    return sizeBasedLodIndex;
}

// ======================================================================================================================
// extents
// ======================================================================================================================

// the bounding box of the lod's primitives relative to the skeleton's extent (the zero vector takes part in the minimum / maximum as in the original)
void SkeletalAppearance2::calculateExtentDeltas(int lodIndex, Vector &minDelta, Vector &maxDelta) const
{
    const ShaderPrimitiveVector &primitives = (*m_lodPrimitives)[static_cast<size_t>(lodIndex)];
    if (!primitives.empty())
    {
        Vector minimum(0.0f, 0.0f, 0.0f);
        Vector maximum(0.0f, 0.0f, 0.0f);

        if (primitives[0])
            calculatePrimitiveBoundingBox(*primitives[0], minimum, maximum);

        for (size_t i = 1; i < primitives.size(); ++i)
        {
            if (!primitives[i])
                continue;
            Vector primitiveMinimum(0.0f, 0.0f, 0.0f);
            Vector primitiveMaximum(0.0f, 0.0f, 0.0f);
            if (calculatePrimitiveBoundingBox(*primitives[i], primitiveMinimum, primitiveMaximum))
            {
                minimum.x = std::min(minimum.x, primitiveMinimum.x);
                minimum.y = std::min(minimum.y, primitiveMinimum.y);
                minimum.z = std::min(minimum.z, primitiveMinimum.z);
                maximum.x = std::max(maximum.x, primitiveMaximum.x);
                maximum.y = std::max(maximum.y, primitiveMaximum.y);
                maximum.z = std::max(maximum.z, primitiveMaximum.z);
            }
        }

        const Skeleton &skeleton = const_cast<SkeletalAppearance2 *>(this)->getSkeleton(lodIndex);
        const BoxExtent &skeletonExtent = *skeleton.getExtent();
        minDelta.x = minimum.x - skeletonExtent.getMin().x;
        minDelta.y = minimum.y - skeletonExtent.getMin().y;
        minDelta.z = minimum.z - skeletonExtent.getMin().z;
        maxDelta.x = maximum.x - skeletonExtent.getMax().x;
        maxDelta.y = maximum.y - skeletonExtent.getMax().y;
        maxDelta.z = maximum.z - skeletonExtent.getMax().z;
        return;
    }
    minDelta = Vector(0.0f, 0.0f, 0.0f);
    maxDelta = Vector(0.0f, 0.0f, 0.0f);
}

// the lod's skeleton extent grown by the primitive deltas
void SkeletalAppearance2::getNoAttachmentExtent(BoxExtent &extent, int lodIndex) const
{
    const Skeleton &skeleton = const_cast<SkeletalAppearance2 *>(this)->getSkeleton(lodIndex);
    const BoxExtent &skeletonExtent = *skeleton.getExtent();
    const Vector &minDelta = (*m_lodExtentLowDelta)[static_cast<size_t>(lodIndex)];
    const Vector &maxDelta = (*m_lodExtentHighDelta)[static_cast<size_t>(lodIndex)];

    AxialBox box;
    box.setMin(Vector(minDelta.x + skeletonExtent.getMin().x, minDelta.y + skeletonExtent.getMin().y, minDelta.z + skeletonExtent.getMin().z));
    box.setMax(Vector(maxDelta.x + skeletonExtent.getMax().x, maxDelta.y + skeletonExtent.getMax().y, maxDelta.z + skeletonExtent.getMax().z));
    extent.setBox(box);
}

// x87 order of the original: every product / sum runs in double, the operands and results are floats
void SkeletalAppearance2::updateExtentWithLod(BoxExtent &extent, int lodIndex) const
{
    SkeletalAppearance2 *const self = const_cast<SkeletalAppearance2 *>(this);
    bool ready;
    {
        const RenderCpuStatistics::PartScope part("sa2.rebuildLodIfReady");
        ready = self->rebuildLodIfReady(lodIndex);
    }
    if (!ready)
    {
        // the lod is not available yet: a unit box until it is
        AxialBox box;
        box.setMin(Vector(-Vector::xyz111.x, -Vector::xyz111.y, -Vector::xyz111.z));
        box.setMax(Vector::xyz111);
        extent.setBoxKeepSphere(box);
        extent.setSphere(Sphere(Vector::zero, 1.0f));
        updateDpvsTestObjectWithExtents();
        extentChanged();
        return;
    }

    BoxExtent local;
    {
        const RenderCpuStatistics::PartScope part("sa2.getNoAttachmentExtent");
        getNoAttachmentExtent(local, lodIndex);
    }

    if (!m_attachments || m_attachments->empty())
    {
        extent.setBoxKeepSphere(local.getBox());
        extent.setSphere(local.getBoundingSphere());
    }
    else
    {
        const RenderCpuStatistics::PartScope part("sa2.extentAttachments");
        extent.setBoxKeepSphere(local.getBox());
        const Skeleton &skeleton = const_cast<SkeletalAppearance2 *>(this)->getSkeleton(lodIndex);
        bool changed = false;
        size_t i = 0;
        while (i < m_attachments->size())
        {
            AttachedAppearance *const attached = (*m_attachments)[i];
            const Appearance *const appearance = attached->getAppearance();
            if (!appearance)
            {
                delete attached;
                m_attachments->erase(m_attachments->begin() + static_cast<std::ptrdiff_t>(i));
                changed = true;
                continue;
            }

            const Sphere *const spherePointer = appearance->getSphere();
            if (!spherePointer)
            {
                ++i;   // (the original dereferences the null sphere of an appearance without an extent)
                continue;
            }
            const Sphere &sphere = *spherePointer;
            const float r = sphere.getRadius();
            const Transform &jointToRoot = skeleton.getJointToRootTransformArray()[attached->getTransformIndex(lodIndex)];
            const Transform::matrix_t &m = jointToRoot.getMatrix();

            // the corner (c - r)
            const float a = static_cast<float>(static_cast<double>(sphere.getCenter().x) - static_cast<double>(r));
            const float b = static_cast<float>(static_cast<double>(sphere.getCenter().y) - static_cast<double>(r));
            const float c = static_cast<float>(static_cast<double>(sphere.getCenter().z) - static_cast<double>(r));
            Vector corner0;
            corner0.x = static_cast<float>(((static_cast<double>(b) * m[0][1] + static_cast<double>(c) * m[0][2]) + static_cast<double>(a) * m[0][0]) + m[0][3]);
            corner0.y = static_cast<float>(((static_cast<double>(a) * m[1][0] + static_cast<double>(b) * m[1][1]) + static_cast<double>(c) * m[1][2]) + m[1][3]);
            corner0.z = static_cast<float>(((static_cast<double>(b) * m[2][1] + static_cast<double>(c) * m[2][2]) + static_cast<double>(a) * m[2][0]) + m[2][3]);
            extent.updateMinAndMax(corner0);

            // the corner (c + r)
            const float z2 = static_cast<float>(static_cast<double>(r) + static_cast<double>(sphere.getCenter().z));
            const float y2 = static_cast<float>(static_cast<double>(r) + static_cast<double>(sphere.getCenter().y));
            const float x2 = static_cast<float>(static_cast<double>(r) + static_cast<double>(sphere.getCenter().x));
            Vector corner1;
            corner1.z = static_cast<float>(((static_cast<double>(z2) * m[2][2] + static_cast<double>(y2) * m[2][1]) + static_cast<double>(x2) * m[2][0]) + m[2][3]);
            corner1.y = static_cast<float>(((static_cast<double>(x2) * m[1][0] + static_cast<double>(z2) * m[1][2]) + static_cast<double>(y2) * m[1][1]) + m[1][3]);
            corner1.x = static_cast<float>(((static_cast<double>(z2) * m[0][2] + static_cast<double>(y2) * m[0][1]) + static_cast<double>(x2) * m[0][0]) + m[0][3]);
            extent.updateMinAndMax(corner1);
            ++i;
        }
        extent.calculateCenterAndRadius();
        if (changed && s_destroyedAttachmentWearableCallback && self->getOwner())
            s_destroyedAttachmentWearableCallback(*self->getOwner());
    }

    {
        const RenderCpuStatistics::PartScope part("sa2.updateDpvsTestObjectWithExtents");
        updateDpvsTestObjectWithExtents();
    }
    {
        const RenderCpuStatistics::PartScope part("sa2.extentChanged");
        extentChanged();
    }
}

void SkeletalAppearance2::updateDpvsTestObjectWithExtents() const
{
    fixBoxExtentMinMax(m_boxExtent);
    DPVS::Model *const model = ClientObjectDpvs::createBoxModel(m_boxExtent.getBox());
    ClientObjectDpvs::setTestModel(m_dpvsTestObject, model);
    ClientObjectDpvs::release(model);
}

// ======================================================================================================================
// unloading / fading
// ======================================================================================================================

// a lod that was not used for freeShaderPrimitiveFrameCount frames gives up its generators and primitives (a lod with a generator that is not ready stays)
void SkeletalAppearance2::unloadUnusedResources()
{
    if (m_lodPinnedByUser)
        return;

    const int freeFrameCount = ConfigClientSkeletalAnimation::getFreeShaderPrimitiveFrameCount();
    const int frame = getLodFrameNumber();                                               // (Os::getNumberOfUpdates unless fastAppearances is on)

    for (size_t lod = 0; lod < m_lodPrimitives->size(); ++lod)
    {
        if (m_highestLoadedLod <= static_cast<int>(lod))
            return;

        ShaderPrimitiveVector &primitives = (*m_lodPrimitives)[lod];
        if (!primitives.empty() && freeFrameCount < frame - (*m_lodLastUsedFrame)[lod])
        {
            MeshGeneratorVector &generators = (*m_lodGenerators)[lod];
            bool notReady = false;
            for (size_t i = 0; i < generators.size(); ++i)
            {
                if (generators[i] && !generators[i]->isReadyForUse())
                {
                    notReady = true;
                    (*m_lodLastUsedFrame)[lod] = frame;
                }
            }
            if (notReady)
                continue;

            const RenderCpuStatistics::PartScope part("sa2.freeLod");                          // the cost breakdown (measurement only)
            for (size_t i = 0; i < generators.size(); ++i)
                generators[i]->release();
            generators.clear();

            for (size_t i = 0; i < primitives.size(); ++i)
                destroyShaderPrimitive(primitives[i]);
            primitives.clear();

            (*m_lodNeedsRebuild)[lod] = true;
            if (m_shownLod == static_cast<int>(lod))
                m_shownLod = m_highestLoadedLod;
        }
    }
}

// waiting for the first complete lod -> fading in (one second) -> not fading
void SkeletalAppearance2::handleFade(float elapsedTime)
{
    if (m_fade == FS_waitingForLoadCompletion)
    {
        if (m_shownLod >= 0 && isDetailLevelAvailable(m_shownLod))
            m_fade = FS_fadingIn;
    }
    else if (m_fade == FS_fadingIn)
    {
        const double sum = static_cast<double>(elapsedTime) + static_cast<double>(m_fadeAmount);
        m_fadeAmount = static_cast<float>(sum);
        if (!(sum < 1.0))
        {
            m_fade = FS_notFading;
            m_fadeAmount = 1.0f;
        }
    }
}
