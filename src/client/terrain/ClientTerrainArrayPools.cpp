// see ClientTerrainArrayPools.h
#include "ClientTerrainArrayPools.h"

#include <cstdlib>
#include <new>

using swg::terrain::Array2d;

namespace
{
    std::mutex                  s_lock;                         // CRITICAL_SECTION
    std::vector<void *>         s_pool[ClientTerrainArrayPools::PK_COUNT];
    bool                        s_installed;

    // an Array2d is {width, height, data}; the pool never looks at the element type, it only frees the data block
    struct RawArray2d
    {
        int   width;
        int   height;
        void *data;
    };

    template <class T> Array2d<T> *createArray(int width, int height)
    {
        // an empty Array2d (operator new(0xc), all zero) is grown to the request: the first branch of every
        // allocator ("if (width < w || height < h)") is always taken for a fresh object
        Array2d<T> *array = static_cast<Array2d<T> *>(::operator new(sizeof(Array2d<T>)));
        array->width = 0;
        array->height = 0;
        array->data = nullptr;
        array->width = width;
        array->height = height;
        const size_t count = static_cast<size_t>(width) * static_cast<size_t>(height);
        array->data = static_cast<T *>(::operator new(count * sizeof(T) ? count * sizeof(T) : 1));
        std::memset(array->data, 0, count * sizeof(T));         // every element default constructor of the pools zeroes the element
        return array;
    }

    template <class T> void destroyArray(Array2d<T> *array)
    {
        if (array)
        {
            ::operator delete(array->data);
            ::operator delete(array);
        }
    }
}

void ClientTerrainArrayPools::install(bool warmCache)
{
    s_installed = true;
    if (warmCache)
    {
        std::lock_guard<std::mutex> guard(s_lock);
        for (int i = 0; i < PK_COUNT; ++i)
            s_pool[i].reserve(2048);
    }
}

// runs garbageCollect, then clears the installed flag
void ClientTerrainArrayPools::remove()
{
    if (!s_installed)
        return;
    garbageCollect();
    s_installed = false;
}

// When the pools are installed, every pooled array of the seven free lists is destroyed and the lists are emptied under the pool lock
// (the vector erase keeps their capacity).  The arrays in use by live chunks are not in the lists and stay.  The pools stay installed.
// Game's memory limit collection calls it too.
void ClientTerrainArrayPools::garbageCollect()
{
    if (!s_installed)
        return;
    std::lock_guard<std::mutex> guard(s_lock);
    // every pooled array is destroyed with the element size of its pool
    static const size_t elementSize[PK_COUNT] = { 3, 3, 2, 2, 1, 12, 1 };
    for (int i = 0; i < PK_COUNT; ++i)
    {
        (void)elementSize[i];
        for (size_t j = 0; j < s_pool[i].size(); ++j)
        {
            RawArray2d *array = static_cast<RawArray2d *>(s_pool[i][j]);
            if (array)
            {
                ::operator delete(array->data);
                ::operator delete(array);
            }
        }
        s_pool[i].clear();
    }
}

bool ClientTerrainArrayPools::isInstalled() { return s_installed; }

void ClientTerrainArrayPools::lock() { s_lock.lock(); }
void ClientTerrainArrayPools::unlock() { s_lock.unlock(); }

template <class T> Array2d<T> *ClientTerrainArrayPools::acquire(PoolKind kind, int width, int height)
{
    std::vector<void *> &pool = s_pool[kind];
    if (!pool.empty())
    {
        // pops the last pooled array (no size check)
        Array2d<T> *array = static_cast<Array2d<T> *>(pool.back());
        pool.pop_back();
        return array;
    }
    return createArray<T>(width, height);
}

template <class T> void ClientTerrainArrayPools::release(PoolKind kind, Array2d<T> *array)
{
    if (!array)
        return;
    s_pool[kind].push_back(array);
}

int ClientTerrainArrayPools::getPooledCount(PoolKind kind) { return static_cast<int>(s_pool[kind].size()); }

template Array2d<swg::terrain::PackedRgb> *ClientTerrainArrayPools::acquire<swg::terrain::PackedRgb>(PoolKind, int, int);
template Array2d<swg::terrain::ShaderInfo> *ClientTerrainArrayPools::acquire<swg::terrain::ShaderInfo>(PoolKind, int, int);
template Array2d<swg::terrain::FloraInfo> *ClientTerrainArrayPools::acquire<swg::terrain::FloraInfo>(PoolKind, int, int);
template Array2d<swg::terrain::EnvironmentInfo> *ClientTerrainArrayPools::acquire<swg::terrain::EnvironmentInfo>(PoolKind, int, int);
template Array2d<swg::terrain::Vec3f> *ClientTerrainArrayPools::acquire<swg::terrain::Vec3f>(PoolKind, int, int);
template Array2d<uint8_t> *ClientTerrainArrayPools::acquire<uint8_t>(PoolKind, int, int);

template void ClientTerrainArrayPools::release<swg::terrain::PackedRgb>(PoolKind, Array2d<swg::terrain::PackedRgb> *);
template void ClientTerrainArrayPools::release<swg::terrain::ShaderInfo>(PoolKind, Array2d<swg::terrain::ShaderInfo> *);
template void ClientTerrainArrayPools::release<swg::terrain::FloraInfo>(PoolKind, Array2d<swg::terrain::FloraInfo> *);
template void ClientTerrainArrayPools::release<swg::terrain::EnvironmentInfo>(PoolKind, Array2d<swg::terrain::EnvironmentInfo> *);
template void ClientTerrainArrayPools::release<swg::terrain::Vec3f>(PoolKind, Array2d<swg::terrain::Vec3f> *);
template void ClientTerrainArrayPools::release<uint8_t>(PoolKind, Array2d<uint8_t> *);
