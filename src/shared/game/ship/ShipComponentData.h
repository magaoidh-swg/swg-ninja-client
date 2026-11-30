// ShipComponentData.h -- the in-memory representation of one ship component's dynamic attributes (hit points, efficiency, mass, flags ...),
// the common base of the client's ShipComponentDataXxx classes.
//
//
// ShipObject / TangibleObject live in the client's object libraries: ShipComponentDataSource (client library) lists the ShipObject
// accessors that readDataFromShip needs, so a ShipObject (or an adapter around one) implements it; TangibleObject is
// only forward declared because the 2005 client's readDataFromComponent / writeDataToComponent never touch the component.
#ifndef SWG_SHARED_GAME_SHIP_SHIPCOMPONENTDATA_H
#define SWG_SHARED_GAME_SHIP_SHIPCOMPONENTDATA_H

#include "NetworkId.h"
#include "Unicode.h"

#include <string>
#include <utility>
#include <vector>

class ShipComponentDescriptor;
class ShipObject;
class TangibleObject;

// Interface of the ShipObject accessors readDataFromShip reads (declared in the client library: ShipComponentDataSource.h).
class ShipComponentDataSource;

class ShipComponentData
{
public:
    typedef std::pair<std::string, Unicode::String> AttributePair;
    typedef std::vector<AttributePair> AttributeVector;

    explicit ShipComponentData(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentData() = 0;

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship) = 0;
    virtual void writeDataToShip(int chassisSlot, ShipObject &ship) const = 0;
    virtual bool readDataFromComponent(const TangibleObject &component) = 0;
    virtual void writeDataToComponent(TangibleObject &component) const = 0;

    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

    const ShipComponentDescriptor &getDescriptor() const { return *m_descriptor; }

protected:
    const ShipComponentDescriptor *m_descriptor;                // +8
    const Unicode::String cm_slash;                             // +0xc
    const std::string cm_shipComponentCategory;                 // +0x18

public:
    float m_armorHitpointsCurrent;                              // +0x24
    float m_armorHitpointsMaximum;                              // +0x28
    float m_efficiencyGeneral;                                  // +0x2c
    float m_efficiencyEnergy;                                   // +0x30
    float m_energyMaintenanceRequirement;                       // +0x34
    float m_mass;                                               // +0x38
    float m_hitpointsCurrent;                                   // +0x3c
    float m_hitpointsMaximum;                                   // +0x40
    int m_flags;                                                // +0x44
    Unicode::String m_name;                                     // +0x48
    NetworkId m_creator;                                        // +0x58

private:
    ShipComponentData(const ShipComponentData &);
    ShipComponentData &operator=(const ShipComponentData &);
};

#endif
