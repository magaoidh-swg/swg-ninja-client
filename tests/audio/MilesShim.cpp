// MilesShim.cpp -- see MilesShim.h.
#include "MilesShim.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>

namespace
{
    MilesShim::Config s_cfg;
    std::vector<std::string> s_log;
    int  s_nextSample = 0;
    int  s_positionMs = 0;
    std::map<HSAMPLE, MilesSampleCallback> s_eos2d;
    std::map<H3DSAMPLE, Miles3DSampleCallback> s_eos3d;
    std::map<HSTREAM, MilesStreamCallback> s_eosStream;
    MilesFileOpenCallback  s_open = nullptr;
    MilesFileCloseCallback s_close = nullptr;
    MilesFileSeekCallback  s_seek = nullptr;
    MilesFileReadCallback  s_read = nullptr;
    std::map<intptr_t, float> s_volume3d;
    std::map<HSAMPLE, std::pair<float, float> > s_levels;
    std::map<intptr_t, int> s_rate;
    char s_nameBuffers[16][64];

    void rec(const char *format, ...)
    {
        char buffer[512];
        va_list args;
        va_start(args, format);
        std::vsnprintf(buffer, sizeof(buffer), format, args);
        va_end(args);
        s_log.push_back(buffer);
    }
    unsigned bitsOf(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }

}

#define FB(x) bitsOf(x)

MilesShim::Config::Config()
    : failOpenDigitalDriver(false), totalMs(2000), mixerChannels(32), fileTypeResult(1), setNamedSampleFileResult(1),
      set3DSampleFileResult(1), room3dType(0), openStreamFails(false)
{
    providers.push_back("Miles Fast 2D Positional Audio");
    providers.push_back("Dolby Surround");
    providers.push_back("DirectSound3D Software - Light Quality");
    providerOpenError.assign(3, 0);
}

// ------------------------------------------------------------------------------------------------ the fake Miles
namespace
{
    void MILESCALL f_startup() { rec("AIL_startup()"); }
    void MILESCALL f_shutdown() { rec("AIL_shutdown()"); }
    const char *MILESCALL f_last_error() { rec("AIL_last_error()"); return "shim error"; }
    const char *MILESCALL f_set_redist_directory(const char *d) { rec("AIL_set_redist_directory(%s)", d ? d : "(null)"); return "."; }
    int32_t MILESCALL f_get_preference(uint32_t i) { rec("AIL_get_preference(%u)", i); return i == 1 ? s_cfg.mixerChannels : 0; }
    int32_t MILESCALL f_set_preference(uint32_t i, int32_t v) { rec("AIL_set_preference(%u,%d)", i, v); return 0; }
    void MILESCALL f_lock() { rec("AIL_lock()"); }
    void MILESCALL f_unlock() { rec("AIL_unlock()"); }
    void MILESCALL f_serve() { rec("AIL_serve()"); }
    int32_t MILESCALL f_get_timer_highest_delay() { rec("AIL_get_timer_highest_delay()"); return 7; }
    void MILESCALL f_set_file_callbacks(MilesFileOpenCallback o, MilesFileCloseCallback c, MilesFileSeekCallback s, MilesFileReadCallback r)
    {
        rec("AIL_set_file_callbacks(%d,%d,%d,%d)", o != nullptr, c != nullptr, s != nullptr, r != nullptr);
        s_open = o; s_close = c; s_seek = s; s_read = r;
    }
    int32_t MILESCALL f_file_type(const void *d, uint32_t n) { rec("AIL_file_type(%d,%u)", d != nullptr, n); return static_cast<int32_t>(s_cfg.fileTypeResult); }
    int32_t MILESCALL f_WAV_info(const void *d, MilesSoundInfo *info)
    {
        rec("AIL_WAV_info(%d)", d != nullptr);
        std::memset(info, 0, sizeof(*info));
        info->format = 1; info->rate = 22050; info->bits = 16; info->channels = 1; info->samples = 1000; info->data_len = 2000; info->block_size = 2;
        return 1;
    }
    HDIGDRIVER MILESCALL f_open_digital_driver(uint32_t rate, int32_t bits, int32_t channels, uint32_t flags)
    {
        rec("AIL_open_digital_driver(%u,%d,%d,%u)", rate, bits, channels, flags);
        return s_cfg.failOpenDigitalDriver ? 0 : 0x1000;
    }
    void MILESCALL f_close_digital_driver(HDIGDRIVER d) { rec("AIL_close_digital_driver(%x)", static_cast<unsigned>(d)); }
    int32_t MILESCALL f_digital_CPU_percent(HDIGDRIVER d) { rec("AIL_digital_CPU_percent(%x)", static_cast<unsigned>(d)); return 3; }
    int32_t MILESCALL f_digital_latency(HDIGDRIVER d) { rec("AIL_digital_latency(%x)", static_cast<unsigned>(d)); return 40; }

    int32_t MILESCALL f_enumerate_3D_providers(HPROENUM *next, HPROVIDER *dest, char **name)
    {
        const unsigned index = *next;
        if (index >= s_cfg.providers.size())
        {
            rec("AIL_enumerate_3D_providers(%u)->0", index);
            return 0;
        }
        *dest = 0x500 + static_cast<HPROVIDER>(index);
        std::snprintf(s_nameBuffers[index], sizeof(s_nameBuffers[index]), "%s", s_cfg.providers[index].c_str());
        *name = s_nameBuffers[index];
        *next = index + 1;
        rec("AIL_enumerate_3D_providers(%u)->1", index);
        return 1;
    }
    int32_t MILESCALL f_open_3D_provider(HPROVIDER p)
    {
        const size_t index = static_cast<size_t>(p - 0x500);
        const int error = index < s_cfg.providerOpenError.size() ? s_cfg.providerOpenError[index] : 0;
        rec("AIL_open_3D_provider(%x)->%d", static_cast<unsigned>(p), error);
        return error;
    }
    void MILESCALL f_close_3D_provider(HPROVIDER p) { rec("AIL_close_3D_provider(%x)", static_cast<unsigned>(p)); }
    H3DPOBJECT MILESCALL f_open_3D_listener(HPROVIDER p) { rec("AIL_open_3D_listener(%x)", static_cast<unsigned>(p)); return 0x700; }
    void MILESCALL f_close_3D_listener(H3DPOBJECT l) { rec("AIL_close_3D_listener(%x)", static_cast<unsigned>(l)); }
    void MILESCALL f_set_3D_position(H3DPOBJECT o, float x, float y, float z) { rec("AIL_set_3D_position(%x,f:%08x,f:%08x,f:%08x)", static_cast<unsigned>(o), FB(x), FB(y), FB(z)); }
    void MILESCALL f_set_3D_velocity_vector(H3DPOBJECT o, float x, float y, float z) { rec("AIL_set_3D_velocity_vector(%x,f:%08x,f:%08x,f:%08x)", static_cast<unsigned>(o), FB(x), FB(y), FB(z)); }
    void MILESCALL f_set_3D_orientation(H3DPOBJECT o, float a, float b, float c, float d, float e, float f)
    {
        rec("AIL_set_3D_orientation(%x,f:%08x,f:%08x,f:%08x,f:%08x,f:%08x,f:%08x)", static_cast<unsigned>(o), FB(a), FB(b), FB(c), FB(d), FB(e), FB(f));
    }
    void MILESCALL f_set_3D_rolloff_factor(HPROVIDER p, float v) { rec("AIL_set_3D_rolloff_factor(%x,f:%08x)", static_cast<unsigned>(p), FB(v)); }
    void MILESCALL f_set_3D_room_type(HPROVIDER p, int32_t t) { rec("AIL_set_3D_room_type(%x,%d)", static_cast<unsigned>(p), t); s_cfg.room3dType = t; }
    int32_t MILESCALL f_3D_room_type(HPROVIDER p) { rec("AIL_3D_room_type(%x)", static_cast<unsigned>(p)); return s_cfg.room3dType; }

    HSAMPLE MILESCALL f_allocate_sample_handle(HDIGDRIVER d) { const HSAMPLE h = 0x2000 + s_nextSample++; rec("AIL_allocate_sample_handle(%x)->%x", static_cast<unsigned>(d), static_cast<unsigned>(h)); return h; }
    void MILESCALL f_init_sample(HSAMPLE s) { rec("AIL_init_sample(%x)", static_cast<unsigned>(s)); }
    void MILESCALL f_release_sample_handle(HSAMPLE s) { rec("AIL_release_sample_handle(%x)", static_cast<unsigned>(s)); }
    int32_t MILESCALL f_set_named_sample_file(HSAMPLE s, const char *ext, const void *data, uint32_t size, int32_t off)
    {
        rec("AIL_set_named_sample_file(%x,%s,%d,%u,%d)", static_cast<unsigned>(s), ext ? ext : "(null)", data != nullptr, size, off);
        return s_cfg.setNamedSampleFileResult;
    }
    void MILESCALL f_start_sample(HSAMPLE s) { rec("AIL_start_sample(%x)", static_cast<unsigned>(s)); }
    void MILESCALL f_stop_sample(HSAMPLE s) { rec("AIL_stop_sample(%x)", static_cast<unsigned>(s)); }
    void MILESCALL f_end_sample(HSAMPLE s) { rec("AIL_end_sample(%x)", static_cast<unsigned>(s)); }
    uint32_t MILESCALL f_sample_status(HSAMPLE s) { rec("AIL_sample_status(%x)", static_cast<unsigned>(s)); return SMP_PLAYING; }
    void MILESCALL f_set_sample_loop_count(HSAMPLE s, int32_t c) { rec("AIL_set_sample_loop_count(%x,%d)", static_cast<unsigned>(s), c); }
    void MILESCALL f_set_sample_loop_block(HSAMPLE s, int32_t a, int32_t b) { rec("AIL_set_sample_loop_block(%x,%d,%d)", static_cast<unsigned>(s), a, b); }
    void MILESCALL f_register_EOS_callback(HSAMPLE s, MilesSampleCallback cb) { rec("AIL_register_EOS_callback(%x,%d)", static_cast<unsigned>(s), cb != nullptr); s_eos2d[s] = cb; }
    void MILESCALL f_set_sample_volume_levels(HSAMPLE s, float l, float r) { rec("AIL_set_sample_volume_levels(%x,f:%08x,f:%08x)", static_cast<unsigned>(s), FB(l), FB(r)); s_levels[s] = std::make_pair(l, r); }
    void MILESCALL f_sample_volume_levels(HSAMPLE s, float *l, float *r)
    {
        rec("AIL_sample_volume_levels(%x)", static_cast<unsigned>(s));
        std::map<HSAMPLE, std::pair<float, float> >::iterator it = s_levels.find(s);
        *l = it != s_levels.end() ? it->second.first : 1.0f;
        *r = it != s_levels.end() ? it->second.second : 1.0f;
    }
    void MILESCALL f_set_sample_reverb_levels(HSAMPLE s, float d, float w) { rec("AIL_set_sample_reverb_levels(%x,f:%08x,f:%08x)", static_cast<unsigned>(s), FB(d), FB(w)); }
    void MILESCALL f_set_sample_playback_rate(HSAMPLE s, int32_t r) { rec("AIL_set_sample_playback_rate(%x,%d)", static_cast<unsigned>(s), r); s_rate[s] = r; }
    int32_t MILESCALL f_sample_playback_rate(HSAMPLE s) { rec("AIL_sample_playback_rate(%x)", static_cast<unsigned>(s)); std::map<intptr_t, int>::iterator it = s_rate.find(s); return it != s_rate.end() ? it->second : 22050; }
    void MILESCALL f_sample_ms_position(HSAMPLE s, int32_t *total, int32_t *current)
    {
        rec("AIL_sample_ms_position(%x)", static_cast<unsigned>(s));
        *total = s_cfg.totalMs;
        *current = s_positionMs;
    }
    void MILESCALL f_set_sample_ms_position(HSAMPLE s, int32_t ms) { rec("AIL_set_sample_ms_position(%x,%d)", static_cast<unsigned>(s), ms); }

    H3DSAMPLE MILESCALL f_allocate_3D_sample_handle(HPROVIDER p) { const H3DSAMPLE h = 0x3000 + s_nextSample++; rec("AIL_allocate_3D_sample_handle(%x)->%x", static_cast<unsigned>(p), static_cast<unsigned>(h)); return h; }
    void MILESCALL f_release_3D_sample_handle(H3DSAMPLE s) { rec("AIL_release_3D_sample_handle(%x)", static_cast<unsigned>(s)); }
    int32_t MILESCALL f_set_3D_sample_file(H3DSAMPLE s, const void *f) { rec("AIL_set_3D_sample_file(%x,%d)", static_cast<unsigned>(s), f != nullptr); return s_cfg.set3DSampleFileResult; }
    void MILESCALL f_start_3D_sample(H3DSAMPLE s) { rec("AIL_start_3D_sample(%x)", static_cast<unsigned>(s)); }
    void MILESCALL f_stop_3D_sample(H3DSAMPLE s) { rec("AIL_stop_3D_sample(%x)", static_cast<unsigned>(s)); }
    void MILESCALL f_end_3D_sample(H3DSAMPLE s) { rec("AIL_end_3D_sample(%x)", static_cast<unsigned>(s)); }
    uint32_t MILESCALL f_3D_sample_status(H3DSAMPLE s) { rec("AIL_3D_sample_status(%x)", static_cast<unsigned>(s)); return SMP_PLAYING; }
    void MILESCALL f_set_3D_sample_loop_count(H3DSAMPLE s, int32_t c) { rec("AIL_set_3D_sample_loop_count(%x,%d)", static_cast<unsigned>(s), c); }
    void MILESCALL f_register_3D_EOS_callback(H3DSAMPLE s, Miles3DSampleCallback cb) { rec("AIL_register_3D_EOS_callback(%x,%d)", static_cast<unsigned>(s), cb != nullptr); s_eos3d[s] = cb; }
    void MILESCALL f_set_3D_sample_volume(H3DSAMPLE s, float v) { rec("AIL_set_3D_sample_volume(%x,f:%08x)", static_cast<unsigned>(s), FB(v)); s_volume3d[s] = v; }
    float MILESCALL f_3D_sample_volume(H3DSAMPLE s) { rec("AIL_3D_sample_volume(%x)", static_cast<unsigned>(s)); std::map<intptr_t, float>::iterator it = s_volume3d.find(s); return it != s_volume3d.end() ? it->second : 1.0f; }
    void MILESCALL f_set_3D_sample_playback_rate(H3DSAMPLE s, int32_t r) { rec("AIL_set_3D_sample_playback_rate(%x,%d)", static_cast<unsigned>(s), r); s_rate[s] = r; }
    int32_t MILESCALL f_3D_sample_playback_rate(H3DSAMPLE s) { rec("AIL_3D_sample_playback_rate(%x)", static_cast<unsigned>(s)); std::map<intptr_t, int>::iterator it = s_rate.find(s); return it != s_rate.end() ? it->second : 22050; }
    void MILESCALL f_set_3D_sample_offset(H3DSAMPLE s, uint32_t o) { rec("AIL_set_3D_sample_offset(%x,%u)", static_cast<unsigned>(s), o); }
    int32_t MILESCALL f_3D_sample_offset(H3DSAMPLE s) { rec("AIL_3D_sample_offset(%x)", static_cast<unsigned>(s)); return s_positionMs * 44; }
    void MILESCALL f_set_3D_sample_distances(H3DSAMPLE s, float a, float b) { rec("AIL_set_3D_sample_distances(%x,f:%08x,f:%08x)", static_cast<unsigned>(s), FB(a), FB(b)); }
    void MILESCALL f_set_3D_sample_effects_level(H3DSAMPLE s, float l) { rec("AIL_set_3D_sample_effects_level(%x,f:%08x)", static_cast<unsigned>(s), FB(l)); }
    float MILESCALL f_3D_sample_effects_level(H3DSAMPLE s) { rec("AIL_3D_sample_effects_level(%x)", static_cast<unsigned>(s)); return 0.5f; }
    void MILESCALL f_set_3D_sample_occlusion(H3DSAMPLE s, float o) { rec("AIL_set_3D_sample_occlusion(%x,f:%08x)", static_cast<unsigned>(s), FB(o)); }
    void MILESCALL f_set_3D_sample_obstruction(H3DSAMPLE s, float o) { rec("AIL_set_3D_sample_obstruction(%x,f:%08x)", static_cast<unsigned>(s), FB(o)); }

    HSTREAM MILESCALL f_open_stream(HDIGDRIVER d, const char *name, int32_t mem)
    {
        const HSTREAM h = s_cfg.openStreamFails ? 0 : 0x4000 + s_nextSample++;
        rec("AIL_open_stream(%x,%s,%d)->%x", static_cast<unsigned>(d), name ? name : "(null)", mem, static_cast<unsigned>(h));
        return h;
    }
    void MILESCALL f_close_stream(HSTREAM s) { rec("AIL_close_stream(%x)", static_cast<unsigned>(s)); }
    void MILESCALL f_start_stream(HSTREAM s) { rec("AIL_start_stream(%x)", static_cast<unsigned>(s)); }
    uint32_t MILESCALL f_stream_status(HSTREAM s) { rec("AIL_stream_status(%x)", static_cast<unsigned>(s)); return SMP_PLAYING; }
    void MILESCALL f_set_stream_loop_count(HSTREAM s, int32_t c) { rec("AIL_set_stream_loop_count(%x,%d)", static_cast<unsigned>(s), c); }
    void MILESCALL f_set_stream_loop_block(HSTREAM s, int32_t a, int32_t b) { rec("AIL_set_stream_loop_block(%x,%d,%d)", static_cast<unsigned>(s), a, b); }
    void MILESCALL f_register_stream_callback(HSTREAM s, MilesStreamCallback cb) { rec("AIL_register_stream_callback(%x,%d)", static_cast<unsigned>(s), cb != nullptr); s_eosStream[s] = cb; }
    void MILESCALL f_set_stream_volume_levels(HSTREAM s, float l, float r) { rec("AIL_set_stream_volume_levels(%x,f:%08x,f:%08x)", static_cast<unsigned>(s), FB(l), FB(r)); }
    void MILESCALL f_stream_volume_levels(HSTREAM s, float *l, float *r) { rec("AIL_stream_volume_levels(%x)", static_cast<unsigned>(s)); *l = 0.25f; *r = 0.75f; }
    void MILESCALL f_set_stream_reverb_levels(HSTREAM s, float d, float w) { rec("AIL_set_stream_reverb_levels(%x,f:%08x,f:%08x)", static_cast<unsigned>(s), FB(d), FB(w)); }
    void MILESCALL f_set_stream_playback_rate(HSTREAM s, int32_t r) { rec("AIL_set_stream_playback_rate(%x,%d)", static_cast<unsigned>(s), r); s_rate[s] = r; }
    int32_t MILESCALL f_stream_playback_rate(HSTREAM s) { rec("AIL_stream_playback_rate(%x)", static_cast<unsigned>(s)); std::map<intptr_t, int>::iterator it = s_rate.find(s); return it != s_rate.end() ? it->second : 22050; }
    void MILESCALL f_stream_ms_position(HSTREAM s, int32_t *total, int32_t *current)
    {
        rec("AIL_stream_ms_position(%x)", static_cast<unsigned>(s));
        *total = s_cfg.totalMs;
        *current = s_positionMs;
    }
    void MILESCALL f_set_stream_ms_position(HSTREAM s, int32_t ms) { rec("AIL_set_stream_ms_position(%x,%d)", static_cast<unsigned>(s), ms); }

    MilesApi s_api;
    bool     s_apiBuilt = false;

    struct ImportEntry { const char *name; const void *function; };
    std::vector<ImportEntry> s_imports;

    void buildApi()
    {
        if (s_apiBuilt) return;
        s_apiBuilt = true;
        std::memset(&s_api, 0, sizeof(s_api));
#define BIND(fn, bytes, impl) s_api.fn = impl; s_imports.push_back({ "_" #fn "@" #bytes, reinterpret_cast<const void *>(impl) });
        BIND(AIL_startup, 0, f_startup) BIND(AIL_shutdown, 0, f_shutdown) BIND(AIL_last_error, 0, f_last_error)
        BIND(AIL_set_redist_directory, 4, f_set_redist_directory) BIND(AIL_get_preference, 4, f_get_preference)
        BIND(AIL_set_preference, 8, f_set_preference) BIND(AIL_lock, 0, f_lock) BIND(AIL_unlock, 0, f_unlock)
        BIND(AIL_serve, 0, f_serve) BIND(AIL_get_timer_highest_delay, 0, f_get_timer_highest_delay)
        BIND(AIL_set_file_callbacks, 16, f_set_file_callbacks) BIND(AIL_file_type, 8, f_file_type) BIND(AIL_WAV_info, 8, f_WAV_info)
        BIND(AIL_open_digital_driver, 16, f_open_digital_driver) BIND(AIL_close_digital_driver, 4, f_close_digital_driver)
        BIND(AIL_digital_CPU_percent, 4, f_digital_CPU_percent) BIND(AIL_digital_latency, 4, f_digital_latency)
        BIND(AIL_enumerate_3D_providers, 12, f_enumerate_3D_providers) BIND(AIL_open_3D_provider, 4, f_open_3D_provider)
        BIND(AIL_close_3D_provider, 4, f_close_3D_provider) BIND(AIL_open_3D_listener, 4, f_open_3D_listener)
        BIND(AIL_close_3D_listener, 4, f_close_3D_listener) BIND(AIL_set_3D_position, 16, f_set_3D_position)
        BIND(AIL_set_3D_velocity_vector, 16, f_set_3D_velocity_vector) BIND(AIL_set_3D_orientation, 28, f_set_3D_orientation)
        BIND(AIL_set_3D_rolloff_factor, 8, f_set_3D_rolloff_factor) BIND(AIL_set_3D_room_type, 8, f_set_3D_room_type)
        BIND(AIL_3D_room_type, 4, f_3D_room_type)
        BIND(AIL_allocate_sample_handle, 4, f_allocate_sample_handle) BIND(AIL_init_sample, 4, f_init_sample)
        BIND(AIL_release_sample_handle, 4, f_release_sample_handle) BIND(AIL_set_named_sample_file, 20, f_set_named_sample_file)
        BIND(AIL_start_sample, 4, f_start_sample) BIND(AIL_stop_sample, 4, f_stop_sample) BIND(AIL_end_sample, 4, f_end_sample)
        BIND(AIL_sample_status, 4, f_sample_status) BIND(AIL_set_sample_loop_count, 8, f_set_sample_loop_count)
        BIND(AIL_set_sample_loop_block, 12, f_set_sample_loop_block) BIND(AIL_register_EOS_callback, 8, f_register_EOS_callback)
        BIND(AIL_set_sample_volume_levels, 12, f_set_sample_volume_levels) BIND(AIL_sample_volume_levels, 12, f_sample_volume_levels)
        BIND(AIL_set_sample_reverb_levels, 12, f_set_sample_reverb_levels) BIND(AIL_set_sample_playback_rate, 8, f_set_sample_playback_rate)
        BIND(AIL_sample_playback_rate, 4, f_sample_playback_rate) BIND(AIL_sample_ms_position, 12, f_sample_ms_position)
        BIND(AIL_set_sample_ms_position, 8, f_set_sample_ms_position)
        BIND(AIL_allocate_3D_sample_handle, 4, f_allocate_3D_sample_handle) BIND(AIL_release_3D_sample_handle, 4, f_release_3D_sample_handle)
        BIND(AIL_set_3D_sample_file, 8, f_set_3D_sample_file) BIND(AIL_start_3D_sample, 4, f_start_3D_sample)
        BIND(AIL_stop_3D_sample, 4, f_stop_3D_sample) BIND(AIL_end_3D_sample, 4, f_end_3D_sample)
        BIND(AIL_3D_sample_status, 4, f_3D_sample_status) BIND(AIL_set_3D_sample_loop_count, 8, f_set_3D_sample_loop_count)
        BIND(AIL_register_3D_EOS_callback, 8, f_register_3D_EOS_callback) BIND(AIL_set_3D_sample_volume, 8, f_set_3D_sample_volume)
        BIND(AIL_3D_sample_volume, 4, f_3D_sample_volume) BIND(AIL_set_3D_sample_playback_rate, 8, f_set_3D_sample_playback_rate)
        BIND(AIL_3D_sample_playback_rate, 4, f_3D_sample_playback_rate) BIND(AIL_set_3D_sample_offset, 8, f_set_3D_sample_offset)
        BIND(AIL_3D_sample_offset, 4, f_3D_sample_offset) BIND(AIL_set_3D_sample_distances, 12, f_set_3D_sample_distances)
        BIND(AIL_set_3D_sample_effects_level, 8, f_set_3D_sample_effects_level) BIND(AIL_3D_sample_effects_level, 4, f_3D_sample_effects_level)
        BIND(AIL_set_3D_sample_occlusion, 8, f_set_3D_sample_occlusion) BIND(AIL_set_3D_sample_obstruction, 8, f_set_3D_sample_obstruction)
        BIND(AIL_open_stream, 12, f_open_stream) BIND(AIL_close_stream, 4, f_close_stream) BIND(AIL_start_stream, 4, f_start_stream)
        BIND(AIL_stream_status, 4, f_stream_status) BIND(AIL_set_stream_loop_count, 8, f_set_stream_loop_count)
        BIND(AIL_set_stream_loop_block, 12, f_set_stream_loop_block) BIND(AIL_register_stream_callback, 8, f_register_stream_callback)
        BIND(AIL_set_stream_volume_levels, 12, f_set_stream_volume_levels) BIND(AIL_stream_volume_levels, 12, f_stream_volume_levels)
        BIND(AIL_set_stream_reverb_levels, 12, f_set_stream_reverb_levels) BIND(AIL_set_stream_playback_rate, 8, f_set_stream_playback_rate)
        BIND(AIL_stream_playback_rate, 4, f_stream_playback_rate) BIND(AIL_stream_ms_position, 12, f_stream_ms_position)
        BIND(AIL_set_stream_ms_position, 8, f_set_stream_ms_position)
#undef BIND
    }
}

void MilesShim::reset(const Config &config)
{
    buildApi();
    s_cfg = config;
    s_log.clear();
    s_nextSample = 0;
    s_positionMs = 0;
    s_eos2d.clear();
    s_eos3d.clear();
    s_eosStream.clear();
    s_volume3d.clear();
    s_levels.clear();
    s_rate.clear();
    s_open = nullptr; s_close = nullptr; s_seek = nullptr; s_read = nullptr;
}

const MilesApi *MilesShim::api() { buildApi(); return &s_api; }
std::vector<std::string> &MilesShim::log() { return s_log; }
void MilesShim::clearLog() { s_log.clear(); }
std::string MilesShim::joinedLog()
{
    std::string all;
    for (size_t i = 0; i < s_log.size(); ++i) { all += s_log[i]; all += '\n'; }
    return all;
}

const void *MilesShim::lookupImport(const char *decoratedName)
{
    buildApi();
    for (size_t i = 0; i < s_imports.size(); ++i)
        if (std::strcmp(s_imports[i].name, decoratedName) == 0)
            return s_imports[i].function;
    return nullptr;
}
int MilesShim::importCount() { buildApi(); return static_cast<int>(s_imports.size()); }
const char *MilesShim::importName(int index) { buildApi(); return s_imports[static_cast<size_t>(index)].name; }

void MilesShim::finishSample(HSAMPLE h) { std::map<HSAMPLE, MilesSampleCallback>::iterator it = s_eos2d.find(h); if (it != s_eos2d.end() && it->second) it->second(h); }
void MilesShim::finish3DSample(H3DSAMPLE h) { std::map<H3DSAMPLE, Miles3DSampleCallback>::iterator it = s_eos3d.find(h); if (it != s_eos3d.end() && it->second) it->second(h); }
void MilesShim::finishStream(HSTREAM h) { std::map<HSTREAM, MilesStreamCallback>::iterator it = s_eosStream.find(h); if (it != s_eosStream.end() && it->second) it->second(h); }
MilesFileOpenCallback MilesShim::fileOpen() { return s_open; }
MilesFileCloseCallback MilesShim::fileClose() { return s_close; }
MilesFileSeekCallback MilesShim::fileSeek() { return s_seek; }
MilesFileReadCallback MilesShim::fileRead() { return s_read; }
void MilesShim::setPositionMs(int milliseconds) { s_positionMs = milliseconds; }

#undef FB
