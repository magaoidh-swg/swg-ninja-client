// SwgCuiSpaceRadar.h -- the radar of the space HUD: a frame with the player's coordinates, the range text, zoom buttons and the ship station icon that hosts the three radar
// displays (planar "radarPlanar", spherical "radarSpherical", spherical2 "radarSpherical2": SwgCuiSpaceRadarPlanar / Spherical / Spherical2), one of them active, picked by the
// preference "radarSelect" (CuiPreferences::getRadarSelect).
//
//
// Original layout (0xd4): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 CallbackReceiver | +0x8c float lastRadarUpdate | +0x90 bool radarDirty (true) | +0x94 UIImage *iconImage |
// +0x98 long lastCoord.x | +0x9c long lastCoord.y | +0xa0 long lastSize.x | +0xa4 long lastSize.y | +0xa8 UIButton *topZoomButton ("ZoomTop") | +0xac UIButton *bottomZoomButton
// ("ZoomBottom") | +0xb0 UIText *textLat | +0xb4 UIText *textHeight | +0xb8 UIText *textLong | +0xbc UIText *rangeIndicatorText ("RangeIndicator") | +0xc0 SwgCuiSpaceRadarAction *action |
// +0xc4 vector<CuiMediator *> *radarMediators | +0xc8 int radarActiveIndex (-1) | +0xcc hash_map<int, UIImage *> *stationImageMap | +0xd0 UIImage *stationImageCurrent.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADAR_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADAR_H

#include "Callback.h"
#include "CuiActionManager.h"
#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "UITypes.h"
#include "Vector.h"

#include <map>
#include <vector>

class UIButton;
class UIImage;
class UIPage;
class UIText;
struct UIMessage;

class SwgCuiSpaceRadar : public CuiMediator, public UIEventCallback, public CallbackReceiver
{
public:
    class SwgCuiSpaceRadarAction;

    static const char *const MediatorName;              // "SwgCuiSpaceRadar"
    static const char *const SettingRange;
    static const char *const ActionRadarRangeDecrease;  // the CuiAction id that zooms in
    static const char *const ActionRadarRangeIncrease;  // zooms out
    static const char *const SoundZoomIn;               // "item_zoom_in_st"  0x19797 (statics)
    static const char *const SoundZoomOut;              // "item_zoom_out_st"
    static const char *const RadarSphericalPage;        // "radarSpherical"
    static const char *const RadarSpherical2Page;       // "radarSpherical2"
    static const char *const RadarPlanarPage;           // "radarPlanar"

    static const int MinRadarRange = 64;                // the clamps of loadSettings and the zoom limits
    static const int MaxRadarRange = 8192;

    // the ship stations (CreatureObject::getSeatType): the keys of the station image map
    enum Station { Station_None = 0, Station_Pilot = 1, Station_Operations = 3, Station_GunnerFirst = 4, Station_GunnerLast = 11 };

    explicit SwgCuiSpaceRadar(UIPage &page);

    // the steps SwgCuiHudWindowManagerSpace performs around the constructor: the page "RadarPage" is shown then hidden, the radar is built
    // setSettingsAutoSizeLocation(true, true), setStickyVisible(true), fetch, activate; the caller adds it to the HUD workspace
    // For a host WITHOUT the space HUD window manager only: SwgCuiHudWindowManagerSpace (space/hud, SpaceHudHost) performs these steps itself and asks SpaceHud::registerHudMediator
    // for the bare constructor; register `[](UIPage &page) { return new SwgCuiSpaceRadar(page); }` under "SwgCuiSpaceRadar", NOT this function (the steps would run twice).
    static SwgCuiSpaceRadar *createForHud(UIPage &radarPage);

    // ---- UIEventCallback (the sub-object at +0x84) --------------------------------------------------------------------------------------------------------
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);        // ctrl + mouse wheel zoom

    // ---- CallbackReceiver (the sub-object at +0x88) ---------------------------------------------------------------------------------------------------------
    virtual void performCallback();                                         // the radar select preference changed

    // ---- CuiMediator ---------------------------------------------------------------------------------------------------------------------------------------------------
    virtual void update(float deltaTimeSecs);
    virtual void saveSettings() const;
    virtual void loadSettings();

    void zoomIn();                                                          // halves the range down to 64
    void zoomOut();                                                         // doubles the range up to 8192
    void updateRadar(const Vector &pos);                                    // the coordinate and range texts
    void buildRadarPages();
    void releaseRadarPages();
    void setRadarActiveIndex(int index);
    CuiMediator *getRadarActiveMediator() const;
    void initializeStations();
    void setStationIcon(int station);

    // test / tool access
    UIImage *getIconImage() const { return m_iconImage; }
    UIButton *getTopZoomButton() const { return m_topZoomButton; }
    UIButton *getBottomZoomButton() const { return m_bottomZoomButton; }
    UIText *getTextLat() const { return m_textLat; }
    UIText *getTextHeight() const { return m_textHeight; }
    UIText *getTextLong() const { return m_textLong; }
    UIText *getRangeIndicatorText() const { return m_rangeIndicatorText; }
    SwgCuiSpaceRadarAction *getAction() const { return m_action; }
    bool isRadarDirty() const { return m_radarDirty; }
    void setRadarDirty(bool dirty) { m_radarDirty = dirty; }
    float getLastRadarUpdate() const { return m_lastRadarUpdate; }
    const std::vector<CuiMediator *> &getRadarMediators() const { return *m_radarMediators; }
    int getRadarActiveIndex() const { return m_radarActiveIndex; }
    UIImage *getStationImageCurrent() const { return m_stationImageCurrent; }
    UIImage *getStationImage(int station) const;
    const UIPoint &getLastCoord() const { return m_lastCoord; }

protected:
    virtual ~SwgCuiSpaceRadar();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSpaceRadar();
    SwgCuiSpaceRadar(const SwgCuiSpaceRadar &);
    SwgCuiSpaceRadar &operator=(const SwgCuiSpaceRadar &);

    float m_lastRadarUpdate;                        // +0x8c
    bool m_radarDirty;                              // +0x90
    UIImage *m_iconImage;                           // +0x94
    UIPoint m_lastCoord;                            // +0x98
    UISize m_lastSize;                              // +0xa0
    UIButton *m_topZoomButton;                      // +0xa8
    UIButton *m_bottomZoomButton;                   // +0xac
    UIText *m_textLat;                              // +0xb0
    UIText *m_textHeight;                           // +0xb4
    UIText *m_textLong;                             // +0xb8
    UIText *m_rangeIndicatorText;                   // +0xbc
    SwgCuiSpaceRadarAction *m_action;               // +0xc0
    std::vector<CuiMediator *> *m_radarMediators;   // +0xc4
    int m_radarActiveIndex;                         // +0xc8
    std::map<int, UIImage *> *m_stationImageMap;    // +0xcc
    UIImage *m_stationImageCurrent;                 // +0xd0
};

// the CuiAction the radar registers for the two zoom actions (8 bytes: vtable, +4 the radar)
class SwgCuiSpaceRadar::SwgCuiSpaceRadarAction : public CuiAction
{
public:
    explicit SwgCuiSpaceRadarAction(SwgCuiSpaceRadar &radar) : m_radar(radar) {}
    virtual bool performAction(const std::string &id, const Unicode::String &params) const;

private:
    SwgCuiSpaceRadarAction();
    SwgCuiSpaceRadarAction(const SwgCuiSpaceRadarAction &);
    SwgCuiSpaceRadarAction &operator=(const SwgCuiSpaceRadarAction &);

    SwgCuiSpaceRadar &m_radar;                      // +4
};

#endif
