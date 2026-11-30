// the Array2d pools of ClientProceduralTerrainAppearance
// ClientTerrainArrayPools.h
//
#ifndef SWG_CLIENT_TERRAIN_CLIENTTERRAINARRAYPOOLS_H
#define SWG_CLIENT_TERRAIN_CLIENTTERRAINARRAYPOOLS_H

#include "ChunkData.h"

#include <mutex>
#include <vector>

class ClientTerrainArrayPools
{
public:
    enum PoolKind
    {
        PK_color,               // swg::terrain::PackedRgb
        PK_shader,              // swg::terrain::ShaderInfo
        PK_floraStatic,         // swg::terrain::FloraInfo (collidable / non collidable)
        PK_floraDynamic,        // swg::terrain::FloraInfo (dynamic near / far)
        PK_environment,         // swg::terrain::EnvironmentInfo
        PK_vector,              // swg::terrain::Vec3f
        PK_byte,                // uint8_t
        PK_COUNT
    };

    // install: with warmCache every list reserves room for 2048 pooled arrays; remove: garbageCollect, then not installed
    static void install(bool warmCache);
    static void remove();
    static bool isInstalled();
    // every pooled (unused) array is freed, the pools stay installed; Game's memory limit collection calls it
    static void garbageCollect();

    // the caller brackets all acquires of one chunk, like the original
    static void lock();
    static void unlock();

    template <class T> static swg::terrain::Array2d<T> *acquire(PoolKind kind, int width, int height);
    template <class T> static void release(PoolKind kind, swg::terrain::Array2d<T> *array);

    static int getPooledCount(PoolKind kind);
};

#endif
