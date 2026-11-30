// SwgCuiLocations.h -- the "Locations" debug dialog: two volume pages (planets, locations of the selected planet) filled from the text file "locations.txt", and an OK
// button that sends the player there (the server command "planetwarp <planet> x y z" online; offline the scene is reloaded and the player is placed).
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UIButton * "OkButton" | +0x8c UIButton * "CancelButton" | +0x90 UIVolumePage * "planetsVolumePage" | +0x94 UIVolumePage *
//   "locationsVolumePage" | +0x98 UIText * "sample" (hidden; duplicated for every row) | +0x9c LocationsFile * (created by fillPlanets) | +0xa0 std::string (never used)
//   | +0xac std::string (the zone name the offline teleport last selected)  (sizeof 0xb8)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUILOCATIONS_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUILOCATIONS_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <string>

class UIPage;
class UIText;
class UIWidget;

class SwgCuiLocations : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;       // "Locations"
    static const char *const PagePath;           // "/Loc"

    explicit SwgCuiLocations(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnVolumePageSelectionChanged(UIWidget *context);      // slot 24: the locations of the selected planet

    UIWidget *getPlanetsPage() const { return m_planetsPage; }
    UIWidget *getLocationsPage() const { return m_locationsPage; }

protected:
    virtual ~SwgCuiLocations();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiLocations();
    SwgCuiLocations(const SwgCuiLocations &);
    SwgCuiLocations &operator=(const SwgCuiLocations &);

    void fillPlanets();
    void addRows(UIWidget &volumePage, int count, int planet);         // the common tail of (duplicate "sample" per row, add, link)

    UIWidget *m_buttonOk;                                              // +0x88
    UIWidget *m_buttonCancel;                                          // +0x8c
    UIWidget *m_planetsPage;                                           // +0x90
    UIWidget *m_locationsPage;                                         // +0x94
    UIText *m_sample;                                                  // +0x98
    bool m_locationsLoaded;                                            // +0x9c != 0
    std::string m_unused;                                              // +0xa0
    std::string m_lastZone;                                            // +0xac
};

#endif
