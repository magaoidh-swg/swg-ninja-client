// GameLight.h -- a point light that can flicker between two colours / ranges and follow the time of day, plus the light chunk reader.
//
#ifndef SWG_CLIENT_GAME_CLIENTDATAFILE_GAMELIGHT_H
#define SWG_CLIENT_GAME_CLIENTDATAFILE_GAMELIGHT_H

#include "Colors.h"
#include "Light.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;

#pragma pack(push, 4)
class GameLight : public Light
{
public:
    GameLight();
    virtual ~GameLight();

    virtual float alter(float elapsedTime);

    void setFlicker(bool flicker) { m_flicker = flicker; }
    void setColor(const VectorArgb &newMinColor, const VectorArgb &newMaxColor) { m_minColor = newMinColor; m_maxColor = newMaxColor; }
    void setFlickerRange(float newMinRange, float newMaxRange) { m_minRange = newMinRange; m_maxRange = newMaxRange; }
    void setTime(float newMinTime, float newMaxTime) { m_minTime = newMinTime; m_maxTime = newMaxTime; }
    void setDayNightAware(bool dayNightAware) { m_dayNightAware = dayNightAware; }

    bool getFlicker() const { return m_flicker; }
    bool getDayNightAware() const { return m_dayNightAware; }
    const VectorArgb &getMinColor() const { return m_minColor; }
    const VectorArgb &getMaxColor() const { return m_maxColor; }
    float getMinRange() const { return m_minRange; }
    float getMaxRange() const { return m_maxRange; }
    float getMinTime() const { return m_minTime; }
    float getMaxTime() const { return m_maxTime; }
    float getTimerExpireTime() const { return m_timerExpireTime; }
    float getTimerTime() const { return m_timerTime; }

    // may create either a GameLight or a Light; NULL (nothing consumed) for an unknown chunk
    static Light *createLight(Iff &iff);
    static void setNight(bool night);
    static bool getNight();

    // field offsets (the binary's, for the layout checks and the differential tests)
    static const int OffsetMinColor = 0x128;
    static const int OffsetMaxColor = 0x138;
    static const int OffsetMinRange = 0x148;
    static const int OffsetMaxRange = 0x14c;
    static const int OffsetMinTime = 0x150;
    static const int OffsetMaxTime = 0x154;
    static const int OffsetTimerExpireTime = 0x158;
    static const int OffsetTimerTime = 0x15c;
    static const int OffsetFlicker = 0x160;
    static const int OffsetDayNightAware = 0x161;
    static void verifyLayout();

private:
    GameLight(const GameLight &);
    GameLight &operator=(const GameLight &);

    VectorArgb m_minColor;          // +0x128
    VectorArgb m_maxColor;          // +0x138
    float m_minRange;               // +0x148
    float m_maxRange;               // +0x14c
    float m_minTime;                // +0x150
    float m_maxTime;                // +0x154
    float m_timerExpireTime;        // +0x158
    float m_timerTime;              // +0x15c
    bool m_flicker;                 // +0x160
    bool m_dayNightAware;           // +0x161
    unsigned char m_reserved162[6]; // 0x162..0x167: never written or read, but the allocation is 0x168 bytes (operator new(0x168))
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(GameLight) == 0x168, "GameLight is 0x168 bytes (allocation)");

#endif
