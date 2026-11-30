// Bloom.h -- the glow post process: the 3D scene is rendered into a render target, shrunk to a quarter size texture, blurred in two passes
// (horizontal then vertical, a 16 tap gaussian per direction) and added back on top of the frame buffer.
#ifndef SWG_CLIENT_GAME_COMBATVISUALS_BLOOM_H
#define SWG_CLIENT_GAME_COMBATVISUALS_BLOOM_H

class ConfigFile;

class Bloom
{
public:
    static void install(const ConfigFile &config);
    static void remove();                                     // the exit chain entry
    static bool isSupported();
    static void setEnabled(bool enabled);
    static bool getEnabled();
    static bool isActive();                                   // the resources exist
    static void preSceneRender();
    static void postSceneRender();

    // pieces, public for the tests
    static void enable();
    static void disable();
    static void createResources();
    static void releaseResources();
    static void setBlurConstants(float dx, float dy);
    static float getStandardDeviation();
    static float getWeightMultiplier();
    static void  setParametersForTesting(float standardDeviation, float weightMultiplier);
};

#endif
