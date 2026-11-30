// Skeleton.h -- the runtime skeleton of a SkeletalAppearance2: BasicSkeletonTemplate "segments" attached to each other plus hardpoints, the per frame
// joint-to-root evaluation from the animation resolver, and what is derived from it (bind pose model-to-root, extent).
//
// Objects of the original:
//   Skeleton (0x44; constructor, destructor; pool "Skeleton memoryBlockManager")
//     +0x00 TransformAnimationResolver &   +0x04 transform count   +0x08 vector<Segment *> *   +0x0c / +0x10 joint-to-root store / its 32 byte aligned
//     array (0x30 per transform)   +0x14 / +0x18 bind pose model-to-root store / aligned array (0x40 per transform)   +0x1c / +0x20 / +0x24 frame numbers
//     of the last joint-to-root / bind pose / extent pass   +0x28 SkeletonTransformNameMap *   +0x2c BoxExtent *   +0x30 bool modifying
//     +0x34 LocalShaderPrimitive *   +0x38 Transform * scale transform   +0x3c float scale   +0x40 map<int, TransformModifier *> *
//   Skeleton::Segment (0x34; pool "Skeleton::Segment memoryBlockManager")
//     +0x00 const BasicSkeletonTemplate &   +0x04 parent Segment *   +0x08 parent-local transform index   +0x0c first / +0x10 last / +0x14 parent global
//     transform index   +0x18 bind pose model-to-joint transforms   +0x1c ModelToJointInfo *   +0x20 vector<Hardpoint *> *
//     +0x24 map<const CrcString *, int> * (hardpoint name -> local index)   +0x28 vector<int> resolver index per joint
//   Skeleton::Hardpoint (0x44; pool "Skeleton::Hardpoint memoryBlockManager")
//     +0x00 PersistentCrcString name   +0x10 Transform local-to-parent   +0x40 parent-local transform index
//   SkeletonTransformNameMap: +4 const Skeleton *
// Not implemented (draw paths that need ShaderPrimitive / Graphics): Skeleton::LocalShaderPrimitive,
// Skeleton::addShaderPrimitives, drawNow, drawJointFramesNow, Segment::drawHardpointsNow.
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETON_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETON_H

#include "CrcStrings.h"
#include "SkeletalAnimation.h"
#include "SkeletonTemplate.h"
#include "SoftwareBlendSkinning.h"
#include "Transform.h"
#include "Vector.h"

#include <map>
#include <vector>

class BoxExtent;
class SkeletalAppearance2;
class SkeletonTransformNameMap;
class TransformAnimationResolver;
class TransformModifier;

class Skeleton
{
public:
    class Segment;
    class Hardpoint;
    using TransformVector = BasicSkeletonTemplate::TransformVector;

    enum TransformType
    {
        TT_joint,
        TT_hardpoint
    };

    // ---- class-wide ---------------------------------------------------------------------------------------------------------------------
    static void install();      // the three pools and the ExitChain entry "Skeleton"
    static void remove();
    static bool isInstalled();

    static void *operator new(size_t requested);
    static void  operator delete(void *block);

    // ---- life cycle (BasicSkeletonTemplate::createSkeleton is "new Skeleton(*this, resolver)") ---------------------------------------------
    Skeleton(const BasicSkeletonTemplate &rootSegment, TransformAnimationResolver &resolver);
    ~Skeleton();

    // ---- building: everything between begin and end ------------------------------------------------------------------------------------
    void beginSkeletonModification();                                                     // forgets the transform modifiers too
    void endSkeletonModification();
    int  attachSkeletonSegment(const BasicSkeletonTemplate &segmentTemplate, CrcString const &hostJoint);         // the new segment's number
    void removeSkeletonSegment(int segment);
    void removeAllSegments();
    void addHardpoint(CrcString const &name, CrcString const &parentName, const Transform &toParent);
    void removeAllHardpoints();                                                           // Segment::removeAllHardpoints per segment

    // ---- names and indices ----------------------------------------------------------------------------------------------------------------
    void findTransformIndex(CrcString const &name, int *index, bool *found) const;
    const Transform *findTransform(CrcString const &name) const;
    int  getTransformIndex(CrcString const &name) const;                                  // Fatal "failed to find transform named [%s]"
    int  getParentTransformIndex(int child) const;
    CrcString const &getTransformName(int index) const;                                   // Fatal "failed to find transform name for given index [%d]"
    const TransformNameMap &getTransformNameMap() const;
    int  getTransformCount() const { return m_count; }

    // ---- per-frame products (each computed at most once per Os update) --------------------------------------------------------------------
    const Transform          *getJointToRootTransformArray() const;
    const PoseModelTransform *getBindPoseModelToRootTransforms() const;
    const BoxExtent          *getExtent() const;
    // public so the differential test can drive them
    void calculateJointToRootTransforms() const;
    void calculateBindPoseModelToRootTransforms() const;
    void calculateExtent() const;

    TransformAnimationResolver       &getAnimationResolver() { return m_resolver; }
    const TransformAnimationResolver &getAnimationResolver() const { return m_resolver; }

    void  setScale(float uniformScale);
    float getScale() const { return m_uniformScale; }

    void clearAllTransformModifiers();
    void attachTransformModifier(int index, TransformModifier *modifier);                   // an existing entry for the index stays

    SkeletalAppearance2 *getSkeletalAppearance() const;

    // ---- inspection (tests, diagnostics) ----------------------------------------------------------------------------------------------
    int  getSegmentCount() const;
    const Segment *getSegment(int segment) const;
    bool isModifyingSkeleton() const { return m_building; }
    int  getFrameLastJointToRootCalculate() const { return m_poseFrame; }
    const Transform &getScaleTransform() const { return *m_rootScale; }   // +0x38 (handed to the original code by the differential test)

private:
    using ModifierTable = std::map<int, TransformModifier *>;
    using SegmentList   = std::vector<Segment *>;

    Skeleton(const Skeleton &) = delete;
    Skeleton &operator=(const Skeleton &) = delete;

    int  segmentHolding(int globalIndex) const;
    void locateInSegments(CrcString const &name, int &segment, int &local, bool &found) const;
    void relinkSegments();
    void sizeTransformStores(int total);

    TransformAnimationResolver &m_resolver;           // +0x00
    int                         m_count;              // +0x04
    SegmentList                *m_segments;           // +0x08
    unsigned char              *m_poseStore;          // +0x0c
    mutable Transform          *m_pose;               // +0x10 joint-to-root
    unsigned char              *m_skinStore;          // +0x14
    mutable PoseModelTransform *m_skin;               // +0x18 bind pose model-to-root
    mutable int                 m_poseFrame;          // +0x1c
    mutable int                 m_skinFrame;          // +0x20
    mutable int                 m_extentFrame;        // +0x24
    SkeletonTransformNameMap   *m_names;              // +0x28
    mutable BoxExtent          *m_box;                // +0x2c
    bool                        m_building;           // +0x30
    void                       *m_debugPrimitive;     // +0x34 LocalShaderPrimitive (draw path, never created here)
    Transform                  *m_rootScale;          // +0x38
    float                       m_uniformScale;       // +0x3c
    ModifierTable              *m_modifiers;          // +0x40
};

// ----------------------------------------------------------------------------------------------------------------------------------------------
class Skeleton::Hardpoint
{
public:
    Hardpoint(CrcString const &label, const Transform &offset, int parentSlot);
    static void *operator new(size_t requested);
    static void  operator delete(void *block);

    CrcString const &getName() const { return m_label; }
    Transform const &getLocalToParent() const { return m_offset; }
    int              getParentLocalTransformIndex() const { return m_parentSlot; }

private:
    Hardpoint(const Hardpoint &) = delete;
    Hardpoint &operator=(const Hardpoint &) = delete;

    PersistentCrcString m_label;        // +0x00
    Transform           m_offset;       // +0x10
    int                 m_parentSlot;   // +0x40
};

// ----------------------------------------------------------------------------------------------------------------------------------------------
class Skeleton::Segment
{
public:
    using AttachmentChain = BasicSkeletonTemplate::AttachmentChain;

    static int transformCountAccumulate(int sum, const Segment *item);
    static void *operator new(size_t requested);
    static void  operator delete(void *block);

    Segment(const BasicSkeletonTemplate &pattern, Segment *above, int aboveSlot);
    ~Segment();

    void findLocalTransformIndex(CrcString const &wanted, int &local, bool &hit) const;
    void findParentIndex(int local, const Segment *&holder, int &holderLocal, bool &hit) const;
    CrcString const &getTransformName(int local) const;
    void setupBindPoseModelToJointTransforms(const AttachmentChain &links, const Transform &aboveModelToJoint);
    void addHardpoint(CrcString const &label, int parentLocal, const Transform &offset);
    void removeAllHardpoints();
    void calculateHardpointToRootTransforms(int firstGlobal, Transform *poses) const;
    void buildTransformResolverJointIndexMap(const TransformAnimationResolver &lookup);

    const BasicSkeletonTemplate &getSkeletonTemplate() const { return m_source; }
    bool           isAttached() const { return m_parent != nullptr; }
    Segment       &getParentSegment() { return *m_parent; }
    const Segment *getParentSegmentPointer() const { return m_parent; }
    int  getParentLocalTransformIndex() const { return m_parentLocal; }
    int  getFirstTransformIndex() const { return m_first; }
    int  getLastTransformIndex() const { return m_last; }
    void setFirstTransformIndex(int global) { m_first = global; }
    void setLastTransformIndex(int global) { m_last = global; }
    int  getParentGlobalTransformIndex() const { return m_parentGlobal; }
    void setParentGlobalTransformIndex(int global) { m_parentGlobal = global; }
    const TransformVector &getBindPoseModelToJointTransforms() const { return *m_modelToJoint; }
    const BasicSkeletonTemplate::ModelToJointInfo *getModelToJointInfo() const { return m_modelToJointHandle; }
    const std::vector<int> &getTransformResolverJointIndexMap() const { return m_resolverIndex; }
    int  getHardpointCount() const { return (m_points != nullptr) ? static_cast<int>(m_points->size()) : 0; }
    const Hardpoint *getHardpoint(int which) const { return (*m_points)[static_cast<size_t>(which)]; }

private:
    // hardpoints by name, CrcString operator< on the pointed-to names
    struct ByName
    {
        bool operator()(const CrcString *left, const CrcString *right) const { return *left < *right; }
    };
    using PointList  = std::vector<Hardpoint *>;
    using PointIndex = std::map<const CrcString *, int, ByName>;

    Segment(const Segment &) = delete;
    Segment &operator=(const Segment &) = delete;

    const BasicSkeletonTemplate                   &m_source;              // +0x00
    Segment                                       *m_parent;              // +0x04
    int                                            m_parentLocal;         // +0x08
    int                                            m_first;               // +0x0c
    int                                            m_last;                // +0x10
    int                                            m_parentGlobal;        // +0x14
    const TransformVector                         *m_modelToJoint;        // +0x18
    const BasicSkeletonTemplate::ModelToJointInfo *m_modelToJointHandle;  // +0x1c
    PointList                                     *m_points;              // +0x20
    PointIndex                                    *m_pointIndex;          // +0x24
    std::vector<int>                               m_resolverIndex;       // +0x28
};

// ----------------------------------------------------------------------------------------------------------------------------------------------
// the skeleton seen as a TransformNameMap (vtable: destructor, findTransformIndex, getTransformIndex
// getTransformCount, getTransformName)
class SkeletonTransformNameMap final : public TransformNameMap
{
public:
    explicit SkeletonTransformNameMap(const Skeleton *owner) : m_owner(owner) {}
    void findTransformIndex(CrcString const &wanted, int *slot, bool *hit) const override { m_owner->findTransformIndex(wanted, slot, hit); }
    int  getTransformIndex(CrcString const &wanted) const override { return m_owner->getTransformIndex(wanted); }
    int  getTransformCount() const override { return m_owner->getTransformCount(); }
    CrcString const &getTransformName(int slot) const override { return m_owner->getTransformName(slot); }
private:
    const Skeleton *m_owner;   // +4
};

// BasicSkeletonTemplate::createSkeleton(TransformAnimationResolver &) as a free function
Skeleton *createSkeletonFromTemplate(const BasicSkeletonTemplate &, TransformAnimationResolver &);

#endif
