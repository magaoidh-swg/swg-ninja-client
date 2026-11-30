// ShipComponentDataEngine.cpp -- see ShipComponentDataEngine.h.
#include "ShipComponentDataEngine.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

#include <cstdio>

namespace
{
    const float cs_pi = 3.14159274f;                    // 0x40490fdb, static float

    // printDebugString: fld 1.0; fdiv PI; ... fmul rate; fmul 180.0
    double radiansToDegreesForPrint(float radians)
    {
        const double oneOverPi = 1.0 / static_cast<double>(cs_pi);
        return (oneOverPi * static_cast<double>(radians)) * 180.0;
    }

    // getAttributes: fld 180.0; fdiv PI; fmul rate
    double radiansToDegreesForAttribute(float radians)
    {
        const double degreesPerRadian = 180.0 / static_cast<double>(cs_pi);
        return degreesPerRadian * static_cast<double>(radians);
    }
}

ShipComponentDataEngine::ShipComponentDataEngine(const ShipComponentDescriptor &shipComponentDescriptor)
    : ClientShipComponentData(shipComponentDescriptor),
      m_engineAccelerationRate(30.0f),
      m_engineDecelerationRate(30.0f),
      m_enginePitchAccelerationRate(cs_pi),
      m_engineYawAccelerationRate(cs_pi),
      m_engineRollAccelerationRate(cs_pi),
      m_enginePitchRateMaximum(cs_pi),
      m_engineYawRateMaximum(cs_pi),
      m_engineRollRateMaximum(cs_pi),
      m_engineSpeedMaximum(50.0f)
{
}

ShipComponentDataEngine::~ShipComponentDataEngine()
{
}

bool ShipComponentDataEngine::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    if (!ClientShipComponentData::readDataFromShip(chassisSlot, ship))
        return false;
    m_engineAccelerationRate = ship.getEngineAccelerationRate();
    m_engineDecelerationRate = ship.getEngineDecelerationRate();
    m_enginePitchAccelerationRate = ship.getEnginePitchAccelerationRate();
    m_engineYawAccelerationRate = ship.getEngineYawAccelerationRate();
    m_engineRollAccelerationRate = ship.getEngineRollAccelerationRate();
    m_enginePitchRateMaximum = ship.getEnginePitchRateMaximum();
    m_engineYawRateMaximum = ship.getEngineYawRateMaximum();
    m_engineRollRateMaximum = ship.getEngineRollRateMaximum();
    m_engineSpeedMaximum = ship.getEngineSpeedMaximum();
    return true;
}

void ShipComponentDataEngine::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ShipComponentData::printDebugString(result, padding);

    char buf[1024];
    const std::string nPad = Unicode::wideToNarrow(padding) + "   ";
    std::snprintf(buf, sizeof(buf),
                  "%sEngineAccelerationRate:  %f\n"
                  "%sEngineDecelerationRate:  %f\n"
                  "%sEnginePitchAccelerationRate:  %f\n"
                  "%sEngineYawAccelerationRate:  %f\n"
                  "%sEngineRollAccelerationRate:  %f\n"
                  "%sEnginePitchRateMaximum:  %f\n"
                  "%sEngineYawRateMaximum:  %f\n"
                  "%sEngineRollRateMaximum:  %f\n"
                  "%sEngineSpeedMaximum:  %f\n",
                  nPad.c_str(), static_cast<double>(m_engineAccelerationRate),
                  nPad.c_str(), static_cast<double>(m_engineDecelerationRate),
                  nPad.c_str(), radiansToDegreesForPrint(m_enginePitchAccelerationRate),
                  nPad.c_str(), radiansToDegreesForPrint(m_engineYawAccelerationRate),
                  nPad.c_str(), radiansToDegreesForPrint(m_engineRollAccelerationRate),
                  nPad.c_str(), radiansToDegreesForPrint(m_enginePitchRateMaximum),
                  nPad.c_str(), radiansToDegreesForPrint(m_engineYawRateMaximum),
                  nPad.c_str(), radiansToDegreesForPrint(m_engineRollRateMaximum),
                  nPad.c_str(), static_cast<double>(m_engineSpeedMaximum));
    result += Unicode::narrowToWide(buf);
}

void ShipComponentDataEngine::getAttributes(AttributeVector &data) const
{
    ClientShipComponentData::getAttributes(data);

    char buffer[128];
    Unicode::String attrib;

    std::snprintf(buffer, sizeof(buffer), "%.1f", radiansToDegreesForAttribute(m_enginePitchRateMaximum));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::engine_pitch_rate_maximum, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.1f", radiansToDegreesForAttribute(m_engineYawRateMaximum));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::engine_yaw_rate_maximum, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.1f", radiansToDegreesForAttribute(m_engineRollRateMaximum));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::engine_roll_rate_maximum, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_engineSpeedMaximum));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::engine_speed_maximum, attrib));
}
