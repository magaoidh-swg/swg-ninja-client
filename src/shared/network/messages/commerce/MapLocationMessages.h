// MapLocationMessages.h -- planetary map location messages (sharedNetworkMessages).
//
//
//   AddMapLocationMessage  vtable  build ctor  unpack ctor
//        std::string planetName +0x38, NetworkId locationId +0x48, Unicode locationName +0x58, f32 x +0x68, f32 y +0x70,
//        u8 category +0x78, u8 subCategory +0x80.
//   GetMapLocationsMessage  vtable  build  unpack
//        std::string planetName +0x38, i32 cacheVersionStatic +0x48, i32 cacheVersionDynamic +0x50, i32 cacheVersionPersist +0x58.
//   GetMapLocationsResponseMessage  vtable  build  unpack
//        std::string planetName +0x38, AutoArray<MapLocation> static +0x48, dynamic +0x58, persist +0x68, i32 versionStatic
//        +0x78, i32 versionDynamic +0x80, i32 versionPersist +0x88.
#ifndef SWG_NETWORK_MESSAGES_COMMERCE_MAPLOCATIONMESSAGES_H
#define SWG_NETWORK_MESSAGES_COMMERCE_MAPLOCATIONMESSAGES_H

#include "CommerceTypes.h"

class AddMapLocationMessage : public GameNetworkMessage
{
public:
    AddMapLocationMessage(const std::string &planetName, int64_t locationId, const std::u16string &locationName, float x, float y,
                          uint8_t category, uint8_t subCategory)
        : GameNetworkMessage("AddMapLocationMessage"), m_planetName(planetName), m_locationId(locationId), m_locationName(locationName),
          m_locationX(x), m_locationY(y), m_category(category), m_subCategory(subCategory)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(AddMapLocationMessage, "AddMapLocationMessage")
    const std::string &getPlanetName() const { return m_planetName.get(); }
    int64_t getLocationId() const { return m_locationId.get(); }
    const std::u16string &getLocationName() const { return m_locationName.get(); }
    float getLocationX() const { return m_locationX.get(); }
    float getLocationY() const { return m_locationY.get(); }
    uint8_t getCategory() const { return m_category.get(); }
    uint8_t getSubCategory() const { return m_subCategory.get(); }

private:
    void init()
    {
        addVariable(m_planetName);
        addVariable(m_locationId);
        addVariable(m_locationName);
        addVariable(m_locationX);
        addVariable(m_locationY);
        addVariable(m_category);
        addVariable(m_subCategory);
    }
    Archive::AutoVariable<std::string> m_planetName;
    Archive::AutoVariable<int64_t> m_locationId;
    Archive::AutoVariable<std::u16string> m_locationName;
    Archive::AutoVariable<float> m_locationX, m_locationY;
    Archive::AutoVariable<uint8_t> m_category, m_subCategory;
};

class GetMapLocationsMessage : public GameNetworkMessage
{
public:
    GetMapLocationsMessage(const std::string &planetName, int32_t cacheVersionStatic, int32_t cacheVersionDynamic, int32_t cacheVersionPersist)
        : GameNetworkMessage("GetMapLocationsMessage"), m_planetName(planetName), m_cacheVersionStatic(cacheVersionStatic),
          m_cacheVersionDynamic(cacheVersionDynamic), m_cacheVersionPersist(cacheVersionPersist)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(GetMapLocationsMessage, "GetMapLocationsMessage")
    const std::string &getPlanetName() const { return m_planetName.get(); }
    int32_t getCacheVersionStatic() const { return m_cacheVersionStatic.get(); }
    int32_t getCacheVersionDynamic() const { return m_cacheVersionDynamic.get(); }
    int32_t getCacheVersionPersist() const { return m_cacheVersionPersist.get(); }

private:
    void init()
    {
        addVariable(m_planetName);
        addVariable(m_cacheVersionStatic);
        addVariable(m_cacheVersionDynamic);
        addVariable(m_cacheVersionPersist);
    }
    Archive::AutoVariable<std::string> m_planetName;
    Archive::AutoVariable<int32_t> m_cacheVersionStatic, m_cacheVersionDynamic, m_cacheVersionPersist;
};

class GetMapLocationsResponseMessage : public GameNetworkMessage
{
public:
    typedef std::vector<NetMapLocation> MapLocationVector;
    GetMapLocationsResponseMessage(const std::string &planetName, const MapLocationVector &locStatic, const MapLocationVector &locDynamic,
                                   const MapLocationVector &locPersist, int32_t versionStatic, int32_t versionDynamic, int32_t versionPersist)
        : GameNetworkMessage("GetMapLocationsResponseMessage"), m_planetName(planetName), m_mapLocationsStatic(locStatic),
          m_mapLocationsDynamic(locDynamic), m_mapLocationsPersist(locPersist), m_versionStatic(versionStatic),
          m_versionDynamic(versionDynamic), m_versionPersist(versionPersist)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(GetMapLocationsResponseMessage, "GetMapLocationsResponseMessage")
    const std::string &getPlanetName() const { return m_planetName.get(); }
    const MapLocationVector &getMapLocationsStatic() const { return m_mapLocationsStatic.get(); }
    const MapLocationVector &getMapLocationsDynamic() const { return m_mapLocationsDynamic.get(); }
    const MapLocationVector &getMapLocationsPersist() const { return m_mapLocationsPersist.get(); }
    int32_t getVersionStatic() const { return m_versionStatic.get(); }
    int32_t getVersionDynamic() const { return m_versionDynamic.get(); }
    int32_t getVersionPersist() const { return m_versionPersist.get(); }

private:
    void init()
    {
        addVariable(m_planetName);
        addVariable(m_mapLocationsStatic);
        addVariable(m_mapLocationsDynamic);
        addVariable(m_mapLocationsPersist);
        addVariable(m_versionStatic);
        addVariable(m_versionDynamic);
        addVariable(m_versionPersist);
    }
    Archive::AutoVariable<std::string> m_planetName;
    Archive::AutoArray<NetMapLocation> m_mapLocationsStatic, m_mapLocationsDynamic, m_mapLocationsPersist;
    Archive::AutoVariable<int32_t> m_versionStatic, m_versionDynamic, m_versionPersist;
};

#endif
