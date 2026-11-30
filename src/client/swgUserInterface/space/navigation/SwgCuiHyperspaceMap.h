// SwgCuiHyperspaceMap.h -- the "WS_HyperspaceMap" window (page "/space.hyperspace"): the galaxy map of the space systems.  A button per system opens a popup of its hyperspace
// points (HyperspaceManager, the points the player's command list allows); picking a point shows its name, description and location, and the Hyperspace button sends the
// server command "hyperspace" with the point's name.
//
// Original layout (sizeof 0xd8): UIEventCallback +0 | CuiMediator +4 (0x84) | +0x88 UIButton *buttonHyperspace | +0x8c buttonCancel | +0x90 buttonCorellia | +0x94 buttonDantooine |
// +0x98 buttonDathomir | +0x9c buttonEndor | +0xa0 buttonLok | +0xa4 buttonNaboo | +0xa8 buttonRori | +0xac buttonTalus | +0xb0 buttonTatooine | +0xb4 buttonYavin4 | +0xb8 / +0xbc two
// more buttons that the constructor zeroes and never looks up (OnButtonPressed still tests them: "space_light1" / "space_heavy1") | +0xc0 UIText *hyperspacePointName | +0xc4
// hyperspacePointDescription | +0xc8 hyperspacePointSystemLocation | +0xcc std::string selected hyperspace point (STLport string, 12 bytes).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_NAVIGATION_SWGCUIHYPERSPACEMAP_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_NAVIGATION_SWGCUIHYPERSPACEMAP_H

#include "CuiMediator.h"
#include "HyperspaceManager.h"
#include "UIEventCallback.h"
#include "UIString.h"

#include <string>

class UIButton;
class UIPage;
class UIText;
class UIWidget;

class SwgCuiHyperspaceMap : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;       // "WS_HyperspaceMap"
    static const char *const PagePath;           // "/space.hyperspace"

    explicit SwgCuiHyperspaceMap(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);           // UIEventCallback slot 11
    virtual void OnPopupMenuSelection(UIWidget *context);      // UIEventCallback slot 23

    // " (<x>, <y>, <z>)" after the localized system name (StringId planet_n:<scene>), the coordinates with "%.0f"
    static UIString formatSystemLocation(const HyperspaceManager::HyperspaceLocation &location);
    // the CodeData names of the ten system buttons and the scene id each of them opens, in the order of OnButtonPressed (the "space_light1" / "space_heavy1" pair has no button)
    struct SystemButton
    {
        const char *codeDataName;   // "buttonCorellia" ...
        const char *sceneId;        // "space_corellia" ...
    };
    static const SystemButton *systemButtons();
    static int systemButtonCount();

    const std::string &getSelectedHyperspacePoint() const { return m_selectedHyperspacePoint; }
    UIButton *getButtonHyperspace() const { return m_buttonHyperspace; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getSystemButton(int index) const;
    UIText *getTextName() const { return m_hyperspacePointName; }
    UIText *getTextDescription() const { return m_hyperspacePointDescription; }
    UIText *getTextSystemLocation() const { return m_hyperspacePointSystemLocation; }

protected:
    virtual ~SwgCuiHyperspaceMap();
    virtual void performActivate();              // CuiMediator slot 9: CuiMediator::performActivate, CuiManager::requestPointer(true)
    virtual void performDeactivate();            // CuiMediator slot 10: CuiMediator::performDeactivate, CuiManager::requestPointer(false)

private:
    SwgCuiHyperspaceMap();
    SwgCuiHyperspaceMap(const SwgCuiHyperspaceMap &);
    SwgCuiHyperspaceMap &operator=(const SwgCuiHyperspaceMap &);

    void createContextMenu(const std::string &starSystem);

    UIButton *m_buttonHyperspace;                // +0x88
    UIButton *m_buttonCancel;                    // +0x8c
    UIButton *m_systemButtons[10];               // +0x90 .. +0xb4: Corellia, Dantooine, Dathomir, Endor, Lok, Naboo, Rori, Talus, Tatooine, Yavin4
    UIButton *m_buttonLight1;                    // +0xb8 (never set)
    UIButton *m_buttonHeavy1;                    // +0xbc (never set)
    UIText *m_hyperspacePointName;               // +0xc0
    UIText *m_hyperspacePointDescription;        // +0xc4
    UIText *m_hyperspacePointSystemLocation;     // +0xc8
    std::string m_selectedHyperspacePoint;       // +0xcc
};

#endif
