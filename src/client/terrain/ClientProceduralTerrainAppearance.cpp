// the static part of ClientProceduralTerrainAppearance; the appearance
// object itself is in src/client/terrain/appearance
#include "ClientProceduralTerrainAppearance.h"

#include "ConfigClientTerrain.h"
#include "ExitChain.h"
#include "LocalMachineOptionManager.h"
#include "Object.h"

namespace
{
    // data (initialised to 1 in the exe): renderTerrain, b5 staticNonCollidableFloraEnabled, b6 dynamicFarFloraEnabled, b7 dynamicNearFloraEnabled
    bool  s_renderTerrain = true;
    bool  s_staticNonCollidableFloraEnabled = true;
    bool  s_dynamicFarFloraEnabled = true;
    bool  s_dynamicNearFloraEnabled = true;
    float s_detailLevelFloraValue1 = 1.0f;
    // .bss
    float s_staticNonCollidableFloraDistance;
    float s_dynamicNearFloraDistance;
    float s_dynamicFarFloraDistance;
    float s_detailLevelFloraValue0;
    const Object *s_player;
    Vector s_lastCameraPosition;
    bool  s_multiThreadedCopy;
    bool  s_debugFlag91;
    bool  s_debugFlag92;
    bool  s_debugFlag81;
    bool  s_showShaderPassability;
    int   s_systemMemoryMegabytes = 0x7fffffff;     // MemoryManager limit: the figure given to install; unlimited until then
    ClientProceduralTerrainAppearance::ShadowBlobFunction s_shadowBlobFunction = nullptr;
    ClientProceduralTerrainAppearance::RenderShadowBlobsFunction s_renderShadowBlobsFunction = nullptr;   // injected

    const ClientProceduralTerrainAppearance::RegisteredOption s_options[5] =
    {
        { "ClientTerrain", "staticNonCollidableFloraEnabled", 'b' },
        { "ClientTerrain", "staticNonCollidableFloraDistance", 'f' },
        { "ClientTerrain", "dynamicFarFloraEnabled", 'b' },
        { "ClientTerrain", "dynamicNearFloraEnabled", 'b' },
        { "ClientTerrain", "dynamicNearFloraDistance", 'f' },
    };
}

void ClientProceduralTerrainAppearance::install(int systemMemoryMegabytes)
{
    s_systemMemoryMegabytes = systemMemoryMegabytes;
    s_multiThreadedCopy = ConfigClientTerrain::getTerrainMultiThreaded();
    if (systemMemoryMegabytes < 750)
    {
        if (systemMemoryMegabytes < 563)
        {
            if (systemMemoryMegabytes < 376)
            {
                if (systemMemoryMegabytes < 263)
                {
                    s_detailLevelFloraValue0 = 4.0f;            // 0x40800000
                    s_detailLevelFloraValue1 = 2.0f;            // 0x40000000
                }
                else
                {
                    s_detailLevelFloraValue0 = 8.0f;            // 0x41000000
                    s_detailLevelFloraValue1 = 3.0f;            // 0x40400000
                }
            }
            else
            {
                s_detailLevelFloraValue0 = 12.0f;               // 0x41400000
                s_detailLevelFloraValue1 = 4.0f;                // 0x40800000
            }
        }
        else
        {
            s_detailLevelFloraValue0 = 16.0f;                   // 0x41800000
            s_detailLevelFloraValue1 = 5.0f;                    // 0x40a00000
        }
    }
    else
    {
        s_detailLevelFloraValue0 = 20.0f;                       // 0x41a00000
        s_detailLevelFloraValue1 = 6.0f;                        // 0x40c00000
    }
    s_staticNonCollidableFloraEnabled = ConfigClientTerrain::getStaticNonCollidableFloraEnabled();
    s_staticNonCollidableFloraDistance = ConfigClientTerrain::getStaticNonCollidableFloraDistance();
    s_dynamicNearFloraEnabled = ConfigClientTerrain::getDynamicNearFloraEnabled();
    s_dynamicNearFloraDistance = ConfigClientTerrain::getDynamicNearFloraDistance();
    s_dynamicFarFloraEnabled = ConfigClientTerrain::getDynamicFarFloraEnabled();
    LocalMachineOptionManager::registerOption(s_staticNonCollidableFloraEnabled, s_options[0].section, s_options[0].key);
    LocalMachineOptionManager::registerOption(s_staticNonCollidableFloraDistance, s_options[1].section, s_options[1].key);
    LocalMachineOptionManager::registerOption(s_dynamicFarFloraEnabled, s_options[2].section, s_options[2].key);
    LocalMachineOptionManager::registerOption(s_dynamicNearFloraEnabled, s_options[3].section, s_options[3].key);
    LocalMachineOptionManager::registerOption(s_dynamicNearFloraDistance, s_options[4].section, s_options[4].key);
    ExitChain::add(&ClientProceduralTerrainAppearance::remove, "ClientProceduralTerrainAppearance::remove", 0, false);
}

void ClientProceduralTerrainAppearance::remove() {}

const ClientProceduralTerrainAppearance::RegisteredOption *ClientProceduralTerrainAppearance::getRegisteredOptions(int &count)
{
    count = 5;
    return s_options;
}

void ClientProceduralTerrainAppearance::setRenderTerrain(bool enable) { s_renderTerrain = enable; }
bool ClientProceduralTerrainAppearance::getRenderTerrain() { return s_renderTerrain; }
void ClientProceduralTerrainAppearance::setDynamicNearFloraEnabled(bool enable) { s_dynamicNearFloraEnabled = enable; }
bool ClientProceduralTerrainAppearance::getDynamicNearFloraEnabled() { return s_dynamicNearFloraEnabled; }
void ClientProceduralTerrainAppearance::setDynamicNearFloraDistance(float distance) { s_dynamicNearFloraDistance = distance; }
float ClientProceduralTerrainAppearance::getDynamicNearFloraDistance() { return s_dynamicNearFloraDistance; }
void ClientProceduralTerrainAppearance::setDynamicFarFloraEnabled(bool enable) { s_dynamicFarFloraEnabled = enable; }
bool ClientProceduralTerrainAppearance::getDynamicFarFloraEnabled() { return s_dynamicFarFloraEnabled; }
void ClientProceduralTerrainAppearance::setStaticNonCollidableFloraEnabled(bool enable) { s_staticNonCollidableFloraEnabled = enable; }
bool ClientProceduralTerrainAppearance::getStaticNonCollidableFloraEnabled() { return s_staticNonCollidableFloraEnabled; }
void ClientProceduralTerrainAppearance::setStaticNonCollidableFloraDistance(float distance) { s_staticNonCollidableFloraDistance = distance; }
float ClientProceduralTerrainAppearance::getStaticNonCollidableFloraDistance() { return s_staticNonCollidableFloraDistance; }
const bool &ClientProceduralTerrainAppearance::getStaticNonCollidableFloraEnabledReference() { return s_staticNonCollidableFloraEnabled; }
const bool &ClientProceduralTerrainAppearance::getDynamicFarFloraEnabledReference() { return s_dynamicFarFloraEnabled; }
const bool &ClientProceduralTerrainAppearance::getDynamicNearFloraEnabledReference() { return s_dynamicNearFloraEnabled; }
const float &ClientProceduralTerrainAppearance::getStaticNonCollidableFloraDistanceReference() { return s_staticNonCollidableFloraDistance; }
const float &ClientProceduralTerrainAppearance::getDynamicFarFloraDistanceReference() { return s_dynamicFarFloraDistance; }
const float &ClientProceduralTerrainAppearance::getDynamicNearFloraDistanceReference() { return s_dynamicNearFloraDistance; }
void ClientProceduralTerrainAppearance::setDynamicFarFloraDistance(float distance) { s_dynamicFarFloraDistance = distance; }
float ClientProceduralTerrainAppearance::getDetailLevelFloraValue0() { return s_detailLevelFloraValue0; }
float ClientProceduralTerrainAppearance::getDetailLevelFloraValue1() { return s_detailLevelFloraValue1; }
void ClientProceduralTerrainAppearance::setPlayerObject(const Object *player) { s_player = player; }
const Object *ClientProceduralTerrainAppearance::getPlayerObject() { return s_player; }

void ClientProceduralTerrainAppearance::setLastCameraPosition(const Vector &position) { s_lastCameraPosition = position; }
const Vector &ClientProceduralTerrainAppearance::getLastCameraPosition() { return s_lastCameraPosition; }
void ClientProceduralTerrainAppearance::setMultiThreadedCopy(bool enable) { s_multiThreadedCopy = enable; }
bool ClientProceduralTerrainAppearance::getMultiThreadedCopy() { return s_multiThreadedCopy; }
void ClientProceduralTerrainAppearance::setDebugFlag91(bool enable) { s_debugFlag91 = enable; }
void ClientProceduralTerrainAppearance::setDebugFlag92(bool enable) { s_debugFlag92 = enable; }
void ClientProceduralTerrainAppearance::setDebugFlag81(bool enable) { s_debugFlag81 = enable; }
int ClientProceduralTerrainAppearance::getSystemMemoryMegabytes() { return s_systemMemoryMegabytes; }
bool ClientProceduralTerrainAppearance::getDebugFlag81() { return s_debugFlag81; }
void ClientProceduralTerrainAppearance::setShadowBlobFunction(ShadowBlobFunction function) { s_shadowBlobFunction = function; }
ClientProceduralTerrainAppearance::ShadowBlobFunction ClientProceduralTerrainAppearance::getShadowBlobFunction() { return s_shadowBlobFunction; }
void ClientProceduralTerrainAppearance::setRenderShadowBlobsFunction(RenderShadowBlobsFunction function) { s_renderShadowBlobsFunction = function; }
ClientProceduralTerrainAppearance::RenderShadowBlobsFunction ClientProceduralTerrainAppearance::getRenderShadowBlobsFunction() { return s_renderShadowBlobsFunction; }
void ClientProceduralTerrainAppearance::setShowShaderPassability(bool enable) { s_showShaderPassability = enable; }
bool ClientProceduralTerrainAppearance::getShowShaderPassability() { return s_showShaderPassability; }

// Graphics::getShaderCapability > 0x100 and the 'DOT3' shader capability gate and more than 374 megabytes
bool ClientProceduralTerrainAppearance::isDot3Enabled(bool dot3Supported, int shaderCapability, int systemMemoryMegabytes)
{
    return dot3Supported && shaderCapability >= 0x101 && systemMemoryMegabytes >= 375;
}
