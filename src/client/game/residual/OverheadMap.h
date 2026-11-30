// OverheadMap.h -- clientGame OverheadMap: the radar / overhead map of the ground scene (state, zoom, client path, label placement).
//
#ifndef SWG_CLIENT_GAME_RESIDUAL_OVERHEADMAP_H
#define SWG_CLIENT_GAME_RESIDUAL_OVERHEADMAP_H

#include "IndexedTriangleList.h"
#include "Unicode.h"
#include "Vector.h"

#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CellProperty;

class OverheadMap
{
public:
    typedef std::vector<Vector> PointList;

    class Location
    {
    public:
        Location(const Vector &position_w, const Unicode::String &name) : m_position_w(position_w), m_name(name) {}
        const Vector &getPosition_w() const { return m_position_w; }
        const Unicode::String &getName() const { return m_name; }
    private:
        Vector m_position_w;
        Unicode::String m_name;
    };
    typedef std::vector<Location *> LocationList;
    typedef std::vector<CellProperty const *> CellPropertyList;

    enum ZoomSound { ZS_none, ZS_zoomIn, ZS_zoomOut };

    class Host
    {
    public:
        virtual ~Host() {}
        virtual void *createRadarCamera() = 0;                    // new ObjectListCamera(1)
        virtual void destroyRadarCamera(void *camera) = 0;        // deletes the camera
        virtual void requestEntries() = 0;                        // PlanetMapManagerClient::requestEntries
        virtual void playZoomSound(ZoomSound sound) = 0;          // CuiSoundManager::play of the zoom in / zoom out sound
        virtual void refreshLocationList(OverheadMap &map) = 0;
        // the whole map draw (the radar camera, the object lists, the cells, the way points, the names, the creatures).  A host without it logs UNIMPLEMENTED once.
        virtual void render(OverheadMap &map);
    };

    static void setHost(Host *host);
    static Host *getHost();

    OverheadMap();
    ~OverheadMap();

    bool getRenderMap() const { return m_renderMap; }
    void toggle();
    void zoom(bool in);
    void update(float elapsedTime);
    void render();                                                // through the host
    void setLastPlayerPosition_w(const Vector &position) { m_lastPlayerPosition_w = position; }   // stores the 2d player position before it refreshes the locations
    CellPropertyList &getRadarCellListForUpdate() { return *m_radarCellList; }                    // the interior branch of rebuilds it every frame
    const PointList &getClientPathList() const { return *m_clientPath; }
    void setClientPath(const PointList &clientPath);
    void clearClientPath();
    void avoidScreenOverlap(Vector &location) const;

    // additional accessors (not in the original)
    void *getRadarCamera() const { return m_radarCamera; }
    int getRadarZoomSetting() const { return m_radarZoomSetting; }
    float getNormalizedRadarZoom() const { return m_normalizedRadarZoom; }
    float getRadarZoom() const { return m_radarZoom; }
    const IndexedTriangleList *getCreatureIndexedTriangleList() const { return m_creatureIndexedTriangleList; }
    const IndexedTriangleList *getWaypointIndexedTriangleList() const { return m_waypointIndexedTriangleList; }
    const CellPropertyList &getRadarCellList() const { return *m_radarCellList; }
    const PointList &getClientPath() const { return *m_clientPath; }
    LocationList &getLocationList() { return *m_locationList; }
    const Vector &getLastPlayerPosition_w() const { return m_lastPlayerPosition_w; }
    float getTimer() const { return m_timer; }
    float getTimerMaximum() const { return m_timerMaximum; }
    const PointList &getScreenOverlapLocations() const { return *m_screenOverlapLocations; }
    void resetScreenOverlapLocations() const { m_screenOverlapLocations->clear(); }       // the (UNIMPLEMENTED) render empties the overlap list every frame
    static bool getAllowRotate();
    static void setAllowRotate(bool allow);

private:
    OverheadMap(const OverheadMap &);
    OverheadMap &operator=(const OverheadMap &);

    bool m_renderMap;                                             // +0x00
    void *m_radarCamera;                                          // +0x04
    int m_radarZoomSetting;                                       // +0x08
    float m_normalizedRadarZoom;                                  // +0x0c
    float m_radarZoom;                                            // +0x10
    IndexedTriangleList *m_creatureIndexedTriangleList;           // +0x14
    IndexedTriangleList *m_waypointIndexedTriangleList;           // +0x18
    CellPropertyList *m_radarCellList;                            // +0x1c
    PointList *m_clientPath;                                      // +0x20
    LocationList *m_locationList;                                 // +0x24
    Vector m_lastPlayerPosition_w;                                // +0x28
    float m_timerMaximum;                                         // +0x34
    float m_timer;                                                // +0x38
    PointList *m_screenOverlapLocations;                          // +0x3c
};

SWG_ORIGINAL_LAYOUT(sizeof(OverheadMap) == 0x40, "OverheadMap is 0x40 bytes (ctor)");

#endif
