// SwgCuiLoadingGround.h -- the full-screen "loading the ground scene" page: a progress bar (or a bouncing bar while the percentage is unknown), the status text, five
// load-stage check boxes and a Back button that cancels the connection.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UINotification (UI clock listener) | +0x8c Receiver | +0x98 progressbar | +0x9c textdesc | +0xa0
//   textplanet | +0xa4 screenshotname | +0xa8 percentscroll | +0xac flagImage | +0xb0 planetImage | +0xb4 genericRight | +0xb8 screenshot | +0xbc bounce position |
//   +0xc0 bouncing | +0xc1 bounce direction | +0xc4 buttonPrev | +0xc8 textProgress | +0xcc checkserverobjects | +0xd0 checkfilecaching | +0xd4 checkworldloaded |
//   +0xd8 checkterraingenerated | +0xdc checkplayerready.
//
// setLoadingInfo picks the flag / planet / generic images, the planet name and the texts; the loading datatable picker that calls it with its row (CuiLoadingManager
// 703 bytes) is CuiLoadingPicker (swgUserInterface/core).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOADINGGROUND_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOADINGGROUND_H

#include "CuiMediator.h"
#include "Receiver.h"
#include "UIEventCallback.h"
#include "UINotification.h"

#include <string>

class StringId;
class UIButton;
class UICheckbox;
class UIImage;
class UIPage;
class UIText;

// The five load-stage flags of the loading screen and the "loading ground screen is showing" flag: CuiLoadingManager statics (setters
// getters) and.  The stage flags are kept by CuiLoadingManager (set / get forward to its
// setLoadStage / getLoadStage); the two other flags live in SwgCuiLoadingGround.cpp.
namespace CuiLoadingStages
{
    enum Stage
    {
        ServerObjects = 0,      // setter, getter, check box "checkserverobjects"
        FileCaching = 1,        // setter, getter, check box "checkfilecaching"
        WorldLoaded = 2,        // setter, getter, check box "checkworldloaded"
        TerrainGenerated = 3,   // setter, getter, check box "checkterraingenerated"
        PlayerReady = 4,        // setter, getter, check box "checkplayerready"
        NumStages = 5
    };
    void set(Stage stage, bool value);
    bool get(Stage stage);
    void setLoadingGroundShowing(bool b);
    bool isLoadingGroundShowing();
    // the loading data picker CuiLoadingManager sets it when it fell back to the "general" datatable
    // setLoadingInfo then shows the generic flag and a generic picture instead of the planet's
    void setGenericLoadingData(bool b);
    bool isGenericLoadingData();
}

class SwgCuiLoadingGround : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiLoadingGround(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    // planet, tip title, caption, screenshot -> flag / planet / generic images and the texts
    void setLoadingInfo(const std::string &planet, const StringId &planetTitle, const StringId &description, const std::string &screenshot);
    void tick();                                                       // the per-frame clock notification (loading text + progress)
    void updateProgress();
    void resetStages();

    UIWidget *getProgressBar() const { return m_progressBar; }
    UIButton *getButtonPrev() const { return m_buttonPrev; }
    UIText *getTextProgress() const { return m_textProgress; }
    UICheckbox *getCheckbox(CuiLoadingStages::Stage stage) const { return m_checks[stage]; }
    int getBouncePosition() const { return m_bouncePosition; }
    UIText *getTextDesc() const { return m_textDesc; }
    UIText *getTextPlanet() const { return m_textPlanet; }
    UIText *getScreenshotName() const { return m_screenshotName; }
    UIImage *getFlagImage() const { return m_flagImage; }
    UIImage *getPlanetImage() const { return m_planetImage; }
    UIImage *getGenericRight() const { return m_genericRight; }
    UIImage *getScreenshot() const { return m_screenshot; }

protected:
    virtual ~SwgCuiLoadingGround();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiLoadingGround();
    SwgCuiLoadingGround(const SwgCuiLoadingGround &);
    SwgCuiLoadingGround &operator=(const SwgCuiLoadingGround &);

    class ClockListener : public UINotification
    {
    public:
        explicit ClockListener(SwgCuiLoadingGround &owner) : m_owner(owner) {}
        virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);
    private:
        SwgCuiLoadingGround &m_owner;
    };

    ClockListener m_clockListener;                                     // +0x88
    MessageDispatch::MemberFunctionReceiver<SwgCuiLoadingGround> m_receiver;       // +0x8c
    UIWidget *m_progressBar;                                           // +0x98  "progressbar"
    UIText *m_textDesc;                                                // +0x9c  "textdesc"
    UIText *m_textPlanet;                                              // +0xa0  "textplanet"
    UIText *m_screenshotName;                                          // +0xa4  "screenshotname"
    UIText *m_percentScroll;                                           // +0xa8  "percentscroll"
    UIImage *m_flagImage;                                              // +0xac  "flagImage"
    UIImage *m_planetImage;                                            // +0xb0  "planetImage"
    UIImage *m_genericRight;                                           // +0xb4  "genericRight"
    UIImage *m_screenshot;                                             // +0xb8  "screenshot"
    int m_bouncePosition;                                              // +0xbc
    bool m_bouncing;                                                   // +0xc0
    bool m_bounceUp;                                                   // +0xc1
    UIButton *m_buttonPrev;                                            // +0xc4  "buttonPrev"
    UIText *m_textProgress;                                            // +0xc8  "textProgress"
    UICheckbox *m_checks[CuiLoadingStages::NumStages];                 // +0xcc .. +0xdc
};

#endif
