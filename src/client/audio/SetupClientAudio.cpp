// SetupClientAudio.cpp -- see SetupClientAudio.h.
#include "SetupClientAudio.h"

#include "Audio.h"
#include "ConfigClientAudio.h"
#include "ExitChain.h"
#include "Sound2.h"
#include "Sound2d.h"
#include "Sound3d.h"
#include "SoundTemplateList.h"

void SetupClientAudio::install()
{
    ConfigClientAudio::install();
    Sound2::install();
    Sound2d::install();
    Sound3d::install();
    SoundTemplateList::install();
    Audio::install();
    ExitChain::add(&SetupClientAudio::remove, "SetupClientAudio::remove", 0, false);
}

void SetupClientAudio::remove()
{
    SoundTemplateList::remove();
    Audio::remove();
}
