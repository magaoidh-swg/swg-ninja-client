// NebulaHitData.h -- sharedNetworkMessages NebulaLightningHitData and EnvironmentalHitData: the payloads of the controller messages 0x3f8 (lightning hit) and
// 0x3f9 (environmental hit) that ShipController::handleMessage hands to NebulaManagerClient::handleServerHit
// handleServerEnvironmentalDamage.
//
#ifndef SWG_SHARED_NETWORK_MESSAGES_WORLD_NEBULAHITDATA_H
#define SWG_SHARED_NETWORK_MESSAGES_WORLD_NEBULAHITDATA_H

#include <cstdint>

struct NebulaLightningHitData
{
    uint16_t lightningId;
    int8_t side;    // 0: the front of the ship was hit
    float damage;
    NebulaLightningHitData() : lightningId(0), side(0), damage(0.0f) {}
    NebulaLightningHitData(uint16_t id, int8_t s, float d) : lightningId(id), side(s), damage(d) {}
};

struct EnvironmentalHitData
{
    int nebulaId;
    int8_t side;
    float damage;
    EnvironmentalHitData() : nebulaId(0), side(0), damage(0.0f) {}
    EnvironmentalHitData(int id, int8_t s, float d) : nebulaId(id), side(s), damage(d) {}
};

#endif
