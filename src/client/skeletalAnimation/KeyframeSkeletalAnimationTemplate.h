// KeyframeSkeletalAnimationTemplate.h -- KFAT (.ans) keyframe animation data: Euler-free quaternion/translation channels.
//
// Object layout (sizeof 0x70, MemoryBlockManager "KeyframeSkeletalAnimationTemplate")
//   +0x00 vtable   +0x04 PersistentCrcString name (base)   +0x14 refcount (base)
//   +0x18 float framesPerSecond   +0x1c int frameCount
//   +0x20 vector<TransformInfo*>          +0x2c vector<RotationChannel> (0xc each: vector<QuaternionKeyData>)
//   +0x38 vector<TranslationChannel> (0xc each: vector<RealKeyData>)
//   +0x44 vector<Quaternion> staticRotations   +0x50 vector<float> staticTranslations
//   +0x5c vector<Message*>*   +0x60 vector<QuaternionKeyData>* locomotionRotationKeys   +0x64 vector<VectorKeyData>* locomotionTranslationKeys
//   +0x68 float averageTranslationSpeed  +0x6c getLocomotion function pointer (none, rotation, both, translation)
//
// install registers KFAT with create (TransformInfo::install, MemoryBlockManager sizeof 0x70, the "inefficient format" name set, ExitChain remove).
// The constructor dispatches on the version: 0002 (Euler channels, converted to quaternions), 0003, else Fatal "unknown or unsupported
// KeyframeSkeletalAnimationTemplate version [%s]".
#ifndef SWG_CLIENT_SKELETALANIMATION_KEYFRAMESKELETALANIMATIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_KEYFRAMESKELETALANIMATIONTEMPLATE_H

#include "SkeletalAnimationTemplate.h"
#include "KeyframeSkeletalAnimationTemplateDef.h"
#include "Quaternion.h"
#include "Vector.h"
#include <cstddef>
#include <memory>
#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class KeyframeSkeletalAnimationTemplate : public SkeletalAnimationTemplate
{
public:
    // ---- key records (recovered element sizes 0xc / 0x18 / 0x14 from the vector arithmetic of the loaders) ----
    struct RealKeyData
    {
        float m_frameNumber;
        float m_keyValue;
        float m_oneOverDistanceToNextKeyframe;
        RealKeyData(float frameNumber, float keyValue) : m_frameNumber(frameNumber), m_keyValue(keyValue), m_oneOverDistanceToNextKeyframe(1.0f) {}
    };
    struct QuaternionKeyData
    {
        float      m_frameNumber;
        Quaternion m_rotation;
        float      m_oneOverDistanceToNextKeyframe;
        QuaternionKeyData(float frameNumber, const Quaternion &rotation) : m_frameNumber(frameNumber), m_rotation(rotation), m_oneOverDistanceToNextKeyframe(1.0f) {}
    };
    struct VectorKeyData
    {
        float  m_frameNumber;
        Vector m_vector;
        float  m_oneOverDistanceToNextKeyframe;
        VectorKeyData(float frameNumber, const Vector &vector) : m_frameNumber(frameNumber), m_vector(vector), m_oneOverDistanceToNextKeyframe(1.0f) {}
    };

    typedef std::vector<QuaternionKeyData> QuaternionKeyDataVector;
    typedef std::vector<RealKeyData>       RealKeyDataVector;
    typedef std::vector<VectorKeyData>     VectorKeyDataVector;
    typedef std::vector<int>               IntVector;
    typedef std::vector<float>             FloatVector;

    // TransformInfo (sizeof 0x28: PersistentCrcString name @0, bool animatedRotation @0x10, rotation channel @0x14, translation mask @0x18, x/y/z channel @0x1c/0x20/0x24)
    class TransformInfo
    {
    public:
        TransformInfo(const char *name, bool hasAnimatedRotation, int rotationChannelIndex, unsigned translationMask,
                      int xTranslationChannelIndex, int yTranslationChannelIndex, int zTranslationChannelIndex);   // inline init
        CrcString const &getTransformName() const { return m_name; }
        bool     hasAnimatedRotation() const { return m_hasAnimatedRotation; }
        int      getRotationChannelIndex() const { return m_rotationChannelIndex; }
        unsigned getTranslationMask() const { return m_translationMask; }
        int      getXTranslationChannelIndex() const { return m_xTranslationChannelIndex; }
        int      getYTranslationChannelIndex() const { return m_yTranslationChannelIndex; }
        int      getZTranslationChannelIndex() const { return m_zTranslationChannelIndex; }
    private:
        PersistentCrcString m_name;
        bool     m_hasAnimatedRotation;
        int      m_rotationChannelIndex;
        unsigned m_translationMask;
        int      m_xTranslationChannelIndex;
        int      m_yTranslationChannelIndex;
        int      m_zTranslationChannelIndex;
    };

    class Message
    {
    public:
        const CrcLowerString &getName() const { return m_name; }
        const IntVector      &getSignaledFrameNumbers() const { return m_signaledFrameNumbers; }
        static Message *createFromIff(Iff &iff);    // identical bodies; load
    private:
        Message() {}
        void load(Iff &iff);
        CrcLowerString m_name;
        IntVector      m_signaledFrameNumbers;
    };

    struct RotationChannel { QuaternionKeyDataVector keys; };
    struct TranslationChannel { RealKeyDataVector keys; };

public:
    static void install();
    static void remove();                       // ExitChain
    static bool isInstalled();
    // names of the animations loaded from the older, inefficient 0002 format (reported when the chain runs)
    static const std::vector<std::string> &getInefficientFormatNames();

    // the SkeletalAnimationTemplateList create function registered for tag KFAT
    static SkeletalAnimationTemplate *create(const CrcLowerString &name, Iff &iff);

    KeyframeSkeletalAnimationTemplate(const CrcString &name, Iff &iff);
    virtual ~KeyframeSkeletalAnimationTemplate();

    // ---- evaluation kernels (x87 precision reproduced: see the .cpp) ----
    static Quaternion computeQuaternionFromKeys(const QuaternionKeyDataVector &keys, float frameTime, int &startKeyIndex);
    static Vector     computeVectorFromKeys(const VectorKeyDataVector &keys, float frameTime, int &startKeyIndex);
    // keyframe channel evaluation used by the animation instance
    static float      computeFloatFromKeys(const RealKeyDataVector &keys, float frameTime, int &startKeyIndex);
    static void calculateVectorDistanceToNextFrame(VectorKeyDataVector &keys);
    static void calculateQuaternionDistanceToNextFrame(QuaternionKeyDataVector &keys);
    static void calculateFloatDistanceToNextFrame(RealKeyDataVector &keys);

    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const;

    float getFramesPerSecond() const { return m_framesPerSecond; }
    int   getFrameCount() const { return m_frameCount; }

    int                  getTransformCount() const;                          // neighbour: (end-begin)/4 of +0x20
    const TransformInfo &getTransformInfo(int index) const;
    int                  getTransformIndex(CrcString const &transformName) const;   // -1 when absent; relies on name-CRC sorted infos
    CrcString const     &getName(const TransformInfo &transformInfo) const { return transformInfo.getTransformName(); }

    bool                           hasAnimatedRotation(const TransformInfo &transformInfo) const { return transformInfo.hasAnimatedRotation(); }
    const QuaternionKeyDataVector &getAnimatedRotationData(const TransformInfo &transformInfo) const;
    const Quaternion              &getStaticRotation(const TransformInfo &transformInfo) const;

    bool animatesTranslation(const TransformInfo &transformInfo) const { return (transformInfo.getTranslationMask() & SATCCF_translationMask) != 0; }
    bool animatesTranslationX(const TransformInfo &transformInfo) const { return (transformInfo.getTranslationMask() & SATCCF_xTranslation) != 0; }
    bool animatesTranslationY(const TransformInfo &transformInfo) const { return (transformInfo.getTranslationMask() & SATCCF_yTranslation) != 0; }
    bool animatesTranslationZ(const TransformInfo &transformInfo) const { return (transformInfo.getTranslationMask() & SATCCF_zTranslation) != 0; }
    const RealKeyDataVector &getXTranslationChannelData(const TransformInfo &transformInfo) const;
    const RealKeyDataVector &getYTranslationChannelData(const TransformInfo &transformInfo) const;
    const RealKeyDataVector &getZTranslationChannelData(const TransformInfo &transformInfo) const;
    float getStaticXTranslation(const TransformInfo &transformInfo) const;
    float getStaticYTranslation(const TransformInfo &transformInfo) const;
    float getStaticZTranslation(const TransformInfo &transformInfo) const;

    int                   getMessageCount() const;                           // sibling (messages vector size)
    const CrcLowerString &getMessageName(int index) const;
    const Message &getMessage(int index) const { return *m_messages.at(static_cast<size_t>(index)); }
    void getSignaledMessages(int beginFrameNumber, int endFrameNumber, IntVector &signaledMessageIndices, FloatVector &signaledMessageFrameNumbers) const;

    const QuaternionKeyDataVector *getLocomotionRotationKeys() const { return m_locomotionRotationKeys.get(); }
    const VectorKeyDataVector     *getLocomotionTranslationKeys() const { return m_locomotionTranslationKeys.get(); }
    float                          getAverageTranslationSpeed() const { return m_averageTranslationSpeed; }

    // one of four variants (none, rotation, rotation and translation, translation), selected in the constructor
    void getLocomotion(float beginFrameTime, float endFrameTime, int &rotationStartKeyIndex, int &translationStartKeyIndex, Quaternion &rotation, Vector &translation) const;

    // accessors for the tests (census)
    size_t getRotationChannelCount() const { return m_rotationChannels.size(); }
    size_t getTranslationChannelCount() const { return m_translationChannels.size(); }
    size_t getStaticRotationCount() const { return m_staticRotations.size(); }
    size_t getStaticTranslationCount() const { return m_staticTranslations.size(); }
    const RotationChannel    &getRotationChannel(size_t i) const { return m_rotationChannels.at(i); }
    const TranslationChannel &getTranslationChannel(size_t i) const { return m_translationChannels.at(i); }
    const std::vector<Quaternion> &getStaticRotations() const { return m_staticRotations; }
    const FloatVector &getStaticTranslations() const { return m_staticTranslations; }
    int getLoadedVersion() const { return m_loadedVersion; }

private:
    struct EvaluateRotationRequest;
    typedef std::vector<EvaluateRotationRequest> EvaluateRotationRequestVector;

    void load_0002(Iff &iff);
    void load_0003(Iff &iff);
    static void loadTranslationChannel(TranslationChannel &channel, Iff &iff);     // also used for the 0002 Euler channels
    static void loadRotationChannel(RotationChannel &channel, Iff &iff);
    static void buildQuaternionKeyframesFromEulers(const EvaluateRotationRequestVector &requestVector, int frameCount,
                                                   const std::vector<TranslationChannel> &animatedEulerRotationChannels,
                                                   const FloatVector &staticEulerRotationChannels, std::vector<RotationChannel> &rotationChannels);
    static void buildStaticQuaternionsFromEulers(const EvaluateRotationRequestVector &staticRequestVector,
                                                 const FloatVector &eulerStaticRotationChannels, std::vector<Quaternion> &staticRotations);

    enum LocomotionMode { LM_none, LM_rotation, LM_rotationTranslation, LM_translation };

    float                      m_framesPerSecond;                 // +0x18
    int                        m_frameCount;                      // +0x1c
    std::vector<std::unique_ptr<TransformInfo> > m_transformInfoVector;   // +0x20
    std::vector<RotationChannel>    m_rotationChannels;           // +0x2c
    std::vector<TranslationChannel> m_translationChannels;        // +0x38
    std::vector<Quaternion>    m_staticRotations;                 // +0x44
    FloatVector                m_staticTranslations;              // +0x50
    std::vector<std::unique_ptr<Message> > m_messages;            // +0x5c (null pointer in the original when absent; empty vector here)
    std::unique_ptr<QuaternionKeyDataVector> m_locomotionRotationKeys;      // +0x60
    std::unique_ptr<VectorKeyDataVector>     m_locomotionTranslationKeys;   // +0x64
    float                      m_averageTranslationSpeed;         // +0x68
    LocomotionMode             m_locomotionMode;                  // +0x6c (function pointer in the original)
    int                        m_loadedVersion;                   // not in the original (diagnostics)
};

SWG_ORIGINAL_LAYOUT(sizeof(KeyframeSkeletalAnimationTemplate::RealKeyData) == 0xc, "RealKeyData element size 0xc");
SWG_ORIGINAL_LAYOUT(sizeof(KeyframeSkeletalAnimationTemplate::QuaternionKeyData) == 0x18, "QuaternionKeyData element size 0x18");
SWG_ORIGINAL_LAYOUT(sizeof(KeyframeSkeletalAnimationTemplate::VectorKeyData) == 0x14, "VectorKeyData element size 0x14");
SWG_ORIGINAL_LAYOUT(offsetof(KeyframeSkeletalAnimationTemplate::QuaternionKeyData, m_oneOverDistanceToNextKeyframe) == 0x14, "oneOver at +0x14");
SWG_ORIGINAL_LAYOUT(offsetof(KeyframeSkeletalAnimationTemplate::VectorKeyData, m_oneOverDistanceToNextKeyframe) == 0x10, "oneOver at +0x10");
SWG_ORIGINAL_LAYOUT(offsetof(KeyframeSkeletalAnimationTemplate::RealKeyData, m_oneOverDistanceToNextKeyframe) == 0x8, "oneOver at +8");

#endif
