// ShipTimer.h -- the sharedFoundation Timer (expire time + elapsed time) as used by ShipObject.
//
#ifndef SWG_CLIENT_GAME_SHIP_SHIPTIMER_H
#define SWG_CLIENT_GAME_SHIP_SHIPTIMER_H

class ShipTimer
{
public:
    ShipTimer() : expireTime(0.0f), time(0.0f) {}
    explicit ShipTimer(float seconds) : expireTime(seconds), time(0.0f) {}

    void setExpireTime(float seconds) { expireTime = seconds; }
    void extendExpireTime(float seconds) { expireTime += seconds; }
    void reset() { time = 0.0f; }
    void setElapsedTime(float seconds) { time = seconds; }

    bool updateNoReset(float elapsedTime)
    {
        time += elapsedTime;
        return time >= expireTime;
    }
    bool updateZero(float elapsedTime)
    {
        if (updateNoReset(elapsedTime))
        {
            reset();
            return true;
        }
        return false;
    }
    bool updateSubtract(float elapsedTime)
    {
        if (updateNoReset(elapsedTime))
        {
            time -= expireTime;
            return true;
        }
        return false;
    }

    bool isExpired() const { return time >= expireTime; }
    float getExpireTime() const { return expireTime; }
    float getElapsedTime() const { return time; }
    float getElapsedRatio() const { return expireTime != 0.0f ? time / expireTime : 0.0f; }
    float getRemainingRatio() const { return expireTime != 0.0f ? ((expireTime - time) / expireTime) : 0.0f; }
    float getExpirationOvershoot() const { return time - expireTime; }
    float getRemainingTime() const { return expireTime - time; }

private:
    float expireTime;   // +0
    float time;         // +4
};

#endif
