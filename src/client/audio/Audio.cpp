// Audio.cpp -- see Audio.h.
#include "Audio.h"
#include "LessPointerComparator.h"

#include "AudioMath.h"
#include "AudioServices.h"
#include "ConfigClientAudio.h"
#include "ConfigFile.h"
#include "DataTable.h"
#include "Fatal.h"
#include "FrameStutter.h"
#include "Iff.h"
#include "Os.h"
#include "PerThreadData.h"
#include "PerformanceTimer.h"
#include "Sound2.h"
#include "Sound2d.h"
#include "Sound3d.h"
#include "SoundTemplate.h"
#include "SoundTemplateList.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <list>
#include <map>
#include <memory>
#include <vector>

// ======================================================================================================================
// Sample records (Sample2d.., Sample3d.., SampleStream..) -- each holds one cache reference
// ======================================================================================================================
namespace
{
    struct SampleRecordBase
    {
        SampleRecordBase() : sound(nullptr), status(Audio::PS_notStarted), path(nullptr) {}
        Sound2 *sound;
        Audio::PlayBackStatus status;
        const CrcString *path;             // cache key, one reference held

        void releasePath()
        {
            if (path != nullptr)
                Audio::decreaseReferenceCount(*path);
            path = nullptr;
        }
        void setPathRef(const char *p, bool cacheSample)
        {
            if (path != nullptr)
                Audio::decreaseReferenceCount(*path);
            path = Audio::increaseReferenceCount(p, cacheSample);
        }
    };

    // Sample2d: +0 handle, +4 sound, +8 status (1), +0xc path.  setPath uses cacheSample = false.
    struct Sample2d : SampleRecordBase
    {
        Sample2d() : handle(0) {}
        Sample2d(const Sample2d &rhs) : SampleRecordBase(), handle(rhs.handle)
        {
            sound = rhs.sound;
            status = rhs.status;
            path = nullptr;
            setPathRef(rhs.path->getString(), false);
        }
        Sample2d &operator=(const Sample2d &rhs)
        {
            if (this != &rhs)
            {
                setPathRef(rhs.path->getString(), false);
                handle = rhs.handle;
                sound = rhs.sound;
                status = rhs.status;
            }
            return *this;
        }
        ~Sample2d()
        {
            releasePath();
            handle = 0;
            sound = nullptr;
            status = Audio::PS_notStarted;
        }
        HSAMPLE handle;
    };

    // SampleStream: same shape
    struct SampleStream : SampleRecordBase
    {
        SampleStream() : handle(0) {}
        SampleStream(const SampleStream &rhs) : SampleRecordBase(), handle(rhs.handle)
        {
            sound = rhs.sound;
            status = rhs.status;
            path = nullptr;
            setPathRef(rhs.path->getString(), false);
        }
        SampleStream &operator=(const SampleStream &rhs)
        {
            if (this != &rhs)
            {
                setPathRef(rhs.path->getString(), false);
                handle = rhs.handle;
                sound = rhs.sound;
                status = rhs.status;
            }
            return *this;
        }
        ~SampleStream()
        {
            releasePath();
            handle = 0;
            sound = nullptr;
            status = Audio::PS_notStarted;
        }
        HSTREAM handle;
    };

    // Sample3d: + fileSize at +0x10; setPath(path, fileSize) uses cacheSample = true
    struct Sample3d : SampleRecordBase
    {
        Sample3d() : handle(0), fileSize(0) {}
        Sample3d(const Sample3d &rhs) : SampleRecordBase(), handle(rhs.handle), fileSize(rhs.fileSize)
        {
            sound = rhs.sound;
            status = rhs.status;
            path = nullptr;
            setPathRef(rhs.path->getString(), true);
        }
        Sample3d &operator=(const Sample3d &rhs)
        {
            if (this != &rhs)
            {
                setPathRef(rhs.path->getString(), true);
                handle = rhs.handle;
                sound = rhs.sound;
                status = rhs.status;
                fileSize = rhs.fileSize;
            }
            return *this;
        }
        ~Sample3d()
        {
            releasePath();
            handle = 0;
            sound = nullptr;
            status = Audio::PS_notStarted;
            fileSize = 0;
        }
        H3DSAMPLE handle;
        int       fileSize;
    };

    // SampleCacheEntry (map node value, +0x14 data, +0x18 size, +0x1c time, +0x20 refcount, +0x24 extension)
    struct SampleCacheEntry
    {
        SampleCacheEntry() : size(0), time(0.0f), referenceCount(0) { extension[0] = '\0'; }
        std::vector<uint8_t> data;       // +0x14 (null when the sample is not cached)
        int   size;                      // +0x18
        float time;                      // 0x1c  total seconds
        int   referenceCount;            // +0x20
        char  extension[5];              // 0x24 ".wav" style
        std::unique_ptr<PersistentCrcString> key;   // node key (+0x10), allocated with operator new(0x10)
        bool  hasData() const { return !data.empty(); }
        void setExtension(const char *path)      // exactly a 4 character ".xxx" suffix found with strstr(path, ".")
        {
            extension[0] = '\0';
            if (path != nullptr)
            {
                const char *dot = std::strstr(path, ".");
                if (dot != nullptr && std::strlen(dot) == 4)
                {
                    extension[0] = '.';
                    extension[1] = dot[1];
                    extension[2] = dot[2];
                    extension[3] = dot[3];
                    extension[4] = '\0';
                }
            }
        }
    };

    typedef LessPointerComparator CrcPtrLess;   // CrcString::operator< on the pointees (src/shared/foundation/LessPointerComparator.h)

    struct SoundBucketData
    {
        SoundBucketData() : sound(nullptr), distanceSquared(0.0f), alreadyPlaying(false) {}
        Sound2 *sound;
        float   distanceSquared;
        bool    alreadyPlaying;
    };
    typedef std::map<const CrcString *, SoundBucketData, CrcPtrLess> SoundBucketList;

    struct ProviderInfo
    {
        ProviderInfo() : handle(0), available(false) {}
        HPROVIDER   handle;
        bool        available;     // opened successfully (AIL_open_3D_provider returned 0)
        std::string name;
    };

    struct ListenerState
    {
        H3DPOBJECT handle;
        Vector position;           // +4
        Vector forward;            // +0x10
        Vector up;                 // +0x1c
        Vector previousPosition;   // +0x28
        // the listener block is zero initialised: orientation vectors stay (0,0,0) until the first alter with a listener
        ListenerState() : handle(0), position(), forward(), up(), previousPosition() {}
    };

    // ---- the static state of the audio module ----
    bool        s_installed = false;
    bool        s_enabled = true;
    bool        s_disableMiles = false;
    float       s_categoryVolume[13];
    float       s_masterVolume = 1.0f;
    float       s_fadeAllFactor = 1.0f;
    bool        s_fadeInActive = false;
    float       s_fadeInTime = 0.0f;
    int         s_fallOffPower = 3;
    int         s_soundIdCounter = 1;
    int         s_sampleIdCounter = 1;
    bool        s_threadCheck = true;
    HDIGDRIVER  s_digitalDriver = 0;
    HPROVIDER   s_provider = 0;
    std::string s_providerName;
    ListenerState s_listener;
    AudioObjectWatcher s_listenerObject;
    int         s_requestedMaxSamples = 0;
    int         s_maxCached2dSampleSize = 0;
    int         s_maxMixerChannels = 0;
    int         s_3dSampleCount = 0;
    float       s_obstruction = 0.0f;
    float       s_occlusion = 0.0f;
    bool        s_toolApplication = false;
    float       s_centerConsolidateDistanceSquared = 1600.0f;
    int         s_cacheSize = 0;
    int         s_cacheHits = 0;
    int         s_cacheMisses = 0;
    int         s_tooFarCount = 0;
    int         s_timerHighestDelay = 0;
    int         s_timerCurrentDelay = 0;
    int         s_digitalLatency = 0;
    int         s_digitalCpuPercent = 0;
    float       s_averageTimerDelay = 0.0f;
    float       s_serveElapsed = 0.0f;
    std::unique_ptr<PerformanceTimer> s_serveTimer;
    uint32_t    s_fileHandleCounter = 0;

    typedef std::map<SoundId, Sound2 *> SoundMap;
    SoundMap                          s_sounds;
    std::map<SampleId, Sample2d>      s_samples2d;
    std::map<SampleId, Sample3d>      s_samples3d;
    std::map<SampleId, SampleStream>  s_sampleStreams;
    std::map<const CrcString *, SampleCacheEntry, CrcPtrLess> s_sampleCache;
    std::map<HPROVIDER, ProviderInfo> s_providers;
    std::map<uint32_t, std::unique_ptr<AudioFile> > s_milesFiles;
    std::map<const CrcString *, int, CrcPtrLess> s_musicMap;    // owns its keys: PersistentCrcString objects
    std::unique_ptr<DataTable>        s_musicTable;

    std::list<Sound2 *> s_playingSounds;                 // priority ordered
    std::list<Sound2 *> s_queuedSamples;
    std::list<Sound2 *> s_centerBucket;
    SoundBucketList     s_frontBucket;
    SoundBucketList     s_backBucket;
    SoundBucketList     s_leftBucket;
    SoundBucketList     s_rightBucket;
    std::vector<Sound2 *> s_utilitySounds;
    std::vector<SoundId>  s_soundIdScratch;

    const char *const cms_clientAudio = "ClientAudio";

    // ---- helpers -------------------------------------------------------------------------------------------------

    SoundMap::iterator findSound(const SoundId &id) { return s_sounds.find(id); }

    // position, local frame J, local frame K of a Transform
    Vector transformPosition(const Transform &t) { return Vector(t.matrix[0][3], t.matrix[1][3], t.matrix[2][3]); }
    Vector transformFrameJ(const Transform &t) { return Vector(t.matrix[0][1], t.matrix[1][1], t.matrix[2][1]); }
    Vector transformFrameK(const Transform &t) { return Vector(t.matrix[0][2], t.matrix[1][2], t.matrix[2][2]); }

    int floatToInt(float v) { return static_cast<int>(v); }          // __ftol: truncation toward zero

    void report(const char *text) { FoundationDebug::report(FoundationDebug::RF_log, text); }

    // size of a file in the VFS (the file is not opened); -1 when it does not exist
    int fileSizeOf(const char *path)
    {
        AudioFileSystem *fs = AudioServices::getFileSystem();
        return fs ? fs->getFileSize(path) : -1;
    }

    // ordered insertion by (priority, distance squared) -- list kept ascending
    void insertionSort(std::list<Sound2 *> &list, Sound2 *sound)
    {
        const int priority = sound->getTemplate()->getPriority();
        const float distanceSquared = sound->getDistanceSquaredFromListener();
        for (std::list<Sound2 *>::iterator it = list.begin(); it != list.end(); ++it)
        {
            const int otherPriority = (*it)->getTemplate()->getPriority();
            const float otherDistanceSquared = (*it)->getDistanceSquaredFromListener();
            if (priority < otherPriority || (priority == otherPriority && distanceSquared < otherDistanceSquared))
            {
                list.insert(it, sound);
                return;
            }
        }
        list.push_back(sound);
    }

    // insert a started sound into the playing list (only when it is registered in the sound map)
    void addPlayingSound(Sound2 *sound)
    {
        if (s_sounds.find(sound->getSoundId()) == s_sounds.end())
            return;
        Sound2 *mapSound = s_sounds.find(sound->getSoundId())->second;
        const int priority = mapSound->getTemplate()->getPriority();
        const float distanceSquared = mapSound->getDistanceSquaredFromListener();
        for (std::list<Sound2 *>::iterator it = s_playingSounds.begin(); it != s_playingSounds.end(); ++it)
        {
            const int otherPriority = (*it)->getTemplate()->getPriority();
            const float otherDistanceSquared = (*it)->getDistanceSquaredFromListener();
            if (priority < otherPriority || (priority == otherPriority && distanceSquared < otherDistanceSquared))
            {
                s_playingSounds.insert(it, mapSound);
                return;
            }
        }
        s_playingSounds.push_back(mapSound);
    }

    // remove the sound with the same id from the playing list
    void removePlayingSound(const Sound2 *sound)
    {
        for (std::list<Sound2 *>::iterator it = s_playingSounds.begin(); it != s_playingSounds.end(); ++it)
        {
            if ((*it)->getSoundId().getId() == sound->getSoundId().getId())
            {
                s_playingSounds.erase(it);
                return;
            }
        }
    }

    // id allocators (skip ids that are in use, wrap before 0x7fffffff)
    SampleId nextSampleId()
    {
        do
        {
            ++s_sampleIdCounter;
            if (0x7ffffffe < s_sampleIdCounter)
                s_sampleIdCounter = 1;
        } while (Audio::isSampleValid(SampleId(s_sampleIdCounter)));
        return SampleId(s_sampleIdCounter);
    }

    int nextSoundId()
    {
        do
        {
            ++s_soundIdCounter;
            if (0x7ffffffe < s_soundIdCounter)
                s_soundIdCounter = 1;
        } while (s_sounds.find(SoundId(s_soundIdCounter)) != s_sounds.end());
        return s_soundIdCounter;
    }

    // stop a sound; unless it is kept alive and the fade time is zero it is unregistered and deleted
    void stopSoundInternal(const SoundId &soundId, float fadeOutTime, bool keepAlive)
    {
        SoundMap::iterator it = s_sounds.find(soundId);
        if (it == s_sounds.end())
            return;
        Sound2 *sound = it->second;
        sound->stop(fadeOutTime, keepAlive);
        if (!keepAlive && fadeOutTime <= 0.0f)
        {
            s_sounds.erase(it);
            delete sound;
        }
    }

    // Miles end-of-sample callbacks
    void MILESCALL eosCallback2d(HSAMPLE sample)
    {
        for (std::map<SampleId, Sample2d>::iterator it = s_samples2d.begin(); it != s_samples2d.end(); ++it)
        {
            if (it->second.handle == sample)
            {
                it->second.status = Audio::PS_done;
                it->second.sound->endOfSample();
                return;
            }
        }
    }
    void MILESCALL eosCallback3d(H3DSAMPLE sample)
    {
        for (std::map<SampleId, Sample3d>::iterator it = s_samples3d.begin(); it != s_samples3d.end(); ++it)
        {
            if (it->second.handle == sample)
            {
                it->second.status = Audio::PS_done;
                it->second.sound->endOfSample();
                return;
            }
        }
    }
    void MILESCALL eosCallbackStream(HSTREAM stream)
    {
        for (std::map<SampleId, SampleStream>::iterator it = s_sampleStreams.begin(); it != s_sampleStreams.end(); ++it)
        {
            if (it->second.handle == stream)
            {
                it->second.status = Audio::PS_done;
                it->second.sound->endOfSample();
                return;
            }
        }
    }

    // Miles file callbacks
    void checkCallbackThread()
    {
        // the first call from a thread other than the main thread installs that thread's PerThreadData, once
        if (s_threadCheck && !Os::isMainThread())
        {
            s_threadCheck = false;
            PerThreadData::threadInstall();
        }
    }

    uint32_t MILESCALL fileOpenCallback(const char *name, uint32_t *fileHandle)
    {
        checkCallbackThread();
        AudioFileSystem *fs = AudioServices::getFileSystem();
        std::unique_ptr<AudioFile> file = fs ? fs->open(name) : nullptr;      // TreeFile::open(name, AudioStream priority 2, true)
        if (!file)
        {
            *fileHandle = 0;
            return 0;
        }
        *fileHandle = s_fileHandleCounter;
        s_milesFiles[s_fileHandleCounter] = std::move(file);
        ++s_fileHandleCounter;
        return 1;
    }

    void MILESCALL fileCloseCallback(uint32_t fileHandle)
    {
        checkCallbackThread();
        std::map<uint32_t, std::unique_ptr<AudioFile> >::iterator it = s_milesFiles.find(fileHandle);
        if (it != s_milesFiles.end())
            s_milesFiles.erase(it);          // file->close() then delete
    }

    int32_t MILESCALL fileSeekCallback(uint32_t fileHandle, int32_t offset, uint32_t type)
    {
        checkCallbackThread();
        std::map<uint32_t, std::unique_ptr<AudioFile> >::iterator it = s_milesFiles.find(fileHandle);
        if (it == s_milesFiles.end())
            return 0;
        AudioFile *file = it->second.get();
        if (type == 0)
            file->seek(0, offset);
        else if (type == 1)
            file->seek(1, offset);
        else if (type == 2)
            file->seek(2, offset);
        else
            Fatal("Unkown file seek callback type: %d", static_cast<int>(type));
        return file->tell();
    }

    uint32_t MILESCALL fileReadCallback(uint32_t fileHandle, void *buffer, uint32_t bytes)
    {
        checkCallbackThread();
        std::map<uint32_t, std::unique_ptr<AudioFile> >::iterator it = s_milesFiles.find(fileHandle);
        if (it == s_milesFiles.end())
            return 0;
        return static_cast<uint32_t>(it->second->read(buffer, static_cast<int>(bytes)));
    }

    // engine RoomType <-> Miles EAX room type
    const int cms_engineToMilesRoom[26] =
    {
        0x0e, 0x09, 0x06, 0x03, 0x0c, 0x08, 0x10, 0x07, 0x18, 0x17, 0x0f, 0x00, 0x0c,
        0x0a, 0x04, 0x11, 0x01, 0x14, 0x13, 0x19, 0x12, 0x02, 0x15, 0x0d, 0x05, 0x16
    };
    const int cms_milesToEngineRoom[26] =
    {
        0x0b, 0x10, 0x15, 0x03, 0x0e, 0x18, 0x02, 0x07, 0x05, 0x01, 0x0d, 0x04, 0x0c,
        0x17, 0x00, 0x0a, 0x06, 0x0f, 0x14, 0x12, 0x11, 0x16, 0x19, 0x09, 0x08, 0x13
    };
}

// ======================================================================================================================
// Simple accessors / tables
// ======================================================================================================================

// Test seam (no counterpart in the original): returns the process-lifetime counters and statistics to their start-up values, the
// state a freshly started process has.  The sound / sample id counters and the cache statistics are never reset by install/remove.
void Audio::resetStatisticsForTesting()
{
    s_soundIdCounter = 1;
    s_sampleIdCounter = 1;
    s_cacheSize = 0;
    s_cacheHits = 0;
    s_cacheMisses = 0;
    s_tooFarCount = 0;
    s_timerHighestDelay = 0;
    s_averageTimerDelay = 0.0f;
    s_serveElapsed = 0.0f;
    s_fileHandleCounter = 0;
    s_3dSampleCount = 0;
    s_fadeInActive = false;
    s_fadeInTime = 0.0f;
    s_fadeAllFactor = 1.0f;
    s_masterVolume = 1.0f;
    s_fallOffPower = 3;
    s_threadCheck = true;
}

float Audio::getServeElapsedForTesting() { return s_serveElapsed; }

const char *Audio::getAttenuationMethodString(int attenuationMethod)
{
    if (attenuationMethod == 0) return "attenuation: none";
    if (attenuationMethod == 1) return "attenuation: 2D";
    if (attenuationMethod == 2) return "attenuation: 3D";
    return "invalid";
}

bool Audio::isInstalled() { return s_installed; }
bool Audio::isEnabled() { return s_enabled; }
void Audio::setEnabled(bool enabled) { s_enabled = enabled; }
bool Audio::isToolApplication() { return s_toolApplication; }
void Audio::setToolApplication(bool toolApplication) { s_toolApplication = toolApplication; }
void Audio::lock() { Miles::api()->AIL_lock(); }
void Audio::unLock() { Miles::api()->AIL_unlock(); }
const AudioObject *Audio::getListener() { return s_listenerObject.getPointer(); }
const Vector &Audio::getListenerPosition() { return s_listener.position; }
const std::string &Audio::getCurrent3dProvider() { return s_providerName; }
int Audio::getSample2dCount() { return static_cast<int>(s_samples2d.size()); }
int Audio::getSample3dCount() { return static_cast<int>(s_samples3d.size()); }
int Audio::getSampleStreamCount() { return static_cast<int>(s_sampleStreams.size()); }
int Audio::getSoundCount() { return static_cast<int>(s_sounds.size()); }
int Audio::getCachedSampleCount() { return static_cast<int>(s_sampleCache.size()); }
int Audio::getCacheHitCount() { return s_cacheHits; }
int Audio::getCacheMissCount() { return s_cacheMisses; }
int Audio::getCurrentCacheSize() { return s_cacheSize; }
int Audio::getTooFarCullCount() { return s_tooFarCount; }
float Audio::getObstruction() { return s_obstruction; }
float Audio::getOcclusion() { return s_occlusion; }

int Audio::getDigitalCpuPercent()
{
    return s_installed ? Miles::api()->AIL_digital_CPU_percent(s_digitalDriver) : 0;
}
int Audio::getDigitalLatency()
{
    return s_installed ? Miles::api()->AIL_digital_latency(s_digitalDriver) : 0;
}

void Audio::setLargePreMixBuffer()
{
    Miles::api()->AIL_set_preference(MILES_PREF_SERVICE_0x2a, 64);
    Miles::api()->AIL_serve();
}
void Audio::setNormalPreMixBuffer()
{
    Miles::api()->AIL_set_preference(MILES_PREF_SERVICE_0x2a, 16);
    Miles::api()->AIL_serve();
}

void Audio::silenceAll()
{
    s_fadeInActive = false;
    s_fadeAllFactor = 0.0f;
}
void Audio::beginFadeIn()
{
    s_fadeInActive = true;
    s_fadeInTime = 0.0f;
}

// ---- volumes ----------------------------------------------------------------------------------------------------------
void Audio::setCategoryVolume(int category, float volume)
{
    if (volume < 0.0f)
    {
        s_categoryVolume[category] = 0.0f;
        return;
    }
    if (1.0f < volume)
    {
        s_categoryVolume[category] = 1.0f;
        return;
    }
    s_categoryVolume[category] = volume;
}
float Audio::getCategoryVolume(int category)
{
    float v = s_categoryVolume[category];
    if (category != SC_backGroundMusic)
        v = v * s_fadeAllFactor;
    return v;
}
void Audio::setMasterVolume(float volume)
{
    if (volume < 0.0f)
    {
        s_masterVolume = 0.0f;
        return;
    }
    if (1.0f < volume)
    {
        s_masterVolume = 1.0f;
        return;
    }
    s_masterVolume = volume;
}
float Audio::getMasterVolume() { return s_masterVolume; }
// the sound effect categories
void Audio::setSoundEffectVolume(float volume)
{
    setCategoryVolume(SC_explosion, volume);
    setCategoryVolume(SC_item, volume);
    setCategoryVolume(SC_vehicle, volume);
    setCategoryVolume(SC_vocalization, volume);
    setCategoryVolume(SC_weapon, volume);
    setCategoryVolume(SC_movement, volume);
    setCategoryVolume(SC_ambient, volume);
    setCategoryVolume(SC_machine, volume);
    setCategoryVolume(SC_installation, volume);
}
void Audio::setBackGroundMusicVolume(float volume) { setCategoryVolume(SC_backGroundMusic, volume); }
void Audio::setPlayerMusicVolume(float volume) { setCategoryVolume(SC_playerMusic, volume); }
void Audio::setUserInterfaceVolume(float volume) { setCategoryVolume(SC_userInterface, volume); }
float Audio::getSoundEffectVolume() { return s_categoryVolume[SC_explosion]; }
float Audio::getBackGroundMusicVolume() { return s_categoryVolume[SC_backGroundMusic]; }
float Audio::getPlayerMusicVolume() { return s_categoryVolume[SC_playerMusic]; }
float Audio::getUserInterfaceVolume() { return s_categoryVolume[SC_userInterface]; }

void Audio::setRequestedMaxNumberOfSamples(int max)
{
    if (max < 16)
    {
        s_requestedMaxSamples = 16;
        return;
    }
    s_requestedMaxSamples = 64;
    if (max < 65)
        s_requestedMaxSamples = max;
}
int Audio::getRequestedMaxNumberOfSamples() { return s_requestedMaxSamples; }
int Audio::getMaxDigitalMixerChannels() { return s_maxMixerChannels; }
void Audio::setMaxCached2dSampleSize(int bytes)
{
    if (bytes < 65536)
    {
        s_maxCached2dSampleSize = 65536;
        return;
    }
    s_maxCached2dSampleSize = 524288;
    if (bytes < 524289)
        s_maxCached2dSampleSize = bytes;
}
int Audio::getMaxCached2dSampleSize() { return s_maxCached2dSampleSize; }

void Audio::setSoundFallOffPower(int power)
{
    if (power < 3)
    {
        s_fallOffPower = 3;
        return;
    }
    s_fallOffPower = 6;
    if (power < 7)
        s_fallOffPower = power;
}
float Audio::getFallOffDistance(float minDistance)
{
    return AudioMath::fallOffDistance(minDistance, s_fallOffPower);
}

// min(Miles mixer channels, requested maximum)
static int getMaxNumberOfSamples()
{
    const int a = Audio::getMaxDigitalMixerChannels();
    const int b = Audio::getRequestedMaxNumberOfSamples();
    return b < a ? b : a;
}

// ======================================================================================================================
// 3D provider handling
// ======================================================================================================================

// enumerate and probe every 3D provider
void Audio::enumerate3dProviders()
{
    s_providers.clear();
    HPROENUM next = 0;
    HPROVIDER provider[64];
    char *names[64];
    int index = 0;
    // AIL_enumerate_3D_providers(&next, &dest, &name) returns non-zero while providers remain
    int more = Miles::api()->AIL_enumerate_3D_providers(&next, &provider[0], &names[0]);
    while (more != 0 && index < 63)
    {
        ProviderInfo info;
        info.handle = provider[index];
        const int error = Miles::api()->AIL_open_3D_provider(info.handle);
        info.available = (error == 0);
        info.name = names[index] ? names[index] : "";
        s_providers[info.handle] = info;
        if (info.available)
            Miles::api()->AIL_close_3D_provider(info.handle);
        ++index;
        more = Miles::api()->AIL_enumerate_3D_providers(&next, &provider[index], &names[index]);
    }
}

std::vector<std::string> Audio::get3dProviders()
{
    std::vector<std::string> result;
    for (std::map<HPROVIDER, ProviderInfo>::const_iterator it = s_providers.begin(); it != s_providers.end(); ++it)
        if (it->second.available)
            result.push_back(it->second.name);
    return result;
}

// the version string is string resource 1 of MSS32.DLL
std::string Audio::getMilesVersion()
{
    char buffer[256];
    HMODULE module = LoadLibraryA("MSS32.DLL");
    if (reinterpret_cast<uintptr_t>(module) < 33)
        buffer[0] = '\0';
    else
    {
        LoadStringA(module, 1, buffer, 256);
        FreeLibrary(module);
    }
    return std::string(buffer);
}

// select a 3D provider by name ("Creative..." providers are replaced by "Dolby Surround")
static bool selectProvider(const std::string &requested)
{
    bool result = false;
    std::string lookup = requested;
    if (requested.find("Creative", 0, 8) != std::string::npos)
        lookup = "Dolby Surround";

    for (std::map<HPROVIDER, ProviderInfo>::iterator it = s_providers.begin(); it != s_providers.end(); ++it)
    {
        if (it->second.name == lookup)
        {
            if (s_provider != 0)
                Miles::api()->AIL_close_3D_provider(s_provider);
            s_provider = it->second.handle;
            const int error = Miles::api()->AIL_open_3D_provider(s_provider);
            if (error == 0)
            {
                if (&requested != &s_providerName)
                    s_providerName = requested;
                if (s_listener.handle != 0)
                {
                    Miles::api()->AIL_close_3D_listener(s_listener.handle);
                    s_listener.handle = 0;
                    s_listener.position = Vector();
                }
                s_listener.handle = Miles::api()->AIL_open_3D_listener(s_provider);
                s_listener.previousPosition = s_listener.position;
                Miles::api()->AIL_set_3D_position(s_listener.handle, s_listener.position.x, s_listener.position.y, s_listener.position.z);
                Miles::api()->AIL_set_3D_velocity_vector(s_listener.handle, 0.0f, 0.0f, 0.0f);
                Miles::api()->AIL_set_3D_orientation(s_listener.handle, s_listener.forward.x, s_listener.forward.y, s_listener.forward.z,
                                                     s_listener.up.x, s_listener.up.y, s_listener.up.z);
                Miles::api()->AIL_set_3D_rolloff_factor(s_provider, 0.0f);
                s_maxMixerChannels = Miles::api()->AIL_get_preference(MILES_PREF_DIG_MIXER_CHANNELS);
                result = true;
            }
            else
            {
                s_provider = 0;
            }
            break;
        }
    }
    return result;
}

bool Audio::set3dProvider(const std::string &provider)
{
    if (s_provider != 0 && provider == s_providerName)
        return true;
    stopAllSounds(0.0f);
    return selectProvider(provider);
}

bool Audio::setDefault3dProvider()
{
    return set3dProvider(std::string("Miles Fast 2D Positional Audio"));
}

void Audio::setRoomType(RoomType roomType)
{
    if (s_installed && isRoomTypeSupported() && static_cast<unsigned>(roomType) < 26u)
        Miles::api()->AIL_set_3D_room_type(s_provider, cms_engineToMilesRoom[roomType]);
}

Audio::RoomType Audio::getRoomType()
{
    RoomType result = RT_notSupported;
    if (s_provider != 0)
    {
        const unsigned miles = static_cast<unsigned>(Miles::api()->AIL_3D_room_type(s_provider));
        if (miles < 26u)
            result = static_cast<RoomType>(cms_milesToEngineRoom[miles]);
    }
    return result;
}

bool Audio::isRoomTypeSupported() { return getRoomType() != RT_notSupported; }

// ======================================================================================================================
// Install / remove
// ======================================================================================================================

// delete the keys of the music-name map
static void clearMusicMap()
{
    for (std::map<const CrcString *, int, CrcPtrLess>::iterator it = s_musicMap.begin(); it != s_musicMap.end(); ++it)
        delete static_cast<const PersistentCrcString *>(it->first);
    s_musicMap.clear();
}

bool Audio::install()
{
    // reads disableMiles directly with ConfigFile::getKeyBool("ClientAudio", "disableMiles", false) (not an option)
    s_disableMiles = false;
    if (AudioOptions::getConfigFile())
        s_disableMiles = AudioOptions::getConfigFile()->getKeyBool(cms_clientAudio, "disableMiles", 0, false);
    if (s_disableMiles)
    {
        report("Audio: Miles is disabled. To enable miles, set \"disableMiles=false\" in the [ClientAudio] section of client.cfg.\n");
        return false;
    }

    report("Audio: Starting intialization\n");

    for (int i = 0; i < 13; ++i)
    {
        if (i == 8)      s_categoryVolume[i] = 0.75f;
        else if (i == 9) s_categoryVolume[i] = 0.5f;
        else if (i == 4) s_categoryVolume[i] = 0.75f;
        else             s_categoryVolume[i] = 1.0f;
    }
    AudioOptions::registerFloat(&s_masterVolume, cms_clientAudio, "masterVolume");
    AudioOptions::registerFloat(&s_categoryVolume[SC_explosion], cms_clientAudio, "soundEffectVolume");
    AudioOptions::registerFloat(&s_categoryVolume[SC_backGroundMusic], cms_clientAudio, "backGroundMusicVolume");
    AudioOptions::registerFloat(&s_categoryVolume[SC_playerMusic], cms_clientAudio, "playerMusicVolume");
    AudioOptions::registerFloat(&s_categoryVolume[SC_userInterface], cms_clientAudio, "userInterfaceVolume");
    AudioOptions::registerInt(&s_requestedMaxSamples, cms_clientAudio, "maxSampleCount");
    AudioOptions::registerBool(&s_enabled, cms_clientAudio, "enabled");
    AudioOptions::registerString(&s_providerName, cms_clientAudio, "soundProvider");

    if (!s_enabled)
        report("Audio: Audio is disabled. To enable audio, set \"disable=false\" in the [ClientAudio] section of client.cfg, or enable audio in the game options menu.\n");

    setRequestedMaxNumberOfSamples(s_requestedMaxSamples);
    setMaxCached2dSampleSize(ConfigClientAudio::getMaxCached2dSampleSize());
    setSoundEffectVolume(s_categoryVolume[SC_explosion]);
    s_soundIdScratch.clear();

    const MilesApi *miles = Miles::api();
    if (!miles)
    {
        Warning("Audio: Miles Sound System is not loaded. Shutting down the audio system.");
        setEnabled(false);
        return false;
    }

    miles->AIL_set_redist_directory("miles");
    miles->AIL_startup();
    miles->AIL_set_file_callbacks(&fileOpenCallback, &fileCloseCallback, &fileSeekCallback, &fileReadCallback);
    s_digitalDriver = miles->AIL_open_digital_driver(22050, 16, 2, 0);          // 22050 Hz, 16 bit, stereo
    if (s_digitalDriver == 0)
    {
        Warning("Audio: 2D Digital Audio - Shutting down the audio system. Miles Error (%s)", miles->AIL_last_error());
        remove();
        setEnabled(false);
        return false;
    }

    enumerate3dProviders();
    report("Audio: Initializing 3d provider...\n");
    if (!set3dProvider(s_providerName) && !setDefault3dProvider())
    {
        Warning("Audio: Error initializing 3d sound. Shutting down the audio system. Miles Error (%s)\n", miles->AIL_last_error());
        remove();
        setEnabled(false);
        return false;
    }

    FoundationDebug::reportf(FoundationDebug::RF_log, "Audio: %s\n", getCurrent3dProvider().c_str());
    FoundationDebug::reportf(FoundationDebug::RF_log, "Audio: Miles Max DIG_MIXER_CHANNELS(%d)\n", getMaxDigitalMixerChannels());
    setRoomType(RT_generic);
    s_obstruction = ConfigClientAudio::getObstruction();
    s_occlusion = ConfigClientAudio::getOcclusion();
    clearMusicMap();

    AudioFileSystem *fs = AudioServices::getFileSystem();
    std::unique_ptr<AudioFile> musicFile = fs ? fs->open("datatables/music/music.iff") : nullptr;
    if (musicFile)
    {
        Iff iff(musicFile->readEntireFile());
        s_musicTable.reset(new DataTable);
        s_musicTable->load(iff);
        const int rows = s_musicTable->getNumRows();
        for (int row = 0; row < rows; ++row)
        {
            const std::string &name = s_musicTable->getStringValue(0, row);
            PersistentCrcString *key = new PersistentCrcString(name.c_str(), true);
            if (!s_musicMap.insert(std::make_pair(static_cast<const CrcString *>(key), row)).second)
                delete key;                                            // duplicate name: the first row wins
        }
    }

    setNormalPreMixBuffer();
    AudioServices::setFileReadHook(&Audio::serve);                     // keeps Miles served during blocking whole-file reads
    report("Audio: Finished initializing\n");
    s_serveTimer.reset(new PerformanceTimer);
    s_installed = true;
    return true;
}

void Audio::remove()
{
    setRoomType(RT_generic);
    stopAllSounds(0.0f);
    s_sampleStreams.clear();                                          // records release their cache references
    s_samples3d.clear();
    s_samples2d.clear();
    s_providers.clear();
    s_soundIdScratch.clear();

    if (s_installed)
    {
        s_installed = false;
        if (s_provider != 0)
        {
            Miles::api()->AIL_close_3D_provider(s_provider);
            s_provider = 0;
        }
        if (s_digitalDriver != 0)
        {
            Miles::api()->AIL_close_digital_driver(s_digitalDriver);
            s_digitalDriver = 0;
        }
        Miles::api()->AIL_shutdown();
    }
    clearMusicMap();
    s_musicTable.reset();
    s_sampleCache.clear();
    s_serveTimer.reset();
}

// ======================================================================================================================
// Sample cache
// ======================================================================================================================

// play length of an in-memory sample, measured by briefly loading it into a Miles sample handle
void Audio::getSampleDurations(const char *path, const void *data, int size, float &timeTotal, float &timeCurrent)
{
    timeTotal = 0.0f;
    timeCurrent = 0.0f;
    if (s_installed && 0 < size)
    {
        int total = 0;
        int current = 0;
        const HSAMPLE sample = Miles::api()->AIL_allocate_sample_handle(s_digitalDriver);
        if (sample != 0)
        {
            Miles::api()->AIL_init_sample(sample);
            SampleCacheEntry extension;                              // the ".xxx" of the path
            extension.setExtension(path);
            if (data != nullptr)
            {
                const int ok = Miles::api()->AIL_set_named_sample_file(sample, extension.extension, data, static_cast<uint32_t>(size), 0);
                if (ok != 0)
                {
                    Miles::api()->AIL_sample_ms_position(sample, &total, &current);
                    Miles::api()->AIL_end_sample(sample);
                    Miles::api()->AIL_release_sample_handle(sample);
                }
            }
            // NOTE: when the sample cannot be opened the original neither ends nor releases the handle (leaks it); reproduced.
        }
        timeTotal = static_cast<float>(total) * 0.001f;
        timeCurrent = static_cast<float>(current) * 0.001f;
    }
}

static std::map<const CrcString *, SampleCacheEntry, CrcPtrLess>::iterator findCacheEntry(const CrcString &key)
{
    return s_sampleCache.find(&key);
}

// load the file's bytes into the cache entry
static void cacheSampleData(const CrcString &key, AudioFile &file, SampleCacheEntry &entry)
{
    const int size = file.length();
    const std::vector<uint8_t> &bytes = file.readEntireFile();      // readEntireFileAndClose
    if (size != 0)
    {
        entry.data = bytes;
        float timeTotal = 0.0f;
        float timeCurrent = 0.0f;
        Audio::getSampleDurations(key.getString(), entry.data.data(), size, timeTotal, timeCurrent);
        s_cacheSize += size;
        entry.size = size;
        entry.time = timeTotal;
    }
}

static const CrcString *increaseReferenceCountInternal(const CrcString &key, bool cacheSample)
{
    const CrcString *result = nullptr;
    if (s_installed && !key.isEmpty())
    {
        std::map<const CrcString *, SampleCacheEntry, CrcPtrLess>::iterator it = findCacheEntry(key);
        const bool found = it != s_sampleCache.end();
        if (found && (!cacheSample || it->second.hasData()))
        {
            ++it->second.referenceCount;
            ++s_cacheHits;
            return it->second.key.get();
        }
        FrameStutter::Scope stutterScope("soundSample");                                   // diagnostics (no counterpart in the original): a sample read in a long frame
        AudioFileSystem *fs = AudioServices::getFileSystem();
        std::unique_ptr<AudioFile> file = fs ? fs->open(key.getString()) : nullptr;     // TreeFile::open(path, 1, true)
        if (!file)
            return nullptr;
        ++s_cacheMisses;
        if (found)
        {
            cacheSampleData(key, *file, it->second);
        }
        else
        {
            std::unique_ptr<PersistentCrcString> owned(new PersistentCrcString(key.getString(), key.getCrc()));
            SampleCacheEntry entry;
            entry.setExtension(key.getString());
            entry.key = std::move(owned);
            const CrcString *mapKey = entry.key.get();
            it = s_sampleCache.insert(std::make_pair(mapKey, std::move(entry))).first;
            if (cacheSample)
                cacheSampleData(key, *file, it->second);
        }
        ++it->second.referenceCount;
        result = it->second.key.get();
    }
    return result;
}

const CrcString *Audio::increaseReferenceCount(const char *path, bool cacheSample)
{
    TemporaryCrcString key(path, true);
    return increaseReferenceCountInternal(key, cacheSample);
}

void Audio::decreaseReferenceCount(const CrcString &path)
{
    std::map<const CrcString *, SampleCacheEntry, CrcPtrLess>::iterator it = s_sampleCache.find(&path);
    if (it == s_sampleCache.end())
        return;
    if (--it->second.referenceCount < 1)
    {
        s_cacheSize -= it->second.size;
        s_sampleCache.erase(it);                                    // frees the data and the key
    }
}

int Audio::getSampleSize(const char *path) { return fileSizeOf(path); }

// loop block offsets of a music file (table lookup by the file name after the last '/')
bool Audio::getLoopOffsets(const CrcString &path, int &loopStartOffset, int &loopEndOffset)
{
    const char *name = path.getString();
    for (const char *slash = std::strchr(name, '/'); slash != nullptr; slash = std::strchr(name, '/'))
        name = slash + 1;
    TemporaryCrcString key(name, true);
    std::map<const CrcString *, int, CrcPtrLess>::iterator it = s_musicMap.find(&key);
    if (it == s_musicMap.end())
    {
        loopStartOffset = 0;
        loopEndOffset = -1;
        return false;
    }
    loopStartOffset = s_musicTable->getIntValue(1, it->second);
    loopEndOffset = s_musicTable->getIntValue(2, it->second);
    return true;
}

// ======================================================================================================================
// Sample handles
// ======================================================================================================================

bool Audio::isSampleValid(const SampleId &sampleId)
{
    if (!s_installed)
        return false;
    return s_samples2d.find(sampleId) != s_samples2d.end() || s_samples3d.find(sampleId) != s_samples3d.end()
        || s_sampleStreams.find(sampleId) != s_sampleStreams.end();
}

Audio::PlayBackStatus Audio::getSamplePlayBackStatus(const SampleId &sampleId)
{
    if (s_installed)
    {
        int milesStatus = 3;
        PlayBackStatus stored = PS_done;
        std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
        if (i2 != s_samples2d.end())
        {
            milesStatus = static_cast<int>(Miles::api()->AIL_sample_status(i2->second.handle));
            stored = i2->second.status;
        }
        else
        {
            std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
            if (i3 != s_samples3d.end())
            {
                milesStatus = static_cast<int>(Miles::api()->AIL_3D_sample_status(i3->second.handle));
                stored = i3->second.status;
            }
            else
            {
                std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
                if (is != s_sampleStreams.end())
                {
                    milesStatus = static_cast<int>(Miles::api()->AIL_stream_status(is->second.handle));
                    stored = is->second.status;
                }
            }
        }
        if (milesStatus == SMP_DONE)
            return stored;
        if (milesStatus == SMP_PLAYING)
            return PS_playing;
    }
    return PS_done;
}

// effective volume of a sample = category volume x master volume x requested volume, clamped to 0..1
static float effectiveSampleVolume(const Sound2 *sound, float volume)
{
    if (!s_enabled)
        return 0.0f;
    float v = Audio::getCategoryVolume(sound->getTemplate()->getSoundCategory());
    v = v * s_masterVolume;
    v = v * volume;
    if (0.0f <= v)
    {
        if (1.0f < v)
            v = 1.0f;
    }
    else
    {
        v = 0.0f;
    }
    return v;
}

void Audio::setSampleVolume(const SampleId &sampleId, float volume)
{
    std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
    if (i2 != s_samples2d.end())
    {
        const float v = effectiveSampleVolume(i2->second.sound, volume);
        Miles::api()->AIL_set_sample_volume_levels(i2->second.handle, v, v);
        Miles::api()->AIL_set_sample_reverb_levels(i2->second.handle, 1.0f, 0.0f);
        return;
    }
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
    {
        const float v = effectiveSampleVolume(i3->second.sound, volume);
        float stored = v;
        if (static_cast<double>(v) < 0.01)
            stored = 0.0f;
        Miles::api()->AIL_set_3D_sample_volume(i3->second.handle, stored);
        Miles::api()->AIL_set_3D_sample_effects_level(i3->second.handle, 0.0f);
        return;
    }
    std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
    if (is != s_sampleStreams.end())
    {
        const float v = effectiveSampleVolume(is->second.sound, volume);
        Miles::api()->AIL_set_stream_volume_levels(is->second.handle, v, v);
        Miles::api()->AIL_set_stream_reverb_levels(is->second.handle, 1.0f, 0.0f);
    }
}

float Audio::getSampleVolume(const SampleId &sampleId)
{
    std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
    if (i2 != s_samples2d.end())
    {
        float left = 0.0f;
        float right = 0.0f;
        Miles::api()->AIL_sample_volume_levels(i2->second.handle, &left, &right);
        return (right + left) * 0.5f;
    }
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
        return Miles::api()->AIL_3D_sample_volume(i3->second.handle);
    std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
    if (is != s_sampleStreams.end())
    {
        float left = 0.0f;
        float right = 0.0f;
        Miles::api()->AIL_stream_volume_levels(is->second.handle, &left, &right);
        return (right + left) * 0.5f;
    }
    return 0.0f;
}

// new rate := clamp(ftol(playBackRate * delta), 5000, 60000); only when delta > 0
void Audio::setSamplePlayBackRate(const SampleId &sampleId, int playBackRate, float playBackRateDelta)
{
    if (s_installed && 0.0f < playBackRateDelta)
    {
        const int rate = floatToInt(static_cast<float>(playBackRate) * playBackRateDelta);
        int clamped;
        if (rate < 5000)
            clamped = 5000;
        else
        {
            clamped = 60000;
            if (rate < 60001)
                clamped = rate;
        }
        std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
        if (i2 != s_samples2d.end())
        {
            Miles::api()->AIL_set_sample_playback_rate(i2->second.handle, clamped);
            return;
        }
        std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
        if (i3 != s_samples3d.end())
        {
            Miles::api()->AIL_set_3D_sample_playback_rate(i3->second.handle, clamped);
            return;
        }
        std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
        if (is != s_sampleStreams.end())
            Miles::api()->AIL_set_stream_playback_rate(is->second.handle, clamped);
    }
}

int Audio::getSamplePlayBackRate(const SampleId &sampleId)
{
    if (s_installed)
    {
        std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
        if (i2 != s_samples2d.end())
            return Miles::api()->AIL_sample_playback_rate(i2->second.handle);
        std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
        if (i3 != s_samples3d.end())
            return Miles::api()->AIL_3D_sample_playback_rate(i3->second.handle);
        std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
        if (is != s_sampleStreams.end())
            return Miles::api()->AIL_stream_playback_rate(is->second.handle);
    }
    return 0;
}

void Audio::setSampleOcclusion(const SampleId &sampleId, float occlusion)
{
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
        Miles::api()->AIL_set_3D_sample_occlusion(i3->second.handle, AudioMath::clamp01(occlusion));
}
void Audio::setSampleObstruction(const SampleId &sampleId, float obstruction)
{
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
        Miles::api()->AIL_set_3D_sample_obstruction(i3->second.handle, AudioMath::clamp01(obstruction));
}

void Audio::setSamplePosition_w(const SampleId &sampleId, const Vector &position_w)
{
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
        Miles::api()->AIL_set_3D_position(i3->second.handle, position_w.x, position_w.y, position_w.z);
}

void Audio::setSampleEffectsLevel(const SampleId &sampleId, float level)
{
    if (!s_installed)
        return;
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
        Miles::api()->AIL_set_3D_sample_effects_level(i3->second.handle, AudioMath::clamp01(level));
}
float Audio::getSampleEffectsLevel(const SampleId &sampleId)
{
    if (s_installed)
    {
        std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
        if (i3 != s_samples3d.end())
            return Miles::api()->AIL_3D_sample_effects_level(i3->second.handle);
    }
    return 0.0f;
}

void Audio::getSampleTime(const SampleId &sampleId, float &timeTotal, float &timeCurrent)
{
    timeTotal = 0.0f;
    timeCurrent = 0.0f;
    if (!s_installed)
        return;
    std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
    if (i2 != s_samples2d.end())
    {
        int total = 0;
        int current = 0;
        Miles::api()->AIL_sample_ms_position(i2->second.handle, &total, &current);
        timeTotal = static_cast<float>(total) * 0.001f;
        timeCurrent = static_cast<float>(current) * 0.001f;
        return;
    }
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
    {
        timeCurrent = 0.0f;
        std::map<const CrcString *, SampleCacheEntry, CrcPtrLess>::iterator c = s_sampleCache.find(i3->second.path);
        if (c == s_sampleCache.end())
            return;
        timeTotal = c->second.time;
        const int offset = Miles::api()->AIL_3D_sample_offset(i3->second.handle);
        const int fileSize = i3->second.fileSize;
        if (fileSize < 1)
            return;
        timeCurrent = (static_cast<float>(offset) / static_cast<float>(fileSize)) * timeTotal;
        return;
    }
    std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
    if (is != s_sampleStreams.end())
    {
        int total = 0;
        int current = 0;
        Miles::api()->AIL_stream_ms_position(is->second.handle, &total, &current);
        timeTotal = static_cast<float>(total) * 0.001f;
        timeCurrent = static_cast<float>(current) * 0.001f;
    }
}

int Audio::getSampleCurrentTime(const SampleId &sampleId)
{
    std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
    if (i2 != s_samples2d.end())
    {
        int total = 0;
        int current = 0;
        Miles::api()->AIL_sample_ms_position(i2->second.handle, &total, &current);
        return current;
    }
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
    {
        std::map<const CrcString *, SampleCacheEntry, CrcPtrLess>::iterator c = s_sampleCache.find(i3->second.path);
        if (c != s_sampleCache.end())
        {
            const int offset = Miles::api()->AIL_3D_sample_offset(i3->second.handle);
            const int fileSize = i3->second.fileSize;
            if (0 < fileSize)
                return floatToInt(((static_cast<float>(offset) / static_cast<float>(fileSize)) * c->second.time) * 1000.0f);
        }
        return 0;
    }
    std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
    if (is != s_sampleStreams.end())
    {
        int total = 0;
        int current = 0;
        Miles::api()->AIL_stream_ms_position(is->second.handle, &total, &current);
        return current;
    }
    return 0;
}

int Audio::getSampleTotalTime(const SampleId &sampleId)
{
    std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
    if (i2 != s_samples2d.end())
    {
        int total = 0;
        int current = 0;
        Miles::api()->AIL_sample_ms_position(i2->second.handle, &total, &current);
        return total;
    }
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
    {
        std::map<const CrcString *, SampleCacheEntry, CrcPtrLess>::iterator c = s_sampleCache.find(i3->second.path);
        if (c != s_sampleCache.end())
            return floatToInt(c->second.time * 1000.0f);
        return 0;
    }
    std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
    if (is != s_sampleStreams.end())
    {
        int total = 0;
        int current = 0;
        Miles::api()->AIL_stream_ms_position(is->second.handle, &total, &current);
        return total;
    }
    return 0;
}

void Audio::setSampleCurrentTime(const SampleId &sampleId, int milliSeconds)
{
    std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
    if (i2 != s_samples2d.end())
    {
        if (milliSeconds == 0)
            Miles::api()->AIL_start_sample(i2->second.handle);
        else
            Miles::api()->AIL_set_sample_ms_position(i2->second.handle, milliSeconds);
        return;
    }
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
    {
        const int total = getSampleTotalTime(sampleId);
        if (0 < total)
        {
            const int fileSize = getSampleSize(i3->second.path->getString());
            const float position = static_cast<float>(fileSize) * (static_cast<float>(milliSeconds) / static_cast<float>(total));
            const int offset = floatToInt(position);
            Miles::api()->AIL_set_3D_sample_offset(i3->second.handle, static_cast<uint32_t>(offset - (offset & 3)));
        }
        return;
    }
    std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
    if (is != s_sampleStreams.end())
    {
        if (milliSeconds == 0)
            Miles::api()->AIL_start_stream(is->second.handle);
        else
            Miles::api()->AIL_set_stream_ms_position(is->second.handle, milliSeconds);
    }
}

// stop the Miles object of a sound's sample (streams are closed)
void Audio::stopSampleHandle(const SampleId &sampleId)
{
    if (!s_installed)
        return;
    std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
    if (i2 != s_samples2d.end())
    {
        Miles::api()->AIL_stop_sample(i2->second.handle);
        Miles::api()->AIL_end_sample(i2->second.handle);
        return;
    }
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
    {
        Miles::api()->AIL_stop_3D_sample(i3->second.handle);
        Miles::api()->AIL_end_3D_sample(i3->second.handle);
        return;
    }
    std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
    if (is != s_sampleStreams.end())
    {
        Miles::api()->AIL_close_stream(is->second.handle);
        is->second.handle = 0;
    }
}

void Audio::releaseSampleId(const Sound2 *sound)
{
    if (!s_installed)
        return;
    const SampleId sampleId = sound->getSampleId();
    stopSampleHandle(sampleId);
    std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
    if (i2 != s_samples2d.end())
    {
        Miles::api()->AIL_release_sample_handle(i2->second.handle);
        i2->second.handle = 0;
        s_samples2d.erase(i2);
        removePlayingSound(sound);
        return;
    }
    std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
    if (i3 != s_samples3d.end())
    {
        Miles::api()->AIL_release_3D_sample_handle(i3->second.handle);
        --s_3dSampleCount;
        i3->second.handle = 0;
        s_samples3d.erase(i3);
        removePlayingSound(sound);
        return;
    }
    std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
    if (is != s_sampleStreams.end())
    {
        s_sampleStreams.erase(is);
        removePlayingSound(sound);
    }
}

SampleId Audio::requestSample(Sound2 *sound)
{
    SampleId result;
    const CrcString *path = sound->getSamplePath();
    if (path == nullptr)
        return result;

    std::map<const CrcString *, SampleCacheEntry, CrcPtrLess>::iterator c = s_sampleCache.find(path);
    int fileSize;
    if (c == s_sampleCache.end() || c->second.size == 0)
        fileSize = getSampleSize(path->getString());
    else
        fileSize = c->second.size;

    if (sound->is2d())
    {
        if (s_maxCached2dSampleSize < fileSize)
        {
            HSTREAM stream = Miles::api()->AIL_open_stream(s_digitalDriver, path->getString(), 0);
            if (stream != 0)
            {
                SampleStream record;
                record.handle = stream;
                record.setPathRef(path->getString(), false);
                record.sound = sound;
                record.status = PS_notStarted;
                const SampleId id = nextSampleId();
                s_sampleStreams.insert(std::make_pair(id, record));
                result = id;
            }
        }
        else if (0 < fileSize)
        {
            HSAMPLE sample = Miles::api()->AIL_allocate_sample_handle(s_digitalDriver);
            if (sample != 0)
            {
                Miles::api()->AIL_init_sample(sample);
                Sample2d record;
                record.handle = sample;
                record.setPathRef(path->getString(), false);
                record.sound = sound;
                record.status = PS_notStarted;
                const SampleId id = nextSampleId();
                s_samples2d.insert(std::make_pair(id, record));
                result = id;
            }
        }
        return result;
    }

    if (sound->is3d())
    {
        H3DSAMPLE sample = Miles::api()->AIL_allocate_3D_sample_handle(s_provider);
        if (sample != 0)
        {
            ++s_3dSampleCount;
            Sample3d record;
            record.handle = sample;
            record.setPathRef(path->getString(), true);
            record.fileSize = fileSize;
            record.sound = sound;
            record.status = PS_notStarted;
            const SampleId id = nextSampleId();
            s_samples3d.insert(std::make_pair(id, record));
            result = id;
        }
    }
    return result;
}

void Audio::startSample(Sound2 *sound)
{
    const SampleId id = requestSample(sound);
    bool started = false;
    if (id.getId() != 0)
    {
        const MilesApi *miles = Miles::api();
        std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(id);
        if (i2 != s_samples2d.end())
        {
            std::map<const CrcString *, SampleCacheEntry, CrcPtrLess>::iterator c = s_sampleCache.find(i2->second.path);
            if (c != s_sampleCache.end())
            {
                const HSAMPLE handle = i2->second.handle;
                const int ok = miles->AIL_set_named_sample_file(handle, c->second.extension, c->second.data.data(),
                                                                 static_cast<uint32_t>(c->second.size), 0);
                if (ok != 0)
                {
                    setSampleVolume(id, sound->getVolume());
                    sound->setPlayBackRate(getSamplePlayBackRate(id));
                    setSamplePlayBackRate(id, sound->getPlayBackRate(), sound->getPlayBackRateDelta());
                    int loopStart;
                    int loopEnd;
                    if (getLoopOffsets(*i2->second.path, loopStart, loopEnd))
                        miles->AIL_set_sample_loop_block(handle, loopStart, loopEnd);
                    const SoundTemplate *tpl = i2->second.sound->getTemplate();
                    const int loopCount = i2->second.sound->getLoopCount();
                    const bool infinite = tpl->isInfiniteLooping();
                    const bool noLoopDelay = !(tpl->getLoopDelayMax() > 0.0f);
                    const int sampleCount = tpl->getSampleCount();
                    if (!infinite || !noLoopDelay || 1 < sampleCount)
                    {
                        if (0 < loopCount && noLoopDelay && sampleCount < 2)
                            miles->AIL_set_sample_loop_count(handle, loopCount);
                        miles->AIL_register_EOS_callback(handle, &eosCallback2d);
                    }
                    else
                    {
                        miles->AIL_set_sample_loop_count(handle, 0);
                    }
                    miles->AIL_start_sample(handle);
                    sound->setSampleId(id);
                    addPlayingSound(sound);
                    started = true;
                }
            }
        }
        else
        {
            std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(id);
            if (i3 != s_samples3d.end())
            {
                std::map<const CrcString *, SampleCacheEntry, CrcPtrLess>::iterator c = s_sampleCache.find(i3->second.path);
                if (c != s_sampleCache.end())
                {
                    const H3DSAMPLE handle = i3->second.handle;
                    const int ok = miles->AIL_set_3D_sample_file(handle, c->second.data.data());
                    if (ok != 0)
                    {
                        setSampleVolume(id, sound->getVolume());
                        setSampleOcclusion(id, sound->getOcclusion());
                        setSampleObstruction(id, sound->getObstruction());
                        sound->setPlayBackRate(getSamplePlayBackRate(id));
                        setSamplePlayBackRate(id, sound->getPlayBackRate(), sound->getPlayBackRateDelta());
                        const SoundTemplate *tpl = i3->second.sound->getTemplate();
                        const int loopCount = i3->second.sound->getLoopCount();
                        const bool infinite = i3->second.sound->isInfiniteLooping();
                        const bool noLoopDelay = !(tpl->getLoopDelayMax() > 0.0f);
                        const int sampleCount = tpl->getSampleCount();
                        if (infinite && noLoopDelay && sampleCount < 2)
                        {
                            miles->AIL_set_3D_sample_loop_count(handle, 0);
                        }
                        else
                        {
                            if (0 < loopCount && noLoopDelay && sampleCount < 2)
                                miles->AIL_set_3D_sample_loop_count(handle, loopCount);
                            miles->AIL_register_3D_EOS_callback(handle, &eosCallback3d);
                        }
                        const Vector position = i3->second.sound->getPosition_w();
                        miles->AIL_set_3D_position(handle, position.x, position.y, position.z);
                        miles->AIL_set_3D_velocity_vector(handle, 0.0f, 0.0f, 0.0f);
                        float minDistance = tpl->getDistanceAtMaxVolume();
                        if (minDistance <= 0.0f)
                            minDistance = 2.0f;
                        const float maxDistance = getFallOffDistance(minDistance);
                        miles->AIL_set_3D_sample_distances(handle, maxDistance, minDistance);
                        miles->AIL_start_3D_sample(handle);
                        sound->setSampleId(id);
                        addPlayingSound(sound);
                        started = true;
                    }
                }
            }
            else
            {
                std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(id);
                if (is != s_sampleStreams.end())
                {
                    if (is->second.handle != 0)
                    {
                        const HSTREAM handle = is->second.handle;
                        setSampleVolume(id, sound->getVolume());
                        sound->setPlayBackRate(getSamplePlayBackRate(id));
                        setSamplePlayBackRate(id, sound->getPlayBackRate(), sound->getPlayBackRateDelta());
                        int loopStart;
                        int loopEnd;
                        if (getLoopOffsets(*is->second.path, loopStart, loopEnd))
                            miles->AIL_set_stream_loop_block(handle, loopStart, loopEnd);
                        const int loopCount = is->second.sound->getLoopCount();
                        const SoundTemplate *tpl = is->second.sound->getTemplate();
                        const bool noLoopDelay = !(tpl->getLoopDelayMax() > 0.0f);
                        const int sampleCount = tpl->getSampleCount();
                        if (loopCount < 0 && noLoopDelay && sampleCount < 2)
                        {
                            miles->AIL_set_stream_loop_count(handle, 0);
                        }
                        else
                        {
                            if (0 < loopCount && noLoopDelay && sampleCount < 2)
                                miles->AIL_set_stream_loop_count(handle, loopCount);
                            miles->AIL_register_stream_callback(handle, &eosCallbackStream);
                        }
                        miles->AIL_start_stream(handle);
                        sound->setSampleId(id);
                        addPlayingSound(sound);
                        started = true;
                    }
                    else
                    {
                        s_sampleStreams.erase(is);
                    }
                }
            }
        }
    }
    if (!started)
        stopSoundInternal(sound->getSoundId(), 0.0f, sound->isInfiniteLooping());
}

// ======================================================================================================================
// Sound queries and control (all by SoundId)
// ======================================================================================================================

bool Audio::isSoundValid(const SoundId &soundId)
{
    if (!s_installed)
        return false;
    return s_sounds.find(soundId) != s_sounds.end();
}

Sound2 *Audio::getSoundById(const SoundId &soundId)
{
    SoundMap::iterator it = s_sounds.find(soundId);
    return it != s_sounds.end() ? it->second : nullptr;
}

Audio::PlayBackStatus Audio::getSoundPlayBackStatus(const SoundId &soundId)
{
    if (s_installed)
    {
        SoundMap::iterator it = s_sounds.find(soundId);
        if (it != s_sounds.end())
            return it->second->isPlaying() ? PS_playing : PS_done;
    }
    return PS_doesNotExist;
}

bool Audio::isSoundPlaying(const SoundId &soundId)
{
    Sound2 *sound = getSoundById(soundId);
    if (sound)
        return isSampleValid(sound->getSampleId());
    return false;
}
bool Audio::isSampleForSoundIdPlaying(const SoundId &soundId) { return isSoundPlaying(soundId); }

void Audio::setAutoDelete(const SoundId &soundId, bool autoDelete)
{
    if (Sound2 *s = getSoundById(soundId)) s->setAutoDelete(autoDelete);
}
void Audio::setEndOfSampleCallBack(const SoundId &soundId, EndOfSampleCallBack callBack)
{
    if (Sound2 *s = getSoundById(soundId)) s->setEndOfSampleCallBack(callBack);
}
void Audio::setSoundPosition_w(const SoundId &soundId, const Vector &position_w)
{
    if (Sound2 *s = getSoundById(soundId)) s->setPosition_w(position_w);
}
void Audio::setSoundVolume(const SoundId &soundId, float volume)
{
    if (Sound2 *s = getSoundById(soundId)) s->setUserVolume(volume);
}
void Audio::setSoundPitchDelta(const SoundId &soundId, float pitchDelta)
{
    if (Sound2 *s = getSoundById(soundId)) s->setUserPitchDelta(pitchDelta);
}

Vector Audio::getSoundPosition_w(const SoundId &soundId)
{
    Sound2 *s = getSoundById(soundId);
    return s ? s->getPosition_w() : Vector();
}
bool Audio::getSoundWorldPosition(const SoundId &soundId, Vector &position)
{
    SoundMap::iterator it = s_sounds.find(soundId);
    if (it == s_sounds.end())
        return false;
    position = it->second->getPosition_w();
    return true;
}

float Audio::getSoundTemplateVolume(const SoundId &soundId)
{
    Sound2 *s = getSoundById(soundId);
    return s ? s->getTemplateVolume() : 0.0f;
}
float Audio::getSoundAttenuation(const SoundId &soundId)
{
    Sound2 *s = getSoundById(soundId);
    return s ? s->getAttenuation() : 0.0f;
}
float Audio::getSoundVolume(const SoundId &soundId)
{
    Sound2 *s = getSoundById(soundId);
    return s ? s->getVolume() : 0.0f;
}
float Audio::getSoundPitchDelta(const SoundId &soundId)
{
    Sound2 *s = getSoundById(soundId);
    return s ? s->getPitchDelta() : 0.0f;
}
float Audio::getDistanceAtVolumeCutOff(const SoundId &soundId)
{
    Sound2 *s = getSoundById(soundId);
    return s ? s->getDistanceAtVolumeCutOff() : 0.0f;
}

// the sample path of the sound's current sample
void Audio::getCurrentSample(const SoundId &soundId, TemporaryCrcString &path)
{
    Sound2 *sound = getSoundById(soundId);
    if (!sound)
        return;
    SampleId sampleId = sound->getSampleId();
    if (sampleId.getId() == 0)
        return;
    const CrcString *samplePath = nullptr;
    std::map<SampleId, Sample2d>::iterator i2 = s_samples2d.find(sampleId);
    if (i2 != s_samples2d.end())
        samplePath = i2->second.path;
    else
    {
        std::map<SampleId, Sample3d>::iterator i3 = s_samples3d.find(sampleId);
        if (i3 != s_samples3d.end())
            samplePath = i3->second.path;
        else
        {
            std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(sampleId);
            if (is == s_sampleStreams.end())
                return;
            samplePath = is->second.path;
        }
    }
    path.set(samplePath->getString(), samplePath->getCrc());
}

void Audio::getCurrentSampleTime(const SoundId &soundId, float &timeTotal, float &timeCurrent)
{
    timeTotal = 0.0f;
    timeCurrent = 0.0f;
    SoundMap::iterator it = s_sounds.find(soundId);
    if (it != s_sounds.end())
    {
        const SampleId id = it->second->getSampleId();
        if (id.getId() != 0)
            getSampleTime(id, timeTotal, timeCurrent);
    }
}

void Audio::setCurrentSoundTime(const SoundId &soundId, int milliSecond)
{
    if (Sound2 *s = getSoundById(soundId)) s->setCurrentTime(milliSecond);
}
bool Audio::getCurrentSoundTime(const SoundId &soundId, int &milliSecond)
{
    Sound2 *s = getSoundById(soundId);
    if (!s) return false;
    milliSecond = s->getCurrentTime();
    return true;
}
bool Audio::getTotalSoundTime(const SoundId &soundId, int &totalMilliSecond)
{
    Sound2 *s = getSoundById(soundId);
    if (!s) return false;
    totalMilliSecond = s->getTotalTime();
    return true;
}
bool Audio::getCurrentSoundTime(const SoundId &soundId, int &totalMilliSecond, int &milliSecond)
{
    Sound2 *s = getSoundById(soundId);
    if (!s) return false;
    milliSecond = s->getCurrentTime();
    totalMilliSecond = s->getTotalTime();
    return true;
}

// only streams report an end position
bool Audio::isSampleAtEnd(const SoundId &soundId)
{
    SoundMap::iterator it = s_sounds.find(soundId);
    if (it != s_sounds.end())
    {
        std::map<SampleId, SampleStream>::iterator is = s_sampleStreams.find(it->second->getSampleId());
        if (is != s_sampleStreams.end())
        {
            int total = 0;
            int current = 0;
            Miles::api()->AIL_stream_ms_position(is->second.handle, &total, &current);
            return total == current;
        }
    }
    return false;
}

void Audio::getSoundsAttachedToObject(const AudioObject &object, std::vector<Sound2 *> &sounds)
{
    for (SoundMap::iterator it = s_sounds.begin(); it != s_sounds.end(); ++it)
        if (it->second && it->second->getObject() == &object)
            sounds.push_back(it->second);
}

void Audio::transferOwnershipOfSounds(const AudioObject &previousOwner, const AudioObject *newOwner)
{
    for (SoundMap::iterator it = s_sounds.begin(); it != s_sounds.end(); ++it)
        if (it->second && it->second->getObject() == &previousOwner)
            it->second->setObject(newOwner);
}

// stopSound -> with keepAlive false
void Audio::stopSound(const SoundId &soundId, float fadeOutTime)
{
    stopSoundInternal(soundId, fadeOutTime, false);
}
void Audio::detachSound(const SoundId &soundId, float fadeOutTime) { stopSound(soundId, fadeOutTime); }

void Audio::stopAllSounds(float fadeOutTime)
{
    s_soundIdScratch.clear();
    for (SoundMap::iterator it = s_sounds.begin(); it != s_sounds.end(); ++it)
        s_soundIdScratch.push_back(it->first);
    for (size_t i = 0; i < s_soundIdScratch.size(); ++i)
        stopSoundInternal(s_soundIdScratch[i], fadeOutTime, false);
    s_soundIdScratch.clear();
    alter(0.0f, s_listenerObject.getPointer());
}

// the original returns a stray register value; nothing uses it
void Audio::detachSound(const AudioObject &object, float fadeOutTime)
{
    s_soundIdScratch.clear();
    for (SoundMap::iterator it = s_sounds.begin(); it != s_sounds.end(); ++it)
        if (it->second->getObject() == &object)
            s_soundIdScratch.push_back(it->first);
    for (size_t i = 0; i < s_soundIdScratch.size(); ++i)
        stopSoundInternal(s_soundIdScratch[i], fadeOutTime, false);
    s_soundIdScratch.clear();
}

// ======================================================================================================================
// Creating and playing sounds
// ======================================================================================================================

bool Audio::isTooFarToPlay(const SoundTemplate *soundTemplate, const Vector &position)
{
    if (s_listenerObject.getPointer() != nullptr)
    {
        if (!soundTemplate->isInfiniteLooping())
        {
            const float cutOff = getFallOffDistance(soundTemplate->getDistanceAtMaxVolume());
            const Transform &t = s_listenerObject.getPointer()->getTransform_o2w();
            const float dx = position.x - t.matrix[0][3];
            const float dy = position.y - t.matrix[1][3];
            const float dz = position.z - t.matrix[2][3];
            const float distanceSquared = dz * dz + dy * dy + dx * dx;   // the original sums z, y, x (x87 order)
            const float cutOffSquared = cutOff * cutOff;
            if (cutOffSquared < distanceSquared)
            {
                ++s_tooFarCount;
                return true;
            }
        }
    }
    return false;
}

static SoundId createSound2d(const SoundTemplate *tpl, const Vector *position, const AudioCell *parentCell)
{
    SoundId result;
    if (s_installed && tpl->is2d())
    {
        const char *name = tpl->getCrcName().getString();
        SoundId soundId(nextSoundId(), name ? name : "");
        Sound2d *sound = new Sound2d(static_cast<const Sound2dTemplate *>(tpl), soundId);
        if (position)
            sound->setPosition_w(*position);
        sound->setParentCell(parentCell);
        s_sounds.insert(std::make_pair(soundId, static_cast<Sound2 *>(sound)));
        result = soundId;
    }
    return result;
}

static SoundId createSound3d(const SoundTemplate *tpl, const Vector *position, const AudioCell *parentCell)
{
    SoundId result;
    if (s_installed && tpl->is3d())
    {
        const char *name = tpl->getCrcName().getString();
        SoundId soundId(nextSoundId(), name ? name : "");
        Sound3d *sound = new Sound3d(static_cast<const Sound3dTemplate *>(tpl), soundId);
        sound->setPosition_w(*position);
        sound->setParentCell(parentCell);
        s_sounds.insert(std::make_pair(soundId, static_cast<Sound2 *>(sound)));
        result = soundId;
    }
    return result;
}

static SoundId createAttachedSound(const SoundTemplate *tpl, const AudioObject *object, const char *hardPointName)
{
    SoundId result;
    if (!s_installed || tpl == nullptr || object == nullptr)
        return result;
    const char *name = tpl->getCrcName().getString();
    SoundId soundId(nextSoundId(), name ? name : "");
    Sound2 *sound = nullptr;
    if (tpl->is3d())
    {
        sound = new Sound3d(static_cast<const Sound3dTemplate *>(tpl), soundId);
    }
    else
    {
        if (!tpl->is2d() || tpl->getAttenuationMethod() != Audio::AM_2d)
            return result;
        sound = new Sound2d(static_cast<const Sound2dTemplate *>(tpl), soundId);
    }
    sound->setObject(object);
    sound->setHardPointName(hardPointName);
    s_sounds.insert(std::make_pair(soundId, sound));
    result = soundId;
    return result;
}

SoundId Audio::createSoundId(const char *path) { return SoundId(0, path); }

SoundId Audio::playSound(const char *path, const Vector *position, const AudioObject *object, const char *hardPointName,
                         const AudioCell *parentCell)
{
    SoundId result(0, path);
    if (s_installed && path != nullptr)
    {
        const char *extension = path;
        for (const char *dot = std::strchr(extension, '.'); dot != nullptr; dot = std::strchr(extension, '.'))
            extension = dot + 1;
        if (_stricmp(extension, "snd") == 0)
        {
            const SoundTemplate *tpl = SoundTemplateList::fetch(path);
            if (tpl != nullptr)
            {
                bool tooFar = false;
                if (tpl->getAttenuationMethod() != AM_none)
                {
                    if (position != nullptr && isTooFarToPlay(tpl, *position))
                        tooFar = true;
                    else if (object != nullptr)
                    {
                        const Vector objectPosition = transformPosition(object->getTransform_o2w());
                        if (isTooFarToPlay(tpl, objectPosition))
                            tooFar = true;
                    }
                }
                if (!tooFar)
                {
                    if (tpl->is3d())
                    {
                        if (object == nullptr)
                        {
                            if (position == nullptr)
                                result = createSound2d(tpl, nullptr, parentCell);
                            else
                                result = createSound3d(tpl, position, parentCell);
                        }
                        else
                            result = createAttachedSound(tpl, object, hardPointName);
                    }
                    else if (tpl->is2d())
                    {
                        if (object == nullptr || tpl->getAttenuationMethod() == AM_none)
                            result = createSound2d(tpl, position, parentCell);
                        else
                            result = createAttachedSound(tpl, object, hardPointName);
                    }
                }
                SoundTemplateList::release(tpl);
            }
        }
        else
        {
            Warning("Attempting to play unsupported file: %s", path);
        }
    }
    return result;
}

SoundId Audio::playSound(const char *path) { return playSound(path, nullptr, nullptr, nullptr, nullptr); }
SoundId Audio::playSound(const char *path, const AudioCell *parentCell) { return playSound(path, nullptr, nullptr, nullptr, parentCell); }
SoundId Audio::playSound(const char *path, const Vector &position, const AudioCell *parentCell)
{
    return playSound(path, &position, nullptr, nullptr, parentCell);
}

SoundId Audio::attachSound(const char *path, const AudioObject *object, const char *hardPointName)
{
    return playSound(path, nullptr, object, hardPointName, nullptr);
}

SoundId Audio::playSound(Iff &iff, const Vector *position)
{
    SoundId result;
    if (s_installed)
    {
        const SoundTemplate *tpl = SoundTemplateList::fetch(iff);
        if (tpl)
        {
            if (position == nullptr || !tpl->is3d())
            {
                if (tpl->is2d())
                    result = createSound2d(tpl, position, nullptr);
            }
            else
                result = createSound3d(tpl, position, nullptr);
            SoundTemplateList::release(tpl);
        }
    }
    return result;
}

SoundId Audio::attachSound(Iff &iff, const AudioObject *object, const char *hardPointName)
{
    SoundId result;
    if (s_installed && object != nullptr)
    {
        const SoundTemplate *tpl = SoundTemplateList::fetch(iff);
        if (tpl)
        {
            result = createAttachedSound(tpl, object, hardPointName);
            SoundTemplateList::release(tpl);
        }
    }
    return result;
}

void Audio::playSound(SoundId &soundId, const Vector *position, const AudioCell *parentCell)
{
    if (s_installed)
    {
        stopSound(soundId, 0.0f);
        soundId = playSound(soundId.getPath().getString(), position, nullptr, nullptr, parentCell);
    }
}

SoundId Audio::restartSound(const char *path, const Vector *position, float fadeOutTime)
{
    SoundId result;
    if (s_installed)
    {
        TemporaryCrcString key(path, true);
        s_soundIdScratch.clear();
        for (SoundMap::iterator it = s_sounds.begin(); it != s_sounds.end(); ++it)
            if (it->first.getPath() == key)
                s_soundIdScratch.push_back(it->first);
        for (size_t i = 0; i < s_soundIdScratch.size(); ++i)
            stopSound(s_soundIdScratch[i], fadeOutTime);
        s_soundIdScratch.clear();
        result = playSound(path, position, nullptr, nullptr, nullptr);
    }
    return result;
}

void Audio::restartSound(SoundId &soundId, const Vector *position, float fadeOutTime)
{
    if (s_installed)
        soundId = restartSound(soundId.getPath().getString(), position, fadeOutTime);
}

// ======================================================================================================================
// Per frame update
// ======================================================================================================================

// Selects the bucket and applies the consolidation rule.
bool Audio::queueSample(Sound2 *sound, bool soundIsAlreadyPlaying)
{
    if (sound->getTemplate()->getAttenuationMethod() == AM_none)
    {
        if (!soundIsAlreadyPlaying)
            s_centerBucket.push_back(sound);
        return true;
    }

    const AudioObject *listener = s_listenerObject.getPointer();
    Vector listenerPosition;
    if (listener)
        listenerPosition = transformPosition(listener->getTransform_o2w());
    const Vector position = sound->getPosition_w();
    const float dx = listenerPosition.x - position.x;
    const float dy = listenerPosition.y - position.y;
    const float dz = listenerPosition.z - position.z;
    const float distanceSquared = dz * dz + dy * dy + dx * dx;   // the original sums z, y, x (x87 order)

    // fcomp + `test ah,0x41; jp`: less or equal stays in the centre, greater AND unordered (NaN) go to a bucket
    if (distanceSquared < s_centerConsolidateDistanceSquared || distanceSquared == s_centerConsolidateDistanceSquared)
    {
        if (!soundIsAlreadyPlaying)
            s_centerBucket.push_back(sound);
        return true;
    }
    if (listener == nullptr)
        return true;

    // the sound position in the listener's frame: components along the local frame I (x) and K (z) -- matrix columns
    const Transform &t = listener->getTransform_o2w();
    const float rx = position.x - t.matrix[0][3];
    const float ry = position.y - t.matrix[1][3];
    const float rz = position.z - t.matrix[2][3];
    // every component is summed z, y, x ((rz*m2k + ry*m1k) + rx*m0k), the same x87 order as the distance
    const float x = rz * t.matrix[2][0] + ry * t.matrix[1][0] + rx * t.matrix[0][0];
    const float z = rz * t.matrix[2][2] + ry * t.matrix[1][2] + rx * t.matrix[0][2];
    const float absX = std::fabs(x);
    const float absZ = std::fabs(z);
    SoundBucketList *bucket;
    if (0.0f < z)
    {
        if (0.0f < x)
            bucket = (x <= z) ? &s_frontBucket : &s_rightBucket;
        else
            bucket = (absX <= z) ? &s_frontBucket : &s_leftBucket;
    }
    else
    {
        if (0.0f < x)
            bucket = (x <= absZ) ? &s_backBucket : &s_rightBucket;
        else
            bucket = (absX <= absZ) ? &s_backBucket : &s_leftBucket;
    }

    // one sound per template name per bucket -- the closest one wins
    const CrcString *key = &sound->getTemplate()->getCrcName();
    SoundBucketList::iterator it = bucket->find(key);
    if (it != bucket->end())
    {
        SoundBucketData &existing = it->second;
        const float e = existing.distanceSquared;
        const float d = distanceSquared;
        const bool infinite = sound->isInfiniteLooping();
        bool replace;
        if (d < e)
        {
            replace = true;
        }
        else if (d == e)
        {
            replace = !infinite;
        }
        else
        {
            replace = false;
            if (!infinite && 0.0f < d)
            {
                const int total = sound->getTotalTime();
                if (0 < total)
                {
                    const float ratio = e / d;
                    const float distancePercent = 1.0f - ratio * ratio;
                    const float playPercent = static_cast<float>(sound->getCurrentTime()) / static_cast<float>(total);
                    replace = distancePercent < playPercent;
                }
            }
        }
        if (!replace)
            return false;
        Sound2 *old = existing.sound;
        stopSoundInternal(old->getSoundId(), 0.0f, old->isInfiniteLooping());
        existing.sound = sound;
        existing.distanceSquared = d;
        existing.alreadyPlaying = soundIsAlreadyPlaying;
        return true;
    }
    SoundBucketData data;
    data.sound = sound;
    data.distanceSquared = distanceSquared;
    data.alreadyPlaying = soundIsAlreadyPlaying;
    (*bucket)[key] = data;
    return true;
}

void Audio::serve()
{
    if (Os::isMainThread() && s_provider != 0)
    {
        if (!s_playingSounds.empty() && s_serveTimer)
        {
            s_serveTimer->stop();
            s_serveElapsed = s_serveTimer->getElapsedTime() + s_serveElapsed;
            s_serveTimer->start();
            if (0.05f < s_serveElapsed)
            {
                s_serveElapsed = 0.0f;
                Miles::api()->AIL_serve();
            }
        }
    }
}

void Audio::alter(float deltaTime, const AudioObject *listener)
{
    if (s_listenerObject.getPointer() != listener)
        s_listenerObject = const_cast<AudioObject *>(listener);
    if (!s_installed)
        return;

    const MilesApi *miles = Miles::api();
    s_timerCurrentDelay = miles->AIL_get_timer_highest_delay();
    if (s_timerHighestDelay < s_timerCurrentDelay)
        s_timerHighestDelay = s_timerCurrentDelay;
    s_digitalLatency = getDigitalLatency();
    s_digitalCpuPercent = getDigitalCpuPercent();
    s_averageTimerDelay = s_averageTimerDelay * 0.95f + static_cast<float>(s_timerCurrentDelay) * 0.05f;

    if (listener != nullptr)
    {
        const Transform &t = listener->getTransform_o2w();
        s_listener.position = transformPosition(t);
        s_listener.forward = transformFrameK(t);
        s_listener.up = transformFrameJ(t);
    }
    s_listener.previousPosition = s_listener.position;
    miles->AIL_set_3D_position(s_listener.handle, s_listener.position.x, s_listener.position.y, s_listener.position.z);
    miles->AIL_set_3D_velocity_vector(s_listener.handle, 0.0f, 0.0f, 0.0f);
    miles->AIL_set_3D_orientation(s_listener.handle, s_listener.forward.x, s_listener.forward.y, s_listener.forward.z,
                                  s_listener.up.x, s_listener.up.y, s_listener.up.z);

    // sounds that are playing but out of range, or that lose their bucket, are stopped
    s_utilitySounds.assign(s_playingSounds.begin(), s_playingSounds.end());
    for (size_t i = 0; i < s_utilitySounds.size(); ++i)
    {
        Sound2 *sound = s_utilitySounds[i];
        const float cutOff = sound->getDistanceAtVolumeCutOff();
        const float distanceSquared = sound->getDistanceSquaredFromListener();
        if (cutOff * cutOff < distanceSquared || !queueSample(sound, true))
            stopSoundInternal(sound->getSoundId(), 0.0f, sound->isInfiniteLooping());
    }
    s_utilitySounds.clear();

    // update every sound (new samples get queued from inside the sound's alter)
    for (SoundMap::iterator it = s_sounds.begin(); it != s_sounds.end(); ++it)
        if (it->second)
            it->second->alter(deltaTime);

    // build the queued sample list from the buckets
    s_queuedSamples.clear();
    for (std::list<Sound2 *>::iterator it = s_centerBucket.begin(); it != s_centerBucket.end(); ++it)
        insertionSort(s_queuedSamples, *it);
    SoundBucketList *buckets[4] = { &s_frontBucket, &s_backBucket, &s_leftBucket, &s_rightBucket };
    for (int b = 0; b < 4; ++b)
        for (SoundBucketList::iterator it = buckets[b]->begin(); it != buckets[b]->end(); ++it)
            if (!it->second.alreadyPlaying)
                insertionSort(s_queuedSamples, it->second.sound);
    s_centerBucket.clear();
    for (int b = 0; b < 4; ++b)
        buckets[b]->clear();

    // delete finished sounds
    s_soundIdScratch.clear();
    for (SoundMap::iterator it = s_sounds.begin(); it != s_sounds.end(); ++it)
        if (it->second == nullptr || it->second->isDeletable())
            s_soundIdScratch.push_back(it->first);
    for (size_t i = 0; i < s_soundIdScratch.size(); ++i)
        stopSound(s_soundIdScratch[i], 0.0f);
    s_soundIdScratch.clear();

    // more sounds than samples: re-sort the playing sounds and drop the worst
    if (getMaxNumberOfSamples() < static_cast<int>(s_playingSounds.size() + s_queuedSamples.size()))
    {
        s_utilitySounds.assign(s_playingSounds.begin(), s_playingSounds.end());
        for (size_t i = 1; i < s_utilitySounds.size(); ++i)
        {
            const int currentPriority = s_utilitySounds[i]->getTemplate()->getPriority();
            const float currentDistance = s_utilitySounds[i]->getDistanceSquaredFromListener();
            const int previousPriority = s_utilitySounds[i - 1]->getTemplate()->getPriority();
            const float previousDistance = s_utilitySounds[i - 1]->getDistanceSquaredFromListener();
            if (currentPriority < previousPriority || (currentPriority == previousPriority && currentDistance < previousDistance))
            {
                for (size_t a = 0; a < s_utilitySounds.size(); ++a)
                {
                    for (size_t j = a + 1; j < s_utilitySounds.size(); ++j)
                    {
                        const int jp = s_utilitySounds[j]->getTemplate()->getPriority();
                        const float jd = s_utilitySounds[j]->getDistanceSquaredFromListener();
                        const int ap = s_utilitySounds[a]->getTemplate()->getPriority();
                        const float ad = s_utilitySounds[a]->getDistanceSquaredFromListener();
                        if (jp < ap || (jp == ap && jd < ad))
                            std::swap(s_utilitySounds[j], s_utilitySounds[a]);
                    }
                }
                break;
            }
        }
        s_playingSounds.assign(s_utilitySounds.begin(), s_utilitySounds.end());

        while (getMaxNumberOfSamples() < static_cast<int>(s_playingSounds.size() + s_queuedSamples.size()))
        {
            if (getMaxNumberOfSamples() < static_cast<int>(s_playingSounds.size()))
            {
                Sound2 *worst = s_playingSounds.back();
                stopSoundInternal(worst->getSoundId(), 0.0f, worst->isInfiniteLooping());
                continue;
            }
            if (!s_playingSounds.empty() && !s_queuedSamples.empty())
            {
                Sound2 *queued = s_queuedSamples.back();
                Sound2 *playing = s_playingSounds.back();
                const int queuedPriority = queued->getTemplate()->getPriority();
                const float queuedDistance = queued->getDistanceSquaredFromListener();
                const int playingPriority = playing->getTemplate()->getPriority();
                if (playingPriority == queuedPriority)
                {
                    if (queuedDistance < playing->getDistanceSquaredFromListener())
                    {
                        stopSoundInternal(playing->getSoundId(), 0.0f, playing->isInfiniteLooping());
                        continue;
                    }
                    stopSoundInternal(queued->getSoundId(), 0.0f, queued->isInfiniteLooping());
                    s_queuedSamples.pop_back();
                }
                else if (queuedPriority < playingPriority)
                {
                    stopSoundInternal(playing->getSoundId(), 0.0f, playing->isInfiniteLooping());
                }
                else
                {
                    stopSoundInternal(queued->getSoundId(), 0.0f, queued->isInfiniteLooping());
                    s_queuedSamples.pop_back();
                }
            }
            else if (!s_queuedSamples.empty())
            {
                Sound2 *queued = s_queuedSamples.back();
                stopSoundInternal(queued->getSoundId(), 0.0f, queued->isInfiniteLooping());
                s_queuedSamples.pop_back();
            }
            else
            {
                break;
            }
        }
    }

    // start the samples that made it
    miles->AIL_lock();
    for (std::list<Sound2 *>::iterator it = s_queuedSamples.begin(); it != s_queuedSamples.end(); ++it)
    {
        Sound2 *sound = *it;
        if (isSoundValid(sound->getSoundId()))
            startSample(sound);
    }
    miles->AIL_unlock();
    s_queuedSamples.clear();

    if (s_fadeInActive)
    {
        s_fadeInTime = s_fadeInTime + deltaTime;
        s_fadeAllFactor = s_fadeInTime / 3.0f;
        if (0.0f <= s_fadeAllFactor)
        {
            if (1.0f < s_fadeAllFactor)
                s_fadeAllFactor = 1.0f;
        }
        else
        {
            s_fadeAllFactor = 0.0f;
        }
        if (3.0f < s_fadeInTime)
        {
            s_fadeInActive = false;
            s_fadeAllFactor = 1.0f;
        }
    }
    serve();
}

// ======================================================================================================================
// File type inspection
// ======================================================================================================================

std::string Audio::getSampleType(const void *fileImage, int fileSize)
{
    std::string result;
    if (s_installed)
    {
        if (fileImage == nullptr || fileSize < 1)
        {
            result = "File does not exist on disk";
        }
        else
        {
            switch (Miles::api()->AIL_file_type(fileImage, static_cast<uint32_t>(fileSize)))
            {
            case 1:    result = "Standard PCM wav file"; break;
            case 2:    result = "IMA ADPCM compressed wave file"; break;
            case 3:    result = "Unsupported compressed wave"; break;
            case 4:    result = "Creative VOC digital sound file"; break;
            case 5:    result = "Standard MIDI file"; break;
            case 6:    result = "XMIDI file"; break;
            case 7:    result = "XMIDI file containing embedded, umcompressed DLS data"; break;
            case 8:    result = "XMIDI file containing embedded, compressed DLS data"; break;
            case 9:    result = "Uncompressed DLS file"; break;
            case 10:   result = "Compressed DLS file"; break;
            case 11:   result = "Compressed MPEG Layer 1 file (which MSS cannot play)"; break;
            case 12:   result = "Compressed MPEG Layer 2 file (which MSS cannot play)"; break;
            case 13:   result = "Compressed MPEG Layer 3 file"; break;
            case 14:   result = "Compressed wave file that is handled by an unspecified ASI decoder"; break;
            default:   result = "The file is not one of the supported types"; break;
            }
        }
    }
    return result;
}

Audio::SampleInformation Audio::getSampleInformation(const std::string &path)
{
    SampleInformation result;
    if (s_installed && !path.empty())
    {
        AudioFileSystem *fileSystem = AudioServices::getFileSystem();
        std::unique_ptr<AudioFile> file = fileSystem ? fileSystem->open(path.c_str()) : std::unique_ptr<AudioFile>();
        if (file)
        {
            const int size = file->length();
            const std::vector<uint8_t> bytes = file->readEntireFile();       // readEntireFileAndClose
            MilesSoundInfo info;
            std::memset(&info, 0, sizeof(info));
            if (Miles::api()->AIL_WAV_info(bytes.data(), &info) != 0)
            {
                result.bitsPerSample = info.bits;
                result.blockSize = static_cast<int>(info.block_size);
                result.channels = info.channels;
                result.dataLength = static_cast<int>(info.data_len);
                result.format = info.format;
                result.sampleRate = static_cast<int>(info.rate);
                result.sampleCount = static_cast<int>(info.samples);
                float current = 0.0f;
                getSampleDurations(path.c_str(), bytes.data(), size, result.totalSeconds, current);
                result.type = getSampleType(bytes.data(), size);
            }
        }
    }
    return result;
}

int Audio::getPlayingSoundCountForTemplate(const CrcString &templateName)
{
    int count = 0;
    for (std::list<Sound2 *>::iterator it = s_playingSounds.begin(); it != s_playingSounds.end(); ++it)
        if ((*it)->getTemplate()->getCrcName() == templateName)
            ++count;
    return count;
}
