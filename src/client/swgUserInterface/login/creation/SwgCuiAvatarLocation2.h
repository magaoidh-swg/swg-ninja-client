// SwgCuiAvatarLocation2.h -- the starting location screen: a 3D viewer with one planet object per starting planet on a turntable, the cities of the selected planet in a
// volume page, the description of the chosen city, Back and Next.  Next sends the "newbieSelectStartingLocation" command with the city name; the server answers with the
// starting location selection result.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 buttonBack | +0x8c buttonNext | +0x90 volumeCities | +0x94 text | +0x98 textPlanet | +0x9c viewer
//   | +0xa0 vector<TangibleObject *> * planets | +0xa4 CuiTurntableAdapter * | +0xa8 map<string, vector<LocationStatus>> * | +0xac vector<LocationStatus> *
//   | +0xb0 std::string selectedLocation | +0xbc bool selectedLocationAvailable | +0xc0 MessageDispatch::Callback * | +0xc4 CuiMessageBox * | +0xc8 bool isFinishing.
//   (This reconstruction keeps the member ORDER, not the binary layout.)
// The planets, the viewer and the turntable are reached through SwgCuiCreationHost; the two server messages arrive as the process-wide transceivers declared below
// (PlayerCreatureController::Messages::StartingLocationsReceived / StartingLocationSelectionResult in the original), which the network layer emits.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARLOCATION2_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARLOCATION2_H

#include "CuiMediator.h"
#include "SwgCuiCreationHost.h"
#include "UIEventCallback.h"

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class CuiMessageBox;
class UIButton;
class UIPage;
class UIText;
class UIVolumePage;
namespace MessageDispatch
{
    class Callback;
}

class SwgCuiAvatarLocation2 : public CuiMediator, public UIEventCallback
{
public:
    typedef SwgCuiCreationHost::LocationStatus LocationStatus;
    typedef SwgCuiCreationHost::LocationStatusVector LocationStatusVector;
    typedef std::map<std::string, LocationStatusVector> LocationStatusMap;

    struct Messages
    {
        // the locations the server offers (Payload = the vector); emitted with Transceiver<const Payload &, StartingLocationsReceived>
        struct StartingLocationsReceived { typedef LocationStatusVector Payload; };
        // the server's answer to newbieSelectStartingLocation: (location name, accepted)
        struct StartingLocationSelectionResult { typedef std::pair<std::string, bool> Payload; };
    };

    explicit SwgCuiAvatarLocation2(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnVolumePageSelectionChanged(UIWidget *context);

    void setLocations(const LocationStatusVector &lsv);
    void onStartingLocationsReceived(const LocationStatusVector &lsv);
    void onStartingLocationSelectionResult(const std::pair<std::string, bool> &payload);
    void onMessageBoxClosed(const CuiMessageBox &box);

    // views for the tests
    UIButton *getButtonBack() const { return m_buttonBack; }
    UIButton *getButtonNext() const { return m_buttonNext; }
    UIVolumePage *getVolumeCities() const { return m_volumeCities; }
    UIText *getText() const { return m_text; }
    UIText *getTextPlanet() const { return m_textPlanet; }
    UIWidget *getViewer() const { return m_viewer; }
    const std::vector<void *> &getPlanets() const { return m_planets; }
    const std::string &getSelectedLocation() const { return m_selectedLocation; }
    bool isSelectedLocationAvailable() const { return m_selectedLocationAvailable; }
    bool isFinishing() const { return m_isFinishing; }
    CuiMessageBox *getMessageBox() const { return m_messageBox; }
    const LocationStatus *findLocationStatus(const std::string &planetName, int cityIndex) const;
    void selectPlanet(int index, bool playSound);

protected:
    virtual ~SwgCuiAvatarLocation2();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAvatarLocation2();
    SwgCuiAvatarLocation2(const SwgCuiAvatarLocation2 &);
    SwgCuiAvatarLocation2 &operator=(const SwgCuiAvatarLocation2 &);

    void setupPlanets();
    void clearPlanets();
    void updateDescription();
    void ok();
    void showWaitBox(const char *textId);                              // the box block ok() and onStartingLocationSelectionResult() share

    UIButton *m_buttonBack;                                            // +0x88  "buttonBack"
    UIButton *m_buttonNext;                                            // +0x8c  "buttonNext"
    UIVolumePage *m_volumeCities;                                      // +0x90  "volumeCities"
    UIText *m_text;                                                    // +0x94  "text"
    UIText *m_textPlanet;                                              // +0x98  "textPlanet"
    UIWidget *m_viewer;                                                // +0x9c  "viewer" (CuiWidget3dObjectListViewer)
    std::vector<void *> m_planets;                                     // +0xa0  TangibleObject * per starting planet
    void *m_turntable;                                                 // +0xa4  CuiTurntableAdapter *
    LocationStatusMap m_locationStatusMap;                             // +0xa8
    LocationStatusVector m_locationStatusVector;                       // +0xac
    std::string m_selectedLocation;                                    // +0xb0
    bool m_selectedLocationAvailable;                                  // +0xbc
    std::unique_ptr<MessageDispatch::Callback> m_callback;             // +0xc0
    CuiMessageBox *m_messageBox;                                       // +0xc4
    bool m_isFinishing;                                                // +0xc8
};

#endif
