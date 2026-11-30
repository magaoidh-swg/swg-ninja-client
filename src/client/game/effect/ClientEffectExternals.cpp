// ClientEffectExternals.cpp -- default implementations of the client effect seams (see ClientEffectExternals.h).
#include "ClientEffectExternals.h"

#include "AppearanceTemplateList.h"
#include "Fatal.h"
#include "ForceFeedbackEffectTemplate.h"
#include "ForceFeedbackEffectTemplateList.h"
#include "SoundTemplateList.h"

#include <set>

namespace
{
    std::set<std::string> s_reported;
    int s_unimplementedCount = 0;

    const AppearanceTemplate *defaultFetchAppearanceTemplate(const char *name) { return AppearanceTemplateList::fetch(name); }
    void defaultReleaseAppearanceTemplate(const AppearanceTemplate *t) { AppearanceTemplateList::release(t); }
    const SoundTemplate *defaultFetchSoundTemplate(const char *name) { return SoundTemplateList::fetch(name, nullptr, nullptr); }
    void defaultReleaseSoundTemplate(const SoundTemplate *t) { SoundTemplateList::release(t); }
    const ForceFeedbackEffectTemplate *defaultFetchForceFeedbackTemplate(const std::string &name) { return ForceFeedbackEffectTemplateList::fetch(name, true); }
    void defaultReleaseForceFeedbackTemplate(const ForceFeedbackEffectTemplate *t) { ForceFeedbackEffectTemplateList::release(t); }
    bool defaultPlayForceFeedbackTemplate(const ForceFeedbackEffectTemplate *t, int iterations) { return t->playEffect(iterations); }

    Object *defaultGetNull() { return nullptr; }                   // the Game globals are zero until a scene exists
    bool defaultGetScreenShake() { return true; }                  // CuiPreferences screenShake default

    void defaultPlaySound(const char *, const Vector &, const CellProperty *)
    {
        ClientEffectExternals::unimplemented("Audio::playSound(name, position, cell) from a client effect: no Object/Cell -> clientAudio adapter installed; the sound is not played");
    }
    void defaultAttachSound(const char *, Object &, const char *)
    {
        ClientEffectExternals::unimplemented("Audio::attachSound(name, object, hardpoint) from a client effect: no Object -> AudioObject adapter installed; the sound is not attached");
    }
    bool defaultGetEffectForEvent(const Object &, const CrcString &, std::string &)
    {
        ClientEffectExternals::unimplemented("ClientDataFile::getEffectForEvent: ClientDataFile is not reconstructed; no effect is bound to the event");
        return false;
    }
    bool defaultGetTerrainHeight(const Vector &, float &)
    {
        ClientEffectExternals::unimplemented("TerrainObject::getHeight for a script based client effect: no terrain hook installed");
        return false;
    }
    bool defaultIsSpace()
    {
        ClientEffectExternals::unimplemented("Game::isSpace for PlayClientEffectLocMessage: no game state hook installed; a ground scene is assumed");
        return false;
    }

    ClientEffectExternals::Hooks makeDefaults()
    {
        ClientEffectExternals::Hooks h = {};
        h.fetchAppearanceTemplate = &defaultFetchAppearanceTemplate;
        h.releaseAppearanceTemplate = &defaultReleaseAppearanceTemplate;
        h.fetchSoundTemplate = &defaultFetchSoundTemplate;
        h.releaseSoundTemplate = &defaultReleaseSoundTemplate;
        h.fetchForceFeedbackTemplate = &defaultFetchForceFeedbackTemplate;
        h.releaseForceFeedbackTemplate = &defaultReleaseForceFeedbackTemplate;
        h.playForceFeedbackTemplate = &defaultPlayForceFeedbackTemplate;
        h.getPlayerCreature = &defaultGetNull;
        h.getPlayerPilotedShip = &defaultGetNull;
        h.getCamera = &defaultGetNull;
        h.getScreenShake = &defaultGetScreenShake;
        h.playSound = &defaultPlaySound;
        h.attachSound = &defaultAttachSound;
        h.getEffectForEvent = &defaultGetEffectForEvent;
        h.getTerrainHeight = &defaultGetTerrainHeight;
        h.isSpace = &defaultIsSpace;
        return h;
    }

    ClientEffectExternals::Hooks s_hooks = makeDefaults();
}

ClientEffectExternals::Hooks &ClientEffectExternals::hooks() { return s_hooks; }
void ClientEffectExternals::resetHooks() { s_hooks = makeDefaults(); }

void ClientEffectExternals::unimplemented(const char *what)
{
    ++s_unimplementedCount;
    if (s_reported.insert(what).second)
        FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: %s\n", what);
}

int ClientEffectExternals::getUnimplementedCount() { return s_unimplementedCount; }

void ClientEffectExternals::resetUnimplementedLog()
{
    s_reported.clear();
    s_unimplementedCount = 0;
}
