// SkeletalAppearance2Internal.h -- private declarations shared by the SkeletalAppearance2 translation units (not part of the public interface).
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETALAPPEARANCE2INTERNAL_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SKELETALAPPEARANCE2INTERNAL_H

#include "CrcStrings.h"
#include "Object.h"
#include "SkeletalAppearance2.h"
#include "TransformModifier.h"
#include "Vector.h"

#include <set>
#include <string>
#include <vector>

class MemoryBlockManager;
class ShaderPrimitive;

// AttachedAppearance: +0 Watcher<Object> (vptr, object at +4), +8 PersistentCrcString transform name, +0x18 vector<int> per lod transform index, +0x24 hidden byte
class SkeletalAppearance2::AttachedAppearance
{
public:
    static void *operator new(size_t size);
    static void operator delete(void *data);

    AttachedAppearance(Object *object, const CrcString &transformName, int detailCount);
    bool lookupTransformIndex(int detailIndex, const Skeleton &skeleton);
    Object *getObject() const { return m_object.getPointer(); }
    Appearance *getAppearance() const;
    const CrcString &getTransformName() const { return m_transformName; }
    int getTransformIndex(int detailIndex) const { return m_perLodTransformIndex[static_cast<size_t>(detailIndex)]; }
    bool isHidden() const { return m_hidden; }
    void setHidden(bool hidden) { m_hidden = hidden; }

private:
    AttachedAppearance(const AttachedAppearance &);
    AttachedAppearance &operator=(const AttachedAppearance &);

    Watcher<Object>     m_object;                  // +4
    PersistentCrcString m_transformName;           // +8
    std::vector<int>    m_perLodTransformIndex;    // +0x18
    bool                m_hidden;                  // +0x24
};

// ctor, dtor (deletes the modifier)
class SkeletalAppearance2::AttachedTransformModifier
{
public:
    AttachedTransformModifier(const CrcString &transformName, TransformModifier *transformModifier) : m_transformName(transformName), m_transformModifier(transformModifier) {}
    ~AttachedTransformModifier() { delete m_transformModifier; }
    const CrcString &getTransformName() const { return m_transformName; }
    TransformModifier *getTransformModifier() const { return m_transformModifier; }
private:
    AttachedTransformModifier(const AttachedTransformModifier &);
    AttachedTransformModifier &operator=(const AttachedTransformModifier &);
    PersistentCrcString m_transformName;
    TransformModifier  *m_transformModifier;
};

namespace SkeletalAppearance2Internal
{
    struct LodInfo
    {
        float maxScreenFraction;
        float minScreenFraction;
    };
    const int cs_maxLodCount = 4;

    extern bool s_installed;
    extern float s_lodBias;
    extern bool s_maximumDesiredDetailLevelEnabled;
    extern int s_maximumDesiredDetailLevelIndex;
    extern bool s_uiContextEnabled;
    extern SkeletalAppearance2::ContainsDestroyedAttachmentWearableCallback s_destroyedAttachmentWearableCallback;
    extern float s_twoOverScreenLength;
    extern CompositeMesh *s_compositeMesh;
    extern bool s_disableBatcher;
    extern int s_batchRendererTestOverride;                     // test switch (-1 none, 0 off, 1 on); never saved
    extern float s_batchRendererStartNearFraction;
    extern float s_batchRendererStartFarFraction;
    extern LodInfo s_lodInfoArray[cs_maxLodCount];
    extern SkeletalAppearance2::Services s_services;
    extern bool s_fastAppearances;                              // improvement: [ClientImprovements] fastAppearances

    void reportUnimplementedService(const char *name);

    // the draw side seams (SkeletalAppearance2::Services)
    bool calculatePrimitiveBoundingBox(const ShaderPrimitive &primitive, Vector &minimum, Vector &maximum);
    void destroyShaderPrimitive(ShaderPrimitive *primitive);
    void setPrimitiveEveryOtherFrameSkinningEnabled(ShaderPrimitive &primitive, bool enabled);
    void addToBatchRenderer(const SkeletalAppearance2 &appearance);

    // the random unload period in [1, 2) * 2^-31 + 1
    float nextUnloadTimeLimit();

    // Graphics::getCurrentRenderTargetWidth / Height
    int getRenderTargetWidth();
    int getRenderTargetHeight();
}

#endif
