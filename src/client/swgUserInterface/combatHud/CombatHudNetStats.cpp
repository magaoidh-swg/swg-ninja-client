// CombatHudNetStats.cpp -- see CombatHudNetStats.h.
#include "CombatHudNetStats.h"

#include "NetworkHandler.h"

namespace
{
    float s_timer = 0.0f;
    int s_recvUncompressedRate = 0;
    int s_recvCompressedRate = 0;
    int s_sendUncompressedRate = 0;
    int s_sendCompressedRate = 0;
    int s_previousRecvUncompressed = 0;
    int s_previousRecvCompressed = 0;
    int s_previousSendUncompressed = 0;
    int s_previousSendCompressed = 0;

    const CombatHud::NetStats::Source *s_source = nullptr;
    int s_updateCount = 0;                 // the frames that called update (not in the original: the integration check of the Game loop hook)

    int recvCompressed()   { return s_source ? s_source->recvCompressed()   : NetworkHandler::getRecvTotalCompressedByteCount(); }
    int recvUncompressed() { return s_source ? s_source->recvUncompressed() : NetworkHandler::getRecvTotalUncompressedByteCount(); }
    int sendCompressed()   { return s_source ? s_source->sendCompressed()   : NetworkHandler::getSendTotalCompressedByteCount(); }
    int sendUncompressed() { return s_source ? s_source->sendUncompressed() : NetworkHandler::getSendTotalUncompressedByteCount(); }

    // (current - previous) divided by the float timer, truncated: the x87 runs at 24 bit precision, so the quotient is a float
    int rate(int current, int previous)
    {
        const float quotient = static_cast<float>(current - previous) / s_timer;
        return static_cast<int>(quotient);
    }
}

void CombatHud::NetStats::update(float frameTime)
{
    ++s_updateCount;
    s_timer = s_timer + frameTime;
    if (!(s_timer > 1.0f))                                       // 1.0f is; the negated form returns for a NaN timer too, as the original compare does
        return;

    s_recvUncompressedRate = rate(recvUncompressed(), s_previousRecvUncompressed);
    s_previousRecvUncompressed = recvUncompressed();
    s_recvCompressedRate = rate(recvCompressed(), s_previousRecvCompressed);
    s_previousRecvCompressed = recvCompressed();
    s_sendUncompressedRate = rate(sendUncompressed(), s_previousSendUncompressed);
    s_previousSendUncompressed = sendUncompressed();
    s_sendCompressedRate = rate(sendCompressed(), s_previousSendCompressed);
    s_previousSendCompressed = sendCompressed();
    s_timer = 0.0f;
}

int CombatHud::NetStats::getRecvBytesPerSecond()
{
    return s_recvCompressedRate;
}

int CombatHud::NetStats::getSendBytesPerSecond()
{
    return s_sendCompressedRate;
}

int CombatHud::NetStats::getRecvUncompressedBytesPerSecond()
{
    return s_recvUncompressedRate;
}

int CombatHud::NetStats::getSendUncompressedBytesPerSecond()
{
    return s_sendUncompressedRate;
}

int CombatHud::NetStats::getUpdateCount()
{
    return s_updateCount;
}

void CombatHud::NetStats::setSource(const Source *source)
{
    s_source = source;
}

void CombatHud::NetStats::reset()
{
    s_timer = 0.0f;
    s_recvUncompressedRate = s_recvCompressedRate = s_sendUncompressedRate = s_sendCompressedRate = 0;
    s_previousRecvUncompressed = s_previousRecvCompressed = s_previousSendUncompressed = s_previousSendCompressed = 0;
    s_source = nullptr;
}
