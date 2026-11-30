// Sound3d.cpp -- see Sound3d.h.
#include "Sound3d.h"

#include "Audio.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"

namespace
{
    MemoryBlockManager *s_memoryBlockManager = nullptr;
    int                 s_maxAllocatedSoundCount = 0;
}

void Sound3d::install()
{
    s_memoryBlockManager = new MemoryBlockManager("Sound3d::install::m_memoryBlockManager", false, static_cast<int>(sizeof(Sound3d)), 128, 1, 0);
    ExitChain::add(&Sound3d::remove, "Sound3d::remove()");
}

void Sound3d::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

void *Sound3d::operator new(size_t)
{
    const int allocated = s_memoryBlockManager->getAllocatedCount();
    if (s_maxAllocatedSoundCount < allocated + 1)
        s_maxAllocatedSoundCount = allocated + 1;
    return s_memoryBlockManager->allocate(false);
}

void Sound3d::operator delete(void *pointer)
{
    s_memoryBlockManager->free(pointer);
}

int Sound3d::getCount() { return s_memoryBlockManager ? s_memoryBlockManager->getAllocatedCount() : 0; }
int Sound3d::getMaxCount() { return s_maxAllocatedSoundCount; }

Sound3d::Sound3d(const Sound3dTemplate *soundTemplate, const SoundId &soundId)
    : Sound2d(soundTemplate, soundId)
{
}

Sound3d::~Sound3d() {}   // Sound2d::~Sound2d

// push the (hardpoint adjusted) world position to the Miles 3D sample, then the 2D update
void Sound3d::alter(float deltaTime)
{
    Audio::setSamplePosition_w(m_sampleId, getPosition_w());
    Sound2d::alter(deltaTime);
}

bool Sound3d::is2d() const { return false; }
bool Sound3d::is3d() const { return true; }
