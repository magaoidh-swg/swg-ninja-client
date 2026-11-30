// CuiPoiManager.h -- the points of interest of datatables/clientpoi/clientpoi.iff as client waypoints.
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUIPOIMANAGER_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUIPOIMANAGER_H

#include "StringId.h"
#include "Unicode.h"
#include "Vector.h"

#include <string>
#include <vector>

class ClientWaypointObject;

class CuiPoiManager
{
public:
    class Host
    {
    public:
        virtual ~Host() {}
        // ClientWaypointObject::createClientWaypoint; NULL when the waypoint cannot be created
        virtual ClientWaypointObject *createClientWaypoint(const Unicode::String &name, const std::string &planet, const Vector &location, const std::string &color,
                                                            bool isGroupWaypoint, const char *appearance, bool isPoi) = 0;
        virtual void setDescription(ClientWaypointObject &waypoint, const StringId &description) = 0;
        virtual bool getFatalOnBadPoiEntry() = 0;
        virtual void destroyWaypoint(ClientWaypointObject *waypoint) = 0;                              // (**vtable)(1): the virtual deleting destructor
    };

    static void setHost(Host *host);
    static Host *getHost();

    static void install();
    static void remove();
    static bool isInstalled();
    static const std::vector<ClientWaypointObject *> &getData();

    static bool isLoadedForTest();
    static bool getFatalOnBadPoiEntryForTest();

    static const char *getTableName();                              // s_datatables_clientpoi_clientpoi_i_018A8350

private:
    static void clearData();
    static void loadData();
};

#endif
