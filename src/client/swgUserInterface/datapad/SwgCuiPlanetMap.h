// SwgCuiPlanetMap.h -- the planet map: the picture of the current planet (a page of "pageMaps" named after the scene id), a zoom slider, the locations of
// PlanetMapManagerClient as markers by category (cities, shuttleports, ... and the player's waypoints and points of interest), a tree of the locations by category,
// the position of the player, and a context menu that creates, renames, activates and destroys waypoints.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UIPage * "pagePlanet" | +0x8c UISliderbar * "sliderZoom" | +0x90/+0x94 int (0xc00, 0xc00: the size of the
//   map at full zoom) | +0x98/+0x9c int (the scroll location last seen) | +0xa0/+0xa4 float (the fraction of the extent at the centre of the page) | +0xa8/+0xac int | +0xb0 bool
//   (scrolling to the target) | +0xb1 bool (resized) | +0xb4/+0xb8 int (offset of the target from the centre) | +0xbc/+0xc0/+0xc4 UICheckbox * "checkShowCities" / "checkShowWaypoints"
//   / "checkShowNames" | +0xc8 UITreeView * "treeLocations" | +0xcc UIWidget * "iconHere" | +0xd0/+0xd4 float (the size of the planet in metres, 16384) | +0xd8 UIButton *
//   "buttonSampleGeneric" | +0xdc UIText * "textSample" | +0xe0 UIPage * "pageMarkers" | +0xe4 UIText * "textPosition" | +0xe8 UIText * "textHeadingRange" | +0xec UIColorEffector *
//   "effectorWaypointFlash" | +0xf0 vector<UIWidget *> * (marker pool) | +0xf4 vector<UIWidget *> * (label pool) | +0xf8 UIText * "textPlanetName" | +0xfc UIPage * "pageMaps"
//   | +0x100 MessageDispatch::Callback * | +0x104/+0x108 int (the page size last laid out) | +0x10c std::string (the planet shown) | +0x118 std::string (the selected tree path)
//   | +0x124 map<UIWidget *, UIWidget *> * (marker -> label) | +0x128 UIButton * "buttonRefresh" | +0x12c map<uint8, UIButton *> * (a sample button per category) | +0x130 UIString
//   (IconPathInactive) | +0x13c UIString (IconPathActive)  (sizeof 0x148)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIPLANETMAP_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIPLANETMAP_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "SwgCuiPlanetMapMath.h"
#include "UIEventCallback.h"
#include "Unicode.h"
#include "Vector.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace MessageDispatch { class Callback; }
class ClientObject;
class ClientWaypointObject;
class UIBaseObject;
class UIButton;
class UICheckbox;
class UIPage;
class UIPopupMenu;
class UISliderbar;
class UIText;
class UIWidget;

class SwgCuiPlanetMap : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;       // "WS_PlanetMap"
    static const char *const PagePath;           // "/PlanetMap.planetMap"

    explicit SwgCuiPlanetMap(UIPage &page);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnSliderbarChanged(UIWidget *context);
    virtual void OnPopupMenuSelection(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);
    virtual void update(float deltaTimeSecs);
    virtual void saveSettings() const;
    virtual void loadSettings();

    // the arithmetic -
    void pointToScale(const int point[2]);
    void scrollTarget(int out[2]) const;
    void worldToMap(const Vector &position, int out[2]) const;
    void worldToMap2d(const float position[2], int out[2]) const;
    void mapToWorld(const int point[2], float out[3]) const;
    void mapToWorld2d(const int point[2], float out[2]) const;

    // ---- the screen -----------------------------------------------------------------------------------------------------------------------------------------------------------
    void resize();
    void updatePlayerIcon();
    void refreshTree();
    void updateMarkers();
    void addMarkers(uint8_t category, uint8_t subCategory, const NetworkId &entry, bool skipInactive, bool skipActive);
    void recycleMarkers();
    void applyNameVisibility();
    void loadPlanetPage();
    UIPopupMenu *createPopup(const float position[2], const Unicode::String &name, const NetworkId &id);
    void clearLastPlanet();                                            // the scene changed

    UIPage *getPagePlanet() const { return m_pagePlanet; }
    UISliderbar *getSliderZoom() const { return m_sliderZoom; }
    UIWidget *getTree() const { return m_tree; }
    UIWidget *getIconHere() const { return m_iconHere; }
    UIPage *getPageMarkers() const { return m_pageMarkers; }
    UIPage *getPageMaps() const { return m_pageMaps; }
    UIText *getTextPosition() const { return m_textPosition; }
    UIText *getTextHeadingRange() const { return m_textHeadingRange; }
    UIText *getTextPlanetName() const { return m_textPlanetName; }
    UIButton *getButtonRefresh() const { return m_buttonRefresh; }
    float getMapWidth() const { return m_mapWidth; }
    float getMapHeight() const { return m_mapHeight; }
    float getScaleX() const { return m_scaleX; }
    float getScaleY() const { return m_scaleY; }
    bool isScrolling() const { return m_scrolling; }
    const std::string &getLastPlanet() const { return m_lastPlanet; }
    const std::string &getLastLocationPath() const { return m_lastLocationPath; }
    size_t getMarkerPoolSize() const { return m_markerPool->size(); }
    size_t getLabelPoolSize() const { return m_labelPool->size(); }
    size_t getLabelCount() const { return m_markerLabels->size(); }
    UIButton *getCategoryButton(uint8_t category) const;
    void setMapSize(float width, float height) { m_mapWidth = width; m_mapHeight = height; }
    int getOffsetX() const { return m_offsetX; }
    int getOffsetY() const { return m_offsetY; }

protected:
    virtual ~SwgCuiPlanetMap();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiPlanetMap();
    SwgCuiPlanetMap(const SwgCuiPlanetMap &);
    SwgCuiPlanetMap &operator=(const SwgCuiPlanetMap &);

    class SceneListener;                                               // SwgCuiPlanetMapNamespace::Listener

    void onContainerChanged(const std::pair<ClientObject *, ClientObject *> &msg);
    void onLocationsRequested(const bool &);
    void onLocationsReceived(const bool &);
    void onNameChanged(const ClientObject &object);
    void onWaypointChanged(const ClientWaypointObject &waypoint);
    void centerOn(const int mousePoint[2], int sliderChange);          // the common tail of the double click, the wheel, the plus and minus keys

    UIPage *m_pagePlanet;                                              // +0x88
    UISliderbar *m_sliderZoom;                                         // +0x8c
    int m_fullSize[2];                                                 // +0x90 / +0x94
    int m_lastScroll[2];                                               // +0x98 / +0x9c
    float m_scaleX;                                                    // +0xa0
    float m_scaleY;                                                    // +0xa4
    bool m_scrolling;                                                  // +0xb0
    bool m_resized;                                                    // +0xb1
    int m_offsetX;                                                     // +0xb4
    int m_offsetY;                                                     // +0xb8
    UICheckbox *m_checkShowCities;                                     // +0xbc
    UICheckbox *m_checkShowWaypoints;                                  // +0xc0
    UICheckbox *m_checkShowNames;                                      // +0xc4
    UIWidget *m_tree;                                                  // +0xc8
    UIWidget *m_iconHere;                                              // +0xcc
    float m_mapWidth;                                                  // +0xd0
    float m_mapHeight;                                                 // +0xd4
    UIButton *m_buttonSampleGeneric;                                   // +0xd8
    UIText *m_textSample;                                              // +0xdc
    UIPage *m_pageMarkers;                                             // +0xe0
    UIText *m_textPosition;                                            // +0xe4
    UIText *m_textHeadingRange;                                        // +0xe8
    UIBaseObject *m_effectorWaypointFlash;                             // +0xec
    std::vector<UIWidget *> *m_markerPool;                             // +0xf0
    std::vector<UIWidget *> *m_labelPool;                              // +0xf4
    UIText *m_textPlanetName;                                          // +0xf8
    UIPage *m_pageMaps;                                                // +0xfc
    MessageDispatch::Callback *m_callback;                             // +0x100
    int m_lastPageSize[2];                                             // +0x104 / +0x108
    std::string m_lastPlanet;                                          // +0x10c
    std::string m_lastLocationPath;                                    // +0x118
    std::map<UIWidget *, UIWidget *> *m_markerLabels;                  // +0x124
    UIButton *m_buttonRefresh;                                         // +0x128
    std::map<uint8_t, UIButton *> *m_categoryButtons;                  // +0x12c
    UIString m_iconInactive;                                           // +0x130
    UIString m_iconActive;                                             // +0x13c
    SceneListener *m_sceneListener;
};

#endif
