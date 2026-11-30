// Sound3d.h -- a positional sound played through a Miles 3D sample.
#ifndef SWG_CLIENT_AUDIO_SOUND3D_H
#define SWG_CLIENT_AUDIO_SOUND3D_H

#include "Sound2d.h"
#include "Sound3dTemplate.h"

class Sound3d : public Sound2d
{
public:
    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void operator delete(void *pointer);
    static int  getCount();
    static int  getMaxCount();

    Sound3d(const Sound3dTemplate *soundTemplate, const SoundId &soundId);
    virtual ~Sound3d();

    virtual void alter(float deltaTime);   // set the 3D position of the sample, then Sound2d::alter
    virtual bool is2d() const;
    virtual bool is3d() const;
};

#endif
