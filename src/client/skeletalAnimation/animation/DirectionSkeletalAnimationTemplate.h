// DirectionSkeletalAnimationTemplate.h -- DRAT: up to 16 directional locomotion animation templates, selected by the angle to the target.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_DIRECTIONSKELETALANIMATIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_DIRECTIONSKELETALANIMATIONTEMPLATE_H

#include "AnimationVariantsCommon.h"
#include <vector>

class DirectionSkeletalAnimationTemplate : public SkeletalAnimationTemplate
{
public:
    enum Magnitude
    {
        M_zero = 0,
        M_positive = 1,
        M_negative = 2
    };

    enum { DIRECTION_COUNT = 16 };

    static void install();
    static void remove();
    static bool isInstalled();
    static SkeletalAnimationTemplate *create(const CrcLowerString &name, Iff &iff);
    static void setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory);        // deletes the previous one; the factory is owned from now on

    static int  encodeDirectionInInt(Magnitude xMagnitude, Magnitude zMagnitude) { return (static_cast<int>(zMagnitude) << 2) | static_cast<int>(xMagnitude); }
    static void decodeDirectionFromInt(int encodedDirection, Magnitude &xMagnitude, Magnitude &zMagnitude)
    {
        xMagnitude = static_cast<Magnitude>(encodedDirection & 3);
        zMagnitude = static_cast<Magnitude>((encodedDirection >> 2) & 3);
    }
    static int  findEncodedDirectionByName(const char *directionName);

    // the constants of the table above (exposed for the tests)
    static float getPiOver180();
    static float getMinYaw();
    static float getMaxYaw();
    static int   getThetaMagnitudeEntryCount();
    static float getThetaMagnitudeEntryYaw(int entry);
    static int   getThetaMagnitudeEntryEncodedDirection(int entry);

    DirectionSkeletalAnimationTemplate(const CrcString &name, Iff &iff);
    DirectionSkeletalAnimationTemplate();

    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const;
    virtual bool supportsWriting() const;
    virtual void write(IffWriter &iff) const;
    virtual const SkeletalAnimationTemplateUiFactory *getConstUiFactory() const;
    virtual void garbageCollect() const;

    void getClosestAvailableEncodedDirections(float targetYaw, int &index1, int &index2, float &blendFactor) const;
    const SkeletalAnimationTemplate *fetchDirectionalAnimationTemplate(int encodedDirection) const;
    unsigned int getSupportedLocomotionDirections() const { return m_supportedLocomotionDirections; }
    void setDirectionalAnimationTemplate(Magnitude xMagnitude, Magnitude zMagnitude, const SkeletalAnimationTemplate *animationTemplate);

protected:
    virtual ~DirectionSkeletalAnimationTemplate();

private:
    void load_0000(Iff &iff);
    void calculateSupportedLocomotionDirections();
    int  countWritableDirections() const;

    std::vector<const SkeletalAnimationTemplate *> m_directionTemplates;            // +0x18 (16 entries)
    unsigned int                                   m_supportedLocomotionDirections; // +0x1c
};

#endif
