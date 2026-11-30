// LightningBolt.h -- one pre-generated random "bolt shape" of the lightning effect: 100 points of a random 3D curve (three random waveforms sampled at 100 percents).
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_LIGHTNINGBOLT_H
#define SWG_CLIENT_PARTICLE_RUNTIME_LIGHTNINGBOLT_H

#include "Vector.h"
#include "WaveForm.h"

class LightningBolt
{
public:
    friend struct ParticleTestAccess;

    LightningBolt();
    ~LightningBolt();

    static int getNumberOfPoints() { return 100; }
    static Vector getCurvePoint(const Vector &start, const Vector &end, float t, float arc);

    void randomize();
    static void randomizeWaveForm(WaveForm &waveForm, int pointCount);

    void setType(int type)
    {
        m_type = type;
        m_time = 0.0f;
    }
    void setField08(float value) { m_field08 = value; }
    void setPeriod(float value) { m_period = value; }
    const Vector &getPoint(int index) const;                                   // the index is clamped to the last point
    void calculatePercent();
    void alter(float deltaTime);

    float getTime() const { return m_time; }
    float getPercent() const { return m_percent; }
    int   getLoopCount() const { return m_loopCount; }

private:
    LightningBolt(const LightningBolt &);
    LightningBolt &operator=(const LightningBolt &);

    int      m_type;            // +0x00
    float    m_time;            // +0x04
    float    m_field08;         // +0x08
    float    m_period;          // +0x0c
    int      m_loopCount;       // +0x10
    float    m_percent;         // +0x14
    Vector   m_points[100];     // +0x18
    WaveForm m_waveX;           // +0x4c8
    WaveForm m_waveY;           // +0x4e0
    WaveForm m_waveZ;           // +0x4f8
};

#endif
