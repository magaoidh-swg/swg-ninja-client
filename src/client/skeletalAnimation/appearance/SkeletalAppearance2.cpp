// SkeletalAppearance2.cpp -- statics, construction, accessors, customization, attachments and wearables.  See SkeletalAppearance2.h.
// (LOD selection, mesh rebuilding and the per frame logic are in SkeletalAppearance2Lod.cpp and SkeletalAppearance2Render.cpp.)
#include "SkeletalAppearance2.h"

#include "AnimationControllerHooks.h"
#include "AnimationEnvironment.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ClientImprovements.h"   // improved: [ClientImprovements] fastAppearances
#include "clientGraphics/FastAppearances.h"
#include "HighFrameRate.h"        // the frames of the original's pacing
#include "Log.h"
#include "ClientObjectServices.h"
#include "CompositeMesh.h"
#include "ConfigClientSkeletalAnimation.h"
#include "CustomizationData.h"
#include "CustomizationDataAdapter.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "LocalMachineOptionManager.h"
#include "MemoryBlockManager.h"
#include "MeshGeneratorTemplate.h"
#include "Object.h"
#include "Os.h"
#include "Random.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "SkeletalAppearance2Internal.h"
#include "SkeletalAppearanceTemplate.h"
#include "Skeleton.h"
#include "TransformAnimationController.h"
#include "TransformAnimationResolver.h"
#include "TransformModifier.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <set>
#include <string>

using namespace SkeletalAppearance2Internal;

// ======================================================================================================================
// statics
// ======================================================================================================================

namespace SkeletalAppearance2Internal
{
    bool s_installed = false;
    float s_lodBias = 1.0f;
    bool s_maximumDesiredDetailLevelEnabled = false;
    int s_maximumDesiredDetailLevelIndex = 0;
    bool s_uiContextEnabled = false;
    SkeletalAppearance2::ContainsDestroyedAttachmentWearableCallback s_destroyedAttachmentWearableCallback = nullptr;
    float s_twoOverScreenLength = 0.0f;
    CompositeMesh *s_compositeMesh = nullptr;
    bool s_disableBatcher = true;                               // the batcher is off by default, as in the original
    int s_batchRendererTestOverride = -1;                       // test switch (no original counterpart)
    float s_batchRendererStartNearFraction = 0.0f;
    float s_batchRendererStartFarFraction = 0.0f;
    LodInfo s_lodInfoArray[cs_maxLodCount];
    MemoryBlockManager *s_poolManager = nullptr;
    MemoryBlockManager *s_attachedAppearanceManager = nullptr;
    SkeletalAppearance2::Services s_services;
    bool s_fastAppearances = false;                             // improvement: off until configureFastAppearances
    int s_unimplementedServiceCalls = 0;
    std::set<std::string> s_reportedServices;

    void reportUnimplementedService(const char *name)
    {
        ++s_unimplementedServiceCalls;
        if (s_reportedServices.insert(name).second)
            FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED SkeletalAppearance2::Services::%s (draw side, render package)\n", name);
    }
}

void SkeletalAppearance2::setServices(const Services &services) { s_services = services; }
const SkeletalAppearance2::Services &SkeletalAppearance2::getServices() { return s_services; }
void SkeletalAppearance2::clearServices() { s_services = Services(); }
int SkeletalAppearance2::getUnimplementedServiceCallCount() { return s_unimplementedServiceCalls; }

// ---- fastAppearances (improvement, no original counterpart) ----------------------------------------------------------------------------------------
// [ClientImprovements] enabled && fastAppearances through the shared reader (ClientImprovements.h; no ConfigFile: on, as configureGpuSkinning)
void SkeletalAppearance2::configureFastAppearances(const ConfigFile *config)
{
    const bool improvements = config ? ClientImprovements::isEnabled(*config) : true;
    const bool on = config ? ClientImprovements::isOn(*config, "fastAppearances") : true;
    setFastAppearancesForTesting(on);
    Log::write("fastAppearances %s%s", on ? "on" : "off", on ? "" : (improvements ? " ([ClientImprovements] fastAppearances=0)" : " ([ClientImprovements] enabled=0)"));
}

void SkeletalAppearance2::setFastAppearancesForTesting(bool on)
{
    s_fastAppearances = on;
    FastAppearances::setOn(on);                                                          // the sorter's side (clientGraphics/FastAppearances.h)
}

bool SkeletalAppearance2::isFastAppearancesEnabled() { return s_fastAppearances; }

int SkeletalAppearance2::getLodFrameNumber()
{
    return s_fastAppearances ? static_cast<int>(HighFrameRate::getOriginalFrameCount()) : Os::getNumberOfUpdates();   // Os::getNumberOfUpdates is the original's clock
}

// ----------------------------------------------------------------------------------------------------------------------
// the animation controller hooks (AnimationControllerHooks) implemented on this class
namespace
{
    SkeletalAppearance2 *hookGetSkeletonAppearance(const Skeleton &skeleton) { return skeleton.getSkeletalAppearance(); }
    Object *hookGetAppearanceOwner(const SkeletalAppearance2 &appearance) { return const_cast<Appearance &>(static_cast<const Appearance &>(appearance)).getOwner(); }
    Object *hookGetAppearanceTargetObject(const SkeletalAppearance2 &appearance) { return const_cast<Object *>(appearance.getTargetObject()); }
    bool hookGetAppearanceTargetPosition_w(const SkeletalAppearance2 &appearance, Vector &position_w)
    {
        if (!appearance.isTargetPositionValid())
            return false;
        position_w = appearance.getTargetPosition_w();
        return true;
    }
    TransformAnimationResolver *hookGetAppearanceAnimationResolver(const SkeletalAppearance2 &appearance)
    {
        return &const_cast<SkeletalAppearance2 &>(appearance).getAnimationResolver();
    }
    const Vector *hookGetAppearanceDesiredVelocity(const SkeletalAppearance2 &appearance) { return &appearance.getDesiredVelocity(); }
    SkeletalAppearance2 *hookGetObjectSkeletalAppearance(Object &object)
    {
        Appearance *const appearance = object.getAppearance();
        return appearance ? static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : nullptr;
    }
    int hookFindAttachmentIndexByHardpoint(SkeletalAppearance2 &appearance, const CrcString &hardpointName)
    {
        return appearance.findAttachmentIndexByHardpoint(hardpointName);
    }
    void hookHideAttachment(SkeletalAppearance2 &appearance, int attachmentIndex, bool hide) { appearance.hideAttachment(attachmentIndex, hide); }
}

// ======================================================================================================================
// SkeletalAppearance2::AttachedAppearance (pool "SkeletalAppearance2::AttachedAppearance", 0x28 bytes)
// ======================================================================================================================

void *SkeletalAppearance2::AttachedAppearance::operator new(size_t size)
{
    if (s_attachedAppearanceManager)
        return s_attachedAppearanceManager->allocate(false);
    return ::operator new(size);
}

void SkeletalAppearance2::AttachedAppearance::operator delete(void *data)
{
    if (!data)
        return;
    if (s_attachedAppearanceManager)
        s_attachedAppearanceManager->free(data);
    else
        ::operator delete(data);
}

// 4 object watcher, +8 transform name, +0x18 per lod transform index vector (all -1), +0x24 hidden
SkeletalAppearance2::AttachedAppearance::AttachedAppearance(Object *object, const CrcString &transformName, int detailCount)
    : m_object(object), m_transformName(transformName), m_perLodTransformIndex(static_cast<size_t>(detailCount), -1), m_hidden(false)
{
}

bool SkeletalAppearance2::AttachedAppearance::lookupTransformIndex(int detailIndex, const Skeleton &skeleton)
{
    int &index = m_perLodTransformIndex[static_cast<size_t>(detailIndex)];
    index = 0;
    bool found = false;
    skeleton.findTransformIndex(m_transformName, &index, &found);
    if (!found)
        index = 0;
    return found;
}

Appearance *SkeletalAppearance2::AttachedAppearance::getAppearance() const
{
    Object *const object = m_object.getPointer();
    return object ? object->getAppearance() : nullptr;
}

// ======================================================================================================================
// the host through which the animation resolver reaches this appearance: its template, its animation environment, the appearance itself and its alter
// ======================================================================================================================

class SkeletalAppearance2::ResolverHost : public TransformAnimationResolver::Host
{
public:
    explicit ResolverHost(SkeletalAppearance2 &appearance) : m_appearance(appearance) {}
    virtual bool shouldCreateAnimationController() const { return m_appearance.getSkeletalAppearanceTemplate().shouldCreateAnimationController(); }
    virtual TransformAnimationController *createAnimationController(const CrcString &skeletonTemplateName, const TransformNameMap &transformNameMap,
                                                                    AnimationEnvironment &animationEnvironment, SkeletalAppearance2 *ownerAppearance, int channel,
                                                                    const AnimationStatePath &initialPath) const
    {
        return m_appearance.getSkeletalAppearanceTemplate().createAnimationController(skeletonTemplateName, &transformNameMap, animationEnvironment, ownerAppearance, channel, initialPath);
    }
    virtual AnimationEnvironment &getAnimationEnvironment() { return m_appearance.getAnimationEnvironment(); }
    virtual SkeletalAppearance2 *getSkeletalAppearance() { return &m_appearance; }
    virtual void fetchAppearanceTemplate() const { AppearanceTemplateList::fetch(m_appearance.getAppearanceTemplate()); }
    virtual void releaseAppearanceTemplate() const { AppearanceTemplateList::release(m_appearance.getAppearanceTemplate()); }
    virtual void alterAppearance(float deltaTime) { m_appearance.alter(deltaTime); }
private:
    SkeletalAppearance2 &m_appearance;
};

// ======================================================================================================================
// statics
// ======================================================================================================================

void *SkeletalAppearance2::operator new(size_t size)
{
    if (s_poolManager)
        return s_poolManager->allocate(false);
    return ::operator new(size);
}

void SkeletalAppearance2::operator delete(void *data)
{
    if (!data)
        return;
    if (s_poolManager)
        s_poolManager->free(data);
    else
        ::operator delete(data);
}

CompositeMesh &SkeletalAppearance2::getCompositeMesh() { return *s_compositeMesh; }

// the table part of install: T[0] = FLT_MAX, then {c1,c1} {c2,c2} {c3,c3}, T[7] = -FLT_MAX; the widths of lods 1..3 are the distances between
// their max and min, lod 0 gets 1 - lod1; every lod's max grows and min shrinks by 0.15 of the neighbouring width (x87: the product is exact, the result rounded to float)
void SkeletalAppearance2::buildLodScreenFractionTable(float lod1ScreenFraction, float lod2ScreenFraction, float lod3ScreenFraction)
{
    s_lodInfoArray[0].maxScreenFraction = FLT_MAX;
    s_lodInfoArray[0].minScreenFraction = lod1ScreenFraction;
    s_lodInfoArray[1].maxScreenFraction = lod1ScreenFraction;
    s_lodInfoArray[1].minScreenFraction = lod2ScreenFraction;
    s_lodInfoArray[2].maxScreenFraction = lod2ScreenFraction;
    s_lodInfoArray[2].minScreenFraction = lod3ScreenFraction;
    s_lodInfoArray[3].maxScreenFraction = lod3ScreenFraction;
    s_lodInfoArray[3].minScreenFraction = -FLT_MAX;

    float lodWidth[cs_maxLodCount];
    for (int lodIndex = 1; lodIndex < cs_maxLodCount; ++lodIndex)
        lodWidth[lodIndex] = static_cast<float>(static_cast<double>(s_lodInfoArray[lodIndex].maxScreenFraction) - static_cast<double>(s_lodInfoArray[lodIndex].minScreenFraction));
    lodWidth[0] = static_cast<float>(1.0 - static_cast<double>(lod1ScreenFraction));

    const double overlapFraction = static_cast<double>(0.15f);
    for (int lodIndex = 3; lodIndex >= 0; --lodIndex)
    {
        if (lodIndex > 0)
            s_lodInfoArray[lodIndex].maxScreenFraction =
                static_cast<float>(static_cast<double>(lodWidth[lodIndex - 1]) * overlapFraction + static_cast<double>(s_lodInfoArray[lodIndex].maxScreenFraction));
        if (lodIndex < cs_maxLodCount - 1)
            s_lodInfoArray[lodIndex].minScreenFraction =
                static_cast<float>(static_cast<double>(s_lodInfoArray[lodIndex].minScreenFraction) - static_cast<double>(lodWidth[lodIndex + 1]) * overlapFraction);
    }
}

void SkeletalAppearance2::getLodScreenFractions(int lodIndex, float &maxScreenFraction, float &minScreenFraction)
{
    maxScreenFraction = s_lodInfoArray[lodIndex].maxScreenFraction;
    minScreenFraction = s_lodInfoArray[lodIndex].minScreenFraction;
}

void SkeletalAppearance2::install()
{
    s_lodBias = 1.0f;

    // the original element sizes; never smaller than this class (a Debug build's std members are larger)
    s_poolManager = new MemoryBlockManager("SkeletalAppearance2 memoryBlockManager", true, static_cast<int>(std::max<size_t>(sizeof(SkeletalAppearance2), 0x18c)), 0, 0, 0);
    s_attachedAppearanceManager = new MemoryBlockManager("SkeletalAppearance2::AttachedAppearance", true, static_cast<int>(std::max<size_t>(sizeof(AttachedAppearance), 0x28)), 0, 0, 0);

    if (LocalMachineOptionManager::isInstalled())
    {
        LocalMachineOptionManager::registerOption(s_lodBias, "ClientSkeletalAnimation", "lodBias");
        LocalMachineOptionManager::registerOption(s_disableBatcher, "ClientSkeletalAnimation", "disableBatcher");
    }

    // pixel to screen fraction: 2 / max(1, min(render target width, height))
    const int width = SkeletalAppearance2Internal::getRenderTargetWidth();
    const int height = SkeletalAppearance2Internal::getRenderTargetHeight();
    const float shorter = static_cast<float>(width < height ? width : height);
    s_twoOverScreenLength = 2.0f / (shorter > 1.0f ? shorter : 1.0f);

    s_compositeMesh = new CompositeMesh();

    buildLodScreenFractionTable(ConfigClientSkeletalAnimation::getLod1ScreenFraction(), ConfigClientSkeletalAnimation::getLod2ScreenFraction(),
                                ConfigClientSkeletalAnimation::getLod3ScreenFraction());

    setBatchRenderScreenFraction(!s_disableBatcher, ConfigClientSkeletalAnimation::getBatchRenderScreenFraction());

    // the animation controllers reach this class through hooks
    AnimationControllerHooks::Hooks hooks;
    hooks.getSkeletonAppearance = hookGetSkeletonAppearance;
    hooks.getAppearanceOwner = hookGetAppearanceOwner;
    hooks.getAppearanceTargetObject = hookGetAppearanceTargetObject;
    hooks.getAppearanceTargetPosition_w = hookGetAppearanceTargetPosition_w;
    hooks.getAppearanceAnimationResolver = hookGetAppearanceAnimationResolver;
    hooks.getAppearanceDesiredVelocity = hookGetAppearanceDesiredVelocity;
    hooks.getObjectSkeletalAppearance = hookGetObjectSkeletalAppearance;
    hooks.findAttachmentIndexByHardpoint = hookFindAttachmentIndexByHardpoint;
    hooks.hideAttachment = hookHideAttachment;
    AnimationControllerHooks::setHooks(hooks);

    s_installed = true;
    ExitChain::add(SkeletalAppearance2::remove, "SkeletalAppearance2");
}

void SkeletalAppearance2::remove()
{
    if (!s_installed)
        return;
    s_installed = false;
    delete s_attachedAppearanceManager;
    s_attachedAppearanceManager = nullptr;
    delete s_compositeMesh;
    s_compositeMesh = nullptr;
    delete s_poolManager;
    s_poolManager = nullptr;
}

bool SkeletalAppearance2::isInstalled() { return s_installed; }

void SkeletalAppearance2::setDetailLevelBias(float lodBias) { s_lodBias = lodBias; }
float SkeletalAppearance2::getDetailLevelBias() { return s_lodBias; }

void SkeletalAppearance2::setContainsDestroyedAttachmentWearableCallback(ContainsDestroyedAttachmentWearableCallback callback)
{
    s_destroyedAttachmentWearableCallback = callback;
}

void SkeletalAppearance2::getMaximumDesiredDetailLevel(bool &enabled, int &lodIndex)
{
    enabled = s_maximumDesiredDetailLevelEnabled;
    lodIndex = s_maximumDesiredDetailLevelIndex;
}

void SkeletalAppearance2::setMaximumDesiredDetailLevel(bool enabled, int lodIndex)
{
    s_maximumDesiredDetailLevelEnabled = enabled;
    s_maximumDesiredDetailLevelIndex = lodIndex;
}

void SkeletalAppearance2::getBatchRenderScreenFraction(bool &enabled, float &screenFraction)
{
    enabled = !s_disableBatcher;
    screenFraction = s_batchRendererStartFarFraction;
}

// the near fraction is the far fraction plus a 20 percent band (x87 product then float store)
void SkeletalAppearance2::setBatchRenderScreenFraction(bool enabled, float screenFraction)
{
    s_disableBatcher = !enabled;
    s_batchRendererStartNearFraction = screenFraction;
    s_batchRendererStartFarFraction = screenFraction;
    if (0.0f < screenFraction)
        s_batchRendererStartNearFraction = static_cast<float>(static_cast<double>(screenFraction) * static_cast<double>(0.2f) + static_cast<double>(screenFraction));
}

void SkeletalAppearance2::setBatchRendererTestOverride(int mode) { s_batchRendererTestOverride = mode < 0 ? -1 : (mode != 0 ? 1 : 0); }
void SkeletalAppearance2::setUiContextEnabled(bool enabled) { s_uiContextEnabled = enabled; }
bool SkeletalAppearance2::getUiContextEnabled() { return s_uiContextEnabled; }

// ======================================================================================================================
// construction / destruction
// ======================================================================================================================

SkeletalAppearance2::SkeletalAppearance2(const SkeletalAppearanceTemplate *appearanceTemplate)
    : Appearance(appearanceTemplate),
      m_environment(new AnimationEnvironment()),
      m_lodSkeletons(new SkeletonVector()),
      m_lodGenerators(new MeshGeneratorVectorVector()),
      m_customization(nullptr),
      m_customizationView(nullptr),
      m_meshVisible(true),
      m_attachmentsVisible(true),
      m_resolver(nullptr),
      m_resolverGlue(nullptr),
      m_borrowedResolver(nullptr),
      m_lodPrimitives(nullptr),
      m_lodLastUsedFrame(new std::vector<int>()),
      m_attachments(nullptr),
      m_wornObjects(nullptr),
      m_wornLocked(false),
      m_lodNeedsRebuild(new std::vector<bool>()),
      m_lodExtentLowDelta(new std::vector<Vector>()),
      m_lodExtentHighDelta(new std::vector<Vector>()),
      m_cachedMeshBox(nullptr),
      m_meshBoxVisible(false),
      m_shownLod(0),
      m_lodPinnedByUser(false),
      m_highestLoadedLod(0),
      m_locomotionVelocityVar(nullptr),
      m_targetDirectionVar(nullptr),
      m_target(),
      m_targetPointKnown(false),
      m_targetPoint_w(0.0f, 0.0f, 0.0f),
      m_boxExtent(),
      m_scaleVar(nullptr),
      m_yawDirectionVar(nullptr),
      m_dpvsTestObject(nullptr),
      m_modifiers(nullptr),
      m_fade(FS_uninitialized),
      m_fadeAmount(0.0f),
      m_lastRenderBatched(false),
      m_plannedLod(0),
      m_plannedLodFrame(-100),
      m_alternateFrameSkinning(false),
      m_hardSkinningForced(false),
      m_extentSource(),
      m_extentSourceBox(),
      m_unloadPeriod(0.0f),
      m_unloadClock(0.0f)
{
    AnimationEnvironment &environment = *m_environment;
    m_locomotionVelocityVar = &environment.getVector(AnimationEnvironmentNames::locomotionVelocity());
    m_targetDirectionVar = &environment.getVector(AnimationEnvironmentNames::targetDirection());
    m_scaleVar = &environment.getFloat(AnimationEnvironmentNames::appearanceScale());
    m_yawDirectionVar = &environment.getInt(AnimationEnvironmentNames::yawDirection());

    // the unload timer limit is a random number of seconds in [1, 2): random() * 2^-31 + 1 (x87: the product is exact in a double)
    m_unloadPeriod = nextUnloadTimeLimit();
    *m_scaleVar = 1.0f;
    *m_yawDirectionVar = 0;
    environment.setSkeletalAppearance(*this);

    m_resolverGlue = new ResolverHost(*this);
    m_resolver = new TransformAnimationResolver(*m_resolverGlue);

    const SkeletalAppearanceTemplate &skeletalTemplate = *appearanceTemplate;
    skeletalTemplate.createSkeletonLods(*m_lodSkeletons, *m_resolver);

    // the number of detail levels with mesh generators: none without mesh generators; the skeleton count with skeletons; else the detail count of the first mesh generator
    const size_t skeletonLodCount = m_lodSkeletons->size();
    size_t meshLodCount = 0;
    const MeshGeneratorTemplate *firstMeshGeneratorTemplate = nullptr;
    if (skeletalTemplate.getMeshGeneratorCount() > 0)
    {
        if (skeletalTemplate.getSkeletonTemplateCount() >= 1)
        {
            meshLodCount = skeletonLodCount;
        }
        else
        {
            firstMeshGeneratorTemplate = MeshGeneratorTemplateList::fetch(skeletalTemplate.getMeshGeneratorName(0));
            if (firstMeshGeneratorTemplate)
                meshLodCount = static_cast<size_t>(firstMeshGeneratorTemplate->getDetailCount());
        }
    }
    m_lodGenerators->resize(meshLodCount);

    m_highestLoadedLod = static_cast<int>(skeletonLodCount) - 1;
    const size_t lodCount = static_cast<size_t>(m_highestLoadedLod + 1);
    m_lodPrimitives = new std::vector<ShaderPrimitiveVector>(lodCount);
    m_lodLastUsedFrame->assign(lodCount, getLodFrameNumber());                     // (Os::getNumberOfUpdates unless fastAppearances is on)
    m_shownLod = m_highestLoadedLod;
    m_plannedLod = m_highestLoadedLod;
    m_lodNeedsRebuild->assign(lodCount, true);
    m_lodExtentLowDelta->assign(lodCount, Vector(0.0f, 0.0f, 0.0f));
    m_lodExtentHighDelta->assign(lodCount, Vector(0.0f, 0.0f, 0.0f));

    // the initial extent (a 10 x 10 x 10 box on the ground) until a lod has been built
    AxialBox initialBox;
    initialBox.setMin(Vector(-5.0f, 0.0f, -5.0f));
    initialBox.setMax(Vector(5.0f, 10.0f, 5.0f));
    m_boxExtent.setBox(initialBox);

    DPVS::Model *const emptyModel = ClientObjectDpvs::getEmptyModel();
    m_dpvsTestObject = ClientObjectDpvs::createObject(this, emptyModel);
    ClientObjectDpvs::release(emptyModel);
    updateDpvsTestObjectWithExtents();

    if (firstMeshGeneratorTemplate)
        firstMeshGeneratorTemplate->release();
}

SkeletalAppearance2::~SkeletalAppearance2()
{
    if (m_modifiers)
    {
        for (size_t i = 0; i < m_modifiers->size(); ++i)
            delete (*m_modifiers)[i];
        delete m_modifiers;
        m_modifiers = nullptr;
    }

    ClientObjectDpvs::release(m_dpvsTestObject);
    m_dpvsTestObject = nullptr;

    if (m_customization)
    {
        m_customization->release();
        m_customization = nullptr;
    }

    delete m_cachedMeshBox;
    m_cachedMeshBox = nullptr;

    if (m_wornObjects)
    {
        for (size_t i = 0; i < m_wornObjects->size(); ++i)
            delete (*m_wornObjects)[i];
        delete m_wornObjects;
        m_wornObjects = nullptr;
    }

    if (m_attachments)
    {
        for (size_t i = 0; i < m_attachments->size(); ++i)
            delete (*m_attachments)[i];
        delete m_attachments;
        m_attachments = nullptr;
    }

    if (m_lodPrimitives)
    {
        for (size_t lod = 0; lod < m_lodPrimitives->size(); ++lod)
            for (size_t i = 0; i < (*m_lodPrimitives)[lod].size(); ++i)
                destroyShaderPrimitive((*m_lodPrimitives)[lod][i]);
        delete m_lodPrimitives;
        m_lodPrimitives = nullptr;
    }

    m_borrowedResolver = nullptr;
    delete m_resolver;
    m_resolver = nullptr;
    delete m_resolverGlue;
    m_resolverGlue = nullptr;

    for (size_t i = 0; i < m_lodSkeletons->size(); ++i)
        delete (*m_lodSkeletons)[i];
    delete m_lodSkeletons;
    m_lodSkeletons = nullptr;

    for (size_t lod = 0; lod < m_lodGenerators->size(); ++lod)
        for (size_t i = 0; i < (*m_lodGenerators)[lod].size(); ++i)
            (*m_lodGenerators)[lod][i]->release();
    delete m_lodGenerators;
    m_lodGenerators = nullptr;

    delete m_environment;
    m_environment = nullptr;

    delete m_customizationView;
    m_customizationView = nullptr;
    delete m_lodLastUsedFrame;
    delete m_lodNeedsRebuild;
    delete m_lodExtentLowDelta;
    delete m_lodExtentHighDelta;
}

// ======================================================================================================================
// Appearance virtuals
// ======================================================================================================================

void *SkeletalAppearance2::asSkeletalAppearance2() { return this; }
const void *SkeletalAppearance2::asSkeletalAppearance2() const { return this; }
bool SkeletalAppearance2::implementsCollide() const { return true; }
DPVS::Object *SkeletalAppearance2::getDpvsObject() const { return m_dpvsTestObject; }

// a valid display lod must be available (loaded); anything else is "nothing more will come"
bool SkeletalAppearance2::isLoaded() const
{
    if (m_shownLod >= 0 && m_shownLod <= m_highestLoadedLod)
        return isDetailLevelAvailable(m_shownLod);
    return true;
}

const BoxExtent &SkeletalAppearance2::getDelegateBoxExtent(bool exactMeshExtents) const
{
    Object *const owner = const_cast<SkeletalAppearance2 *>(this)->getOwner();
    const Object *const delegateObject = m_extentSource.getPointer();
    if (delegateObject && owner)
    {
        const Appearance *const delegateAppearance = delegateObject->getAppearance();
        if (delegateAppearance)
        {
            const Extent *extent = nullptr;
            if (exactMeshExtents)
            {
                const SkeletalAppearance2 *const skeletal = static_cast<const SkeletalAppearance2 *>(delegateAppearance->asSkeletalAppearance2());
                if (skeletal)
                    extent = &const_cast<SkeletalAppearance2 *>(skeletal)->getExactMeshExtent();
            }
            if (!extent)
                extent = delegateAppearance->getExtent();
            if (extent)
            {
                // owner space -> delegate space, then the delegate's extent into this appearance's space
                const Transform transform_owner2delegate = owner->getTransform_o2w().rotateTranslate_p2l(delegateObject->getTransform_o2w());
                m_extentSourceBox.transform(extent, transform_owner2delegate, 1.0f);
                return m_extentSourceBox;
            }
        }
    }
    return m_boxExtent;
}

const Extent *SkeletalAppearance2::getExtent() const
{
    if (m_extentSource.getPointer())
        return &getDelegateBoxExtent(false);
    return &m_boxExtent;
}

AxialBox SkeletalAppearance2::getTangibleExtent() const
{
    const char *const name = getAppearanceTemplateName();
    if (name && *name)
    {
        const Extent *const extent = getExtent();
        if (extent)
            return extent->getBoundingBox();
    }
    return AxialBox();
}

const Sphere *SkeletalAppearance2::getSphere() const
{
    if (m_extentSource.getPointer())
    {
        const Extent *const extent = getExtent();
        if (extent)
            return &extent->getSphere();
    }
    return &m_boxExtent.getSphere();
}

// ======================================================================================================================
// skeletons
// ======================================================================================================================

const SkeletalAppearanceTemplate &SkeletalAppearance2::getSkeletalAppearanceTemplate() const
{
    return *static_cast<const SkeletalAppearanceTemplate *>(getAppearanceTemplate());
}

int SkeletalAppearance2::getSkeletonLodCount() const { return static_cast<int>(m_lodSkeletons->size()); }
const Skeleton &SkeletalAppearance2::getSkeleton(int lodIndex) const { return *(*m_lodSkeletons)[static_cast<size_t>(lodIndex)]; }

// a dirty lod is rebuilt before its skeleton is handed out
Skeleton &SkeletalAppearance2::getSkeleton(int lodIndex)
{
    if ((*m_lodNeedsRebuild)[static_cast<size_t>(lodIndex)])
        rebuildMesh(m_shownLod);
    return *(*m_lodSkeletons)[static_cast<size_t>(lodIndex)];
}

Skeleton *SkeletalAppearance2::getDisplayLodSkeleton()
{
    if (m_highestLoadedLod < 0)
        return nullptr;
    if (m_shownLod < 0 || static_cast<int>(m_lodSkeletons->size()) <= m_shownLod)
        m_shownLod = 0;
    if (!rebuildIfDirtyAndAvailable())
        return nullptr;
    return (*m_lodSkeletons)[static_cast<size_t>(m_shownLod)];
}

const Skeleton *SkeletalAppearance2::getDisplayLodSkeleton() const { return const_cast<SkeletalAppearance2 *>(this)->getDisplayLodSkeleton(); }

TransformAnimationController *SkeletalAppearance2::getAnimationController() { return m_resolver->getAnimationController(0); }
const TransformAnimationController *SkeletalAppearance2::getAnimationController() const { return m_resolver->getAnimationController(0); }

void SkeletalAppearance2::overrideSkeletonNextRender(const SkeletonVector &overridingSkeletons)
{
    if (!overridingSkeletons.empty())
        m_borrowedResolver = &overridingSkeletons.front()->getAnimationResolver();
}

CustomizationData *SkeletalAppearance2::fetchCustomizationData()
{
    if (m_customization)
        m_customization->fetch();
    return m_customization;
}

// ======================================================================================================================
// customization
// ======================================================================================================================

// every mesh generator of every lod gets the new data; the lods are rebuilt
void SkeletalAppearance2::setCustomizationData(CustomizationData *customizationData)
{
    if (customizationData == m_customization)
        return;

    if (m_customization)
        m_customization->release();
    m_customization = customizationData;
    if (customizationData)
        customizationData->fetch();

    CustomizationDataAdapter *const oldAdapter = m_customizationView;
    m_customizationView = customizationData ? new CustomizationDataAdapter(*customizationData) : nullptr;

    for (size_t lod = 0; lod < m_lodGenerators->size(); ++lod)
        for (size_t i = 0; i < (*m_lodGenerators)[lod].size(); ++i)
            (*m_lodGenerators)[lod][i]->setCustomizationData(m_customizationView);

    delete oldAdapter;
    markAsDirty();
}

void SkeletalAppearance2::addCustomizationVariables(CustomizationData &customizationData) const
{
    SkeletalAppearance2 *const self = const_cast<SkeletalAppearance2 *>(this);
    self->m_shownLod = 0;
    if (self->rebuildIfDirtyAndAvailable())
    {
        if (!m_lodGenerators->empty())
        {
            const MeshGeneratorVector &generators = self->getOwnedMeshGeneratorsForDetailLevel(0);
            CustomizationDataAdapter adapter(customizationData);
            for (size_t i = 0; i < generators.size(); ++i)
                generators[i]->addCustomizationVariables(adapter);
        }
        if (!m_lodPrimitives->empty())   // the original tests the outer vector before it reads lod 0
        {
            const ShaderPrimitiveVector &primitives = (*m_lodPrimitives)[0];
            for (size_t i = 0; i < primitives.size(); ++i)
                primitives[i]->addCustomizationVariables(customizationData);
        }
    }
}

// ======================================================================================================================
// hardpoints
// ======================================================================================================================

// the display lod skeleton's transforms (joints and hardpoints), then the attached objects' appearances
bool SkeletalAppearance2::findHardpoint(const CrcString &hardpointName, Transform &hardpointTransform) const
{
    SkeletalAppearance2 *const self = const_cast<SkeletalAppearance2 *>(this);
    Skeleton *const skeleton = self->getDisplayLodSkeleton();
    bool found = false;
    int transformIndex = 0;
    if (skeleton)
    {
        skeleton->findTransformIndex(hardpointName, &transformIndex, &found);
        if (found)
        {
            hardpointTransform = skeleton->getJointToRootTransformArray()[transformIndex];
            return true;
        }
    }

    if (m_attachments)
    {
        for (size_t i = 0; i < m_attachments->size(); ++i)
        {
            AttachedAppearance *const attached = (*m_attachments)[i];
            Appearance *const appearance = attached->getAppearance();
            Transform attachedHardpoint(Transform::IF_none);
            if (appearance && appearance->findHardpoint(hardpointName, attachedHardpoint))
            {
                const int attachTransformIndex = attached->getTransformIndex(m_shownLod);
                if (!skeleton)
                {
                    hardpointTransform = attachedHardpoint;
                    return true;
                }
                hardpointTransform.multiply(skeleton->getJointToRootTransformArray()[attachTransformIndex], attachedHardpoint);
                return true;
            }
        }
    }
    return false;
}

// ======================================================================================================================
// small accessors
// ======================================================================================================================

int SkeletalAppearance2::getDetailLevelCount() const { return m_highestLoadedLod + 1; }

bool SkeletalAppearance2::isDetailLevelAvailable(int lodIndex) const { return areAllMeshGeneratorsReadyForDetailLevel(lodIndex); }

bool SkeletalAppearance2::rebuildIfDirtyAndAvailable() { return rebuildLodIfReady(m_shownLod); }

void SkeletalAppearance2::setDesiredVelocity(const Vector &velocityRelativeToSelf) { *m_locomotionVelocityVar = velocityRelativeToSelf; }
const Vector &SkeletalAppearance2::getDesiredVelocity() const { return *m_locomotionVelocityVar; }

void SkeletalAppearance2::getObjectLocomotion(Quaternion &rotation, Vector &translation, float elapsedTime) const
{
    m_resolver->getObjectLocomotion(rotation, translation, elapsedTime);
}

const Object *SkeletalAppearance2::getTargetObject() const { return m_target.getPointer(); }

// the direction to the target in object space (the target's origin minus this object's origin, rotated into object space, normalized)
void SkeletalAppearance2::setTargetObject(const Object *object)
{
    if (m_target.getPointer() != object)
        m_target = object;

    Vector &direction = *m_targetDirectionVar;
    if (object)
    {
        const Object *const owner = const_cast<SkeletalAppearance2 *>(this)->getOwner();
        if (!owner)
        {
            direction = Vector::unitZ;
            return;
        }
        const Transform &targetTransform = object->getTransform_o2w();
        const Transform &ownerTransform = owner->getTransform_o2w();
        // x87 order of the original: the differences stay unrounded (double) and the sums run z, y, x
        const double dx = static_cast<double>(targetTransform.getPosition_p().x) - static_cast<double>(ownerTransform.getPosition_p().x);
        const double dy = static_cast<double>(targetTransform.getPosition_p().y) - static_cast<double>(ownerTransform.getPosition_p().y);
        const double dz = static_cast<double>(targetTransform.getPosition_p().z) - static_cast<double>(ownerTransform.getPosition_p().z);
        const Vector &fi = ownerTransform.getLocalFrameI_p();
        const Vector &fj = ownerTransform.getLocalFrameJ_p();
        const Vector &fk = ownerTransform.getLocalFrameK_p();
        direction.x = static_cast<float>((dz * fi.z + dy * fi.y) + dx * fi.x);
        direction.y = static_cast<float>((dz * fj.z + dy * fj.y) + dx * fj.x);
        direction.z = static_cast<float>((dz * fk.z + dy * fk.y) + dx * fk.x);
        direction.normalize();
        return;
    }
    direction = Vector::unitZ;
}

void SkeletalAppearance2::setTargetPosition_w(const Vector &position_w)
{
    m_targetPointKnown = true;
    m_targetPoint_w = position_w;
}

// only -1, 0 and 1 are valid yaw directions
void SkeletalAppearance2::setYawDirection(int direction)
{
    if (direction > -2 && direction < 2)
        *m_yawDirectionVar = direction;
}

float SkeletalAppearance2::getUniformScale() const { return *m_scaleVar; }

void SkeletalAppearance2::incrementDetailLevel()
{
    const int next = m_shownLod + 1;
    m_shownLod = next > m_highestLoadedLod ? m_highestLoadedLod : next;
}

void SkeletalAppearance2::decrementDetailLevel()
{
    const int next = m_shownLod - 1;
    m_shownLod = next < 0 ? 0 : next;
}

void SkeletalAppearance2::setDetailLevel(int index)
{
    const int clamped = index >= 0 ? index : 0;
    m_shownLod = clamped > m_highestLoadedLod ? m_highestLoadedLod : clamped;
}

void SkeletalAppearance2::setPlannedLodIndex(int plannedLodIndex)
{
    if (m_highestLoadedLod >= 0)
    {
        m_plannedLod = plannedLodIndex;
        m_plannedLodFrame = Os::getNumberOfUpdates();
    }
}

void SkeletalAppearance2::onScaleModified(const Vector &, const Vector &newScale)
{
    // the non uniform scale of the base class is reduced to its y component; a positive y scale is applied to every skeleton
    if (newScale.y > 0.0f)
    {
        *m_scaleVar = newScale.y;
        const float scale = *m_scaleVar;
        for (size_t i = 0; i < m_lodSkeletons->size(); ++i)
            (*m_lodSkeletons)[i]->setScale(scale);
    }
}

// ======================================================================================================================
// transform modifiers
// ======================================================================================================================

void SkeletalAppearance2::clearAllTransformModifiers()
{
    if (m_modifiers)
    {
        for (size_t i = 0; i < m_modifiers->size(); ++i)
            delete (*m_modifiers)[i];
        m_modifiers->clear();
    }
    for (size_t i = 0; i < m_lodSkeletons->size(); ++i)
        if ((*m_lodSkeletons)[i])
            (*m_lodSkeletons)[i]->clearAllTransformModifiers();
}

// the modifier is owned here and attached to every skeleton that has the transform
void SkeletalAppearance2::addTransformModifierTakeOwnership(const CrcString &transformName, TransformModifier *modifier)
{
    if (!m_modifiers)
        m_modifiers = new std::vector<AttachedTransformModifier *>();
    m_modifiers->push_back(new AttachedTransformModifier(transformName, modifier));

    for (size_t i = 0; i < m_lodSkeletons->size(); ++i)
    {
        Skeleton *const skeleton = (*m_lodSkeletons)[i];
        if (skeleton)
        {
            bool found = false;
            int transformIndex = -1;
            skeleton->findTransformIndex(transformName, &transformIndex, &found);
            if (found)
                skeleton->attachTransformModifier(transformIndex, modifier);
        }
    }
}

// ======================================================================================================================
// attachments (weapons, tools ...)
// ======================================================================================================================

// the attached object follows the named transform of the skeleton
void SkeletalAppearance2::attach(Object *object, const CrcString &transformName)
{
    if (!object)
        return;
    if (!object->getAppearance())
    {
        WarningStrictFatal("appearance [%s]: tried to attach object [%s] with NULL appearance.", getAppearanceTemplateName(), object->getObjectTemplateName());
        return;
    }

    if (!m_attachments)
        m_attachments = new std::vector<AttachedAppearance *>();

    AttachedAppearance *const attached = new AttachedAppearance(object, transformName, static_cast<int>(m_lodSkeletons->size()));
    m_attachments->push_back(attached);

    int lodIndex = 0;
    for (size_t i = 0; i < m_lodSkeletons->size(); ++i, ++lodIndex)
        attached->lookupTransformIndex(lodIndex, *(*m_lodSkeletons)[i]);

    if (object->isInWorld())
        object->removeFromWorld();   // attached objects are drawn through their parent

    updateExtentWithLod(m_boxExtent, m_shownLod);
}

void SkeletalAppearance2::detach(const Object *object)
{
    if (!object)
        return;
    if (m_attachments)
    {
        for (size_t i = 0; i < m_attachments->size(); ++i)
        {
            if ((*m_attachments)[i]->getObject() == object)
            {
                delete (*m_attachments)[i];
                m_attachments->erase(m_attachments->begin() + static_cast<std::ptrdiff_t>(i));
                updateExtentWithLod(m_boxExtent, m_shownLod);
                return;
            }
        }
    }
    WarningStrictFatal("appearance [%s]: tried to detach non-attached [%s]", getAppearanceTemplateName(), object->getObjectTemplateName());
}

int SkeletalAppearance2::getAttachedAppearanceCount() const { return m_attachments ? static_cast<int>(m_attachments->size()) : 0; }

Appearance *SkeletalAppearance2::getAttachedAppearance(int index) { return (*m_attachments)[static_cast<size_t>(index)]->getAppearance(); }
const Appearance *SkeletalAppearance2::getAttachedAppearance(int index) const { return (*m_attachments)[static_cast<size_t>(index)]->getAppearance(); }
Object *SkeletalAppearance2::getAttachedObject(int index) { return (*m_attachments)[static_cast<size_t>(index)]->getObject(); }
const Object *SkeletalAppearance2::getAttachedObject(int index) const { return (*m_attachments)[static_cast<size_t>(index)]->getObject(); }
const CrcString &SkeletalAppearance2::getAttachedAppearanceTransformName(int index) const { return (*m_attachments)[static_cast<size_t>(index)]->getTransformName(); }
void SkeletalAppearance2::hideAttachment(int index, bool hide) { (*m_attachments)[static_cast<size_t>(index)]->setHidden(hide); }
bool SkeletalAppearance2::isAttachmentHidden(int index) const { return (*m_attachments)[static_cast<size_t>(index)]->isHidden(); }

int SkeletalAppearance2::findAttachmentIndexByHardpoint(const CrcString &hardpointName) const
{
    const int count = getAttachedAppearanceCount();
    for (int i = 0; i < count; ++i)
        if (getAttachedAppearanceTransformName(i) == hardpointName)
            return i;
    return -1;
}

Object *SkeletalAppearance2::findAttachedObject(const CrcString &hardpointName)
{
    const int index = findAttachmentIndexByHardpoint(hardpointName);
    if (index < 0)
        return nullptr;
    return getAttachedObject(index);
}

// ======================================================================================================================
// wearables
// ======================================================================================================================

void SkeletalAppearance2::wear(Object *object)
{
    if (!object)
    {
        WarningStrictFatal("attempted to wear a NULL object on SkeletalAppearance [%s].", getOwner() ? getOwner()->getDebugName() : "<null object>");
        return;
    }
    if (m_wornLocked)
        return;

    Appearance *const wearableAppearance = object->getAppearance();
    if (!wearableAppearance || !wearableAppearance->asSkeletalAppearance2())
    {
        WarningStrictFatal("attempted to wear object [%s] on SkeletalAppearance [%s] but wearable is null or non-skeletal.", object->getDebugName(),
                           getOwner() ? getOwner()->getDebugName() : "<null object>");
        return;
    }

    if (!m_wornObjects)
        m_wornObjects = new std::vector<Watcher<Object> *>();
    m_wornObjects->push_back(new Watcher<Object>(object));
    markAsDirty();
}

void SkeletalAppearance2::stopWearing(const Object *object)
{
    if (!object)
    {
        WarningStrictFatal("unwear failed: object arg in NULL.");
        return;
    }
    if (m_wornLocked)
        return;
    if (!m_wornObjects)
    {
        WarningStrictFatal("unwear failed: no items worn.");
        return;
    }
    for (size_t i = 0; i < m_wornObjects->size(); ++i)
    {
        Watcher<Object> *const watcher = (*m_wornObjects)[i];
        if (watcher->getPointer() == object)
        {
            m_wornObjects->erase(m_wornObjects->begin() + static_cast<std::ptrdiff_t>(i));
            delete watcher;
            markAsDirty();
            return;
        }
    }
    WarningStrictFatal("unwear failed: object [%s] not worn.", object->getDebugName());
}

void SkeletalAppearance2::lockWearables() { m_wornLocked = true; }

int SkeletalAppearance2::getWearableCount() const
{
    if (!m_wornObjects)
        return 0;
    const_cast<SkeletalAppearance2 *>(this)->removeDeletedWearables();
    return static_cast<int>(m_wornObjects->size());
}

Object *SkeletalAppearance2::getWearableObject(int index) const { return (*m_wornObjects)[static_cast<size_t>(index)]->getPointer(); }

SkeletalAppearance2 *SkeletalAppearance2::getWearableAppearance(int index)
{
    Object *const object = getWearableObject(index);
    Appearance *const appearance = object ? object->getAppearance() : nullptr;
    return appearance ? static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : nullptr;
}

const SkeletalAppearance2 *SkeletalAppearance2::getWearableAppearance(int index) const
{
    const Object *const object = getWearableObject(index);
    const Appearance *const appearance = object ? object->getAppearance() : nullptr;
    return appearance ? static_cast<const SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : nullptr;
}

// ======================================================================================================================
// extent delegate / exact extents
// ======================================================================================================================

void SkeletalAppearance2::setExtentDelegateObject(const Object *object)
{
    if (m_extentSource.getPointer() != object)
        m_extentSource = object;
    extentChanged();
}

const BoxExtent &SkeletalAppearance2::getApproximateMeshExtent()
{
    if (m_cachedMeshBox && !isLodDirty(m_shownLod))
    {
        if (m_extentSource.getPointer())
            return getDelegateBoxExtent(true);
        return *m_cachedMeshBox;
    }
    return getExactMeshExtent();
}

// the union of the display lod primitives' bounding boxes (a lower lod when this one is not built)
const BoxExtent &SkeletalAppearance2::getExactMeshExtent()
{
    const bool lodReady = rebuildIfDirtyAndAvailable();

    if (!m_cachedMeshBox)
        m_cachedMeshBox = new BoxExtent();

    if (lodReady && !(*m_lodPrimitives)[static_cast<size_t>(m_shownLod)].empty())
    {
        const ShaderPrimitiveVector &primitives = getDisplayLodShaderPrimitives();
        Vector minimum(FLT_MAX, FLT_MAX, FLT_MAX);
        Vector maximum(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        bool any = false;
        for (size_t i = 0; i < primitives.size(); ++i)
        {
            Vector primitiveMinimum(0.0f, 0.0f, 0.0f);
            Vector primitiveMaximum(0.0f, 0.0f, 0.0f);
            if (primitives[i] && calculatePrimitiveBoundingBox(*primitives[i], primitiveMinimum, primitiveMaximum))
            {
                any = true;
                minimum.x = primitiveMinimum.x < minimum.x ? primitiveMinimum.x : minimum.x;
                minimum.y = primitiveMinimum.y < minimum.y ? primitiveMinimum.y : minimum.y;
                minimum.z = primitiveMinimum.z < minimum.z ? primitiveMinimum.z : minimum.z;
                maximum.x = maximum.x < primitiveMaximum.x ? primitiveMaximum.x : maximum.x;
                maximum.y = maximum.y < primitiveMaximum.y ? primitiveMaximum.y : maximum.y;
                maximum.z = maximum.z < primitiveMaximum.z ? primitiveMaximum.z : maximum.z;
            }
        }
        if (any)
        {
            AxialBox box;
            box.setMin(minimum);
            box.setMax(maximum);
            m_cachedMeshBox->setBox(box);
            return m_extentSource.getPointer() ? getDelegateBoxExtent(true) : *m_cachedMeshBox;
        }
    }

    if (m_shownLod < 1)
    {
        AxialBox box;
        box.setMin(Vector(0.0f, 0.0f, 0.0f));
        box.setMax(Vector(0.0f, 0.0f, 0.0f));
        m_cachedMeshBox->setBox(box);
        m_cachedMeshBox->setSphere(Sphere(Vector(0.0f, 0.0f, 0.0f), 1.0f));
    }
    else
    {
        // fall back on the next lower numbered (more detailed) lod's extent
        --m_shownLod;
        getExactMeshExtent();
        ++m_shownLod;
    }
    return m_extentSource.getPointer() ? getDelegateBoxExtent(true) : *m_cachedMeshBox;
}
