// ForceFeedbackEffectTemplate.h -- a loaded force feedback effect file: reference counted set of effects with deferred deletion.
#ifndef SWG_CLIENT_DIRECTINPUT_FORCEFEEDBACKEFFECTTEMPLATE_H
#define SWG_CLIENT_DIRECTINPUT_FORCEFEEDBACKEFFECTTEMPLATE_H

#include "DirectInput.h"

#include <vector>

class ForceFeedbackEffectTemplate
{
    friend class ForceFeedbackEffectTemplateList;
public:
    static void update();
    static void deleteAllQueuedDeletes(bool deletePlayingEffects = true);

    void fetch() const;
    int getReferenceCount() const;                                // inlined at its callers (reads +4)
    bool playEffect(int iterations) const;
    bool stopEffect() const;
    bool isPlaying() const;
    uint32_t getCrc() const;
    void addEffect(DirectInput::ForceFeedbackEffect *effect);

private:
    void release() const;
    ForceFeedbackEffectTemplate(const std::string &name, bool fireAndForget);
    virtual ~ForceFeedbackEffectTemplate();

    mutable int m_referenceCount;                                 // +4
    uint32_t m_crc;                                               // +8
    std::vector<DirectInput::ForceFeedbackEffect *> m_effects;    // +0xc
    bool m_fireAndForget;                                         // +0x18

    ForceFeedbackEffectTemplate(const ForceFeedbackEffectTemplate &);
    ForceFeedbackEffectTemplate &operator=(const ForceFeedbackEffectTemplate &);
};

#endif
