// Skeleton.cpp -- the object layouts and what is not implemented are listed in Skeleton.h.
// A Fatal of the original throws SkeletalAnimationError here with the program's message text.
#include "Skeleton.h"

#include "AnimationControllerHooks.h"
#include "BoxExtent.h"
#include "clientGraphics/RenderCpuStatistics.h"   // the breakdown (measurement only)
#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "Os.h"
#include "Quaternion.h"
#include "SkeletalAnimationCommon.h"
#include "TransformAnimationResolver.h"
#include "TransformModifier.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <numeric>
#include <string>
#include <utility>

namespace
{
    bool                s_poolsReady    = false;
    MemoryBlockManager *s_skeletonPool  = nullptr;
    MemoryBlockManager *s_segmentPool   = nullptr;
    MemoryBlockManager *s_hardpointPool = nullptr;

    void *takeFrom(MemoryBlockManager *pool, size_t bytes)
    {
        return (pool != nullptr) ? pool->allocate(false) : ::operator new(bytes);
    }

    void giveBack(MemoryBlockManager *pool, void *memory)
    {
        if (memory == nullptr)
            return;
        if (pool != nullptr)
            pool->free(memory);
        else
            ::operator delete(memory);
    }

    // the pools use the original element sizes; a Debug build's containers are larger, so an element is never smaller than the class
    MemoryBlockManager *makePool(const char *name, size_t classSize, size_t originalSize)
    {
        return new MemoryBlockManager(name, true, static_cast<int>(std::max(classSize, originalSize)), 0, 0, 0);
    }

    // 32 byte aligned view into a backing store that is 31 bytes longer than the array
    template <typename T>
    T *alignedIn(unsigned char *store)
    {
        const uintptr_t raw = reinterpret_cast<uintptr_t>(store);
        return reinterpret_cast<T *>((raw + 0x1fu) & ~static_cast<uintptr_t>(0x1fu));
    }

    // the translation part of a joint-to-root transform: the original pushes Vector::zero through the matrix row by row
    Vector originOf(const Transform &jointToRoot)
    {
        return jointToRoot.rotateTranslate_l2p(Vector(0.0f, 0.0f, 0.0f));
    }

    std::size_t at(int index)
    {
        return static_cast<std::size_t>(index);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// Skeleton::Hardpoint

void *Skeleton::Hardpoint::operator new(size_t bytes)
{
    return takeFrom(s_hardpointPool, bytes);
}

void Skeleton::Hardpoint::operator delete(void *memory)
{
    giveBack(s_hardpointPool, memory);
}

Skeleton::Hardpoint::Hardpoint(CrcString const &name, const Transform &toParent, int parentLocalIndex)
    : m_label(name),
      m_offset(toParent),
      m_parentSlot(parentLocalIndex)
{
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// Skeleton::Segment

void *Skeleton::Segment::operator new(size_t bytes)
{
    return takeFrom(s_segmentPool, bytes);
}

void Skeleton::Segment::operator delete(void *memory)
{
    giveBack(s_segmentPool, memory);
}

// a segment contributes its joints and its hardpoints
int Skeleton::Segment::transformCountAccumulate(int runningTotal, const Segment *segment)
{
    const int hardpoints = segment->getHardpointCount();
    return segment->m_source.getJointCount() + hardpoints + runningTotal;
}

// every joint starts without a resolver index; the template gains a reference
Skeleton::Segment::Segment(const BasicSkeletonTemplate &source, Segment *parent, int parentLocalIndex)
    : m_source(source),
      m_parent(parent),
      m_parentLocal(parentLocalIndex),
      m_first(-1),
      m_last(-1),
      m_parentGlobal(-1),
      m_modelToJoint(nullptr),
      m_modelToJointHandle(nullptr),
      m_points(nullptr),
      m_pointIndex(nullptr),
      m_resolverIndex(at(source.getJointCount()), -1)
{
    source.fetch();
}

// the hardpoint index and the hardpoints, the bind pose data handed back to the template, then the template reference
Skeleton::Segment::~Segment()
{
    delete m_pointIndex;
    m_pointIndex = nullptr;

    if (m_points != nullptr)
    {
        for (Hardpoint *point : *m_points)
            delete point;
        delete m_points;
        m_points = nullptr;
    }

    m_modelToJoint = nullptr;
    if (m_modelToJointHandle != nullptr)
    {
        m_source.releaseBindPoseModelToJointTransforms(m_modelToJointHandle);
        m_modelToJointHandle = nullptr;
    }

    m_source.release();
    m_parent = nullptr;
}

// joints first, then this segment's hardpoints
void Skeleton::Segment::findLocalTransformIndex(CrcString const &name, int &local, bool &found) const
{
    found = false;
    m_source.findJointIndex(name, &local, &found);
    if (found || m_pointIndex == nullptr)
        return;

    const auto hit = m_pointIndex->find(&name);
    if (hit == m_pointIndex->end())
        return;
    found = true;
    local = hit->second;
}

// a joint's parent is a joint of this segment or, for a root joint, the attachment transform in the parent segment; a hardpoint's
// parent is the transform it was added to
void Skeleton::Segment::findParentIndex(int childLocal, const Segment *&owner, int &ownerLocal, bool &found) const
{
    found = false;
    const int joints = m_source.getJointCount();

    if (childLocal >= joints)
    {
        if (m_points == nullptr)
            return;
        found      = true;
        owner      = this;
        ownerLocal = (*m_points)[at(childLocal - joints)]->getParentLocalTransformIndex();
        return;
    }

    const int parentJoint = m_source.getJointParentIndices()[at(childLocal)];
    if (parentJoint >= 0)
    {
        found      = true;
        owner      = this;
        ownerLocal = parentJoint;
        return;
    }
    if (m_parent != nullptr)
    {
        found      = true;
        owner      = m_parent;
        ownerLocal = m_parentLocal;
    }
}

CrcString const &Skeleton::Segment::getTransformName(int local) const
{
    const int joints = m_source.getJointCount();
    if (local < joints)
        return m_source.getJointName(local);
    return (*m_points)[at(local - joints)]->getName();
}

void Skeleton::Segment::setupBindPoseModelToJointTransforms(const AttachmentChain &chain, const Transform &parentModelToJoint)
{
    m_modelToJointHandle = m_source.fetchBindPoseModelToJointTransforms(chain, parentModelToJoint, &m_modelToJoint);
}

// the containers are made on first use; a name that is already there is ignored.  The new hardpoint's local index follows the joints and
// the earlier hardpoints; the index map is keyed by the hardpoint's own copy of the name.
void Skeleton::Segment::addHardpoint(CrcString const &name, int parentLocal, const Transform &toParent)
{
    if (m_points == nullptr || m_pointIndex == nullptr)
    {
        m_points     = new PointList();
        m_pointIndex = new PointIndex();
    }

    const auto slot = m_pointIndex->lower_bound(&name);
    const bool known = (slot != m_pointIndex->end()) && !(name < *slot->first);
    if (known)
        return;

    const int local = m_source.getJointCount() + static_cast<int>(m_points->size());
    Hardpoint *const point = new Hardpoint(name, toParent, parentLocal);
    m_points->push_back(point);
    m_pointIndex->emplace_hint(slot, &point->getName(), local);
}

// the containers themselves stay
void Skeleton::Segment::removeAllHardpoints()
{
    if (m_points != nullptr)
    {
        for (Hardpoint *point : *m_points)
            delete point;
        m_points->clear();
    }
    if (m_pointIndex != nullptr)
        m_pointIndex->clear();
}

// the hardpoints follow the joints of the segment in the global array: parent's joint-to-root times the local offset
void Skeleton::Segment::calculateHardpointToRootTransforms(int firstGlobal, Transform *jointToRoot) const
{
    if (m_points == nullptr)
        return;

    Transform *out = jointToRoot + (firstGlobal + m_source.getJointCount());
    for (const Hardpoint *point : *m_points)
    {
        out->multiply(jointToRoot[point->getParentLocalTransformIndex() + firstGlobal], point->getLocalToParent());
        ++out;
    }
}

// every joint looks its name up in the resolver (-1 when it is unknown)
void Skeleton::Segment::buildTransformResolverJointIndexMap(const TransformAnimationResolver &resolver)
{
    const int joints = m_source.getJointCount();
    for (int joint = 0; joint < joints; ++joint)
    {
        int &resolverSlot = m_resolverIndex[at(joint)];
        resolverSlot = -1;
        resolver.findTransformIndex(m_source.getJointName(joint), resolverSlot);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// Skeleton

void *Skeleton::operator new(size_t bytes)
{
    return takeFrom(s_skeletonPool, bytes);
}

void Skeleton::operator delete(void *memory)
{
    giveBack(s_skeletonPool, memory);
}

// the pools in the original order (Skeleton, Hardpoint, Segment); the ExitChain entry
void Skeleton::install()
{
    if (s_poolsReady)
        return;
    s_skeletonPool  = makePool("Skeleton memoryBlockManager", sizeof(Skeleton), 0x44);
    s_hardpointPool = makePool("Skeleton::Hardpoint memoryBlockManager", sizeof(Hardpoint), 0x44);
    s_segmentPool   = makePool("Skeleton::Segment memoryBlockManager", sizeof(Segment), 0x34);
    s_poolsReady    = true;
    ExitChain::add(&Skeleton::remove, "Skeleton");
}

void Skeleton::remove()
{
    if (!s_poolsReady)
        return;
    s_poolsReady = false;
    for (MemoryBlockManager **pool : {&s_skeletonPool, &s_segmentPool, &s_hardpointPool})
    {
        delete *pool;
        *pool = nullptr;
    }
}

bool Skeleton::isInstalled()
{
    return s_poolsReady;
}

// sized for the root template's joints, identity scale, then the root segment is added inside a begin / end pair (which links it), and
// finally the name map and the scale transform are set up
Skeleton::Skeleton(const BasicSkeletonTemplate &root, TransformAnimationResolver &resolver)
    : m_resolver(resolver),
      m_count(root.getJointCount()),
      m_segments(new SegmentList()),
      m_poseStore(nullptr),
      m_pose(nullptr),
      m_skinStore(nullptr),
      m_skin(nullptr),
      m_poseFrame(-1),
      m_skinFrame(-1),
      m_extentFrame(-1),
      m_names(nullptr),
      m_box(new BoxExtent()),
      m_building(false),
      m_debugPrimitive(nullptr),
      m_rootScale(new Transform()),
      m_uniformScale(1.0f),
      m_modifiers(nullptr)
{
    sizeTransformStores(m_count);
    m_segments->reserve(1);

    beginSkeletonModification();
    m_segments->push_back(new Segment(root, nullptr, -1));
    endSkeletonModification();

    m_names = new SkeletonTransformNameMap(this);
    m_rootScale->setToScale(Vector(m_uniformScale, m_uniformScale, m_uniformScale));
}

Skeleton::~Skeleton()
{
    delete m_modifiers;
    delete m_rootScale;
    delete m_box;
    delete m_names;

    delete[] m_skinStore;
    m_skin = nullptr;
    delete[] m_poseStore;
    m_pose = nullptr;

    for (Segment *segment : *m_segments)
        delete segment;
    delete m_segments;
}

void Skeleton::beginSkeletonModification()
{
    m_building = true;
    if (m_modifiers != nullptr)
        m_modifiers->clear();
}

void Skeleton::endSkeletonModification()
{
    m_building = false;
    relinkSegments();
}

// appends a segment: with an attachment name the first segment that knows it becomes the parent (otherwise the new segment is unattached); returns the
// new segment's number
int Skeleton::attachSkeletonSegment(const BasicSkeletonTemplate &segmentTemplate, CrcString const &attachTo)
{
    int      parentLocal = -1;
    Segment *parent      = nullptr;

    const char *const attachName = attachTo.getString();
    if (attachName != nullptr && attachName[0] != '\0')
    {
        bool found = false;
        for (Segment *candidate : *m_segments)
        {
            candidate->findLocalTransformIndex(attachTo, parentLocal, found);
            if (found)
            {
                parent = candidate;
                break;
            }
        }
    }

    const int number = static_cast<int>(m_segments->size());
    m_segments->push_back(new Segment(segmentTemplate, parent, parentLocal));
    return number;
}

void Skeleton::removeSkeletonSegment(int segment)
{
    const auto position = m_segments->begin() + segment;
    delete *position;
    m_segments->erase(position);
}

void Skeleton::removeAllSegments()
{
    for (Segment *segment : *m_segments)
        delete segment;
    m_segments->clear();
}

void Skeleton::removeAllHardpoints()
{
    for (Segment *segment : *m_segments)
        segment->removeAllHardpoints();
}

// the first segment that knows the name; `segment` counts the segments passed
void Skeleton::locateInSegments(CrcString const &name, int &segment, int &local, bool &found) const
{
    found   = false;
    segment = 0;
    for (const Segment *candidate : *m_segments)
    {
        candidate->findLocalTransformIndex(name, local, found);
        if (found)
            return;
        ++segment;
    }
    found = false;
}

void Skeleton::findTransformIndex(CrcString const &name, int *index, bool *found) const
{
    int segment = -1;
    int local   = -1;
    locateInSegments(name, segment, local, *found);
    if (*found)
        *index = (*m_segments)[at(segment)]->getFirstTransformIndex() + local;
}

int Skeleton::getTransformIndex(CrcString const &name) const
{
    int  index = -1;
    bool found = false;
    findTransformIndex(name, &index, &found);
    if (!found)
        throw SkeletalAnimationError(std::string("failed to find transform named [") + name.getString() + "]");
    return index;
}

// the joint-to-root transform of the name (null when the name is unknown)
const Transform *Skeleton::findTransform(CrcString const &name) const
{
    int  index = 0;
    bool found = false;
    findTransformIndex(name, &index, &found);
    return found ? getJointToRootTransformArray() + index : nullptr;
}

// the first segment whose [first, last] range holds the index (segment 0 when none does)
int Skeleton::segmentHolding(int globalIndex) const
{
    const int segments = static_cast<int>(m_segments->size());
    for (int segment = 0; segment < segments; ++segment)
    {
        const Segment &candidate = *(*m_segments)[at(segment)];
        if (candidate.getFirstTransformIndex() <= globalIndex && globalIndex <= candidate.getLastTransformIndex())
            return segment;
    }
    return 0;
}

// 1 for a transform without a parent
int Skeleton::getParentTransformIndex(int child) const
{
    const Segment &segment = *(*m_segments)[at(segmentHolding(child))];

    const Segment *owner      = nullptr;
    int            ownerLocal = -1;
    bool           found      = false;
    segment.findParentIndex(child - segment.getFirstTransformIndex(), owner, ownerLocal, found);
    return found ? owner->getFirstTransformIndex() + ownerLocal : -1;
}

CrcString const &Skeleton::getTransformName(int index) const
{
    for (const Segment *segment : *m_segments)
    {
        const int first = segment->getFirstTransformIndex();
        if (first <= index && index <= segment->getLastTransformIndex())
            return segment->getTransformName(index - first);
    }
    throw SkeletalAnimationError("failed to find transform name for given index [" + std::to_string(index) + "]");
}

const TransformNameMap &Skeleton::getTransformNameMap() const
{
    return *m_names;
}

// added to the segment that owns the parent name; ignored when no segment knows it
void Skeleton::addHardpoint(CrcString const &name, CrcString const &parentName, const Transform &toParent)
{
    int  segment = -1;
    int  local   = -1;
    bool found   = false;
    locateInSegments(parentName, segment, local, found);
    if (found)
        (*m_segments)[at(segment)]->addHardpoint(name, local, toParent);
}

// both arrays sit 32 byte aligned in stores of count * size + 31 bytes; every frame stamp is cleared
void Skeleton::sizeTransformStores(int count)
{
    delete[] m_poseStore;
    m_poseStore = nullptr;
    m_pose      = nullptr;
    delete[] m_skinStore;
    m_skinStore = nullptr;
    m_skin      = nullptr;

    const std::size_t slots = at(count);
    m_poseStore = new unsigned char[slots * sizeof(Transform) + 0x1f];
    m_pose      = alignedIn<Transform>(m_poseStore);
    m_skinStore = new unsigned char[slots * sizeof(PoseModelTransform) + 0x1f];
    m_skin      = alignedIn<PoseModelTransform>(m_skinStore);

    m_extentFrame = -1;
    m_poseFrame   = -1;
    m_skinFrame   = -1;
}

// recounts the transforms and reallocates the arrays; then per segment (in list order): the bind pose model-to-joint transforms are
// fetched for its attachment chain (the parent's chain plus "parent template name / attachment transform name"; identity for an unattached segment),
// the previous bind pose data goes back to the template, the segment's global range is assigned and its resolver indices are looked up
void Skeleton::relinkSegments()
{
    m_count = std::accumulate(m_segments->begin(), m_segments->end(), 0, &Segment::transformCountAccumulate);
    sizeTransformStores(m_count);

    using Chain = Segment::AttachmentChain;
    std::vector<Chain> chains(m_segments->size());

    int nextFirst = 0;
    for (std::size_t number = 0; number < m_segments->size(); ++number)
    {
        Segment &segment = *(*m_segments)[number];
        const BasicSkeletonTemplate::ModelToJointInfo *const previousHandle = segment.getModelToJointInfo();

        if (segment.isAttached())
        {
            Segment &parent = segment.getParentSegment();
            segment.setParentGlobalTransformIndex(parent.getFirstTransformIndex() + segment.getParentLocalTransformIndex());

            const std::size_t parentNumber = static_cast<std::size_t>(std::find(m_segments->begin(), m_segments->end(), &parent) - m_segments->begin());
            Chain &chain = chains[number];
            chain = chains[parentNumber];
            chain.push_back(Chain::value_type(parent.getSkeletonTemplate().getName().getString(),
                                              getTransformName(segment.getParentGlobalTransformIndex()).getString()));

            const Transform &attachment = parent.getBindPoseModelToJointTransforms()[at(segment.getParentLocalTransformIndex())];
            segment.setupBindPoseModelToJointTransforms(chain, attachment);
        }
        else
        {
            segment.setupBindPoseModelToJointTransforms(chains[number], Transform::identity);
        }

        if (previousHandle != nullptr)
            segment.getSkeletonTemplate().releaseBindPoseModelToJointTransforms(previousHandle);

        segment.setFirstTransformIndex(nextFirst);
        nextFirst += Segment::transformCountAccumulate(0, &segment);
        segment.setLastTransformIndex(nextFirst - 1);

        segment.buildTransformResolverJointIndexMap(m_resolver);
    }
}

// once per Os update.  For every joint the resolver knows
//     rotation    = postMultiply * ((animation * bindPose) * preMultiply)
//     translation = animation + bindPose
//     jointToRoot = parentToRoot * (rotation, translation)
// where parentToRoot is the parent joint, the attachment transform of the parent segment, or (for the root joint) the scale transform.  The transform
// modifiers keyed by the global index run right after their joint; the cursor starts again at the first map entry for every segment.  Each segment's
// hardpoints follow its joints.
void Skeleton::calculateJointToRootTransforms() const
{
    const int frame = Os::getNumberOfUpdates();
    if (m_poseFrame == frame)
        return;
    const RenderCpuStatistics::PartScope part("skeleton.pose");

    const float elapsed = m_resolver.getMostRecentAlterElapsedTime();
    Quaternion  animatedRotation;
    Vector      animatedOffset(0.0f, 0.0f, 0.0f);

    for (const Segment *segment : *m_segments)
    {
        const BasicSkeletonTemplate &source  = segment->getSkeletonTemplate();
        const int                    joints  = source.getJointCount();
        const int                    first   = segment->getFirstTransformIndex();
        const std::vector<int>      &parents = source.getJointParentIndices();
        const std::vector<Quaternion> &pre   = source.getPreMultiplyRotations();
        const std::vector<Quaternion> &post  = source.getPostMultiplyRotations();
        const std::vector<Vector>     &bindT = source.getBindPoseTranslations();
        const std::vector<Quaternion> &bindR = source.getBindPoseRotations();
        const std::vector<int>      &resolverSlots = segment->getTransformResolverJointIndexMap();

        const bool hasModifiers = (m_modifiers != nullptr) && !m_modifiers->empty();
        ModifierTable::iterator cursor;
        if (hasModifiers)
            cursor = m_modifiers->begin();
        bool cursorLive = hasModifiers;

        for (int joint = 0; joint < joints; ++joint)
        {
            const std::size_t j = at(joint);
            const int resolverSlot = resolverSlots[j];
            if (resolverSlot < 0)
                continue;

            const int global = first + joint;
            m_resolver.getTransformComponents(resolverSlot, animatedRotation, animatedOffset);

            const Quaternion relative = animatedRotation * bindR[j];
            const Vector     offset(animatedOffset.x + bindT[j].x, animatedOffset.y + bindT[j].y, animatedOffset.z + bindT[j].z);
            const Quaternion rotation = post[j] * (relative * pre[j]);

            Transform jointToParent(Transform::IF_none);
            rotation.getTransformPreserveTranslation(&jointToParent);
            jointToParent.setPosition_p(offset);

            const Transform *parentToRoot = m_rootScale;
            if (parents[j] >= 0)
                parentToRoot = m_pose + (first + parents[j]);
            else if (segment->getParentGlobalTransformIndex() >= 0)
                parentToRoot = m_pose + segment->getParentGlobalTransformIndex();

            Transform &jointToRoot = m_pose[global];
            jointToRoot.multiply(*parentToRoot, jointToParent);

            while (cursorLive && cursor->first == global)
            {
                cursor->second->modifyTransform(elapsed, *this, source.getJointName(joint), *parentToRoot, jointToParent, jointToRoot);
                ++cursor;
                cursorLive = (cursor != m_modifiers->end());
            }
        }

        segment->calculateHardpointToRootTransforms(first, m_pose);
    }

    m_poseFrame = frame;
}

// once per Os update: joint-to-root times the bind pose model-to-joint, packed for the skinning code
void Skeleton::calculateBindPoseModelToRootTransforms() const
{
    const int frame = Os::getNumberOfUpdates();
    if (m_skinFrame == frame)
        return;
    const RenderCpuStatistics::PartScope part("skeleton.skin");

    calculateJointToRootTransforms();

    for (const Segment *segment : *m_segments)
    {
        const int              joints      = segment->getSkeletonTemplate().getJointCount();
        const int              first       = segment->getFirstTransformIndex();
        const TransformVector &modelToJoint = segment->getBindPoseModelToJointTransforms();
        for (int joint = 0; joint < joints; ++joint)
        {
            Transform modelToRoot(Transform::IF_none);
            modelToRoot.multiply(m_pose[first + joint], modelToJoint[at(joint)]);
            m_skin[first + joint] = PoseModelTransform(modelToRoot);
        }
    }

    m_skinFrame = frame;
}

// once per Os update: the box around every transform origin (a zero box with a radius 2 sphere when there are no transforms)
void Skeleton::calculateExtent() const
{
    const int frame = Os::getNumberOfUpdates();
    if (m_extentFrame == frame)
        return;
    const RenderCpuStatistics::PartScope part("skeleton.extent");

    calculateJointToRootTransforms();

    if (m_count == 0)
    {
        const Vector origin(0.0f, 0.0f, 0.0f);
        m_box->setBox(AxialBox(origin, origin));
        m_box->setSphere(Sphere(origin, 2.0f));
    }
    else
    {
        const Vector rootOrigin = originOf(m_pose[0]);
        m_box->setBox(AxialBox(rootOrigin, rootOrigin));
        m_box->setSphere(Sphere(rootOrigin, 0.0f));
        for (int transform = 1; transform < m_count; ++transform)
            m_box->updateMinAndMax(originOf(m_pose[transform]));
    }
    m_box->calculateCenterAndRadius();

    m_extentFrame = frame;
}

const Transform *Skeleton::getJointToRootTransformArray() const
{
    calculateJointToRootTransforms();
    return m_pose;
}

const PoseModelTransform *Skeleton::getBindPoseModelToRootTransforms() const
{
    calculateBindPoseModelToRootTransforms();
    return m_skin;
}

const BoxExtent *Skeleton::getExtent() const
{
    calculateExtent();
    return m_box;
}

// a positive scale replaces the root scale transform and invalidates every product
void Skeleton::setScale(float uniformScale)
{
    if (!(0.0f < uniformScale))
        return;
    m_uniformScale = uniformScale;
    m_rootScale->setToScale(Vector(uniformScale, uniformScale, uniformScale));
    m_poseFrame   = -1;
    m_skinFrame   = -1;
    m_extentFrame = -1;
}

void Skeleton::clearAllTransformModifiers()
{
    if (m_modifiers != nullptr)
        m_modifiers->clear();
}

void Skeleton::attachTransformModifier(int index, TransformModifier *modifier)
{
    if (m_modifiers == nullptr)
        m_modifiers = new ModifierTable();
    m_modifiers->emplace(index, modifier);
}

// the original reads the resolver's appearance field (+4); this code asks the resolver
SkeletalAppearance2 *Skeleton::getSkeletalAppearance() const
{
    return m_resolver.getSkeletalAppearance();
}

int Skeleton::getSegmentCount() const
{
    return static_cast<int>(m_segments->size());
}

const Skeleton::Segment *Skeleton::getSegment(int segment) const
{
    return (*m_segments)[at(segment)];
}

// BasicSkeletonTemplate::createSkeleton(TransformAnimationResolver &): the Skeleton class belongs to this library, so the member that
// creates one is defined here (the allocation is the pool operator new)
Skeleton *BasicSkeletonTemplate::createSkeleton(TransformAnimationResolver &resolver) const
{
    return new Skeleton(*this, resolver);
}

Skeleton *createSkeletonFromTemplate(const BasicSkeletonTemplate &source, TransformAnimationResolver &resolver)
{
    return source.createSkeleton(resolver);
}
