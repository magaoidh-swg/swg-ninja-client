// CloneWeaponActionTemplate.h -- playback action template for .pst tag "CWAT".
#ifndef SWG_CLIENT_GAME_PLAYBACK_CLONEWEAPONACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_CLONEWEAPONACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;
class PlaybackScript;

class CloneWeaponActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit CloneWeaponActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual bool update(float deltaTime, PlaybackScript &script) const;
    virtual ~CloneWeaponActionTemplate();

    int getActorIndex() const { return m_actorIndex; }
    Tag getFallbackObjectTemplateNameVariable() const { return m_fallbackObjectTemplateNameVariable; }
    Tag getHardpointNameVariable() const { return m_hardpointNameVariable; }

private:
    void load_0000(Iff &iff);

    CloneWeaponActionTemplate(const CloneWeaponActionTemplate &);
    CloneWeaponActionTemplate &operator=(const CloneWeaponActionTemplate &);

    int       m_actorIndex;   // +0x8
    Tag       m_fallbackObjectTemplateNameVariable;   // +0xc
    Tag       m_hardpointNameVariable;   // +0x10
};

#endif
