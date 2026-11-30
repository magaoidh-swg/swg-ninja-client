// TemporaryAttachedObjectActionTemplate.h -- playback action template for .pst tag "TOAT".
#ifndef SWG_CLIENT_GAME_PLAYBACK_TEMPORARYATTACHEDOBJECTACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_TEMPORARYATTACHEDOBJECTACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

#include <cstddef>

class Iff;

class TemporaryAttachedObjectActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    explicit TemporaryAttachedObjectActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~TemporaryAttachedObjectActionTemplate();

    bool getIsCreateCommand() const { return m_isCreateCommand; }
    Tag getObjectTemplateNameVariable() const { return m_objectTemplateNameVariable; }
    Tag getHardpointNameVariable() const { return m_hardpointNameVariable; }
    int getActorIndex() const { return m_actorIndex; }
    int getCreateCommandThreadIndex() const { return m_createCommandThreadIndex; }
    int getCreateCommandActionIndex() const { return m_createCommandActionIndex; }

private:
    void load_0000(Iff &iff);

    TemporaryAttachedObjectActionTemplate(const TemporaryAttachedObjectActionTemplate &);
    TemporaryAttachedObjectActionTemplate &operator=(const TemporaryAttachedObjectActionTemplate &);

    bool      m_isCreateCommand;   // +0x8
    Tag       m_objectTemplateNameVariable;   // +0xc
    Tag       m_hardpointNameVariable;   // +0x10
    int       m_actorIndex;   // +0x14
    int       m_createCommandThreadIndex;   // +0x18
    int       m_createCommandActionIndex;   // +0x1c
};

#endif
