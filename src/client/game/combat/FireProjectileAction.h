// FireProjectileAction.h -- the runtime action FireSetupActionTemplate puts into each shot's thread: it waits for the "fire<N>[_<M>]" animation message of the attacker's
// attack animation (a callback on the animation notification), then runs the update of its FireProjectileActionTemplate (which creates and launches the projectile).
//
#ifndef SWG_CLIENT_GAME_COMBAT_FIREPROJECTILEACTION_H
#define SWG_CLIENT_GAME_COMBAT_FIREPROJECTILEACTION_H

#include "CrcStrings.h"
#include "PlaybackAction.h"

class CallbackAnimationNotification;
class FireProjectileActionTemplate;

class FireProjectileAction : public PlaybackAction
{
public:
    FireProjectileAction(const FireProjectileActionTemplate &actionTemplate, CallbackAnimationNotification *notification, const char *animationMessageName);
    virtual ~FireProjectileAction();

    virtual bool update(float deltaTime, PlaybackScript &script);

    // test support
    bool  isMessageReceived() const { return m_messageReceived; }
    float getElapsedTimeSinceMessage() const { return m_elapsedTimeSinceMessage; }
    const char *getMessageName() const { return m_messageName.getString(); }

private:
    FireProjectileAction(const FireProjectileAction &);
    FireProjectileAction &operator=(const FireProjectileAction &);

    static void animationMessageCallback(void *context, int channel, const CrcString &animationMessage, float elapsedTimeSinceTrigger);
    void handleAnimationMessage(int channel, const CrcString &animationMessage, float elapsedTimeSinceTrigger);
    void stopListening();

    CallbackAnimationNotification *m_notification;                  // +8
    TemporaryCrcString             m_messageName;                   // +0xc
    bool                           m_messageReceived;               // +0x214
    float                          m_elapsedTimeSinceMessage;       // +0x218
};

#endif
