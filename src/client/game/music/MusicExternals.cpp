// MusicExternals.cpp -- default world, config flag and the UNIMPLEMENTED log of the music managers.
#include "MusicExternals.h"

#include "Audio.h"
#include "ConfigFile.h"
#include "Fatal.h"
#include "SoundTemplate.h"
#include "SoundTemplateList.h"

#include <set>
#include <string>
#include <vector>

namespace
{
    // the world used when none is installed: no terrain object, nothing else is ever asked
    class NoWorld : public GameMusicWorld
    {
    public:
        virtual bool hasTerrainObject() const { return false; }
        virtual const EnvironmentBlock *getCurrentEnvironmentBlock() const { return nullptr; }
        virtual InteriorBlock getCurrentInteriorEnvironmentBlock() const { return nullptr; }
        virtual const CrcString *getInteriorDayAmbientSoundTemplateName(InteriorBlock) const { return nullptr; }
        virtual const CrcString *getInteriorNightAmbientSoundTemplateName(InteriorBlock) const { return nullptr; }
        virtual const CrcString *getInteriorFirstMusicSoundTemplateName(InteriorBlock) const { return nullptr; }
        virtual bool isDay() const { return true; }
        virtual bool isReferenceObjectInWorldCell(const Object *) const { return true; }
        virtual const AudioCell *getReferenceObjectParentCell(const Object *) const { return nullptr; }
        virtual bool isSpace() const { return false; }
        virtual bool getReferenceCreatureState(const Object *, int &, bool &) const { return false; }
        virtual bool getPlayerContainingShipPosition(Vector &) const { return false; }
        virtual bool playerShipHasSpaceCombatMusicCondition() const { return false; }
        virtual bool getObjectPosition(const NetworkId &, Vector &) const { return false; }
        virtual int getNumberOfShipsTargetingPlayer() const { return 0; }
        virtual bool getShipTargetingPlayer(int, NetworkId &, bool &, Vector &) const { return false; }
    };

    SoundId defaultPlaySound(const char *path, const AudioCell *parentCell) { return Audio::playSound(path, parentCell); }
    void defaultStopSound(const SoundId &soundId, float fadeOutTime) { Audio::stopSound(soundId, fadeOutTime); }
    bool defaultIsSoundValid(const SoundId &soundId) { return soundId.isValid(); }
    bool defaultIsSoundPlaying(const SoundId &soundId) { return Audio::isSoundPlaying(soundId); }
    bool defaultPreload(const char *fileName) { SoundTemplateList::preload(fileName); return true; }
    void defaultPreloadVoid(const char *fileName) { defaultPreload(fileName); }

    // PreloadedAssetManager's sound template list (created by PreloadedAssetManager::install)
    std::vector<const SoundTemplate *> &preloadedAssetSoundTemplates()
    {
        static std::vector<const SoundTemplate *> list;
        return list;
    }

    // SoundTemplateList::fetch(name, 0, 0) (no existence test, unlike SoundTemplateList::preload) and keep the reference when there is one
    void defaultPreloadAssetSoundTemplate(const char *fileName)
    {
        if (!SoundTemplateList::isInstalled())
        {
            MusicExternals::unimplemented("PreloadedAssetManager: SoundTemplateList is not installed, the sound template is not preloaded");
            return;
        }
        const SoundTemplate *soundTemplate = SoundTemplateList::fetch(fileName, nullptr, nullptr);
        if (soundTemplate)
            preloadedAssetSoundTemplates().push_back(soundTemplate);
    }

    bool defaultVerifySoundTemplate(const char *soundTemplateName)
    {
        const SoundTemplate *soundTemplate = SoundTemplateList::fetch(soundTemplateName, nullptr, nullptr);
        if (!soundTemplate)
            return false;
        const bool infiniteLooping = soundTemplate->isInfiniteLooping();                     // vtable +0x20
        const int attenuation = static_cast<int>(soundTemplate->getAttenuationMethod());      // vtable +0x90
        SoundTemplateList::release(soundTemplate);
        if (infiniteLooping)
            return false;
        return attenuation == 0;
    }

    MusicExternals::AudioHooks makeAudioDefaults()
    {
        MusicExternals::AudioHooks h;
        h.playSound = &defaultPlaySound;
        h.stopSound = &defaultStopSound;
        h.isSoundValid = &defaultIsSoundValid;
        h.isSoundPlaying = &defaultIsSoundPlaying;
        h.verifySoundTemplate = &defaultVerifySoundTemplate;
        h.preloadSoundTemplate = &defaultPreloadVoid;
        h.preloadAssetSoundTemplate = &defaultPreloadAssetSoundTemplate;
        return h;
    }
    MusicExternals::AudioHooks &audioStorage()
    {
        static MusicExternals::AudioHooks h = makeAudioDefaults();
        return h;
    }

    const GameMusicWorld *s_world = nullptr;
    bool s_preload = true;
    std::set<std::string> &logged()
    {
        static std::set<std::string> s;
        return s;
    }
}

namespace MusicExternals
{
    AudioHooks &audio() { return audioStorage(); }
    void resetAudioHooks() { audioStorage() = makeAudioDefaults(); }

    int getNumberOfPreloadedAssetSoundTemplates() { return static_cast<int>(preloadedAssetSoundTemplates().size()); }

    void releasePreloadedAssetSoundTemplates()
    {
        std::vector<const SoundTemplate *> &list = preloadedAssetSoundTemplates();
        for (size_t i = 0; i < list.size(); ++i)
            SoundTemplateList::release(list[i]);
        list.clear();
    }

    void setWorld(const GameMusicWorld *world) { s_world = world; }

    const GameMusicWorld &world()
    {
        static const NoWorld noWorld;
        return s_world ? *s_world : noWorld;
    }

    void setConfigFile(const ConfigFile *config)
    {
        s_preload = config ? config->getKeyBool("ClientGame", "preloadPlayerMusicManager", 0, true) : true;
    }

    bool getPreloadPlayerMusicManager() { return s_preload; }
    void setPreloadPlayerMusicManager(bool preload) { s_preload = preload; }

    void (*s_performanceRemoveHook)() = nullptr;

    void setPerformanceRemoveHook(void (*hook)()) { s_performanceRemoveHook = hook; }
    void runPerformanceRemoveHook()
    {
        if (s_performanceRemoveHook)
            s_performanceRemoveHook();
    }

    void unimplemented(const char *what)
    {
        if (logged().insert(what).second)
            FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: %s\n", what);
    }

    bool wasUnimplementedLogged(const char *what) { return logged().count(what) != 0; }
    void resetUnimplementedLog() { logged().clear(); }
}
