// SwgCuiGroundRadar.h -- the ground radar mediator of the HUD: the radar widget (CuiWidgetGroundRadar) with its blip and waypoint layers, the compass skins, the zoom
// buttons, the range / region / coordinate texts and the con-mode check box.
//
//
// Layout: CuiMediator (0x84) | +84 UIEventCallback | +88 TooltipCallback | +8c UIImage *radarCompass ("RadarCompass") | +90 UIImage *radarCompassTop ("RadarCompassTop") |
//   +94 CuiWidgetGroundRadar *groundRadar ("RadarWidget") | +98 UIText *rangeIndicatorText | +9c UIText *regionIndicatorText | +a0 float lastRadarUpdate |
//   +a4 UIButton *topZoomButton ("ZoomTop") | +a8 UIButton *bottomZoomButton ("ZoomBottom") | +ac UIImage *iconImage (a duplicate of "iconImage") | +b0 (unused, 0) |
//   +b4 BlipPane *blipPane | +b8 WaypointPane *waypointPane | +bc int radarRange (64) | +c0 float radarDirty (1.0 = dirty) | +c4 SwgCuiGroundRadarAction *action |
//   +c8 UIText *textLat | +cc UIText *textHeight | +d0 UIText *textLong | +d4 UIPoint lastCoord (-99999, -99999) | +dc UISize previousPageSize | +e4 UIPage *pageSquare ("square") |
//   +e8 UICheckbox *conModeCheckbox ("conMode") | +ec bool conMode | +f0 StringId lastRegion (0x1c bytes) | (+10c end).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RADAR_SWGCUIGROUNDRADAR_H
#define SWG_CLIENT_SWGUSERINTERFACE_RADAR_SWGCUIGROUNDRADAR_H

#include "CuiMediator.h"
#include "StringId.h"
#include "SwgCuiGroundRadarHost.h"
#include "UIEventCallback.h"
#include "UIString.h"
#include "Vector.h"

class ClientProceduralTerrainAppearance;
class CuiWidgetGroundRadar;
class UIButton;
class UICheckbox;
class UIImage;
class UIPage;
class UIText;
struct UIMessage;

class SwgCuiGroundRadar : public CuiMediator, public UIEventCallback, public SwgCuiGroundRadarHost::TooltipProvider
{
public:
    class BlipPane;
    class WaypointPane;
    class SwgCuiGroundRadarAction;

    // the mediator names the settings go under, the mediator debug name ("SwgCuiGroundRadar"), the page names and the CuiActions
    static const char *const MediatorName;              // "SwgCuiGroundRadar"
    struct ActionNames
    {
        static const char *const radarRangeDecrease;
        static const char *const radarRangeIncrease;
        static const char *const radarConMode;
    };
    struct SettingNames
    {
        static const char *const range;
        static const char *const conMode;
    };
    struct SoundNames
    {
        static const char *const zoomIn;                // "item_zoom_in_st"
        static const char *const zoomOut;               // "item_zoom_out_st"
    };

    explicit SwgCuiGroundRadar(UIPage &page);

    // the steps the ground HUD performs around the constructor; the caller owns the workspace
    static SwgCuiGroundRadar *createForHud(UIPage &radarPage);

    // ---- UIEventCallback (the sub-object at +0x84) ------------------------------------------------------------------------------------------------------
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);                  // ctrl + mouse wheel zoom
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);

    // ---- UIWidget::TooltipCallback (the sub-object at +0x88) ----------------------------------------------------------------------------------------------
    virtual const UIString &getTooltip(const UIPoint &point);

    // ---- CuiMediator overrides ------------------------------------------------------------------------------------------------------------------------------
    virtual void update(float deltaTimeSecs);
    virtual void saveSettings() const;
    virtual void loadSettings();

    // ---- the radar -----------------------------------------------------------------------------------------------------------------------------------------------
    // refreshes the radar texture around `pos`, the range text and the coordinate texts; nothing happens while the page is hidden
    void updateRadar(const Vector &pos, ClientProceduralTerrainAppearance *appearance, bool force);
    void setAngle(float theta, bool force);                                            // the radar angle and the rotation (in turns) of the compass skins and the icon
    void onSceneChanged();                                                             // the range limits of the new scene, the range clamped to them
    void zoomIn();                                                                     // halves the range (down to the minimum)
    void zoomOut();                                                                    // doubles the range (up to the maximum)
    void setConMode(bool conMode);
    bool getConMode() const { return m_conMode; }
    int getRadarRange() const { return m_radarRange; }                                 // inline (+0xbc)

    // loadRadarMinMaxRangeList reads datatables/radar/radar_range.iff once; updateRadarMinMaxRange sets the limits of the current scene
    static void loadRadarMinMaxRangeList();
    static void updateRadarMinMaxRange();
    static int getCurrentMinRadarRange();
    static int getCurrentMaxRadarRange();
    static void resetRadarRangeListForTest();

    // test / tool access
    CuiWidgetGroundRadar *getGroundRadar() const { return m_groundRadar; }
    BlipPane *getBlipPane() const { return m_blipPane; }
    WaypointPane *getWaypointPane() const { return m_waypointPane; }
    UIImage *getRadarCompass() const { return m_radarCompass; }
    UIImage *getRadarCompassTop() const { return m_radarCompassTop; }
    UIImage *getIconImage() const { return m_iconImage; }
    UIText *getRangeIndicatorText() const { return m_rangeIndicatorText; }
    UIText *getRegionIndicatorText() const { return m_regionIndicatorText; }
    UIText *getTextLat() const { return m_textLat; }
    UIText *getTextHeight() const { return m_textHeight; }
    UIText *getTextLong() const { return m_textLong; }
    UIButton *getTopZoomButton() const { return m_topZoomButton; }
    UIButton *getBottomZoomButton() const { return m_bottomZoomButton; }
    UIPage *getPageSquare() const { return m_pageSquare; }
    UICheckbox *getConModeCheckbox() const { return m_conModeCheckbox; }
    SwgCuiGroundRadarAction *getAction() const { return m_action; }
    float getLastRadarUpdate() const { return m_lastRadarUpdate; }
    bool isRadarDirty() const { return m_radarDirty != 0.0f; }
    void setRadarDirty(bool dirty) { m_radarDirty = dirty ? 1.0f : 0.0f; }
    void setRadarRange(int range) { m_radarRange = range; }
    const UIPoint &getLastCoord() const { return m_lastCoord; }
    const StringId &getLastRegion() const { return m_lastRegion; }

protected:
    virtual ~SwgCuiGroundRadar();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiGroundRadar();
    SwgCuiGroundRadar(const SwgCuiGroundRadar &);
    SwgCuiGroundRadar &operator=(const SwgCuiGroundRadar &);

    UIImage *m_radarCompass;                // +8c
    UIImage *m_radarCompassTop;             // +90
    CuiWidgetGroundRadar *m_groundRadar;    // +94
    UIText *m_rangeIndicatorText;           // +98
    UIText *m_regionIndicatorText;          // +9c
    float m_lastRadarUpdate;                // +a0
    UIButton *m_topZoomButton;              // +a4
    UIButton *m_bottomZoomButton;           // +a8
    UIImage *m_iconImage;                   // +ac
    UIImage *m_blipImage;                   // +b0 (never set)
    BlipPane *m_blipPane;                   // +b4
    WaypointPane *m_waypointPane;           // +b8
    int m_radarRange;                       // +bc
    float m_radarDirty;                     // +c0
    SwgCuiGroundRadarAction *m_action;      // +c4
    UIText *m_textLat;                      // +c8
    UIText *m_textHeight;                   // +cc
    UIText *m_textLong;                     // +d0
    UIPoint m_lastCoord;                    // +d4
    UISize m_previousPageSize;              // +dc
    UIPage *m_pageSquare;                   // +e4
    UICheckbox *m_conModeCheckbox;          // +e8
    bool m_conMode;                         // +ec
    StringId m_lastRegion;                  // +f0
};

// the action object the radar registers with the CuiActionManager (object 8 bytes: vtable, +4 the radar)
class SwgCuiGroundRadar::SwgCuiGroundRadarAction : public SwgCuiGroundRadarHost::ActionHandler
{
public:
    explicit SwgCuiGroundRadarAction(SwgCuiGroundRadar &radar) : m_radar(radar) {}                // the stores
    virtual bool performAction(const std::string &id, const UIString &params) const;

private:
    SwgCuiGroundRadarAction();
    SwgCuiGroundRadarAction(const SwgCuiGroundRadarAction &);
    SwgCuiGroundRadarAction &operator=(const SwgCuiGroundRadarAction &);

    SwgCuiGroundRadar &m_radar;                                                                   // +4
};

#endif
