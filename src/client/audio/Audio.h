// Audio.h -- clientAudio core over Miles 6.5: driver / 3D provider lifetime, sample + stream handles, sound registry,
// listener, volumes, sample cache.
//
// Everything in the original is static state; the same shape is kept (private `State`, see Audio.cpp).  Differences, all
// deliberate: the file system, the options registry and the Object type are reached through the seams in AudioServices.h /
// AudioObject.h; the STLport containers are std::map / std::list / std::vector; Miles is reached through the MilesApi
// table in Miles.h.
//
// Global state of the original:
//   installed, enabled (default true), disableMiles
//   categoryVolume[13] (init in install: ambient 1.0 ... category 8 0.75, 9 0.5, 4 0.75)
//   masterVolume (1.0), fadeAllFactor (1.0), fade-in active/time
//   3D provider name, provider handle, digital driver
//   listener {3D handle, pos, fwd, up, prevPos}, listener Watcher<Object>
//   2D sample map, 3D sample map, stream map, sound map, sample cache map
//   music-name map, music DataTable, 3D provider map, Miles file map
//   requested max samples, max cached 2d sample size, Miles max mixer channels
//   sound id counter, sample id counter, sound fall-off power (3), 3D sample count
#ifndef SWG_CLIENT_AUDIO_AUDIO_H
#define SWG_CLIENT_AUDIO_AUDIO_H

#include "AudioObject.h"
#include "AudioServices.h"
#include "AudioTypes.h"
#include "Miles.h"
#include "Vector.h"

#include <string>
#include <vector>

class CrcString;
class Sound2;
class SoundTemplate;
class Iff;

class Audio
{
public:
    enum AttenuationMethod
    {
        AM_none = 0,
        AM_2d = 1,
        AM_3d = 2
    };

    enum PlayBackStatus
    {
        PS_doesNotExist = 0,
        PS_notStarted = 1,
        PS_playing = 2,
        PS_done = 3
    };

    // The pre-CU client has 13 categories (see AudioTypes.h history): loop bound 0xd in install().
    enum SoundCategory
    {
        SC_ambient = 0,
        SC_explosion,
        SC_item,
        SC_movement,
        SC_userInterface,
        SC_vehicle,
        SC_vocalization,
        SC_weapon,
        SC_backGroundMusic,
        SC_playerMusic,
        SC_machine,
        SC_installation,
        SC_combatMusic,
        SC_count
    };

    // Engine room types; the Miles EAX numbers are in setRoomType / getRoomType.
    enum RoomType
    {
        RT_alley = 0,
        RT_arena,
        RT_auditorium,
        RT_bathRoom,
        RT_carpetedHallway,
        RT_cave,
        RT_city,
        RT_concertHall,
        RT_dizzy,
        RT_drugged,
        RT_forest,
        RT_generic,
        RT_hallway,
        RT_hangar,
        RT_livingRoom,
        RT_mountains,
        RT_paddedCell,
        RT_parkingLot,
        RT_plain,
        RT_psychotic,
        RT_quarry,
        RT_room,
        RT_sewerPipe,
        RT_stoneCorridor,
        RT_stoneRoom,
        RT_underWater,
        RT_notSupported
    };

    typedef void (*EndOfSampleCallBack)();

    // ---- setup -----------------------------------------------------------------------------------------------------
    static bool        install();
    static void        remove();
    static bool        isEnabled();
    static void        setEnabled(bool enabled);
    static bool        isInstalled();
    static void        alter(float deltaTime, const AudioObject *listener);
    static void        serve();                                        // main thread only; AIL_serve at most every 0.05 s
    static void        lock();                                         // AIL_lock
    static void        unLock();                                       // AIL_unlock
    static void        setLargePreMixBuffer();
    static void        setNormalPreMixBuffer();
    static void        silenceAll();                                   // fade factor := 0, fade-in off
    static void        beginFadeIn();                                  // fade-in over 3 s, restarts the timer

    // ---- 3D providers -------------------------------------------------------------------------------------------------
    static const std::string &getCurrent3dProvider();
    static bool        set3dProvider(const std::string &provider);
    static bool        setDefault3dProvider();                         // "Miles Fast 2D Positional Audio"
    static std::vector<std::string> get3dProviders();                  // available providers only
    static void        enumerate3dProviders();                         // fills the provider map
    static std::string getMilesVersion();                              // LoadString(MSS32.DLL, 1)

    // ---- room type ---------------------------------------------------------------------------------------------------
    static void        setRoomType(RoomType roomType);
    static RoomType    getRoomType();
    static bool        isRoomTypeSupported();

    // volumes
    static void        setCategoryVolume(int category, float volume);
    static float       getCategoryVolume(int category);                // x fadeAllFactor except category 8
    static void        setMasterVolume(float volume);
    static float       getMasterVolume();
    static void        setSoundEffectVolume(float volume);
    static void        setBackGroundMusicVolume(float volume);
    static void        setPlayerMusicVolume(float volume);
    static void        setUserInterfaceVolume(float volume);
    static float       getSoundEffectVolume();
    static float       getBackGroundMusicVolume();
    static float       getPlayerMusicVolume();
    static float       getUserInterfaceVolume();
    static void        setRequestedMaxNumberOfSamples(int max);
    static int         getRequestedMaxNumberOfSamples();
    static int         getMaxDigitalMixerChannels();
    static void        setMaxCached2dSampleSize(int bytes);
    static int         getMaxCached2dSampleSize();
    static void        setSoundFallOffPower(int power);
    static float       getFallOffDistance(float minDistance);
    static float       getObstruction();
    static float       getOcclusion();

    // ---- sound creation / control -----------------------------------------------------------------------------------------
    // playSound(path, position, attachedObject, hardpointName, parentCell)
    static SoundId     playSound(const char *path, const Vector *position, const AudioObject *object, const char *hardPointName,
                                 const AudioCell *parentCell);
    static SoundId     playSound(const char *path);                                         // family
    static SoundId     playSound(const char *path, const AudioCell *parentCell);
    static SoundId     playSound(const char *path, const Vector &position, const AudioCell *parentCell);
    static SoundId     attachSound(const char *path, const AudioObject *object, const char *hardPointName = nullptr);
    static SoundId     playSound(Iff &iff, const Vector *position = nullptr);
    static SoundId     attachSound(Iff &iff, const AudioObject *object, const char *hardPointName = nullptr);
    static SoundId     createSoundId(const char *path);
    static void        playSound(SoundId &soundId, const Vector *position, const AudioCell *parentCell);
    static void        restartSound(SoundId &soundId, const Vector *position, float fadeOutTime);
    static SoundId     restartSound(const char *path, const Vector *position, float fadeOutTime);
    static void        stopSound(const SoundId &soundId, float fadeOutTime = 0.0f);
    static void        stopAllSounds(float fadeOutTime = 0.0f);
    static void        detachSound(const AudioObject &object, float fadeOutTime = 0.0f);
    static void        detachSound(const SoundId &soundId, float fadeOutTime = 0.0f);
    static bool        isSoundPlaying(const SoundId &soundId);
    static bool        isSoundValid(const SoundId &soundId);
    static PlayBackStatus getSoundPlayBackStatus(const SoundId &soundId);
    static void        setAutoDelete(const SoundId &soundId, bool autoDelete);
    static void        setEndOfSampleCallBack(const SoundId &soundId, EndOfSampleCallBack callBack);
    static void        setSoundPosition_w(const SoundId &soundId, const Vector &position_w);
    static Vector      getSoundPosition_w(const SoundId &soundId);
    static bool        getSoundWorldPosition(const SoundId &soundId, Vector &position);
    static void        setSoundVolume(const SoundId &soundId, float volume);
    static void        setSoundPitchDelta(const SoundId &soundId, float pitchDelta);
    static float       getSoundTemplateVolume(const SoundId &soundId);
    static float       getSoundAttenuation(const SoundId &soundId);
    static float       getSoundVolume(const SoundId &soundId);
    static float       getSoundPitchDelta(const SoundId &soundId);
    static float       getDistanceAtVolumeCutOff(const SoundId &soundId);
    static void        getCurrentSample(const SoundId &soundId, TemporaryCrcString &path);
    static void        getCurrentSampleTime(const SoundId &soundId, float &timeTotal, float &timeCurrent);
    static void        setCurrentSoundTime(const SoundId &soundId, int milliSecond);
    static bool        getCurrentSoundTime(const SoundId &soundId, int &milliSecond);
    static bool        getCurrentSoundTime(const SoundId &soundId, int &totalMilliSecond, int &milliSecond);
    static bool        getTotalSoundTime(const SoundId &soundId, int &totalMilliSecond);    // Sound2 vtable +0x28; above is +0x24, the current time
    static bool        isSampleAtEnd(const SoundId &soundId);
    static bool        isSampleForSoundIdPlaying(const SoundId &soundId);
    static Sound2     *getSoundById(const SoundId &soundId);
    static void        getSoundsAttachedToObject(const AudioObject &object, std::vector<Sound2 *> &sounds);
    static void        transferOwnershipOfSounds(const AudioObject &previousOwner, const AudioObject *newOwner);

    // ---- statistics ------------------------------------------------------------------------------------------------------
    static int         getSample2dCount();
    static int         getSample3dCount();
    static int         getSampleStreamCount();
    static int         getDigitalCpuPercent();
    static int         getDigitalLatency();
    static const AudioObject *getListener();
    static const Vector &getListenerPosition();

    // ---- sample cache + file inspection ----------------------------------------------------------------------------------------
    static const CrcString *increaseReferenceCount(const char *path, bool cacheSample);
    static void        decreaseReferenceCount(const CrcString &path);
    static int         getSampleSize(const char *path);                                     // file size via TreeFile
    static std::string getSampleType(const void *fileImage, int fileSize);

    // description of a sample file (AIL_WAV_info fields, play length, type text); all-zero / empty when Miles is off or the file is missing
    struct SampleInformation
    {
        int         bitsPerSample;     // +0x00 AILSOUNDINFO.bits
        int         blockSize;         // +0x04 AILSOUNDINFO.block_size
        int         channels;          // +0x08 AILSOUNDINFO.channels
        int         dataLength;        // +0x0c AILSOUNDINFO.data_len
        int         format;            // +0x10 AILSOUNDINFO.format
        float       totalSeconds;      // 0x14 from getSampleDurations
        int         sampleRate;        // +0x18 AILSOUNDINFO.rate
        int         sampleCount;       // +0x1c AILSOUNDINFO.samples
        std::string type;              // +0x20 getSampleType text
        SampleInformation() : bitsPerSample(0), blockSize(0), channels(0), dataLength(0), format(0), totalSeconds(0.0f), sampleRate(0), sampleCount(0) {}
    };
    static SampleInformation getSampleInformation(const std::string &path);
    static bool        getLoopOffsets(const CrcString &path, int &loopStartOffset, int &loopEndOffset);

    // ---- tables --------------------------------------------------------------------------------------------------------
    static const char *getAttenuationMethodString(int attenuationMethod);

    // ---- Miles callbacks / internals used by the Sound classes -----------------------------------------------------------
    // Sample handle bookkeeping (friend access in the original: Sound2, Sound2d, Sound3d, ConfigClientAudio, SoundTemplate)
    static SampleId    requestSample(Sound2 *sound);
    static bool        queueSample(Sound2 *sound, bool soundIsAlreadyPlaying);
    static void        startSample(Sound2 *sound);
    static void        releaseSample(Sound2 *sound);
    static void        releaseSampleId(const Sound2 *sound);
    static void        stopSampleHandle(const SampleId &sampleId);
    static bool        isSampleValid(const SampleId &sampleId);
    static PlayBackStatus getSamplePlayBackStatus(const SampleId &sampleId);
    static void        setSampleVolume(const SampleId &sampleId, float volume);
    static float       getSampleVolume(const SampleId &sampleId);
    static void        setSamplePlayBackRate(const SampleId &sampleId, int playBackRate, float playBackRateDelta);
    static int         getSamplePlayBackRate(const SampleId &sampleId);
    static void        setSampleOcclusion(const SampleId &sampleId, float occlusion);
    static void        setSampleObstruction(const SampleId &sampleId, float obstruction);
    static void        setSamplePosition_w(const SampleId &sampleId, const Vector &position_w);
    static void        setSampleEffectsLevel(const SampleId &sampleId, float level);
    static float       getSampleEffectsLevel(const SampleId &sampleId);
    static void        getSampleTime(const SampleId &sampleId, float &timeTotal, float &timeCurrent);
    static int         getSampleCurrentTime(const SampleId &sampleId);
    static int         getSampleTotalTime(const SampleId &sampleId);
    static void        setSampleCurrentTime(const SampleId &sampleId, int milliSeconds);
    static void        getSampleDurations(const char *path, const void *data, int size, float &timeTotal, float &timeCurrent);

    // Distance (squared) beyond which a 3D sound is not even started (the `tooFar` test)
    static bool        isTooFarToPlay(const SoundTemplate *soundTemplate, const Vector &position);

    static bool        isToolApplication();
    static void        setToolApplication(bool toolApplication);
    static int         getPlayingSoundCountForTemplate(const CrcString &templateName);

    // Test / diagnostic access to the otherwise private counters
    static int         getSoundCount();                                // sound map size
    static int         getCachedSampleCount();
    static int         getCacheHitCount();
    static int         getCacheMissCount();
    static int         getCurrentCacheSize();
    static int         getTooFarCullCount();
    static void        resetStatisticsForTesting();                    // test seam, see Audio.cpp
    static float       getServeElapsedForTesting();                    // test seam: accumulated serve timer seconds

private:
    Audio();
    Audio(const Audio &);
    Audio &operator=(const Audio &);
    ~Audio();
};

#endif
