// ClientEffectTemplate.h -- a .cef client effect template: lists of simple "commands" (create appearance / play sound / create light / shake the
// camera / force feedback) that a ClientEffect runs.  Instance specific data (position, object, hardpoint) lives in the ClientEffect.
//
#ifndef SWG_CLIENT_GAME_EFFECT_CLIENTEFFECTTEMPLATE_H
#define SWG_CLIENT_GAME_EFFECT_CLIENTEFFECTTEMPLATE_H

#include "CrcStrings.h"

#include <cstdint>
#include <string>
#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class AppearanceTemplate;
class CellProperty;
class ClientEffect;
class ForceFeedbackEffectTemplate;
class Iff;
class Object;
class SoundTemplate;
class Transform;
class Vector;

class ClientEffectTemplate
{
    friend class ClientEffect;
    friend class PositionClientEffect;
    friend class ObjectClientEffect;

public:
    struct CreateAppearanceFunc
    {
        CreateAppearanceFunc();

        std::string appearanceTemplateName;        // +0
        const AppearanceTemplate *appearanceTemplate;   // +0xc
        float timeInSeconds;                       // +0x10
        bool softParticleTerminate;                // +0x14
        float minScale;                            // +0x18
        float maxScale;                            // +0x1c
        float minPlaybackRate;                     // +0x20
        float maxPlaybackRate;                     // +0x24
    };

    struct PlaySoundFunc
    {
        PlaySoundFunc();

        std::string soundTemplateName;             // +0
        const SoundTemplate *soundTemplate;        // +0xc
    };

    struct CreateLightFunc
    {
        CreateLightFunc();

        uint8_t r;                                 // +0
        uint8_t g;                                 // +1
        uint8_t b;                                 // +2
        float timeInSeconds;                       // +4
        float constantAttenuation;                 // +8
        float linearAttenuation;                   // +0xc
        float quadraticAttenuation;                // +0x10
        float range;                               // +0x14
    };

    struct CameraShakeFunc
    {
        CameraShakeFunc();

        float magnitudeInMeters;                   // +0
        float frequencyInHz;                       // +4
        float timeInSeconds;                       // +8
        float falloffRadius;                       // +0xc
    };

    struct ForceFeedbackFunc
    {
        ForceFeedbackFunc();                       // the unreconstructed default constructor sets the template to NULL, iterations/range to 0

        std::string forceFeedbackFile;             // +0
        const ForceFeedbackEffectTemplate *forceFeedbackTemplate;   // +0xc
        int iterations;                            // +0x10
        float range;                               // +0x14
    };

    typedef std::vector<CreateAppearanceFunc> CreateAppearanceList;
    typedef std::vector<PlaySoundFunc>        PlaySoundList;
    typedef std::vector<CreateLightFunc>      CreateLightList;
    typedef std::vector<CameraShakeFunc>      CameraShakeList;
    typedef std::vector<ForceFeedbackFunc>    ForceFeedbackList;

public:
    ClientEffectTemplate(Iff &iff, const CrcString &effectName);
    virtual ~ClientEffectTemplate();

    const CrcLowerString &getCrcName() const { return m_name; }
    const char *getName() const { return m_name.getString(); }

    ClientEffect *createClientEffect(const CellProperty *cell, const Vector &position, const Vector &up) const;
    ClientEffect *createClientEffect(Object *object, const CrcLowerString &hardpoint) const;
    ClientEffect *createClientEffect(Object *object, const Transform &transform) const;

    void fetch() const;
    void release() const;
    int  getReferenceCount() const { return m_referenceCount; }

    // read-only access for tests and the census
    const CreateAppearanceList &getCreateAppearanceFuncs() const { return m_cpaFuncs; }
    const PlaySoundList        &getPlaySoundFuncs() const { return m_psFuncs; }
    const CreateLightList      &getCreateLightFuncs() const { return m_clFuncs; }
    const CameraShakeList      &getCameraShakeFuncs() const { return m_csFuncs; }
    const ForceFeedbackList    &getForceFeedbackFuncs() const { return m_ffbFuncs; }

private:
    ClientEffectTemplate(const ClientEffectTemplate &);
    ClientEffectTemplate &operator=(const ClientEffectTemplate &);

    void load(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    void load_0003(Iff &iff);
    void clear();

    mutable int       m_referenceCount;          // +4
    CrcLowerString    m_name;                    // +8 (a heap CrcLowerString in the original)
    CreateAppearanceList m_cpaFuncs;             // +0xc
    PlaySoundList        m_psFuncs;              // +0x10
    CreateLightList      m_clFuncs;              // +0x14
    CameraShakeList      m_csFuncs;              // +0x18
    ForceFeedbackList    m_ffbFuncs;             // +0x1c
};

SWG_ORIGINAL_LAYOUT(sizeof(ClientEffectTemplate::CreateLightFunc) == 0x18, "CreateLightFunc is 0x18 bytes in the original vector");
SWG_ORIGINAL_LAYOUT(sizeof(ClientEffectTemplate::CameraShakeFunc) == 0x10, "CameraShakeFunc is 0x10 bytes in the original vector");

#endif
