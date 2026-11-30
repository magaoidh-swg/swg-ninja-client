// ConfigClientAudio.h -- [ClientAudio] configuration read once at startup.
#ifndef SWG_CLIENT_AUDIO_CONFIGCLIENTAUDIO_H
#define SWG_CLIENT_AUDIO_CONFIGCLIENTAUDIO_H

class ConfigClientAudio
{
public:
    static void install();
    static void remove();

    static int   getMaxCached2dSampleSize();
    static float getObstruction();
    static float getOcclusion();
};

#endif
