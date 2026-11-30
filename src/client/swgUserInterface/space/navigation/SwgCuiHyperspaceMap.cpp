// SwgCuiHyperspaceMap.cpp -- see SwgCuiHyperspaceMap.h.
#include "SwgCuiHyperspaceMap.h"

#include "ClientCommandQueue.h"
#include "CreatureObject.h"
#include "CuiManager.h"
#include "Game.h"
#include "NetworkId.h"
#include "StringId.h"
#include "UIButton.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UIText.h"
#include "UIWidget.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <vector>

const char *const SwgCuiHyperspaceMap::MediatorName = "WS_HyperspaceMap";
const char *const SwgCuiHyperspaceMap::PagePath = "/space.hyperspace";

namespace
{
    // the buttons of the constructor and the scene id strings of OnButtonPressed, in the order of the layout (+0x90 .. +0xb4)
    const SwgCuiHyperspaceMap::SystemButton kSystemButtons[] = {
        { "buttonCorellia", "space_corellia" },
        { "buttonDantooine", "space_dantooine" },
        { "buttonDathomir", "space_dathomir" },
        { "buttonEndor", "space_endor" },
        { "buttonLok", "space_lok" },
        { "buttonNaboo", "space_naboo" },
        { "buttonRori", "space_rori" },
        { "buttonTalus", "space_talus" },
        { "buttonTatooine", "space_tatooine" },
        { "buttonYavin4", "space_yavin4" },
    };
    const int kSystemButtonCount = static_cast<int>(sizeof(kSystemButtons) / sizeof(kSystemButtons[0]));

    const char *const cs_light1 = "space_light1";             // the button at +0xb8 is never created
    const char *const cs_heavy1 = "space_heavy1";             // the button at +0xbc is never created
    const char *const cs_commandHyperspace = "hyperspace";
    const char *const cs_tableHyperspaceName = "hyperspace_points_n";
    const char *const cs_tableHyperspaceDescription = "hyperspace_points_d";
    const char *const cs_tablePlanetName = "planet_n";

    // a pre-localized text clears its local text, any other its text
    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    // UIWidget::FindPopupStyle: the popup style of the widget or of its nearest parent widget that names one
    UIPopupMenuStyle *findPopupStyle(const UIWidget &widget)
    {
        UIBaseObject *style = nullptr;
        for (const UIWidget *w = &widget; w && !style; w = w->GetParentWidget())
            style = w->GetPopupStyle();
        return static_cast<UIPopupMenuStyle *>(style);
    }
}

const SwgCuiHyperspaceMap::SystemButton *SwgCuiHyperspaceMap::systemButtons() { return kSystemButtons; }
int SwgCuiHyperspaceMap::systemButtonCount() { return kSystemButtonCount; }

UIString SwgCuiHyperspaceMap::formatSystemLocation(const HyperspaceManager::HyperspaceLocation &location)
{
    UIString result = StringId(cs_tablePlanetName, location.sceneName).localize();
    char buffer[256];
    // the image's sprintf with the three floats widened to doubles: " (%.0f, %.0f, %.0f)"
    std::snprintf(buffer, sizeof(buffer), " (%.0f, %.0f, %.0f)", static_cast<double>(location.location.x), static_cast<double>(location.location.y),
                  static_cast<double>(location.location.z));
    buffer[sizeof(buffer) - 1] = 0;
    result += Unicode::narrowToWide(buffer);
    return result;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ construction
SwgCuiHyperspaceMap::SwgCuiHyperspaceMap(UIPage &page)
: CuiMediator("SwgCuiHyperspaceMap", page),
  UIEventCallback(),
  m_buttonHyperspace(nullptr),
  m_buttonCancel(nullptr),
  m_buttonLight1(nullptr),
  m_buttonHeavy1(nullptr),
  m_hyperspacePointName(nullptr),
  m_hyperspacePointDescription(nullptr),
  m_hyperspacePointSystemLocation(nullptr),
  m_selectedHyperspacePoint()
{
    for (int i = 0; i < kSystemButtonCount; ++i)
        m_systemButtons[i] = nullptr;

    // the buttons (type 0xe, UIButton) and the texts (type 0x23, UIText); a missing entry is fatal (optional = false)
    getCodeDataObject(TUIButton, m_buttonHyperspace, "buttonHyperspace", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    for (int i = 0; i < kSystemButtonCount; ++i)
        getCodeDataObject(TUIButton, m_systemButtons[i], kSystemButtons[i].codeDataName, false);
    getCodeDataObject(TUIText, m_hyperspacePointName, "hyperspacePointName", false);
    getCodeDataObject(TUIText, m_hyperspacePointDescription, "hyperspacePointDescription", false);
    getCodeDataObject(TUIText, m_hyperspacePointSystemLocation, "hyperspacePointSystemLocation", false);

    registerMediatorObject(*m_buttonHyperspace, true);
    registerMediatorObject(*m_buttonCancel, true);
    for (int i = 0; i < kSystemButtonCount; ++i)
        registerMediatorObject(*m_systemButtons[i], true);

    m_buttonHyperspace->SetEnabled(false);
    clearText(*m_hyperspacePointName);
    clearText(*m_hyperspacePointDescription);
    clearText(*m_hyperspacePointSystemLocation);

    if (!hasState(MS_closeable))
        setState(MS_closeable);                                                                                 // states |= 4
    if (!hasState(MS_closeDeactivates))
        setState(MS_closeDeactivates);                                                                          // states |= 0x4000
}

SwgCuiHyperspaceMap::~SwgCuiHyperspaceMap()
{
    m_buttonHyperspace = nullptr;
    m_buttonCancel = nullptr;
    for (int i = 0; i < kSystemButtonCount; ++i)
        m_systemButtons[i] = nullptr;
    m_buttonLight1 = nullptr;
    m_buttonHeavy1 = nullptr;
    m_hyperspacePointName = nullptr;
    m_hyperspacePointDescription = nullptr;
    m_hyperspacePointSystemLocation = nullptr;
}

UIButton *SwgCuiHyperspaceMap::getSystemButton(int index) const
{
    return index >= 0 && index < kSystemButtonCount ? m_systemButtons[index] : nullptr;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ activation
void SwgCuiHyperspaceMap::performActivate()
{
    CuiMediator::performActivate();
    CuiManager::requestPointer(true);
}

void SwgCuiHyperspaceMap::performDeactivate()
{
    CuiMediator::performDeactivate();
    CuiManager::requestPointer(false);
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ events
void SwgCuiHyperspaceMap::OnButtonPressed(UIWidget *context)
{
    for (int i = 0; i < kSystemButtonCount; ++i)
    {
        if (context == m_systemButtons[i])
        {
            createContextMenu(kSystemButtons[i].sceneId);
            return;
        }
    }
    if (context == m_buttonLight1)                                                                              // +0xb8: null for ever, so only a null context gets here
    {
        createContextMenu(cs_light1);
        return;
    }
    if (context == m_buttonHeavy1)                                                                              // +0xbc
    {
        createContextMenu(cs_heavy1);
        return;
    }
    if (context == m_buttonHyperspace)
    {
        if (m_selectedHyperspacePoint.empty())
            return;
        ClientCommandQueue::enqueueCommand(std::string(cs_commandHyperspace), NetworkId::cms_invalid, Unicode::narrowToWide(m_selectedHyperspacePoint));
        closeThroughWorkspace();
        return;
    }
    if (context == m_buttonCancel)
        closeThroughWorkspace();
}

void SwgCuiHyperspaceMap::createContextMenu(const std::string &starSystem)
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return;

    std::vector<HyperspaceManager::HyperspaceLocation> locations;
    if (!HyperspaceManager::getHyperspacePoints(starSystem, locations))                                         // the original leaks the popup it created before this test
        return;

    UIPopupMenu *const popup = new UIPopupMenu(&getPage());
    popup->SetStyle(findPopupStyle(getPage()));
    for (std::vector<HyperspaceManager::HyperspaceLocation>::const_iterator i = locations.begin(); i != locations.end(); ++i)
    {
        // a point without a required command, or one the player's command list holds (CreatureObject::hasCommand)
        if (i->requiredCommand.empty() || player->hasCommand(i->requiredCommand))
            popup->AddItem(i->name, StringId(cs_tableHyperspaceName, i->name).localize());
    }
    popup->SetVisible(true);                                                                                    // vtable +0xb4
    popup->AddCallback(this);
    popup->SetLocation(UIManager::gUIManager().GetLastMouseCoord());                                            // the last mouse coordinate, UIManager + 0x28
    UIMenuContext::PushContextWidget(popup, 0, true);                                                           // the manager owns the popup now
}

void SwgCuiHyperspaceMap::OnPopupMenuSelection(UIWidget *context)
{
    UIPopupMenu *const popup = dynamic_cast<UIPopupMenu *>(context);
    if (!popup)
        return;

    m_selectedHyperspacePoint = popup->GetSelectedName();                                                       // string assign from popup + 0x13c
    if (m_selectedHyperspacePoint.empty())
        return;

    HyperspaceManager::HyperspaceLocation location;
    if (!HyperspaceManager::getHyperspacePoint(m_selectedHyperspacePoint, location))
        return;

    m_hyperspacePointName->SetText(StringId(cs_tableHyperspaceName, location.name).localize());
    m_hyperspacePointDescription->SetText(StringId(cs_tableHyperspaceDescription, location.name).localize());
    m_hyperspacePointName->SetText(formatSystemLocation(location));
    m_buttonHyperspace->SetEnabled(true);
}
