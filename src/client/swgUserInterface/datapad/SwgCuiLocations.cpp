// SwgCuiLocations.cpp -- see SwgCuiLocations.h.
#include "SwgCuiLocations.h"

#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "SwgCuiDatapadHost.h"
#include "SwgCuiDatapadUtil.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"
#include "Vector.h"

#include <cstdio>
#include <vector>

const char *const SwgCuiLocations::MediatorName = "Locations";
const char *const SwgCuiLocations::PagePath = "/Loc";

namespace
{
    const char *const cs_gameMenu = "GameMenu";
    const char *const cs_planetwarp = "planetwarp";
    const char *const cs_warpFormat = "%s %1.2f %1.2f %1.2f";
    const char *const cs_terrainFormat = "terrain/%s.trn";
    const char *const cs_invalidLocation = "You must select a valid location.";

    void clearPage(UIWidget &widget)                                       // vtable +0xf0 (UIPage::Clear)
    {
        if (UIPage *const page = dynamic_cast<UIPage *>(&widget))
            page->Clear();
    }
}

SwgCuiLocations::SwgCuiLocations(UIPage &page)
: CuiMediator("SwgCuiLocations", page),
  UIEventCallback(),
  m_buttonOk(nullptr),
  m_buttonCancel(nullptr),
  m_planetsPage(nullptr),
  m_locationsPage(nullptr),
  m_sample(nullptr),
  m_locationsLoaded(false),
  m_unused(),
  m_lastZone()
{
    getCodeDataObject(TUIButton, m_buttonCancel, "CancelButton", false);
    getCodeDataObject(TUIButton, m_buttonOk, "OkButton", false);
    getCodeDataObject(TUIVolumePage, m_planetsPage, "planetsVolumePage", false);       // type 0x27
    getCodeDataObject(TUIVolumePage, m_locationsPage, "locationsVolumePage", false);
    getCodeDataObject(TUIText, m_sample, "sample", false);                 // Fatal
    m_sample->SetVisible(false);                                           // vtable +0xb4
}

SwgCuiLocations::~SwgCuiLocations()
{
    deactivate();
    m_buttonOk = nullptr;
    m_buttonCancel = nullptr;
    m_planetsPage = nullptr;
    m_locationsPage = nullptr;
    m_sample = nullptr;
    if (m_locationsLoaded)
        SwgCuiDatapadHost::get().unloadLocations();                        // operator delete
    m_locationsLoaded = false;
}

void SwgCuiLocations::performActivate()
{
    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);
    fillPlanets();
    m_buttonCancel->AddCallback(this);
    m_buttonOk->AddCallback(this);
    m_planetsPage->AddCallback(this);
}

void SwgCuiLocations::performDeactivate()
{
    setPointerInputActive(false);
    setKeyboardInputActive(false);
    setInputToggleActive(true);
    m_buttonCancel->RemoveCallback(this);
    m_buttonOk->RemoveCallback(this);
    m_planetsPage->RemoveCallback(this);
    if (m_locationsLoaded)
        SwgCuiDatapadHost::get().unloadLocations();                        // operator delete
    m_locationsLoaded = false;
    clearPage(*m_planetsPage);                                             // vtable +0xf0
    clearPage(*m_locationsPage);
}

void SwgCuiLocations::addRows(UIWidget &volumePage, int count, int planet)
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    std::vector<UIText *> rows;
    for (int i = 0; i < count; ++i)
    {
        UIText *const row = static_cast<UIText *>(m_sample->DuplicateObject());        // vtable +0x6c
        row->SetVisible(true);                                                          // vtable +0xb4
        row->SetText(SwgCuiDatapadUtil::widen(planet < 0 ? host.getPlanetName(i) : host.getLocationName(planet, i)));
        rows.push_back(row);
    }
    for (std::vector<UIText *>::iterator i = rows.begin(); i != rows.end(); ++i)
        volumePage.AddChild(*i);                                                        // vtable +0x40
    volumePage.Link();                                                                  // vtable +0x68
}

void SwgCuiLocations::fillPlanets()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    clearPage(*m_planetsPage);                                             // vtable +0xf0
    clearPage(*m_locationsPage);
    if (m_locationsLoaded)
        host.unloadLocations();                                            // operator delete
    m_locationsLoaded = host.loadLocations();                              // new LocationsFile("locations.txt")
    if (!m_locationsLoaded)
        return;
    addRows(*m_planetsPage, host.getPlanetCount(), -1);
}

void SwgCuiLocations::OnVolumePageSelectionChanged(UIWidget *context)
{
    if (context != m_planetsPage || !m_locationsLoaded)
        return;
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    const int planet = host.volumeGetSelectedIndex(*m_planetsPage);
    clearPage(*m_locationsPage);                                           // vtable +0xf0
    if (planet < 0)
        return;
    addRows(*m_locationsPage, host.getLocationCount(planet), planet);
}

void SwgCuiLocations::OnButtonPressed(UIWidget *context)
{
    if (context != m_buttonOk)
    {
        if (context != m_buttonCancel)
            return;
        CuiMediatorFactory::activate(cs_gameMenu, nullptr, true);
        deactivate();
        return;
    }

    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    const int planet = host.volumeGetSelectedIndex(*m_planetsPage);
    const int location = host.volumeGetSelectedIndex(*m_locationsPage);
    if (planet < 0 || planet >= host.getPlanetCount() || location < 0 || location >= host.getLocationCount(planet))
    {
        CuiMessageBox::createInfoBox(SwgCuiDatapadUtil::widen(cs_invalidLocation));
        return;
    }
    float x = 0.0f, y = 0.0f, z = 0.0f;
    host.getLocationPosition(planet, location, x, y, z);                   // three floats
    if (host.getClientPlayer() == nullptr)
    {
        deactivate();
        return;
    }
    host.activateLoadingScreen();                                          // activate(0)

    if (!CuiManagersHost::get().isOfflineMode())
    {
        // "planetwarp <planet> x y z" through the command queue
        char buffer[0x400];
        std::snprintf(buffer, sizeof(buffer), cs_warpFormat, host.getPlanetTerrain(planet).c_str(), static_cast<double>(x), static_cast<double>(y), static_cast<double>(z));
        CuiManagersHost::get().enqueueCommand(std::string(cs_planetwarp), NetworkId(), SwgCuiDatapadUtil::widen(buffer));
        deactivate();
        return;
    }

    // offline: the terrain file of the planet, the zone of the location remembered, the player placed there
    char path[0x400];
    std::snprintf(path, sizeof(path), cs_terrainFormat, host.getPlanetTerrain(planet).c_str());
    const std::string zone = host.getLocationTerrain(planet, location);
    const bool zoneChanged = zone != m_lastZone;
    if (zoneChanged)
        m_lastZone = zone;
    if (host.teleportOffline(path, zone, zoneChanged, Vector(x, y, z)))
        deactivate();
}
