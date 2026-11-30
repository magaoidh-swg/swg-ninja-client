// ShipChassis.h -- one row of datatables/space/ship_chassis.iff: a ship hull with its component slots.
//
#ifndef SWG_SHARED_GAME_SHIP_SHIPCHASSIS_H
#define SWG_SHARED_GAME_SHIP_SHIPCHASSIS_H

#include "CrcStrings.h"
#include "ShipChassisSlotType.h"

#include <cstdint>
#include <string>
#include <vector>

class ShipChassisSlot;

class ShipChassis
{
public:
    typedef std::vector<ShipChassisSlot> SlotVector;
    typedef std::vector<int> IntVector;
    typedef std::vector<std::string> StringVector;
    typedef std::vector<PersistentCrcString *> PersistentCrcStringVector;

    static void install();
    static void remove();
    static void load();
    static bool save(const std::string &filename);
    static void setUseWritableChassis(bool onlyUseThisForTools);

    static const PersistentCrcStringVector &getShipChassisCrcVector();
    static StringVector &getSortedNameList(StringVector &chassisNames);
    static const char *getFilename();

    static const ShipChassis *findShipChassisByName(const CrcString &chassisName);
    static const ShipChassis *findShipChassisByCrc(uint32_t chassisCrc);
    static bool isSlotTargetable(uint32_t chassisCrc, ShipChassisSlotType::Type shipChassisSlotType);
    static ShipChassisSlotType::Type getPreviousTargetableSlot(uint32_t chassisCrc, ShipChassisSlotType::Type currentlyTargetedSlotType);
    static ShipChassisSlotType::Type getNextTargetableSlot(uint32_t chassisCrc, ShipChassisSlotType::Type currentlyTargetedSlotType);

    const CrcString &getName() const { return m_name; }
    uint32_t getCrc() const { return m_name.getCrc(); }

    const SlotVector &getSlots() const { return *m_slots; }
    const ShipChassisSlot *getSlot(ShipChassisSlotType::Type shipChassisSlotType) const;
    ShipChassisSlotType::Type getSlotPowerPriority(int slotIndex) const;
    const std::string &getFlyBySound() const { return m_flybySound; }
    void setFlyBySound(const std::string &flyBySound) { m_flybySound = flyBySound; }       // non-virtual direct assignment used by load()
    bool isSlotTargetable(int chassisSlotType) const;
    ShipChassisSlotType::Type getPreviousTargetableSlot(ShipChassisSlotType::Type currentlyTargetedSlotType) const;
    ShipChassisSlotType::Type getNextTargetableSlot(ShipChassisSlotType::Type currentlyTargetedSlotType) const;
    float getWingOpenSpeedFactor() const { return m_wingOpenSpeedFactor; }
    const std::string &getHitSoundGroup() const { return m_hitSoundGroup; }

protected:
    ShipChassis();
    ShipChassis(const ShipChassis &rhs);
    virtual ~ShipChassis();

    virtual bool setName(const CrcString &name);
    virtual void addSlot(const ShipChassisSlot &slot);
    virtual void setSlotTargetable(int chassisSlotType, bool targetable);
    virtual void removeSlot(int chassisSlotType);
    virtual void setFlybySound(const std::string &flybySound);
    ShipChassisSlot *getSlot(ShipChassisSlotType::Type shipChassisSlotType);
    virtual bool addChassis(bool doSort);
    virtual bool removeChassis();
    virtual void setWingOpenSpeedFactor(float wingOpenSpeedFactor);
    virtual void setHitSoundGroup(const std::string &hitSoundGroup);

private:
    ShipChassis &operator=(const ShipChassis &);

    PersistentCrcString m_name;                 // +4
    SlotVector *m_slots;                        // +0x14
    IntVector *m_targetableSlots;               // +0x18
    std::string m_flybySound;                   // +0x1c
    float m_wingOpenSpeedFactor;                // +0x28
    std::string m_hitSoundGroup;                // +0x2c
};

#endif
