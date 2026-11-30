// SkeletalAppearance2.h -- the appearance of a skeletal creature or wearable: one skeleton per level of detail driven by the animation resolver, the
// mesh generators of each level composited into shader primitives, attached objects (weapons ...), worn objects (clothing), customization, level of
// detail selection and the fade-in.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETALAPPEARANCE2_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETALAPPEARANCE2_H

#include "Appearance.h"
#include "BoxExtent.h"
#include "CrcStrings.h"
#include "MeshGeneratorInterfaces.h"
#include "Object.h"
#include "Quaternion.h"
#include "Vector.h"
#include "Watcher.h"

#include <set>
#include <utility>
#include <vector>

class AnimationEnvironment;
class ConfigFile;
class CollisionInfo;
class CompositeMesh;
class CustomizationData;
class CustomizationDataAdapter;
class MeshConstructionHelper;
class MeshGenerator;
class MeshGeneratorTemplate;
class Object;
class ShaderPrimitive;
class SkeletalAppearanceTemplate;
class Skeleton;
class TransformAnimationController;
class TransformAnimationResolver;
class TransformModifier;

// [[nodiscard]] marks the side-effect free const queries (isDetailLevelAvailable and areAllMeshGeneratorsReadyForDetailLevel start loads and are
// also called for that alone, so they stay unmarked).
class SkeletalAppearance2 : public Appearance
{
public:
    using MeshGeneratorVector       = std::vector<MeshGenerator *>;
    using MeshGeneratorVectorVector = std::vector<MeshGeneratorVector>;
    using SkeletonVector            = std::vector<Skeleton *>;
    using ShaderPrimitiveVector     = std::vector<ShaderPrimitive *>;
    using ContainsDestroyedAttachmentWearableCallback = void (*)(Object &);

    class AttachedAppearance;
    class AttachedTransformModifier;
    class SkeletonSegmentDescriptor;
    class ResolverHost;

    // +0x130; the 2005 build knows these four states
    enum FadeState
    {
        FS_uninitialized,
        FS_waitingForLoadCompletion,
        FS_fadingIn,
        FS_notFading
    };

    // The draw-side seams.  Every member is optional: an unset one logs "UNIMPLEMENTED SkeletalAppearance2::Services::<name>" once and the documented
    // fallback is taken.
    struct Services
    {
        // the sink of SkeletalMeshGeneratorTemplate::addShaderPrimitives (SoftwareBlendSkeletalShaderPrimitive creation): append the
        // primitives made from `mesh` for the level of detail
        void (*createShaderPrimitives)(SkeletalAppearance2 &owner, int lod, CustomizationDataAccess *customization, const MeshConstructionHelper &mesh,
                                       ShaderPrimitiveVector &out) = nullptr;
        // SoftwareBlendSkeletalShaderPrimitive::setEveryOtherFrameSkinningEnabled
        void (*setEveryOtherFrameSkinningEnabled)(ShaderPrimitive &primitive, bool on) = nullptr;
        // SoftwareBlendSkeletalShaderPrimitive::calculateBoundingBox -- false for a primitive of another kind
        bool (*calculatePrimitiveBoundingBox)(const ShaderPrimitive &primitive, Vector &low, Vector &high) = nullptr;
        // the primitive's deleting destructor (vtable slot 0); unset, the object is deleted
        void (*destroyShaderPrimitive)(ShaderPrimitive *primitive) = nullptr;
        // the batch renderer draws a batched appearance instead of its primitives
        // FullGeometrySkeletalAppearanceBatchRenderer::install binds it
        void (*addToBatchRenderer)(const SkeletalAppearance2 &owner) = nullptr;
    };
    static void setServices(const Services &replacement);   // a null member brings the UNIMPLEMENTED fallback back
    static const Services &getServices();                   // the batch renderer adds its member to what the primitive class installed
    static void clearServices();
    static int  getUnimplementedServiceCallCount();

    // ---- class-wide state -------------------------------------------------------------------------------------------------------------
    static void install();
    static void remove();
    static bool isInstalled();

    // Improvement (no original counterpart): [ClientImprovements] fastAppearances (default on; enabled=0 or
    // fastAppearances=0: the original behaviour).  SetupClientSkeletalAnimationFull::install reads it (a null configuration: on); it switches
    //   * the level of detail clock: a level of detail that was not shown for freeShaderPrimitiveFrameCount frames gives up its primitives
    //     (in unloadUnusedResources).  The original counts drawn frames, i.e. 1/30 s each; at a higher frame rate the same count is a shorter time, so a
    //     level of detail is freed (and later rebuilt) more often the higher the frame rate.  With the key on, the frames are the frames of the
    //     original's pacing (HighFrameRate::getOriginalFrameCount: every drawn frame at 30 frames a second, 1/30 s + 20 us of drawn frames above), so a level of
    //     detail is kept as long in real time as the original keeps it;
    //   * the graphics side (FastAppearances.h): the sorter's draws leave out the light list and alpha fade calls that hand the plugin what it holds already.
    // Not the original's: the switch is meant to be set once at install (the level of detail stamps of the two clocks are not comparable).
    static void configureFastAppearances(const ConfigFile *config);
    static void setFastAppearancesForTesting(bool on);
    [[nodiscard]] static bool isFastAppearancesEnabled();
    // the clock of the level of detail bookkeeping (m_lodLastUsedFrame, unloadUnusedResources): Os::getNumberOfUpdates (the original) or, with fastAppearances, the frames
    // of the original's pacing
    [[nodiscard]] static int getLodFrameNumber();

    static void  setDetailLevelBias(float bias);
    [[nodiscard]] static float getDetailLevelBias();
    static void  setContainsDestroyedAttachmentWearableCallback(ContainsDestroyedAttachmentWearableCallback onDestroyed);
    static void  getMaximumDesiredDetailLevel(bool &on, int &lod);
    static void  setMaximumDesiredDetailLevel(bool on, int lod);
    static void  getBatchRenderScreenFraction(bool &on, float &fraction);
    static void  setBatchRenderScreenFraction(bool on, float fraction);
    // TEST SWITCH without an original counterpart: 1 forces the batcher on, 0 off, -1 (default) follows the saved option disableBatcher.
    // FullGeometrySkeletalAppearanceBatchRenderer::install sets it from SWG_REPLAY_BATCH_RENDERER.
    static void  setBatchRendererTestOverride(int mode);
    static void  setUiContextEnabled(bool on);
    [[nodiscard]] static bool  getUiContextEnabled();
    static CompositeMesh &getCompositeMesh();
    // the screen fraction table install() builds: entry i = {upper, lower} screen fraction of level i
    static void  getLodScreenFractions(int lod, float &upper, float &lower);
    static void  buildLodScreenFractionTable(float lod1Fraction, float lod2Fraction, float lod3Fraction);

    static void *operator new(size_t requested);
    static void  operator delete(void *block);

    // ---- life cycle ---------------------------------------------------------------------------------------------------------------------
    explicit SkeletalAppearance2(const SkeletalAppearanceTemplate *sourceTemplate);
    ~SkeletalAppearance2() override;

    // ---- Appearance overrides -----------------------------------------------------------------------------------------------------------
    void *asSkeletalAppearance2() override;
    const void *asSkeletalAppearance2() const override;
    bool collide(const Vector &from_o, const Vector &to_o, const void *parameters, void *result) const override;
    bool implementsCollide() const override;
    bool isLoaded() const override;
    const Extent *getExtent() const override;
    AxialBox getTangibleExtent() const override;
    const Sphere *getSphere() const override;
    float alter(float elapsed) override;
    void render() const override;
    void setCustomizationData(CustomizationData *customization) override;
    void addCustomizationVariables(CustomizationData &customization) const override;
    bool findHardpoint(const CrcString &name, Transform &out) const override;

    // ---- skeletons and meshes -----------------------------------------------------------------------------------------------------------
    bool collideForceGeometryUpdate(const Vector &from_o, const Vector &to_o, CollisionInfo &result) const;
    [[nodiscard]] int             getSkeletonLodCount() const;
    [[nodiscard]] const Skeleton &getSkeleton(int lod) const;
    Skeleton       &getSkeleton(int lod);                                      // rebuilds a dirty level
    SkeletonVector       &getSkeletons() { return *m_lodSkeletons; }
    const SkeletonVector &getSkeletons() const { return *m_lodSkeletons; }
    [[nodiscard]] const Skeleton *getDisplayLodSkeleton() const;
    Skeleton       *getDisplayLodSkeleton();
    [[nodiscard]] int  getDetailLevelCount() const;
    bool isDetailLevelAvailable(int lod) const;
    bool rebuildIfDirtyAndAvailable();                                         // rebuilds the shown level
    void rebuildMesh(int lod);

    void setShowMesh(bool visible) { m_meshVisible = visible; }
    bool getShowMesh() const { return m_meshVisible; }
    void setShowAttachments(bool visible) { m_attachmentsVisible = visible; }
    bool getShowAttachments() const { return m_attachmentsVisible; }
    void setShowExactMeshExtent(bool visible) { m_meshBoxVisible = visible; }
    bool getShowExactMeshExtent() const { return m_meshBoxVisible; }

    TransformAnimationController       *getAnimationController();
    [[nodiscard]] const TransformAnimationController *getAnimationController() const;
    TransformAnimationResolver         &getAnimationResolver() { return *m_resolver; }
    const TransformAnimationResolver   &getAnimationResolver() const { return *m_resolver; }
    AnimationEnvironment               &getAnimationEnvironment() { return *m_environment; }
    [[nodiscard]] const SkeletalAppearanceTemplate   &getSkeletalAppearanceTemplate() const;
    void overrideSkeletonNextRender(const SkeletonVector &replacementSkeletons);
    CustomizationData *fetchCustomizationData();

    // ---- attachments and wearables --------------------------------------------------------------------------------------------------------
    void attach(Object *item, const CrcString &jointName);
    void detach(const Object *item);
    [[nodiscard]] int               getAttachedAppearanceCount() const;
    Appearance       *getAttachedAppearance(int slot);
    [[nodiscard]] const Appearance *getAttachedAppearance(int slot) const;
    Object           *getAttachedObject(int slot);
    [[nodiscard]] const Object     *getAttachedObject(int slot) const;
    [[nodiscard]] const CrcString  &getAttachedAppearanceTransformName(int slot) const;
    void hideAttachment(int slot, bool hidden);
    [[nodiscard]] bool isAttachmentHidden(int slot) const;
    [[nodiscard]] int  findAttachmentIndexByHardpoint(const CrcString &jointName) const;
    Object *findAttachedObject(const CrcString &jointName);

    void wear(Object *item);
    void stopWearing(const Object *item);
    void lockWearables();
    [[nodiscard]] int  getWearableCount() const;
    [[nodiscard]] Object *getWearableObject(int slot) const;                                 // inline in the original (the watcher's target)
    SkeletalAppearance2       *getWearableAppearance(int slot);
    [[nodiscard]] const SkeletalAppearance2 *getWearableAppearance(int slot) const;

    // ---- extents ----------------------------------------------------------------------------------------------------------------------
    const BoxExtent &getApproximateMeshExtent();
    const BoxExtent &getExactMeshExtent();
    [[nodiscard]] const BoxExtent &getDelegateBoxExtent(bool exactMesh) const;
    void setExtentDelegateObject(const Object *source);

    // ---- animation environment ---------------------------------------------------------------------------------------------------------
    void setDesiredVelocity(const Vector &velocity_o);
    [[nodiscard]] const Vector &getDesiredVelocity() const;
    void getObjectLocomotion(Quaternion &outRotation, Vector &outTranslation, float elapsed) const;
    void setTargetObject(const Object *target);
    [[nodiscard]] const Object *getTargetObject() const;
    void setTargetPosition_w(const Vector &point_w);
    bool isTargetPositionValid() const { return m_targetPointKnown; }
    const Vector &getTargetPosition_w() const { return m_targetPoint_w; }
    const Vector &getDirectionToTarget() const { return *m_targetDirectionVar; }
    void setYawDirection(int direction);
    [[nodiscard]] float getUniformScale() const;

    // ---- level of detail ------------------------------------------------------------------------------------------------------------------
    void setUserControlledDetailLevel(bool pinned) { m_lodPinnedByUser = pinned; }
    bool getUserControlledDetailLevel() const { return m_lodPinnedByUser; }
    void incrementDetailLevel();
    void decrementDetailLevel();
    void setDetailLevel(int lod);
    int  getDisplayLodIndex() const { return m_shownLod; }
    [[nodiscard]] int  calculateDisplayLodIndex(float screenFraction, int previousLod) const;
    void setPlannedLodIndex(int lod);
    int  getPlannedLodIndex() const { return m_plannedLod; }
    int  getPlannedLodSetFrameNumber() const { return m_plannedLodFrame; }
    int  getMaxAvailableDetailLevelIndex() const { return m_highestLoadedLod; }
    void setEveryOtherFrameSkinningEnabled(bool on) { m_alternateFrameSkinning = on; }
    bool getEveryOtherFrameSkinningEnabled() const { return m_alternateFrameSkinning; }
    void setForceHardSkinningEnabled(bool on) { m_hardSkinningForced = on; }
    bool getForceHardSkinningEnabled() const { return m_hardSkinningForced; }

    // ---- transform modifiers ----------------------------------------------------------------------------------------------------------
    void clearAllTransformModifiers();
    void addTransformModifierTakeOwnership(const CrcString &jointName, TransformModifier *modifier);

    // ---- fading -----------------------------------------------------------------------------------------------------------------------
    FadeState getFadeState() const { return static_cast<FadeState>(m_fade); }
    float     getFadeFraction() const { return m_fadeAmount; }
    bool      isFading() const { return m_fade != FS_notFading; }

    // ---- bookkeeping ----------------------------------------------------------------------------------------------------------------------
    void markAsDirty();                                                        // every level needs a rebuild
    void unloadUnusedResources();
    [[nodiscard]] bool areShaderPrimitivesReadyForDetailLevel(int lod) const;
    bool areAllMeshGeneratorsReadyForDetailLevel(int lod) const;
    [[nodiscard]] const MeshGeneratorVector   &getOwnedMeshGeneratorsForDetailLevel(int lod) const;
    [[nodiscard]] const ShaderPrimitiveVector &getDisplayLodShaderPrimitives() const;
    ShaderPrimitiveVector       &getDisplayLodShaderPrimitives();
    int  getLastMostRecentlyUsedFrame(int lod) const { return (*m_lodLastUsedFrame)[static_cast<size_t>(lod)]; }
    [[nodiscard]] bool isLodDirty(int lod) const;                                            // the level's vector<bool> bit
    void removeDeletedWearables();
    void updateDpvsTestObjectWithExtents() const;
    void updateExtentWithLod(BoxExtent &box, int lod) const;
    void calculateExtentDeltas(int lod, Vector &lowDelta, Vector &highDelta) const;
    void getNoAttachmentExtent(BoxExtent &box, int lod) const;
    void handleFade(float elapsed);
    static void meshGeneratorModifiedCallback(const void *context, MeshGenerator &changed);
    static void getAppearanceTemplateSkeletons(const SkeletalAppearanceTemplate &source, std::set<SkeletonSegmentDescriptor> &unique,
                                               std::vector<SkeletonSegmentDescriptor> &ordered);

protected:
    void onScaleModified(const Vector &previousScale, const Vector &currentScale) override;
    DPVS::Object *getDpvsObject() const override;

private:
    SkeletalAppearance2() = delete;
    SkeletalAppearance2(const SkeletalAppearance2 &) = delete;
    SkeletalAppearance2 &operator=(const SkeletalAppearance2 &) = delete;

    using LodPrimitiveTable = std::vector<ShaderPrimitiveVector>;
    using AttachmentList    = std::vector<AttachedAppearance *>;
    using WornList          = std::vector<Watcher<Object> *>;
    using ModifierList      = std::vector<AttachedTransformModifier *>;

    void resolveAttachmentJoints(int lod);
    void collectLodGenerators(const SkeletalAppearanceTemplate &source, int lod, MeshGeneratorVector &out);
    void assembleLodMesh(CompositeMesh &mesh, int lod) const;
    void appendSkeletonSegments(Skeleton &target, int lod);
    bool rebuildLodIfReady(int lod);
    bool refreshShownLodChoice();

    AnimationEnvironment                     *m_environment;            // +0x54
    SkeletonVector                           *m_lodSkeletons;           // +0x58
    MeshGeneratorVectorVector                *m_lodGenerators;          // +0x5c owned
    CustomizationData                        *m_customization;          // +0x60
    CustomizationDataAdapter                 *m_customizationView;      // the CustomizationDataAccess face of m_customization
    bool                                      m_meshVisible;            // +0x64
    bool                                      m_attachmentsVisible;     // +0x65
    TransformAnimationResolver               *m_resolver;               // +0x68
    ResolverHost                             *m_resolverGlue;           // what the resolver asks this appearance for
    mutable const TransformAnimationResolver *m_borrowedResolver;       // +0x6c
    LodPrimitiveTable                        *m_lodPrimitives;          // +0x70
    mutable std::vector<int>                 *m_lodLastUsedFrame;       // +0x74 (embedded in the original)
    AttachmentList                           *m_attachments;            // +0x80
    WornList                                 *m_wornObjects;            // +0x84
    bool                                      m_wornLocked;             // +0x88
    mutable std::vector<bool>                *m_lodNeedsRebuild;        // +0x8c
    std::vector<Vector>                      *m_lodExtentLowDelta;      // +0xa0
    std::vector<Vector>                      *m_lodExtentHighDelta;     // +0xac
    mutable BoxExtent                        *m_cachedMeshBox;          // +0xb8
    bool                                      m_meshBoxVisible;         // +0xbc
    mutable int                               m_shownLod;               // +0xc0
    bool                                      m_lodPinnedByUser;        // +0xc4
    int                                       m_highestLoadedLod;       // +0xc8
    Vector                                   *m_locomotionVelocityVar;  // +0xcc environment vector
    Vector                                   *m_targetDirectionVar;     // +0xd0 environment vector
    ConstWatcher<Object>                      m_target;                 // +0xd4
    mutable bool                              m_targetPointKnown;       // +0xdc
    Vector                                    m_targetPoint_w;          // +0xe0
    mutable BoxExtent                         m_boxExtent;              // +0xec
    float                                    *m_scaleVar;               // +0x120 environment float
    int                                      *m_yawDirectionVar;        // +0x124 environment int
    DPVS::Object                             *m_dpvsTestObject;         // +0x128
    ModifierList                             *m_modifiers;              // +0x12c
    mutable int                               m_fade;                   // +0x130 FadeState
    mutable float                             m_fadeAmount;             // +0x134
    mutable bool                              m_lastRenderBatched;      // +0x138
    int                                       m_plannedLod;             // +0x13c
    int                                       m_plannedLodFrame;        // +0x140
    bool                                      m_alternateFrameSkinning; // +0x144
    bool                                      m_hardSkinningForced;     // +0x145
    ConstWatcher<Object>                      m_extentSource;           // +0x148
    mutable BoxExtent                         m_extentSourceBox;        // +0x150
    float                                     m_unloadPeriod;           // +0x184
    float                                     m_unloadClock;            // +0x188
};

#endif
