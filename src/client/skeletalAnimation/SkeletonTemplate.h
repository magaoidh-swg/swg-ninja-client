// SkeletonTemplate.h -- skeleton templates (.skt): SkeletonTemplate (base), BasicSkeletonTemplate (SKTM), LodSkeletonTemplate (SLOD),
// SkeletonTemplateList (registry/cache), SkeletonTemplateTransformNameMap.
//
// SkeletonTemplate (base, sizeof 0x18): +4 refcount, +8 PersistentCrcString name.
//   fetch (++refcount), release (--refcount < 1 -> stopTracking + virtual delete).
// BasicSkeletonTemplate: +0x18 int jointCount, +0x1c vector<PersistentCrcString*>* jointNames, +0x20 map<CrcString*,int>*
//   jointNameIndexMap, +0x24 vector<int>* parentIndices, +0x28 vector<Quaternion>* preMultiply, +0x2c postMultiply, +0x30 vector<Vector>* bindPoseTranslations,
//   +0x34 vector<Quaternion>* bindPoseRotations, +0x38 vector<JointRotationOrder>*, +0x3c vector<ModelToJointInfo*>*, +0x40 TransformNameMap* (lazy).
//   load: SKTM (0x534b544d) -> version 0001 (NAME PRNT RPRE RPST BPTR BPRO BPMJ JROR) or 0002 (... without BPMJ);
//   otherwise Fatal "unknown SkeletalTemplate version [%s]".
//   createSkeleton is defined in appearance/Skeleton.cpp, next to the Skeleton class; install registers SKTM and an ExitChain entry.
// LodSkeletonTemplate (sizeof 0x24): +0x18 vector<const BasicSkeletonTemplate*>; install(allowLod0Skipping)
//   registers SLOD (0x534c4f44) with create and reads ClientSkeletalAnimation/skipL0 (default false); getDetailCount = min(4, size);
//   fetchBasicSkeletonTemplate; load (SLOD 0000: INFO int16 lodCount, then one skeleton template per LOD (skipping LOD 0 when skipL0)).
// SkeletonTemplateList: install (create map, name map), registerCreateFunction, deregisterCreateFunction,
//   fetch(CrcString const&), fetch(Iff&), stopTracking.
//   Unknown tags: the original silently returns a null pointer (the Fatal is compiled out of the release build); so does this code.
#ifndef SWG_CLIENT_SKELETALANIMATION_SKELETONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_SKELETONTEMPLATE_H

#include "SkeletalAnimation.h"
#include "LessPointerComparator.h"
#include "SkeletalAnimationCommon.h"
#include "CrcStrings.h"
#include "Quaternion.h"
#include "Transform.h"
#include "Vector.h"
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class ConfigFile;
class BasicSkeletonTemplate;
class LodSkeletonTemplate;
class Skeleton;
class TransformAnimationResolver;

enum JointRotationOrder
{
    JRO_xyz,
    JRO_xzy,
    JRO_yxz,
    JRO_yzx,
    JRO_zxy,
    JRO_zyx,
    JRO_COUNT
};

// ----------------------------------------------------------------------------------------------------------------------
class SkeletonTemplate
{
public:
    virtual int getDetailCount() const = 0;                                                  // vtable +0xc
    virtual const BasicSkeletonTemplate *fetchBasicSkeletonTemplate(int detailIndex) const = 0;   // vtable +0x10 (returned fetched)

    void fetch() const { ++m_referenceCount; }
    void release() const;
    int  getReferenceCount() const { return m_referenceCount; }
    CrcString const &getName() const { return m_name; }

protected:
    explicit SkeletonTemplate(CrcString const &name);
    virtual ~SkeletonTemplate();

private:
    SkeletonTemplate(const SkeletonTemplate &);
    SkeletonTemplate &operator=(const SkeletonTemplate &);

    mutable int         m_referenceCount;     // +4
    PersistentCrcString m_name;               // +8
};

// ----------------------------------------------------------------------------------------------------------------------
class SkeletonTemplateTransformNameMap;

class BasicSkeletonTemplate : public SkeletonTemplate
{
public:
    typedef std::vector<std::pair<std::string, std::string> > AttachmentChain;
    typedef std::vector<Transform>                            TransformVector;

    struct ModelToJointInfo
    {
        explicit ModelToJointInfo(const AttachmentChain &attachmentChain) : m_attachmentChain(attachmentChain), m_referenceCount(0) {}
        AttachmentChain m_attachmentChain;
        TransformVector m_transforms;
        int             m_referenceCount;
    };

    static void install();
    static void remove();
    static bool isInstalled();
    static SkeletonTemplate *createSkeletonTemplate(Iff &iff, CrcString const &name);

    BasicSkeletonTemplate(Iff *iff, CrcString const &name);
    virtual ~BasicSkeletonTemplate();

    virtual int getDetailCount() const;                                                  // 1
    virtual const BasicSkeletonTemplate *fetchBasicSkeletonTemplate(int detailIndex) const;

    int               getJointCount() const { return m_jointCount; }
    int               getJointIndex(CrcString const &jointName) const;                   // 0 when absent, like the release build
    CrcString const  &getJointName(int jointIndex) const;
    void              findJointIndex(CrcString const &jointName, int *jointIndex, bool *found) const;

    const std::vector<int>        &getJointParentIndices() const { return m_jointParentIndices; }
    const std::vector<Quaternion> &getPreMultiplyRotations() const { return m_preMultiplyRotations; }
    const std::vector<Quaternion> &getPostMultiplyRotations() const { return m_postMultiplyRotations; }
    const std::vector<Vector>     &getBindPoseTranslations() const { return m_bindPoseTranslations; }
    const std::vector<Quaternion> &getBindPoseRotations() const { return m_bindPoseRotations; }
    const std::vector<JointRotationOrder> &getJointRotationOrder() const { return m_jointRotationOrder; }

    const TransformNameMap &getTransformNameMap() const;

    const ModelToJointInfo *fetchBindPoseModelToJointTransforms(const AttachmentChain &attachmentChain, const Transform &parentModelToJointTransform,
                                                                const TransformVector **bindPoseModelToJointTransforms) const;
    void releaseBindPoseModelToJointTransforms(const ModelToJointInfo *modelToJointInfo) const;
    // BasicSkeletonTemplate::createSkeleton(TransformAnimationResolver &): "return new Skeleton(*this, resolver)".  The Skeleton class belongs to the skeletal
    // appearance library (src/client/skeletalAnimation/appearance), so the member is DEFINED in appearance/Skeleton.cpp; the data library alone has no Skeleton.
    Skeleton *createSkeleton(TransformAnimationResolver &animationResolver) const;

    void buildModelToJointTransforms(const Transform &inheritedModelToRootTransform, TransformVector &modelToJointTransforms) const;

    // std::accumulate helpers
    static int pointerJointCountAccumulator(int currentCount, const BasicSkeletonTemplate *skeletonTemplate);
    static int referenceJointCountAccumulator(int currentCount, const BasicSkeletonTemplate &skeletonTemplate);

    int getLoadedVersion() const { return m_loadedVersion; }

private:
    typedef LessPointerComparator LessCrcStringPointer;   // compares the pointees with CrcString::operator< (src/shared/foundation/LessPointerComparator.h)
    typedef std::map<const CrcString *, int, LessCrcStringPointer> JointNameIndexMap;

    void load_0001(Iff *iff);
    void load_0002(Iff *iff);
    void loadCommon(Iff *iff, bool hasBindPoseModelToJoint);

    int m_jointCount;                                                      // +0x18
    std::vector<std::unique_ptr<PersistentCrcString> > m_jointNames;       // +0x1c
    JointNameIndexMap m_jointNameIndexMap;                                 // +0x20
    std::vector<int> m_jointParentIndices;                                 // +0x24
    std::vector<Quaternion> m_preMultiplyRotations;                        // +0x28
    std::vector<Quaternion> m_postMultiplyRotations;                       // +0x2c
    std::vector<Vector> m_bindPoseTranslations;                            // +0x30
    std::vector<Quaternion> m_bindPoseRotations;                           // +0x34
    std::vector<JointRotationOrder> m_jointRotationOrder;                  // +0x38
    mutable std::vector<std::unique_ptr<ModelToJointInfo> > m_modelToJointInfo;   // +0x3c (ordered by attachment chain)
    mutable std::unique_ptr<SkeletonTemplateTransformNameMap> m_transformNameMap; // +0x40
    int m_loadedVersion;
};

// ----------------------------------------------------------------------------------------------------------------------
class LodSkeletonTemplate : public SkeletonTemplate
{
public:
    // registers SLOD; `config` supplies ClientSkeletalAnimation/skipL0 when allowLod0Skipping (the original reads the global ConfigFile)
    static void install(bool allowLod0Skipping, const ConfigFile *config = nullptr);
    static void remove();
    static bool isInstalled();
    static bool getSkipL0();
    static void setSkipL0ForTesting(bool skip);
    static SkeletonTemplate *create(Iff &iff, CrcString const &filename);

    LodSkeletonTemplate(Iff &iff, CrcString const &filename);
    virtual ~LodSkeletonTemplate();

    virtual int getDetailCount() const;                                                  // min(4, lodCount)
    virtual const BasicSkeletonTemplate *fetchBasicSkeletonTemplate(int detailIndex) const;
    size_t getLoadedLodCount() const { return m_skeletonTemplates.size(); }

private:
    void load_0000(Iff &iff);

    std::vector<const BasicSkeletonTemplate *> m_skeletonTemplates;                      // +0x18
};

// ----------------------------------------------------------------------------------------------------------------------
class SkeletonTemplateTransformNameMap : public TransformNameMap
{
public:
    explicit SkeletonTemplateTransformNameMap(const BasicSkeletonTemplate &skeletonTemplate) : m_skeletonTemplate(skeletonTemplate) {}
    virtual void findTransformIndex(CrcString const &name, int *transformIndex, bool *found) const { m_skeletonTemplate.findJointIndex(name, transformIndex, found); }
    virtual int  getTransformIndex(CrcString const &name) const { return m_skeletonTemplate.getJointIndex(name); }
    virtual int  getTransformCount() const { return m_skeletonTemplate.getJointCount(); }
    virtual CrcString const &getTransformName(int index) const { return m_skeletonTemplate.getJointName(index); }
private:
    const BasicSkeletonTemplate &m_skeletonTemplate;
};

// ----------------------------------------------------------------------------------------------------------------------
class SkeletonTemplateList
{
public:
    typedef SkeletonTemplate *(*CreateFunction)(Iff &iff, CrcString const &name);

    static void install();
    static void remove();
    static bool isInstalled();
    static void registerCreateFunction(Tag tag, CreateFunction function);
    static void deregisterCreateFunction(Tag tag);
    static const SkeletonTemplate *fetch(CrcString const &pathName);                     // fetched; null for an unregistered tag
    static const SkeletonTemplate *fetch(Iff &iff);
    static void stopTracking(const SkeletonTemplate &skeletonTemplate);
    static size_t getNamedTemplateCount();
};

#endif
