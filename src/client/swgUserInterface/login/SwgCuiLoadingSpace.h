// SwgCuiLoadingSpace.h -- the full-screen "/SpaceLoading" loading page: a tip picture with its title and text, the status line and a pie that fills with the loading percentage,
// plus a Back button that cancels the connection.  SwgCuiManager::showLoadingScreen shows it for the "space_" scenes and for the special first loading page.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UINotification (UI clock listener) | +0x8c screenshotname | +0x90 text | +0x94 pie | +0x98 backbutton |
//   +0x9c screenshot | +0xa0 textprogress.
//
// the loading screens audit: the "pie" is the typed CodeData lookup of a UIPie (with type 0x28, Fatal when the object is missing or is not a pie) and
// update gives it the loading percent (UIPie::SetValue); the UI library has UIPie since 339f47b7.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOADINGSPACE_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOADINGSPACE_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "UINotification.h"

#include <string>

class StringId;
class UIButton;
class UIImage;
class UIPage;
class UIPie;
class UIText;
class UIWidget;

class SwgCuiLoadingSpace : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiLoadingSpace(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    // planet (unused by this page), tip text id, tip title id, picture -> the title / text / picture of the page; an invalid id or an empty picture is replaced by the
    // defaults (loading/tips city_map, loading/tipcms_n city_map, loading/space/images/space_load_escapepod.dds)
    void setupPage(const std::string &planetName, const StringId &textId, const StringId &titleId, const std::string &picture);
    void tick();                                                       // the per-frame clock notification (loading text + pie)
    void update();                                                     // the pie follows the loading percentage

    UIText *getTextScreenshotName() const { return m_textScreenshotName; }
    UIText *getText() const { return m_text; }
    UIPie *getPie() const { return m_pie; }
    UIButton *getBackButton() const { return m_backButton; }
    UIImage *getScreenshot() const { return m_screenshot; }
    UIText *getTextProgress() const { return m_textProgress; }

protected:
    virtual ~SwgCuiLoadingSpace();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiLoadingSpace();
    SwgCuiLoadingSpace(const SwgCuiLoadingSpace &);
    SwgCuiLoadingSpace &operator=(const SwgCuiLoadingSpace &);

    class ClockListener : public UINotification
    {
    public:
        explicit ClockListener(SwgCuiLoadingSpace &owner) : m_owner(owner) {}
        virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);
    private:
        SwgCuiLoadingSpace &m_owner;
    };

    ClockListener m_clockListener;                                     // +0x88
    UIText *m_textScreenshotName;                                      // +0x8c  "screenshotname"
    UIText *m_text;                                                    // +0x90  "text"
    UIPie *m_pie;                                                      // +0x94  "pie" (UIPie, type 0x28)
    UIButton *m_backButton;                                            // +0x98  "backbutton"
    UIImage *m_screenshot;                                             // +0x9c  "screenshot"
    UIText *m_textProgress;                                            // +0xa0  "textprogress"
};

#endif
