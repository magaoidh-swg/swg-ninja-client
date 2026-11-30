// SwgCuiTicketPurchase.h -- the travel terminal window ("WS_TicketPurchase", page "/TicketPurchase.ticketPurchase"): the galactic map with one button per planet, the page of
// the selected planet with one button per travel point, the arrival planet / arrival point combo boxes, the round trip check box and the price; "Purchase" sends the
// purchaseTicket command, "Travel" (the personal ship variant) the launchIntoSpace command.  The server opens it with EnterTicketPurchaseModeMessage (planet, travel point of
// the terminal) and answers the per planet PlanetTravelPointListRequest this window sends when it opens with a PlanetTravelPointListResponse.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TRAVEL_SWGCUITICKETPURCHASE_H
#define SWG_CLIENT_SWGUSERINTERFACE_TRAVEL_SWGCUITICKETPURCHASE_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "Receiver.h"
#include "UIEventCallback.h"

#include <map>
#include <string>
#include <vector>

struct NetworkVector;
class PlanetTravelPointListResponse;
class UIButton;
class UICheckbox;
class UIComboBox;
struct UIMessage;
class UIPage;
class UIText;
class UIWidget;

class SwgCuiTicketPurchase : public UIEventCallback, public CuiMediator, public MessageDispatch::Receiver
{
public:
    static const char *const MediatorName;       // "WS_TicketPurchase"
    static const char *const PagePath;           // "/TicketPurchase.ticketPurchase"

    enum TravelType
    {
        TT_buyTicket = 0,        // the terminal sells tickets: price, round trip, "Purchase"
        TT_personalShip = 1      // launch into space with the player's ship: no price, "Travel"; only interplanetary points
    };

    // one travel point of a planet (original sizeof 0x20: string 0xc | float x, y, z | int cost | bool interplanetary)
    struct TravelPoint
    {
        TravelPoint() : x(0.0f), y(0.0f), z(0.0f), cost(0), interplanetary(false) {}
        std::string name;                        // +00
        float x, y, z;                           // +0c  world position on the planet
        int cost;                                // +18
        bool interplanetary;                     // +1c
    };

    // the entry of a planet: its button on the galactic map (the "button<Planet>" of the page, may be missing) and its travel points
    struct PlanetEntry
    {
        PlanetEntry() : button(nullptr) {}
        UIButton *button;                        // +1c in the tree node (attached, this window is its callback)
        std::vector<TravelPoint> points;         // +20
    };
    typedef std::map<std::string, PlanetEntry> PlanetMap;

    explicit SwgCuiTicketPurchase(UIPage &page);

    // UIEventCallback
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);
    // CuiMediator
    virtual void update(float deltaTimeSecs);
    // MessageDispatch::Receiver
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);

    void processMessage(const PlanetTravelPointListResponse &response);
    bool setData(const std::string &planetName, const std::string &travelPointName);
    void setTravelType(TravelType type);
    void setTerminalId(const NetworkId &terminalId);                                  // also limits the distance to the terminal to 16 metres
    void setShipControlDeviceId(const NetworkId &shipControlDeviceId);

    // The offline (single player) answer of performActivate (the callback it schedules): the four travel points the original invents for planet `planetIndex` of
    // TravelManager on a planet of width `mapWidthInMeters`.  False when the index names no planet.
    struct OfflineAnswer
    {
        std::string planetName;
        std::vector<std::string> names;
        std::vector<NetworkVector> points;
        std::vector<int> costs;
        std::vector<bool> interplanetary;
    };
    static bool computeOfflineAnswer(int planetIndex, float mapWidthInMeters, OfflineAnswer &answer);

    // ---- private in the original; public here for the tests ------------------------------------------------------------------------------------------
    const std::string &getDepartPlanet() const { return m_departPlanet; }
    const std::string &getDepartLocation() const { return m_departLocation; }
    std::string getSelectedArrivePlanet() const;                                      // the Text of the selected row
    std::string getSelectedArriveLocation() const;
    int getTravelPointCost(const std::string &planetName, const std::string &travelPointName) const;
    void updateCost();
    void showGalacticMap();
    void showPlanet(const std::string &planetName);
    void updateTravelType();
    void selectByName(UIComboBox &combo, const std::string &name);

    static std::string spaceToUnderscore(const std::string &source);
    static std::string intToString(int value);

    const PlanetMap &getPlanets() const { return m_planets; }
    const std::vector<UIButton *> &getPointButtons() const { return m_pointButtons; }
    int getRequestsOutstanding() const { return m_requestsOutstanding; }
    int getCurrentSequenceId() const { return m_currentSequenceId; }
    float getTimer() const { return m_timer; }
    TravelType getTravelType() const { return m_travelType; }
    const NetworkId &getTerminalId() const { return m_terminalId; }
    const NetworkId &getShipControlDeviceId() const { return m_shipControlDeviceId; }
    UIComboBox *getComboArrivePlanet() const { return m_comboArrivePlanet; }
    UIComboBox *getComboArriveLocation() const { return m_comboArriveLocation; }
    UICheckbox *getCheckRoundTrip() const { return m_checkRoundTrip; }
    UICheckbox *getCheckNameToggle() const { return m_checkNameToggle; }
    UIText *getLabelNumericCost() const { return m_labelNumericCost; }
    UIButton *getButtonPurchase() const { return m_buttonPurchase; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonSample() const { return m_buttonSample; }
    UIPage *getPageGalacticMap() const { return m_pageGalacticMap; }
    UIPage *getPagePlanets() const { return m_pagePlanets; }
    UIPage *getPagePlanetNames() const { return m_pagePlanetNames; }
    UIText *getTextSample() const { return m_textSample; }
    UIButton *getButtonShowGalaxy() const { return m_buttonShowGalaxy; }
    UIButton *getButtonShowPlanet() const { return m_buttonShowPlanet; }
    UIText *getTextLoadingStatus() const { return m_textLoadingStatus; }
    UIPage *getPageCost() const { return m_pageCost; }
    UICheckbox *getButtonRoundTrip() const { return m_buttonRoundTrip; }
    UIButton *getButtonTravel() const { return m_buttonTravel; }

protected:
    virtual void performActivate();
    virtual void performDeactivate();

private:
    virtual ~SwgCuiTicketPurchase();
    SwgCuiTicketPurchase(const SwgCuiTicketPurchase &);
    SwgCuiTicketPurchase &operator=(const SwgCuiTicketPurchase &);

    void clearPointButtons();
    void updateArriveLocationNames();
    void updateArriveLocationNames(UIComboBox &planetCombo, UIComboBox &locationCombo, bool skipTravelPoint, const std::string *skipTravelPointName);
    void addArrivePlanetUiText(UIComboBox &planetCombo);
    void addArriveLocationUiText(UIComboBox &locationCombo, const std::string &planetName, bool skipTravelPoint, const std::string *skipTravelPointName);
    void removeButtons(UIPage &page) const;

    UIComboBox *m_comboArrivePlanet;                                                  // +94  "comboArrivePlanet"
    UIComboBox *m_comboArriveLocation;                                                // +98  "comboArriveLocation"
    UICheckbox *m_checkRoundTrip;                                                     // +9c  "checkRoundTrip"
    UICheckbox *m_checkNameToggle;                                                    // +a0  "checkNameToggle"
    UIText *m_labelNumericCost;                                                       // +a4  "labelNumericCost"
    UIButton *m_buttonPurchase;                                                       // +a8  "buttonPurchase"
    UIButton *m_buttonCancel;                                                         // +ac  "buttonCancel"
    UIButton *m_buttonSample;                                                         // +b0  "buttonSample"
    UIPage *m_pageGalacticMap;                                                        // +b4  "pageGalacticMap"
    UIPage *m_pagePlanets;                                                            // +b8  "pagePlanets"
    UIPage *m_pagePlanetNames;                                                        // +bc  "pagePlanetNames"
    UIText *m_textSample;                                                             // +c0  "textSample"
    UIButton *m_buttonShowGalaxy;                                                     // +c4  "buttonShowGalaxy"
    UIButton *m_buttonShowPlanet;                                                     // +c8  "buttonShowPlanet"
    UIText *m_textLoadingStatus;                                                      // +cc  "textLoadingStatus"
    UIPage *m_pageCost;                                                               // +d0  "pageCost"
    UICheckbox *m_buttonRoundTrip;                                                    // +d4  "buttonRoundTrip"
    UIButton *m_buttonTravel;                                                         // +d8  "buttonTravel"
    PlanetMap m_planets;                                                              // +dc
    std::vector<UIButton *> m_pointButtons;                                           // +e0
    std::string m_departPlanet;                                                       // +e4
    std::string m_departLocation;                                                     // +f0
    int m_requestsOutstanding;                                                        // +fc
    int m_currentSequenceId;                                                          // +100
    float m_timer;                                                                    // +104
    TravelType m_travelType;                                                          // +108
    NetworkId m_terminalId;                                                           // +110
    NetworkId m_shipControlDeviceId;                                                  // +118
};

#endif
