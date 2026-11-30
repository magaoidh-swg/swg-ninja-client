// NebulaManagerClient.h -- the client side of the space nebulas: the per scene ClientNebulas, the visible quad shells, the lightning, the ambient sounds, the camera shake and the
// server notifications (lightning hits, environmental damage).
//
#ifndef SWG_CLIENT_GAME_SPACEVISUALS_NEBULAMANAGERCLIENT_H
#define SWG_CLIENT_GAME_SPACEVISUALS_NEBULAMANAGERCLIENT_H

#include "Colors.h"
#include "NebulaHitData.h"
#include "Vector.h"
#include "WorldMessageTypes.h"

#include <cstdint>
#include <string>

class ClientNebula;
class ClientObject;
class NebulaShellShaderPrimitive;
class Object;

// NebulaLightningHitData / EnvironmentalHitData: src/shared/network/messages/world/NebulaHitData.h (one definition shared with spaceControl)

class NebulaManagerClient
{
public:
    static void install();
    static void render();
    static void loadScene(const std::string &sceneId);
    static void clear();
    static void update(float deltaTimeSecs);
    static const VectorArgb &getCurrentNebulaCameraHue() { return ms_currentNebulaCameraHue; }
    static void handlePlayerEnter(int id);
    static void handlePlayerExit(int id);
    static void enqueueLightning(const NebulaLightningData &nebulaLightningData);
    static void handleServerHit(const ClientObject &victim, const NebulaLightningHitData &nebulaLightningHitData);
    static void handleServerEnvironmentalDamage(const ClientObject &victim, const EnvironmentalHitData &environmentalHitData);
    static void updateClientNebulaData(const Vector &center, float range);
    static void generateShaderPrimitives();

    static const ClientNebula *getClientNebulaById(int id);
    static void handleEnqueuedLightningEvents();                            // private in the original
    static void generateTestLightningEvents(float elapsedTime);             // private in the original

    // the point one `radius` further from the origin along each axis (zero counts as the negative side)
    static Vector findVectorFarPoint(const Vector &v, float radius);

    class Config
    {
    public:
        static void setOrientedPercent(float f);
        static void setNumShells(int i);
        static void setRegenerate(bool b);
        static void setRandomSeedOffset(int i);
        static void setColorVariance(const VectorArgb &v);
        static void setQuadGenerationRadius(float f);
        static void setRenderNear(bool b);
        static void setRenderFar(bool b);
        static float getOrientedPercent();
        static int getNumShells();
        static bool getRegenerate();
        static int getRandomSeedOffset();
        static const VectorArgb &getColorVariance();      // inline in the original
        static float getQuadGenerationRadius();
        static bool getRenderNear();
        static bool getRenderFar();
    };

    // reconstruction access to the otherwise private state (unit tests and the differential harness)
    struct Diagnostics
    {
        static int getNumberOfClientNebulas();
        static int getNumberOfShells();                    // size of the shell map
        static int getNumberOfShellPrimitives();           // size of the primitive vector
        static const NebulaShellShaderPrimitive *getShellPrimitive(int index);
        static int getNumberOfLightnings();                // size of the lightning vector
        static const NebulaLightningData *getLightningData(int index);
        static Object *getLightningObject(int index);
        static int getNumberOfRecentlyHitObjects();
        static int getNumberOfNebulaSounds();
        static int getNumberOfLightningsSpawnedThisFrame();
        static int getPlayerEnteredNebulasCount();
        static int getShaderPrimitiveCount(bool farShell);
        static int getQuadCount(bool farShell);
        static Object *getNearObject();                    // watcher
        static Object *getFarObject();                     // watcher
        static void setShowNebulaExtents(bool value);      // DebugFlags ClientGame/NebulaManagerClient showNebulaExtents
        static void setLightningEnabled(bool value);       // lightningEnabled
        static bool getLightningEnabled();
        static void setMaxQuadsPerBuffer(int value);
        static int getMaxQuadsPerBuffer();
        static void remove();                              // also an ExitChain entry
    };

private:
    static void updateCameraHue();
    static const NebulaLightningData *findNebulaLightningData(uint16_t lightningId);

    static VectorArgb ms_currentNebulaCameraHue;
};

#endif
