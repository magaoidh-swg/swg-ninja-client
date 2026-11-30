// Miles.cpp -- run-time binding of the Miles Sound System table. See Miles.h.
#include "Miles.h"
#include "MilesCapture.h"
#include "MilesTrace.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace
{
    struct Entry
    {
        const char *name;
        size_t offset;
    };

#define MILES_ENTRY(fn, bytes) { "_" #fn "@" #bytes, offsetof(MilesApi, fn) }

    // Order is irrelevant; decorated byte counts are the argument sizes of the original imports.
    const Entry cms_entries[] =
    {
        MILES_ENTRY(AIL_startup, 0),                    MILES_ENTRY(AIL_shutdown, 0),
        MILES_ENTRY(AIL_last_error, 0),                 MILES_ENTRY(AIL_set_redist_directory, 4),
        MILES_ENTRY(AIL_get_preference, 4),             MILES_ENTRY(AIL_set_preference, 8),
        MILES_ENTRY(AIL_lock, 0),                       MILES_ENTRY(AIL_unlock, 0),
        MILES_ENTRY(AIL_serve, 0),                      MILES_ENTRY(AIL_get_timer_highest_delay, 0),
        MILES_ENTRY(AIL_set_file_callbacks, 16),        MILES_ENTRY(AIL_file_type, 8),
        MILES_ENTRY(AIL_WAV_info, 8),                   MILES_ENTRY(AIL_open_digital_driver, 16),
        MILES_ENTRY(AIL_close_digital_driver, 4),       MILES_ENTRY(AIL_digital_CPU_percent, 4),
        MILES_ENTRY(AIL_digital_latency, 4),
        MILES_ENTRY(AIL_enumerate_3D_providers, 12),    MILES_ENTRY(AIL_open_3D_provider, 4),
        MILES_ENTRY(AIL_close_3D_provider, 4),          MILES_ENTRY(AIL_open_3D_listener, 4),
        MILES_ENTRY(AIL_close_3D_listener, 4),          MILES_ENTRY(AIL_set_3D_position, 16),
        MILES_ENTRY(AIL_set_3D_velocity_vector, 16),    MILES_ENTRY(AIL_set_3D_orientation, 28),
        MILES_ENTRY(AIL_set_3D_rolloff_factor, 8),      MILES_ENTRY(AIL_set_3D_room_type, 8),
        MILES_ENTRY(AIL_3D_room_type, 4),
        MILES_ENTRY(AIL_allocate_sample_handle, 4),     MILES_ENTRY(AIL_init_sample, 4),
        MILES_ENTRY(AIL_release_sample_handle, 4),      MILES_ENTRY(AIL_set_named_sample_file, 20),
        MILES_ENTRY(AIL_start_sample, 4),               MILES_ENTRY(AIL_stop_sample, 4),
        MILES_ENTRY(AIL_end_sample, 4),                 MILES_ENTRY(AIL_sample_status, 4),
        MILES_ENTRY(AIL_set_sample_loop_count, 8),      MILES_ENTRY(AIL_set_sample_loop_block, 12),
        MILES_ENTRY(AIL_register_EOS_callback, 8),      MILES_ENTRY(AIL_set_sample_volume_levels, 12),
        MILES_ENTRY(AIL_sample_volume_levels, 12),      MILES_ENTRY(AIL_set_sample_reverb_levels, 12),
        MILES_ENTRY(AIL_set_sample_playback_rate, 8),   MILES_ENTRY(AIL_sample_playback_rate, 4),
        MILES_ENTRY(AIL_sample_ms_position, 12),        MILES_ENTRY(AIL_set_sample_ms_position, 8),
        MILES_ENTRY(AIL_allocate_3D_sample_handle, 4),  MILES_ENTRY(AIL_release_3D_sample_handle, 4),
        MILES_ENTRY(AIL_set_3D_sample_file, 8),         MILES_ENTRY(AIL_start_3D_sample, 4),
        MILES_ENTRY(AIL_stop_3D_sample, 4),             MILES_ENTRY(AIL_end_3D_sample, 4),
        MILES_ENTRY(AIL_3D_sample_status, 4),           MILES_ENTRY(AIL_set_3D_sample_loop_count, 8),
        MILES_ENTRY(AIL_register_3D_EOS_callback, 8),   MILES_ENTRY(AIL_set_3D_sample_volume, 8),
        MILES_ENTRY(AIL_3D_sample_volume, 4),           MILES_ENTRY(AIL_set_3D_sample_playback_rate, 8),
        MILES_ENTRY(AIL_3D_sample_playback_rate, 4),    MILES_ENTRY(AIL_set_3D_sample_offset, 8),
        MILES_ENTRY(AIL_3D_sample_offset, 4),           MILES_ENTRY(AIL_set_3D_sample_distances, 12),
        MILES_ENTRY(AIL_set_3D_sample_effects_level, 8),MILES_ENTRY(AIL_3D_sample_effects_level, 4),
        MILES_ENTRY(AIL_set_3D_sample_occlusion, 8),    MILES_ENTRY(AIL_set_3D_sample_obstruction, 8),
        MILES_ENTRY(AIL_open_stream, 12),               MILES_ENTRY(AIL_close_stream, 4),
        MILES_ENTRY(AIL_start_stream, 4),               MILES_ENTRY(AIL_stream_status, 4),
        MILES_ENTRY(AIL_set_stream_loop_count, 8),      MILES_ENTRY(AIL_set_stream_loop_block, 12),
        MILES_ENTRY(AIL_register_stream_callback, 8),   MILES_ENTRY(AIL_set_stream_volume_levels, 12),
        MILES_ENTRY(AIL_stream_volume_levels, 12),      MILES_ENTRY(AIL_set_stream_reverb_levels, 12),
        MILES_ENTRY(AIL_set_stream_playback_rate, 8),   MILES_ENTRY(AIL_stream_playback_rate, 4),
        MILES_ENTRY(AIL_stream_ms_position, 12),        MILES_ENTRY(AIL_set_stream_ms_position, 8),
    };
#undef MILES_ENTRY

    MilesApi    s_loadedTable;
    const MilesApi *s_api = nullptr;
    HMODULE     s_module = nullptr;
    const MilesApi *s_traceTable = nullptr;      // the tooling layers loadLibrary installed (environment switches)
    const MilesApi *s_captureTable = nullptr;
}

const MilesApi *Miles::api() { return s_api; }
void Miles::setApi(const MilesApi *table) { s_api = table; }
bool Miles::isLoaded() { return s_module != nullptr; }
int  Miles::entryCount() { return static_cast<int>(sizeof(cms_entries) / sizeof(cms_entries[0])); }

bool Miles::loadLibrary(const char *dllName, const char **missingExport)
{
    if (missingExport) *missingExport = nullptr;
    HMODULE module = LoadLibraryA(dllName);
    if (!module) return false;
    MilesApi table;
    unsigned char *raw = reinterpret_cast<unsigned char *>(&table);
    for (size_t i = 0; i < sizeof(cms_entries) / sizeof(cms_entries[0]); ++i)
    {
        FARPROC proc = GetProcAddress(module, cms_entries[i].name);
        if (!proc)
        {
            if (missingExport) *missingExport = cms_entries[i].name;
            FreeLibrary(module);
            return false;
        }
        *reinterpret_cast<FARPROC *>(raw + cms_entries[i].offset) = proc;
    }
    unloadLibrary();
    s_loadedTable = table;
    s_module = module;
    s_api = &s_loadedTable;

    // tooling, opt-in by environment (std::getenv is read once per bind; nothing else changes when both are unset)
    const char *capture = std::getenv(MilesCapture::environmentVariable());
    if (capture != nullptr && *capture != '\0')
    {
        std::string error;
        bool captured = MilesCapture::install(s_module, &error);
        if (captured && !MilesCapture::openFile(capture))
        {
            MilesCapture::uninstall();                // no capture without its file: give Miles its own waveOut imports back
            error = "the WAV file cannot be created";
            captured = false;
        }
        if (captured)
        {
            MilesCapture::setMemoryCapture(false);
            s_captureTable = MilesCapture::wrap(&s_loadedTable);
            s_api = s_captureTable;
            std::fprintf(stderr, "Miles: %s=%s: output captured through the virtual waveOut device\n", MilesCapture::environmentVariable(), capture);
        }
        else
            std::fprintf(stderr, "Miles: %s=%s: capture not available (%s)\n", MilesCapture::environmentVariable(), capture, error.c_str());
    }
    const char *trace = std::getenv(MilesTrace::environmentVariable());
    if (trace != nullptr && *trace != '\0')
    {
        const MilesApi *traced = MilesTrace::begin(s_api, trace);
        if (traced != nullptr)
        {
            s_traceTable = traced;
            s_api = traced;
        }
        else
            std::fprintf(stderr, "Miles: %s=%s: the trace file cannot be created\n", MilesTrace::environmentVariable(), trace);
    }
    return true;
}

void Miles::unloadLibrary()
{
    if (s_module)
    {
        if (s_api == &s_loadedTable || (s_api != nullptr && (s_api == s_traceTable || s_api == s_captureTable)))
            s_api = nullptr;
        if (s_traceTable != nullptr)
        {
            MilesTrace::end();
            s_traceTable = nullptr;
        }
        if (s_captureTable != nullptr)
        {
            s_captureTable = nullptr;
            MilesCapture::uninstall();                // completes the WAV file
        }
        FreeLibrary(s_module);
        s_module = nullptr;
    }
}

void *Miles::moduleHandle() { return s_module; }
const MilesApi *Miles::boundApi() { return s_module ? &s_loadedTable : nullptr; }
