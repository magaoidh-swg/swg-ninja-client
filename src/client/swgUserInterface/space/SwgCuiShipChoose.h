// SwgCuiShipChoose.h -- the ship selection window of a space terminal ("WS_ShipChoose", page "/space.shipchoose"): one panel per ship of the player's datapad (3D view, name,
// condition, parking location, Select button).  Select opens the ship view for the ship ("shipView" action, "<ship id> <terminal id>").
//
//
// ShipParkingDataReceived: the controller message 0x41D (SpaceTerminalResponse) of the player creature carries a list of (id, location): the first entry is the terminal and its
// location, the others are ships and where they are parked.  PlayerCreatureController emits it as PlayerCreatureController::Messages::ShipParkingDataReceived
// the controller of this reconstruction hands the message to PlayerMessageExternals::hooks().spaceMessage, which the production host (src/client/cuiGame/hosts/ShipScreenHost.cpp) chains to emit this tag.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPCHOOSE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPCHOOSE_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

class ShipObject;
class UIButton;
class UIComposite;
class UIPage;
namespace MessageDispatch { class Callback; }

class SwgCuiShipChoose : public CuiMediator, public UIEventCallback
{
public:
    // PlayerCreatureController::Messages::ShipParkingDataReceived (payload: vector<pair<NetworkId, std::string>>)
    struct ShipParkingDataReceived
    {
        typedef std::vector<std::pair<NetworkId, std::string> > Payload;
    };

    static const char *const MediatorName;                                                          // "WS_ShipChoose"
    static const char *const PagePath;                                                              // "/space.shipchoose"
    static const char *const ShipNetworkIdProperty;                                                 // "ShipNetworkId" (UILowerString) of a Select button

    explicit SwgCuiShipChoose(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    void setTerminal(const NetworkId &terminal);
    void onShipParkingDataReceived(const ShipParkingDataReceived::Payload &payload);

    // ---- private in the original; public for the tests ---------------------------------------------------------------------------------------------------------------
    void clearUI();
    void populateUI();
    void addShipCompPage(ShipObject &ship);

    UIComposite *getShipComp() const { return m_shipComp; }
    UIPage *getSampleShip() const { return m_sample; }
    UIButton *getCloseButton() const { return m_closeButton; }
    bool isParkingDataReceived() const { return m_parkingDataReceived; }

    static const NetworkId &getTerminal();
    static bool isClosing();
    static bool needsToBuildPages();
    static const std::map<NetworkId, UIComposite *> &getShipCompPages();
    static void resetStateForTests();

    static const float MaxRangeFromTerminal;                                                        // 16.0f (0x41800000)

protected:
    virtual ~SwgCuiShipChoose();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiShipChoose();
    SwgCuiShipChoose(const SwgCuiShipChoose &);
    SwgCuiShipChoose &operator=(const SwgCuiShipChoose &);

    MessageDispatch::Callback *m_callback;                                                          // +0x88
    UIComposite *m_shipComp;                                                                        // +0x8C "shipComp"
    UIPage *m_sample;                                                                               // +0x90 "sampleShip"
    UIButton *m_closeButton;                                                                        // +0x94 "closeButton"
    bool m_parkingDataReceived;                                                                     // +0x98
};

#endif
