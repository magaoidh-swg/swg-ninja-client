// Waypoint.h -- handle to a shared, reference-counted WaypointData (all handles with one network id see the same data and the same
// change notification).
//
#ifndef SWG_SHARED_GAME_PACKAGING_WAYPOINT_H
#define SWG_SHARED_GAME_PACKAGING_WAYPOINT_H

#include "WaypointData.h"

#include <string>

class Waypoint
{
public:
    enum
    {
        Invisible,
        Blue,
        Green,
        Orange,
        Yellow,
        Purple,
        White,
        Space,
        NumColors
    };

    typedef MessageDispatch::Transceiver<const Waypoint &, void *> ChangeNotification;
    typedef MessageDispatch::Transceiver<ChangeNotification &, void *> LoadNotification;

    Waypoint();
    Waypoint(const Waypoint &source);
    explicit Waypoint(const NetworkId &id);
    ~Waypoint();

    Waypoint &operator=(const Waypoint &rhs);
    bool operator!=(const Waypoint &rhs) const;

    static unsigned char getColorIdByName(const std::string &colorName);
    static const std::string &getColorNameById(unsigned char color);
    static Waypoint getWaypointById(const NetworkId &id);

    unsigned int getAppearanceNameCrc() const { return m_data->m_appearanceNameCrc; }
    ChangeNotification &getChangeNotification() { return *m_data->m_changeNotification; }
    LoadNotification &getLoadNotification() { return m_loadNotification; }
    const Location &getLocation() const { return m_data->m_location; }
    const Unicode::String &getName() const { return m_data->m_name; }
    const NetworkId &getNetworkId() const { return m_data->m_networkId; }
    unsigned char getColor() const { return m_data->m_color; }
    bool isActive() const { return m_data->m_active; }
    bool isValid() const { return m_data->m_networkId != NetworkId::cms_invalid; }
    bool isVisible() const { return m_data->m_color != Invisible; }
    const WaypointDataBase &getWaypointDataBase() const { return *m_data; }

    void set(const WaypointDataBase &wd);
    void setAppearanceNameCrc(unsigned int crc);
    void setLocation(const Location &location);
    void setName(const Unicode::String &name);
    void setColor(unsigned char color);
    void setActive(bool active);

    void releaseData(WaypointData *replacementData);            // private in the original; Archive::get(Waypoint &) reaches it through a friend

private:
    WaypointData *   m_data;
    LoadNotification m_loadNotification;
};

#endif
