// LightningManager.h -- the shared pool of 50 random LightningBolt shapes that every LightningAppearance picks its bolt shapes from.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_LIGHTNINGMANAGER_H
#define SWG_CLIENT_PARTICLE_RUNTIME_LIGHTNINGMANAGER_H

class LightningBolt;

class LightningManager
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static void alter(float deltaTime);
    static int  getBoltCount();
    static const LightningBolt *getBolt(int index);
};

#endif
