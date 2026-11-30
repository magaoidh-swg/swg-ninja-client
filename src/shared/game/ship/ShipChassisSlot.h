// ShipChassisSlot.h -- one component slot of a ship chassis: slot type, accepted compatibility strings, hit weight, targetable flag.
//
#ifndef SWG_SHARED_GAME_SHIP_SHIPCHASSISSLOT_H
#define SWG_SHARED_GAME_SHIP_SHIPCHASSISSLOT_H

#include "ShipChassisSlotType.h"
#include "Unicode.h"

#include <string>
#include <vector>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CrcString;
class ShipComponentDescriptor;

class ShipChassisSlot
{
public:
    typedef std::vector<CrcString *> CompatibilityVector;

    ShipChassisSlot();
    ShipChassisSlot(ShipChassisSlotType::Type slotType, const std::string &compatibilities, int hitWeight, bool targetable);
    ShipChassisSlot(const ShipChassisSlot &rhs);
    ShipChassisSlot &operator=(const ShipChassisSlot &rhs);
    ~ShipChassisSlot();

    ShipChassisSlotType::Type getSlotType() const { return m_slotType; }
    const CompatibilityVector &getCompatibilities() const { return *m_compatibilities; }
    std::string getCompatibilityString() const;
    Unicode::String getLocalizedSlotName() const;                                // "ship_slot_n" / "ship_slot_compatabilities_n"
    Unicode::String getLocalizedSlotDescription() const;                         // "ship_slot_d" / "ship_slot_compatabilities_d"
    std::string getMatchingCompatibilityString(const ShipComponentDescriptor &descriptor) const;

    bool canAcceptComponent(const ShipComponentDescriptor &descriptor) const;
    bool canAcceptComponentType(int shipComponentType) const;
    bool canAcceptCompatibility(const CrcString &compatibility) const;
    int getHitWeight() const { return m_hitWeight; }
    bool isTargetable() const { return m_targetable; }

    // editor use
    void setTargetable(bool targetable) { m_targetable = targetable; }
    void setHitWeight(int hitWeight) { m_hitWeight = hitWeight; }
    void setCompatibilities(const std::string &compatibilities);
    void removeCompatibility(const std::string &compat);
    void addCompatibility(const std::string &compat);

private:
    void unpackCompatibilities(const std::string &compatibilities);
    Unicode::String getLocalizedSlotInformation(const std::string &stringTableGeneral, const std::string &stringTableSpecific) const;
    void sortCompatibilities();

    ShipChassisSlotType::Type m_slotType;       // +0
    CompatibilityVector *m_compatibilities;     // +4
    int m_hitWeight;                            // +8
    bool m_targetable;                          // +0xc
};

SWG_ORIGINAL_LAYOUT(sizeof(ShipChassisSlot) == 0x10, "ShipChassisSlot is 0x10 bytes (vector element stride 0x10)");

#endif
