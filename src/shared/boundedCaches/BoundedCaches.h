// BoundedCaches.h -- [ClientImprovements] boundedCaches: the long session memory growth fix of the improved client.
//
//
// The switch: [ClientImprovements] enabled (default 1) and boundedCaches (default 1) of the client's ConfigFile.  enabled=0 or boundedCaches=0 is the v1.0 path,
// exactly the code of the faithful client.  Without a ConfigFile (unit tests that never install Game) the switch is off.
//
// What it changes: the default of [Direct3d9] dynamicIndexBufferSize, the size of the graphics plugin's one dynamic index buffer (in units of 512 indices; the
// plugin's own default 64 = 32768 indices = 64 KB).  The improved default is 1024 (524288 indices, 1 MB).  A value the configuration sets is kept.
// Why: the plugin appends to the dynamic index buffer with D3DLOCK_NOOVERWRITE and locks it with D3DLOCK_DISCARD when it is full.  32768 indices
// is exactly the largest batch of FullGeometrySkeletalAppearanceBatchRenderer (0x8000 indices), so every full batch of distant characters, a few times
// a frame, discards the buffer, and a display driver may commit more private memory outside the heaps at every discard and never give it back (megabytes a
// minute on the measured system).  Only the size changes: the same draws, the same indices, fewer discards.
#ifndef SWG_SHARED_BOUNDEDCACHES_BOUNDEDCACHES_H
#define SWG_SHARED_BOUNDEDCACHES_BOUNDEDCACHES_H

class ConfigFile;

namespace BoundedCaches
{
    // the plugin's default of [Direct3d9] dynamicIndexBufferSize and the improved one
    const int kOriginalDynamicIndexBufferSize = 64;
    const int kImprovedDynamicIndexBufferSize = 1024;

    // [ClientImprovements] enabled && boundedCaches of `config` (both default 1); null: false
    bool isEnabledIn(const ConfigFile *config);

    // the answer to the graphics plugin's ConfigFile::getKeyInt("Direct3d9", "dynamicIndexBufferSize", def): the configured value when there is one, else the
    // improved default when the switch is on in `config`, else `def` (the v1.0 answer)
    int dynamicIndexBufferSize(const ConfigFile *config, int def);
}

#endif
