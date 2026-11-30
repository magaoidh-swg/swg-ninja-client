// Miles.h -- the Miles Sound System 6.5 (MSS32.DLL) call surface used by clientAudio.
#ifndef SWG_CLIENT_AUDIO_MILES_H
#define SWG_CLIENT_AUDIO_MILES_H

#include <cstdint>

typedef intptr_t MilesHandle;               // HSAMPLE / H3DSAMPLE / HSTREAM / HDIGDRIVER / HPROVIDER / H3DPOBJECT (pointer sized)
typedef MilesHandle HDIGDRIVER;
typedef MilesHandle HSAMPLE;
typedef MilesHandle H3DSAMPLE;
typedef MilesHandle HSTREAM;
typedef MilesHandle HPROVIDER;
typedef MilesHandle H3DPOBJECT;
typedef uint32_t    HPROENUM;

#define MILESCALL

// Miles sample status values (AIL_sample_status / AIL_stream_status / AIL_3D_sample_status), mss.h.
enum MilesSampleStatus
{
    SMP_FREE = 1,
    SMP_DONE = 2,
    SMP_PLAYING = 4,
    SMP_STOPPED = 8,
    SMP_PLAYINGBUTRELEASED = 16
};

// AIL_set_preference / AIL_get_preference indices used by the client.
enum MilesPreference
{
    MILES_PREF_DIG_MIXER_CHANNELS = 1,   // AIL_get_preference(1): logged as "Miles Max DIG_MIXER_CHANNELS(%d)"
    MILES_PREF_SERVICE_0x2a = 0x2a       // set to 64 by setLargePreMixBuffer / 16 by setNormalPreMixBuffer
};

// Result of AIL_WAV_info (AILSOUNDINFO, mss.h 6.5)
struct MilesSoundInfo
{
    int32_t format;
    const void *data_ptr;
    uint32_t data_len;
    uint32_t rate;
    int32_t bits;
    int32_t channels;
    uint32_t samples;
    uint32_t block_size;
    const void *initial_ptr;
};

typedef uint32_t (MILESCALL *MilesFileOpenCallback)(const char *name, uint32_t *fileHandle);
typedef void     (MILESCALL *MilesFileCloseCallback)(uint32_t fileHandle);
typedef int32_t  (MILESCALL *MilesFileSeekCallback)(uint32_t fileHandle, int32_t offset, uint32_t type);
typedef uint32_t (MILESCALL *MilesFileReadCallback)(uint32_t fileHandle, void *buffer, uint32_t bytes);
typedef void     (MILESCALL *MilesSampleCallback)(HSAMPLE sample);
typedef void     (MILESCALL *Miles3DSampleCallback)(H3DSAMPLE sample);
typedef void     (MILESCALL *MilesStreamCallback)(HSTREAM stream);

struct MilesApi
{
    // driver / system
    void       (MILESCALL *AIL_startup)();
    void       (MILESCALL *AIL_shutdown)();
    const char*(MILESCALL *AIL_last_error)();
    const char*(MILESCALL *AIL_set_redist_directory)(const char *dir);
    int32_t    (MILESCALL *AIL_get_preference)(uint32_t index);
    int32_t    (MILESCALL *AIL_set_preference)(uint32_t index, int32_t value);
    void       (MILESCALL *AIL_lock)();
    void       (MILESCALL *AIL_unlock)();
    void       (MILESCALL *AIL_serve)();
    int32_t    (MILESCALL *AIL_get_timer_highest_delay)();
    void       (MILESCALL *AIL_set_file_callbacks)(MilesFileOpenCallback, MilesFileCloseCallback, MilesFileSeekCallback, MilesFileReadCallback);
    int32_t    (MILESCALL *AIL_file_type)(const void *data, uint32_t size);
    int32_t    (MILESCALL *AIL_WAV_info)(const void *data, MilesSoundInfo *info);
    HDIGDRIVER (MILESCALL *AIL_open_digital_driver)(uint32_t rate, int32_t bits, int32_t channels, uint32_t flags);
    void       (MILESCALL *AIL_close_digital_driver)(HDIGDRIVER);
    int32_t    (MILESCALL *AIL_digital_CPU_percent)(HDIGDRIVER);
    int32_t    (MILESCALL *AIL_digital_latency)(HDIGDRIVER);
    // 3D providers / listener
    int32_t    (MILESCALL *AIL_enumerate_3D_providers)(HPROENUM *next, HPROVIDER *dest, char **name);
    int32_t    (MILESCALL *AIL_open_3D_provider)(HPROVIDER);
    void       (MILESCALL *AIL_close_3D_provider)(HPROVIDER);
    H3DPOBJECT (MILESCALL *AIL_open_3D_listener)(HPROVIDER);
    void       (MILESCALL *AIL_close_3D_listener)(H3DPOBJECT);
    void       (MILESCALL *AIL_set_3D_position)(H3DPOBJECT, float x, float y, float z);
    void       (MILESCALL *AIL_set_3D_velocity_vector)(H3DPOBJECT, float x, float y, float z);
    void       (MILESCALL *AIL_set_3D_orientation)(H3DPOBJECT, float fx, float fy, float fz, float ux, float uy, float uz);
    void       (MILESCALL *AIL_set_3D_rolloff_factor)(HPROVIDER, float factor);
    void       (MILESCALL *AIL_set_3D_room_type)(HPROVIDER, int32_t type);
    int32_t    (MILESCALL *AIL_3D_room_type)(HPROVIDER);
    // 2D samples
    HSAMPLE    (MILESCALL *AIL_allocate_sample_handle)(HDIGDRIVER);
    void       (MILESCALL *AIL_init_sample)(HSAMPLE);
    void       (MILESCALL *AIL_release_sample_handle)(HSAMPLE);
    int32_t    (MILESCALL *AIL_set_named_sample_file)(HSAMPLE, const char *ext, const void *data, uint32_t size, int32_t offset);
    void       (MILESCALL *AIL_start_sample)(HSAMPLE);
    void       (MILESCALL *AIL_stop_sample)(HSAMPLE);
    void       (MILESCALL *AIL_end_sample)(HSAMPLE);
    uint32_t   (MILESCALL *AIL_sample_status)(HSAMPLE);
    void       (MILESCALL *AIL_set_sample_loop_count)(HSAMPLE, int32_t count);
    void       (MILESCALL *AIL_set_sample_loop_block)(HSAMPLE, int32_t start, int32_t end);
    void       (MILESCALL *AIL_register_EOS_callback)(HSAMPLE, MilesSampleCallback);
    void       (MILESCALL *AIL_set_sample_volume_levels)(HSAMPLE, float left, float right);
    void       (MILESCALL *AIL_sample_volume_levels)(HSAMPLE, float *left, float *right);
    void       (MILESCALL *AIL_set_sample_reverb_levels)(HSAMPLE, float dry, float wet);
    void       (MILESCALL *AIL_set_sample_playback_rate)(HSAMPLE, int32_t rate);
    int32_t    (MILESCALL *AIL_sample_playback_rate)(HSAMPLE);
    void       (MILESCALL *AIL_sample_ms_position)(HSAMPLE, int32_t *total, int32_t *current);
    void       (MILESCALL *AIL_set_sample_ms_position)(HSAMPLE, int32_t ms);
    // 3D samples
    H3DSAMPLE  (MILESCALL *AIL_allocate_3D_sample_handle)(HPROVIDER);
    void       (MILESCALL *AIL_release_3D_sample_handle)(H3DSAMPLE);
    int32_t    (MILESCALL *AIL_set_3D_sample_file)(H3DSAMPLE, const void *file);
    void       (MILESCALL *AIL_start_3D_sample)(H3DSAMPLE);
    void       (MILESCALL *AIL_stop_3D_sample)(H3DSAMPLE);
    void       (MILESCALL *AIL_end_3D_sample)(H3DSAMPLE);
    uint32_t   (MILESCALL *AIL_3D_sample_status)(H3DSAMPLE);
    void       (MILESCALL *AIL_set_3D_sample_loop_count)(H3DSAMPLE, int32_t count);
    void       (MILESCALL *AIL_register_3D_EOS_callback)(H3DSAMPLE, Miles3DSampleCallback);
    void       (MILESCALL *AIL_set_3D_sample_volume)(H3DSAMPLE, float volume);
    float      (MILESCALL *AIL_3D_sample_volume)(H3DSAMPLE);
    void       (MILESCALL *AIL_set_3D_sample_playback_rate)(H3DSAMPLE, int32_t rate);
    int32_t    (MILESCALL *AIL_3D_sample_playback_rate)(H3DSAMPLE);
    void       (MILESCALL *AIL_set_3D_sample_offset)(H3DSAMPLE, uint32_t offset);
    int32_t    (MILESCALL *AIL_3D_sample_offset)(H3DSAMPLE);
    void       (MILESCALL *AIL_set_3D_sample_distances)(H3DSAMPLE, float maxDist, float minDist);
    void       (MILESCALL *AIL_set_3D_sample_effects_level)(H3DSAMPLE, float level);
    float      (MILESCALL *AIL_3D_sample_effects_level)(H3DSAMPLE);
    void       (MILESCALL *AIL_set_3D_sample_occlusion)(H3DSAMPLE, float occlusion);
    void       (MILESCALL *AIL_set_3D_sample_obstruction)(H3DSAMPLE, float obstruction);
    // streams
    HSTREAM    (MILESCALL *AIL_open_stream)(HDIGDRIVER, const char *name, int32_t streamMem);
    void       (MILESCALL *AIL_close_stream)(HSTREAM);
    void       (MILESCALL *AIL_start_stream)(HSTREAM);
    uint32_t   (MILESCALL *AIL_stream_status)(HSTREAM);
    void       (MILESCALL *AIL_set_stream_loop_count)(HSTREAM, int32_t count);
    void       (MILESCALL *AIL_set_stream_loop_block)(HSTREAM, int32_t start, int32_t end);
    void       (MILESCALL *AIL_register_stream_callback)(HSTREAM, MilesStreamCallback);
    void       (MILESCALL *AIL_set_stream_volume_levels)(HSTREAM, float left, float right);
    void       (MILESCALL *AIL_stream_volume_levels)(HSTREAM, float *left, float *right);
    void       (MILESCALL *AIL_set_stream_reverb_levels)(HSTREAM, float dry, float wet);
    void       (MILESCALL *AIL_set_stream_playback_rate)(HSTREAM, int32_t rate);
    int32_t    (MILESCALL *AIL_stream_playback_rate)(HSTREAM);
    void       (MILESCALL *AIL_stream_ms_position)(HSTREAM, int32_t *total, int32_t *current);
    void       (MILESCALL *AIL_set_stream_ms_position)(HSTREAM, int32_t ms);
};

namespace Miles
{
    // Current table; null until a library was loaded or a table was installed.
    const MilesApi *api();
    // Install an externally owned table (tests: recording shim). nullptr clears it.
    void setApi(const MilesApi *table);
    // LoadLibrary(dllName) + GetProcAddress("_AIL_xxx@N") for every entry. Returns false (and installs nothing) when the
    // DLL or any export is missing.  Mirrors the original, where a missing MSS32.DLL import fails process start.
    // Tooling (both off unless the environment variable is set; see MilesTrace.h / MilesCapture.h):
    //   SWG_MILES_CAPTURE=<file.wav>  the bound library mixes into a virtual waveOut device whose output is written to the file
    //   SWG_MILES_TRACE=<file>        the installed table records every AIL_ call into the file
    bool loadLibrary(const char *dllName, const char **missingExport);
    void unloadLibrary();
    bool isLoaded();
    // the module of the bound library (HMODULE), nullptr when none is bound
    void *moduleHandle();
    // the table loadLibrary bound, before any tooling layer; nullptr when none is bound
    const MilesApi *boundApi();
    // Number of entries in MilesApi (for tests).
    int entryCount();
}

#endif
