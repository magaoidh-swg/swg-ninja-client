// CompressedKeyframeAnimationTemplate.h -- CKAT (.ans) compressed keyframe animation data: 32-bit packed rotation keys (CompressedQuaternion).
//
//
// Object layout (sizeof 0x70, ctor, vtable): identical field offsets to KeyframeSkeletalAnimationTemplate except
//   +0x1c frameCount is read as an int16, +0x44 vector<FullCompressedQuaternion> (8 bytes each: u32 packed, u8 xFormat, u8 yFormat, u8 zFormat),
//   +0x60 RotationChannel* (locomotion rotation, a compressed channel), +0x6c locomotion function pointer
//   none, rotation, both, translation.
// Element sizes: RealKeyData 0xc, QuaternionKeyData 0xc (float frame, packed u32, float oneOver), VectorKeyData 0x14, RotationChannel 0x10
//   (3 format bytes + vector), TranslationChannel 0xc, TransformInfo 0x28.
//
// Function map (address -> member):
//   install (registers CKAT 0x434b4154, create) create constructor
//   load_0001 RotationChannel::load TranslationChannel::load Message::load (createFromIff)
//   FullCompressedQuaternion ctor FullCompressedQuaternion::expand getStaticRotation
//   computeQuaternionFromKeys computeVectorFromKeys float key evaluation (instance evaluator)
//   calculateVectorDistanceToNextFrame calculateQuaternionDistanceToNextFrame calculateFloatDistanceToNextFrame
//   fetchSkeletalAnimation getTransformInfo getTransformIndex.. rotation/translation accessors
//   getMessageName getSignaledMessages (SignaledMessageReporter)
//   getLocomotion{None,Rotation,RotationTranslation,Translation}
#ifndef SWG_CLIENT_SKELETALANIMATION_COMPRESSEDKEYFRAMEANIMATIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_COMPRESSEDKEYFRAMEANIMATIONTEMPLATE_H

#include "SkeletalAnimationTemplate.h"
#include "KeyframeSkeletalAnimationTemplateDef.h"
#include "KeyframeSkeletalAnimationTemplate.h"
#include "CompressedQuaternion.h"
#include "Quaternion.h"
#include "Vector.h"
#include <cstddef>
#include <memory>
#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CompressedKeyframeAnimationTemplate : public SkeletalAnimationTemplate
{
public:
    struct RealKeyData
    {
        float m_frameNumber;
        float m_keyValue;
        float m_oneOverDistanceToNextKeyframe;
        RealKeyData(float frameNumber, float keyValue) : m_frameNumber(frameNumber), m_keyValue(keyValue), m_oneOverDistanceToNextKeyframe(1.0f) {}
    };
    struct QuaternionKeyData
    {
        float                m_frameNumber;
        CompressedQuaternion m_rotation;
        float                m_oneOverDistanceToNextKeyframe;
        QuaternionKeyData(float frameNumber, const CompressedQuaternion &rotation) : m_frameNumber(frameNumber), m_rotation(rotation), m_oneOverDistanceToNextKeyframe(1.0f) {}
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

    // sizeof 0x28 like the KFAT one; fields: name, bool animatedRotation, int rotationChannel, uint mask, int x/y/z channel (neighbours)
    typedef KeyframeSkeletalAnimationTemplate::TransformInfo TransformInfo;
    // identical code in CKAT and KFAT
    typedef KeyframeSkeletalAnimationTemplate::Message Message;

    // RotationChannel (0x10 bytes): the three per-component CompressedQuaternion formats followed by the key vector
    class RotationChannel
    {
    public:
        RotationChannel() : m_xCompressionFormat(0), m_yCompressionFormat(0), m_zCompressionFormat(0) {}
        uint8_t getXCompressionFormat() const { return m_xCompressionFormat; }
        uint8_t getYCompressionFormat() const { return m_yCompressionFormat; }
        uint8_t getZCompressionFormat() const { return m_zCompressionFormat; }
        const QuaternionKeyDataVector &getKeyDataVector() const { return m_keyDataVector; }
        void load(Iff &iff);
    private:
        uint8_t m_xCompressionFormat, m_yCompressionFormat, m_zCompressionFormat;
        QuaternionKeyDataVector m_keyDataVector;
    };
    struct TranslationChannel { RealKeyDataVector keys; };

    // 8-byte static rotation record: packed value + the three formats
    class FullCompressedQuaternion
    {
    public:
        FullCompressedQuaternion(const CompressedQuaternion &rotation, uint8_t xFormat, uint8_t yFormat, uint8_t zFormat)
            : m_rotation(rotation), m_xFormat(xFormat), m_yFormat(yFormat), m_zFormat(zFormat) {}
        Quaternion expand() const { return m_rotation.expand(m_xFormat, m_yFormat, m_zFormat); }
        const CompressedQuaternion &getCompressed() const { return m_rotation; }
        uint8_t getXFormat() const { return m_xFormat; }
        uint8_t getYFormat() const { return m_yFormat; }
        uint8_t getZFormat() const { return m_zFormat; }
    private:
        CompressedQuaternion m_rotation;
        uint8_t m_xFormat, m_yFormat, m_zFormat;
    };

public:
    static void install();
    static void remove();
    static bool isInstalled();
    static SkeletalAnimationTemplate *create(const CrcLowerString &name, Iff &iff);

    CompressedKeyframeAnimationTemplate(const CrcString &name, Iff &iff);
    virtual ~CompressedKeyframeAnimationTemplate();

    static Quaternion computeQuaternionFromKeys(const RotationChannel &rotationChannel, float frameTime, int &startKeyIndex);
    static Vector     computeVectorFromKeys(const VectorKeyDataVector &keys, float frameTime, int &startKeyIndex);
    static float      computeFloatFromKeys(const RealKeyDataVector &keys, float frameTime, int &startKeyIndex);
    static void calculateVectorDistanceToNextFrame(VectorKeyDataVector &keys);
    static void calculateQuaternionDistanceToNextFrame(QuaternionKeyDataVector &keys);
    static void calculateFloatDistanceToNextFrame(RealKeyDataVector &keys);

    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const;

    float getFramesPerSecond() const { return m_framesPerSecond; }
    int   getFrameCount() const { return m_frameCount; }

    int                  getTransformCount() const { return static_cast<int>(m_transformInfoVector.size()); }
    const TransformInfo &getTransformInfo(int index) const;
    int                  getTransformIndex(CrcString const &transformName) const;
    CrcString const     &getName(const TransformInfo &transformInfo) const { return transformInfo.getTransformName(); }

    bool                   hasAnimatedRotation(const TransformInfo &transformInfo) const { return transformInfo.hasAnimatedRotation(); }
    const RotationChannel &getAnimatedRotationChannel(const TransformInfo &transformInfo) const;
    Quaternion             getStaticRotation(const TransformInfo &transformInfo) const;

    bool animatesTranslation(const TransformInfo &t) const { return (t.getTranslationMask() & SATCCF_translationMask) != 0; }
    bool animatesTranslationX(const TransformInfo &t) const { return (t.getTranslationMask() & SATCCF_xTranslation) != 0; }
    bool animatesTranslationY(const TransformInfo &t) const { return (t.getTranslationMask() & SATCCF_yTranslation) != 0; }
    bool animatesTranslationZ(const TransformInfo &t) const { return (t.getTranslationMask() & SATCCF_zTranslation) != 0; }
    const RealKeyDataVector &getXTranslationChannelData(const TransformInfo &t) const;
    const RealKeyDataVector &getYTranslationChannelData(const TransformInfo &t) const;
    const RealKeyDataVector &getZTranslationChannelData(const TransformInfo &t) const;
    float getStaticXTranslation(const TransformInfo &t) const;
    float getStaticYTranslation(const TransformInfo &t) const;
    float getStaticZTranslation(const TransformInfo &t) const;

    int                   getMessageCount() const { return static_cast<int>(m_messages.size()); }
    const CrcLowerString &getMessageName(int index) const;
    const Message &getMessage(int index) const { return *m_messages.at(static_cast<size_t>(index)); }
    void getSignaledMessages(int beginFrameNumber, int endFrameNumber, IntVector &signaledMessageIndices, FloatVector &signaledMessageFrameNumbers) const;

    void  getLocomotion(float beginFrameTime, float endFrameTime, int &rotationStartKeyIndex, int &translationStartKeyIndex, Quaternion &rotation, Vector &translation) const;
    float getAverageTranslationSpeed() const { return m_averageTranslationSpeed; }
    const RotationChannel     *getLocomotionRotationChannel() const { return m_locomotionRotationChannel.get(); }
    const VectorKeyDataVector *getLocomotionTranslationKeys() const { return m_locomotionTranslationKeys.get(); }

    // census accessors
    size_t getRotationChannelCount() const { return m_rotationChannels.size(); }
    size_t getTranslationChannelCount() const { return m_translationChannels.size(); }
    size_t getStaticRotationCount() const { return m_staticRotations.size(); }
    size_t getStaticTranslationCount() const { return m_staticTranslations.size(); }
    const RotationChannel    &getRotationChannel(size_t i) const { return m_rotationChannels.at(i); }
    const TranslationChannel &getTranslationChannel(size_t i) const { return m_translationChannels.at(i); }
    const std::vector<FullCompressedQuaternion> &getStaticRotations() const { return m_staticRotations; }
    const FloatVector &getStaticTranslations() const { return m_staticTranslations; }

private:
    enum LocomotionMode { LM_none, LM_rotation, LM_rotationTranslation, LM_translation };

    void load_0001(Iff &iff);
    static void loadTranslationChannel(TranslationChannel &channel, Iff &iff);

    float m_framesPerSecond;                 // +0x18
    int   m_frameCount;                      // +0x1c
    std::vector<std::unique_ptr<TransformInfo> > m_transformInfoVector;   // +0x20
    std::vector<RotationChannel>    m_rotationChannels;                   // +0x2c
    std::vector<TranslationChannel> m_translationChannels;                // +0x38
    std::vector<FullCompressedQuaternion> m_staticRotations;              // +0x44
    FloatVector m_staticTranslations;                                     // +0x50
    std::vector<std::unique_ptr<Message> > m_messages;                    // +0x5c
    std::unique_ptr<RotationChannel>     m_locomotionRotationChannel;     // +0x60
    std::unique_ptr<VectorKeyDataVector> m_locomotionTranslationKeys;     // +0x64
    float m_averageTranslationSpeed;                                      // +0x68
    LocomotionMode m_locomotionMode;                                      // +0x6c
};

SWG_ORIGINAL_LAYOUT(sizeof(CompressedKeyframeAnimationTemplate::RealKeyData) == 0xc, "RealKeyData element size 0xc");
SWG_ORIGINAL_LAYOUT(sizeof(CompressedKeyframeAnimationTemplate::QuaternionKeyData) == 0xc, "QuaternionKeyData element size 0xc");
SWG_ORIGINAL_LAYOUT(sizeof(CompressedKeyframeAnimationTemplate::VectorKeyData) == 0x14, "VectorKeyData element size 0x14");
SWG_ORIGINAL_LAYOUT(sizeof(CompressedKeyframeAnimationTemplate::FullCompressedQuaternion) == 8, "FullCompressedQuaternion is 8 bytes (index*8)");
SWG_ORIGINAL_LAYOUT(offsetof(CompressedKeyframeAnimationTemplate::QuaternionKeyData, m_oneOverDistanceToNextKeyframe) == 8, "oneOver at +8");
SWG_ORIGINAL_LAYOUT(offsetof(CompressedKeyframeAnimationTemplate::QuaternionKeyData, m_rotation) == 4, "packed rotation at +4");

#endif
