// SwgCuiHud.cpp -- see SwgCuiHud.h.
#include "SwgCuiHud.h"

#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiRadialMenuManager.h"
#include "CuiWorkspace.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "UICursor.h"
#include "UIImage.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPage.h"

#include <algorithm>
#include <cmath>

namespace
{
    SwgCuiHudServices::Services &svc() { return SwgCuiHudServices::services(); }

    Object *objectOf(const NetworkId &id)
    {
        return id != NetworkId::cms_invalid ? NetworkIdManager::getObjectById(id) : nullptr;
    }

    float now() { return svc().getElapsedTime ? svc().getElapsedTime() : 0.0f; }

    const float kPendingRadialSeconds = 0.25f;                    // stamps now + 0.25
    const float kRadialRepeatSeconds = 0.3f;
    const float kTabTargetClickSeconds = 0.25f;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiHud::SwgCuiHud(UIPage &page)
: CuiMediator("SwgCuiHud", page),
  UIEventCallback(),
  m_workspace(nullptr),
  m_actionHandler(nullptr),
  m_windowManager(nullptr),
  m_hovered(),
  m_pickX(0),
  m_pickY(0),
  m_interactive(true),
  m_reticleCursor(nullptr),
  m_reticle(nullptr),
  m_radialTarget(),
  m_radialPending(false),
  m_radialRefreshTime(0.0f),
  m_radialStamp(0.0f),
  m_radialPoint(0, 0),
  m_pointerEnabled(true),
  m_selectionBoxTemplate(nullptr)
{
    for (int i = 0; i < kNumSelectionBoxes; ++i)
        m_boxes[i] = nullptr;

    m_workspace = new CuiWorkspace(page, true);
    CuiWorkspace::setGameWorkspace(m_workspace);

    getCodeDataObject(TUIImage, m_reticle, "reticleImage", false);
    if (m_reticle)
    {
        m_reticle->SetColor(UIColor::white, false);
        m_reticle->SetOpacity(1.0f);                                                // +0x1c = 1.0
    }
    if (svc().findCursor)
        m_reticleCursor = svc().findCursor("/styles.cursors.reticle_default");      // UIManager::FindCursor, kept at +0x1b0
    else if (svc().setReticleCursor)
        svc().setReticleCursor("/styles.cursors.reticle_default");                  // before the lookup without the result
    else
        SwgCuiHudServices::unimplemented("SwgCuiHud: the reticle cursor lookup (UIManager)");

    // the selection boxes: 57 clones of the "selectionBoxPage" CodeData page, inserted before it in its parent
    UIPage *boxTemplate = nullptr;
    getCodeDataObject(TUIPage, boxTemplate, "selectionBoxPage", false);
    if (boxTemplate)
    {
        m_selectionBoxTemplate = boxTemplate;
        UIPage *const parent = dynamic_cast<UIPage *>(boxTemplate->GetParent());
        // every widget child of the template starts fully opaque (+0x1c = 1.0)
        UIPage::UIWidgetList widgets;
        boxTemplate->GetWidgetList(widgets);
        for (UIPage::UIWidgetList::iterator it = widgets.begin(); it != widgets.end(); ++it)
            (*it)->SetOpacity(1.0f);

        for (int i = 0; i < kNumSelectionBoxes; ++i)
        {
            UIWidget *const box = dynamic_cast<UIWidget *>(boxTemplate->Clone());   // vtable +0x6c
            if (!box)
                continue;
            m_boxes[i] = box;
            if (parent)
                parent->InsertChildBefore(box, boxTemplate);                        // vtable +0xe4
            box->Link();                                                            // vtable +0x68
            box->SetGetsInput(false);                                               // the boxes are pure overlays: they must not take the pick away from the page (UIPage::Clone keeps only the properties of the clone list)
            box->SetEnabled(false);
            box->SetVisible(true);                                                  // vtable +0xb4(1)
            if (i == kHoverBox)
            {
                box->SetName("hover");
                box->SetColor(UIColor(0, 255, 68, 255), false);                     // 0xff44ff00
            }
            else if (i == kTargetBox)
            {
                box->SetName("target");
                box->SetColor(svc().getGameColor ? svc().getGameColor(11) : UIColor::white, false);       // CuiGameColorManager(0xb)
            }
            else
            {
                box->SetName("mission_group");
                box->SetColor(svc().getGameColor ? svc().getGameColor(12) : UIColor::white, false);
            }
        }
        boxTemplate->SetEnabled(false);
        boxTemplate->SetVisible(false);
    }

    // the page accepts GameObject and Command drops (UIWidget::DragAccepts)
    UIString accepts;
    page.GetProperty(UIWidget::PropertyName::DragAccepts, accepts);                 // vtable +0x34
    if (!accepts.empty())
        accepts.push_back(static_cast<UIChar>(','));
    accepts += UIUnicode::narrowToWide("GameObject");
    accepts.push_back(static_cast<UIChar>(','));
    accepts += UIUnicode::narrowToWide("Command");
    page.SetProperty(UIWidget::PropertyName::DragAccepts, accepts);                 // vtable +0x2c
    // UIWidget::SetCursor(nullptr) -- the page has no cursor of its own here (the UIWidget cursor object is only resolved by the UI manager)

    if (svc().getSettingsPath)
        m_settingsPath = svc().getSettingsPath();
    else
        SwgCuiHudServices::unimplemented("SwgCuiHud: the settings path of the player (Game::getPlayerPath)");
}

SwgCuiHud::~SwgCuiHud()
{
    CuiRadialMenuManager::clear();
    for (int i = 0; i < kNumSelectionBoxes; ++i)
    {
        if (m_boxes[i])
        {
            if (UIBaseObject *const parent = m_boxes[i]->GetParent())
                parent->RemoveChild(m_boxes[i]);                                    // vtable +0x44
            m_boxes[i] = nullptr;
        }
    }
    delete m_actionHandler;
    m_actionHandler = nullptr;
    delete m_windowManager;
    m_windowManager = nullptr;
    CuiWorkspace::setGameWorkspace(nullptr);
    delete m_workspace;
    m_workspace = nullptr;
}

void SwgCuiHud::setWindowManager(WindowManager *windowManager)
{
    m_windowManager = windowManager;
}

void SwgCuiHud::setActionHandler(ActionHandler *actionHandler)
{
    m_actionHandler = actionHandler;
}

void SwgCuiHud::performActivate()
{
    CuiWorkspace::setGameWorkspace(m_workspace);
    CuiIoWin *const ioWin = CuiManager::getIoWin();
    if (ioWin)
        ioWin->setRadialMenuActiveHack(false);                                      // +0x34 = 0
    // The HUD uses CuiMediator::setInputToggleActive (it allows the pointer toggle: Alt / CMD_uiPointerToggle), not setPointerInputActive.  With
    // setPointerInputActive(true) the pointer (the UI cursor) is up all the time in the world, so the mouse never turns the camera and the chat page stays enabled
    // (a key up gives the chat input the focus back after every Enter).
    setInputToggleActive(true);
    getPage().AddCallback(static_cast<UIEventCallback *>(this));
    setIsUpdating(true);
    if (m_interactive && m_windowManager)
        m_windowManager->activate();
    if (ioWin)
        ioWin->resetScreenCenter();
}

void SwgCuiHud::performDeactivate()
{
    if (CuiIoWin *const ioWin = CuiManager::getIoWin())
        ioWin->setRadialMenuActiveHack(false);                                      // +0x34 = 0
    setIsUpdating(false);
    getPage().RemoveCallback(static_cast<UIEventCallback *>(this));
    if (m_windowManager)
        m_windowManager->deactivate();
    CuiRadialMenuManager::clear();
    // CuiSettings::save, CurrentUserOptionManager::save, LocalMachineOptionManager::save
    if (svc().saveUserSettings)
        svc().saveUserSettings();
    else
        SwgCuiHudServices::unimplemented("SwgCuiHud::performDeactivate: CuiSettings::save and the two option manager saves: saveUserSettings is not installed");
}

void SwgCuiHud::setInteractive(bool b)
{
    if (b)
        CuiWorkspace::setGameWorkspace(m_workspace);
    for (int i = 0; i < kNumSelectionBoxes; ++i)
        if (m_boxes[i])
            m_boxes[i]->SetEnabled(false);
    if (m_workspace)
        m_workspace->setEnabled(b);
    m_interactive = b;
    if (!b)
    {
        CuiRadialMenuManager::clear();
        if (m_reticle)
            m_reticle->SetVisible(false);                                           // vtable +0xb4(0)
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// rect and clip are {left, top, right, bottom}, minimum is {width, height}.
bool SwgCuiHud::clampRect(int *rect, const int *clip, const int *minimum)
{
    if (rect[0] < clip[0])
        rect[0] = (rect[0] + clip[0]) / 2;
    if (clip[2] < rect[2])
        rect[2] = (rect[2] + clip[2]) / 2;
    if (rect[1] < clip[1])
        rect[1] = (rect[1] + clip[1]) / 2;
    if (clip[3] < rect[3])
        rect[3] = (rect[3] + clip[3]) / 2;
    int height = rect[3] - rect[1];
    if (height < minimum[1])
    {
        height = (minimum[1] - height) / 2;
        rect[1] -= height;
        rect[3] += height;
    }
    int width = rect[2] - rect[0];
    if (width < minimum[0])
    {
        width = (minimum[0] - width) / 2;
        rect[0] -= width;
        rect[2] += width;
    }
    return rect[2] >= clip[0] && rect[0] <= clip[2] && rect[1] <= clip[3] && clip[1] <= rect[3];
}

bool SwgCuiHud::getObjectScreenPosition(const NetworkId &id, UIPoint &position) const
{
    SwgCuiHudServices::ScreenRect rect;
    if (!svc().projectObjectBounds || !svc().projectObjectBounds(id, rect))
        return false;
    position.y = (rect.bottom - rect.top) / 2 + rect.top;
    position.x = (rect.right - rect.left) / 2 + rect.left;
    return true;
}

NetworkId SwgCuiHud::pickObject(const NetworkId &player)
{
    if (!svc().pickObject)
    {
        SwgCuiHudServices::unimplemented("SwgCuiHud::pickObject: the world pick (ClientWorld::collide): pickObject is not installed");
        return NetworkId::cms_invalid;
    }
    const UIPoint mouse = svc().getMouseLocation ? svc().getMouseLocation() : UIPoint(0, 0);
    m_pickX = static_cast<int>(mouse.x);
    m_pickY = static_cast<int>(mouse.y);
    return svc().pickObject(mouse, player);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiHud::showBox(int index, const NetworkId &id, int *top)
{
    UIWidget *const box = m_boxes[index];
    if (!box)
        return false;
    if (!svc().projectObjectBounds)
    {
        SwgCuiHudServices::unimplemented("SwgCuiHud::updateObjectTags: the projection of the object's box to the screen: projectObjectBounds is not installed");
        return false;
    }
    SwgCuiHudServices::ScreenRect rect;
    if (!svc().projectObjectBounds(id, rect))                                       // camera, terrain, object, &rect
        return false;
    const int clip[4] = { 16, 16, static_cast<int>(getPage().GetSize().x) - 16, static_cast<int>(getPage().GetSize().y) - 16 };
    int r[4] = { rect.left, rect.top, rect.right, rect.bottom };
    const int minimum[2] = { static_cast<int>(box->GetMinimumSize().x), static_cast<int>(box->GetMinimumSize().y) };         // +0x9c
    if (!clampRect(r, clip, minimum))
        return false;
    box->SetEnabled(true);
    box->SetRect(UIRect(r[0], r[1], r[2], r[3]));                                   // vtable +0x74
    if (top)
        *top = r[1];
    return true;
}

// In the space mode the mission critical objects take the boxes 3 .. 34 and the group's ships the boxes 36 .. 55; outside it the first defender takes
// box 2 and the look-at target box 1; the hovered object takes box 0 unless one of those boxes already shows it.
void SwgCuiHud::updateObjectTags(const NetworkId &hovered, const NetworkId &player)
{
    if (!(player != NetworkId::cms_invalid))                                        // Game::getPlayer
        return;

    bool used[0x3d] = {};                                                           // 0x3d bytes
    for (int i = 0; i < kNumSelectionBoxes; ++i)
        if (m_boxes[i])
            m_boxes[i]->SetEnabled(false);

    if (!svc().isShipMode)
        SwgCuiHudServices::unimplemented("SwgCuiHud::updateObjectTags: the space mode test: isShipMode is not installed");
    const bool shipMode = svc().isShipMode && svc().isShipMode();

    if (shipMode)
    {
        const NetworkId playerShip = svc().getPlayerShip ? svc().getPlayerShip(player) : NetworkId::cms_invalid;
        if (!svc().getPlayerShip)
            SwgCuiHudServices::unimplemented("SwgCuiHud::updateObjectTags: the player's ship: getPlayerShip is not installed");
        if (playerShip != NetworkId::cms_invalid)
        {
            // the mission critical objects (CreatureObject +0x700): at most 0x20 boxes from box 3, each in the colour of its creature
            std::vector<SwgCuiHudServices::TaggedObject> critical;
            if (svc().getMissionCriticalObjects)
                svc().getMissionCriticalObjects(player, critical);
            else
                SwgCuiHudServices::unimplemented("SwgCuiHud::updateObjectTags: CreatureObject::m_missionCriticalObjects (+0x6f4): getMissionCriticalObjects is not installed");
            int count = 0;
            for (size_t i = 0; i < critical.size(); ++i)
            {
                if (!critical[i].exists)
                    continue;
                if (count < kNumMissionBoxes)
                {
                    if (showBox(kFirstMissionBox + count, critical[i].id) && static_cast<bool>(svc().getGameColor))
                        m_boxes[kFirstMissionBox + count]->SetColor(svc().getGameColor(critical[i].gameColorIndex), true);
                    used[kFirstMissionBox + count] = true;
                    ++count;
                }
                if (svc().showTargetObjectName)
                    svc().showTargetObjectName(critical[i].id);                     // for every resolved object, boxed or not; the original passes (object, 1, 0.0, 1.0, 0)
            }

            // the ships of the group members (at most 0x14 boxes from box 36): each ship once, not the player's own ship in the cockpit view, not a mission
            // critical object; the leader's ship in colour 3, the others in colour 2
            std::vector<NetworkId> ships;
            NetworkId leaderShip;
            if (!svc().getGroupMemberShips)
                SwgCuiHudServices::unimplemented("SwgCuiHud::updateObjectTags: the group members' ships (GroupObject): getGroupMemberShips is not installed");
            else if (svc().getGroupMemberShips(player, ships, leaderShip))
            {
                std::set<NetworkId> seen;                                           // cleared every frame
                if (svc().isCockpitView && svc().isCockpitView())
                    seen.insert(playerShip);
                int shipCount = 0;
                for (size_t i = 0; i < ships.size(); ++i)
                {
                    const NetworkId &ship = ships[i];
                    if (!(ship != NetworkId::cms_invalid) || seen.count(ship) != 0)
                        continue;
                    bool isCritical = false;                                        // walks the whole set, resolvable or not
                    for (size_t c = 0; c < critical.size() && !isCritical; ++c)
                        isCritical = critical[c].id == ship;
                    if (isCritical)
                        continue;
                    seen.insert(ship);
                    if (shipCount < kNumShipGroupBoxes)
                    {
                        if (showBox(kFirstShipGroupBox + shipCount, ship) && static_cast<bool>(svc().getGameColor))
                            m_boxes[kFirstShipGroupBox + shipCount]->SetColor(svc().getGameColor(ship == leaderShip ? 3 : 2), true);
                        // the original marks flag n of the box flags (the boxes 0, 1, ...) and not the flag of the ship's own box: the first ship
                        // keeps the hover box and the second one the look-at target box below from being drawn
                        used[shipCount] = true;
                        ++shipCount;
                    }
                    if (svc().showTargetObjectName)
                        svc().showTargetObjectName(ship);                           // boxed or not; the original passes (ship, 1, 0.0, 1.0, 0)
                }
            }
        }
    }

    // the first defender (box 2) and the look-at target (box 1).  Outside the space mode each gets its box, and the name tag is limited to the box's top; the name tag
    // itself (CuiObjectTextManager::setNameRender) is switched on in either mode (it was left out, a targeted creature showed no name above its head)
    const NetworkId defender = svc().getFirstDefender ? svc().getFirstDefender(player) : NetworkId::cms_invalid;
    const NetworkId lookAt = svc().getLookAtTarget ? svc().getLookAtTarget(player) : NetworkId::cms_invalid;
    int top = 0;
    if (defender != NetworkId::cms_invalid)
    {
        if (!shipMode)
        {
            if (showBox(kDefenderBox, defender, &top) && svc().setObjectHeadPointMaxY)
                svc().setObjectHeadPointMaxY(defender, top);
            if (defender == lookAt)                                                 // CachedNetworkId (+0x598) == the defender's id
                used[kTargetBox] = true;
            if (hovered != NetworkId::cms_invalid && hovered == defender)
                used[kHoverBox] = true;
        }
        if (svc().showTargetObjectName)
            svc().showTargetObjectName(defender);
    }
    if (!used[kTargetBox] && lookAt != NetworkId::cms_invalid)
    {
        if (!shipMode)
        {
            if (showBox(kTargetBox, lookAt, &top) && svc().setObjectHeadPointMaxY)
                svc().setObjectHeadPointMaxY(lookAt, top);
            if (hovered != NetworkId::cms_invalid && hovered == lookAt)
                used[kHoverBox] = true;
        }
        if (svc().showTargetObjectName)
            svc().showTargetObjectName(lookAt);
    }
    if (hovered != NetworkId::cms_invalid && !used[kHoverBox] && showBox(kHoverBox, hovered, &top) && svc().setObjectHeadPointMaxY)
        svc().setObjectHeadPointMaxY(hovered, top);

    // a box that was not enabled again is invisible (+0x1c = 0)
    for (int i = 0; i < kNumSelectionBoxes; ++i)
        if (m_boxes[i] && !m_boxes[i]->IsEnabled())
            m_boxes[i]->SetOpacity(0.0f);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHud::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (!m_workspace || !m_workspace->getEnabled())
        return;

    if (m_windowManager)
        m_windowManager->update();                                                  // vtable +8 of the object at +0x1a4

    const NetworkId player = svc().getPlayerId ? svc().getPlayerId() : NetworkId::cms_invalid;
    if (!(player != NetworkId::cms_invalid))
        return;

    NetworkId hovered;
    if (!m_pointerEnabled)
    {
        m_radialPending = false;
    }
    else if (!CuiRadialMenuManager::isActive())
    {
        if (m_radialPending && m_radialRefreshTime < now())
        {
            m_radialPending = false;
            if (Object *const target = objectOf(m_radialTarget))
                CuiRadialMenuManager::createMenu(*target, m_radialPoint, false);
        }
        if (!CuiRadialMenuManager::isActive())
        {
            const UIPoint mouse = svc().getMouseLocation ? svc().getMouseLocation() : UIPoint(0, 0);
            if (getPage().GetWidgetFromPoint(mouse, true) == &getPage())
                hovered = pickObject(player);
            m_hovered = hovered;
        }
        else
        {
            // the pending menu just opened: the same tail as an open menu
            hovered = m_hovered;
            CuiRadialMenuManager::updateRanges();
        }
    }
    else
    {
        hovered = m_hovered;
        CuiRadialMenuManager::updateRanges();
    }

    if (m_reticle)
    {
        const bool show = !(svc().isReticleSuppressed && svc().isReticleSuppressed());
        m_reticle->SetVisible(show);                                                // vtable +0xb4
    }

    // the cursor over the hovered object: its name tag (CuiObjectTextManager, 2.0 s for the game object type 0x200b) and the cursor of its default action
    // set on the page or, while the reticle image is shown, drawn by the reticle (style, size, the mouse point minus the hot spot)
    UIBaseObject *cursor = nullptr;
    if (hovered != NetworkId::cms_invalid)
    {
        if (svc().showHoveredObjectName)
            svc().showHoveredObjectName(hovered);
        else
            SwgCuiHudServices::unimplemented("SwgCuiHud::update: the hovered object's name tag (CuiObjectTextManager::setNameRender): showHoveredObjectName is not installed");
        if (svc().getObjectCursor)
            cursor = svc().getObjectCursor(hovered);
        else
            SwgCuiHudServices::unimplemented("SwgCuiHud::update: the cursor of the hovered object: getObjectCursor is not installed");
    }
    const bool reticleShown = m_reticle && m_reticle->IsVisible();                  // *(byte *)(reticle + 0x7c) & 1
    if (!reticleShown)
        getPage().SetCursor(cursor);
    else if (!cursor)
        cursor = m_reticleCursor;

    if (!svc().hasTerrain)
        SwgCuiHudServices::unimplemented("SwgCuiHud::update: TerrainObject::getInstance: hasTerrain is not installed, no selection boxes");
    else if (svc().hasTerrain())
        updateObjectTags(hovered, player);                                          // only while TerrainObject::getInstance is set
    if (reticleShown && cursor)
    {
        if (UICursor *const reticleCursor = dynamic_cast<UICursor *>(cursor))
        {
            const UIPoint mouse = svc().getMouseLocation ? svc().getMouseLocation() : UIPoint(0, 0);
            m_reticle->SetStyle(reticleCursor->GetImageStyle());
            m_reticle->SetSize(reticleCursor->GetSize());                           // vtable +0x78
            m_reticle->SetLocation(UIPoint(mouse.x - reticleCursor->GetHotSpot().x, mouse.y - reticleCursor->GetHotSpot().y), false);
        }
    }
    getPage().PackIfDirty();

    // the tail: the drag feedback while a CuiDragInfo is set and SwgCuiHudWindowManager::update(deltaTime) while interactive
    if (m_interactive && m_windowManager)
        m_windowManager->update(deltaTimeSecs);
}

bool SwgCuiHud::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context != &getPage())
        return true;
    if (msg.Type == UIMessage::MouseMove)                                           // 0x12
    {
        if (m_radialPending && !CuiRadialMenuManager::isActive())
        {
            const float threshold = svc().getMouseDragThreshold ? svc().getMouseDragThreshold() : 4.0f;       // UIManager +0x48
            const float dx = static_cast<float>(msg.MouseCoords.x - m_radialPoint.x);
            const float dy = static_cast<float>(msg.MouseCoords.y - m_radialPoint.y);
            const float distance = static_cast<float>(std::sqrt(static_cast<double>(dx) * dx + static_cast<double>(dy) * dy));
            if (threshold < distance)
            {
                m_radialPending = false;
                return false;                                                       // the original returns the fcom status word, whose low byte is 0
            }
        }
        return true;
    }
    if (msg.Type == UIMessage::LeftMouseDoubleClick)                                // 0xb
    {
        UIWidget *const widget = getPage().GetWidgetFromPoint(msg.MouseCoords, true);       // vtable +0xa0(coords, 1)
        if (widget && widget->IsA(TUI3DObjectListViewer) && msg.Modifiers.isControlDown() && !msg.Modifiers.LeftShift && !msg.Modifiers.RightShift)
        {
            // control + double click on a 3D object viewer: the default double click action of the viewer's object (dynamic_cast CuiWidget3dObjectListViewer
            // getObject)
            SwgCuiHudServices::unimplemented("SwgCuiHud::OnMessage: double click on a CuiWidget3dObjectListViewer");
            return false;
        }
        if (widget != &getPage())
            return true;
        const NetworkId player = svc().getPlayerId ? svc().getPlayerId() : NetworkId::cms_invalid;
        if (Object *const target = objectOf(m_hovered))
            if (m_hovered != player && !CuiRadialMenuManager::performDefaultDoubleClickAction(*target))
                CuiRadialMenuManager::performDefaultAction(*target);
        return false;
    }
    switch (msg.Type)
    {
    case UIMessage::KeyDown:
    case UIMessage::KeyRepeat:
    case UIMessage::Character:
    case UIMessage::IMEComposition:
    case UIMessage::IMEChangeCandidate:
        // a key that is not Escape / Enter / Tab (UIMessage statics) starts typing into the chat
        if (msg.Keystroke != UIMessage::Escape && msg.Keystroke != UIMessage::Enter && msg.Keystroke != UIMessage::Tab)
        {
            const bool imeMessage = msg.Type == UIMessage::IMEComposition || msg.Type == UIMessage::IMEChangeCandidate;
            if (svc().getModalChat && svc().getModalChat() && imeMessage)               // the IME manager answers whether it is on; there is none
                SwgCuiHudServices::unimplemented("SwgCuiHud::OnMessage: the IME manager state test of the modal chat branch");
            if (CuiManager::getPointerInputActive())                                    // the pointer is up -- a text widget the user is in keeps its keys
            {
                UIWidget *const focused = UIManager::gUIManager().GetFocusedLeafWidget();      // UIManager root page vtable +0xbc
                if (focused && (focused->IsA(TUITextbox) || focused->IsA(TUIText) || focused->IsA(TUIComboBox) || focused->IsA(TUIList) || focused->IsA(TUITable)))
                    return true;
            }
            if (m_windowManager)
            {
                // Page Up / Page Down (statics) reach the chat output: the input is not forced
                if (msg.Keystroke == UIMessage::PageUp || msg.Keystroke == UIMessage::PageDown)
                {
                    m_windowManager->startChat(false);
                    return true;
                }
                m_windowManager->startChat(true);
            }
        }
        return true;
    case UIMessage::DragOver:                                                       // 0x1c: the page's DropFlagOk off, CuiDragInfo
        // the UI library sends the HUD page DragOver while an object is dragged over the world (UIManager: the page accepts the drag types in
        // its DragAccepts); the drop is allowed when the world drop test sets the flag again
        getPage().SetDropFlagOk(false);
        if (msg.DragObject)                                                         // +0x20
        {
            if (svc().isWorldDropOk)
            {
                if (svc().isWorldDropOk(*msg.DragObject, m_hovered))
                    getPage().SetDropFlagOk(true);
            }
            else
                SwgCuiHudServices::unimplemented("SwgCuiHud::OnMessage: dropping onto the world, the test of (CuiDragInfo / CuiDragManager::isDropOk hook not installed)");
        }
        return false;                                                               // the original returns false here in every case
    case UIMessage::DragEnd:                                                        // 0x1a: CuiDragInfo, the drop
        if (msg.DragObject)                                                         // +0x20
        {
            const UIPoint &echoOffset = UIManager::gUIManager().getDragEchoOffset();
            const UIPoint dropPoint(m_pickX + echoOffset.x, m_pickY + echoOffset.y);  // +0x19c / +0x1a0
            // the chat tab branch of the drop (a command / macro drag info with a command value and "/ui action chatTab " in front, with a window manager):
            // SwgCuiChatWindow(point, __ftol(value))
            int chatTabId = 0;
            if (m_windowManager && svc().readChatTabDrag && svc().dropChatTabIntoWorld && svc().readChatTabDrag(*msg.DragObject, chatTabId))
                svc().dropChatTabIntoWorld(dropPoint, chatTabId);
            else if (svc().dropOnWorld)
                svc().dropOnWorld(*msg.DragObject, m_hovered, dropPoint, m_windowManager != nullptr);
            else
                SwgCuiHudServices::unimplemented("SwgCuiHud::OnMessage: dropping onto the world (CuiDragInfo / CuiDragManager::handleDrop hook not installed)");
        }
        return false;
    default:
        return true;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHud::selectTargetKey(bool pressed)
{
    if (svc().getShowPlayerNames && svc().getShowPlayerNames())                     // the tab targeting preference
        selectTargetTabbed(pressed);
    else
        selectTargetRadial(pressed);
}

void SwgCuiHud::selectTargetTabbed(bool pressed)
{
    static float s_pressTime = 0.0f;
    if (pressed)
    {
        s_pressTime = now();
        return;
    }
    if (now() - s_pressTime >= kTabTargetClickSeconds)
        return;
    const NetworkId player = svc().getPlayerId ? svc().getPlayerId() : NetworkId::cms_invalid;
    const UIPoint mouse = svc().getMouseLocation ? svc().getMouseLocation() : UIPoint(0, 0);
    if (!(player != NetworkId::cms_invalid) || getPage().GetWidgetFromPoint(mouse, true) != &getPage())
        return;
    if (m_hovered != NetworkId::cms_invalid && m_hovered != player)
    {
        if (svc().setIntendedTarget)
            svc().setIntendedTarget(player, m_hovered);
        // the menu opens only in the "avatar" mouse mode (CuiIoWin last mouse-look state == 2) and while no radial / popup menu is up
        if (CuiIoWin::getLastMouseLookState() == CuiIoWin::MouseLookState_Avatar && !CuiRadialMenuManager::isActive())
            if (Object *const target = objectOf(m_hovered))
                CuiRadialMenuManager::createMenu(*target, mouse, false);
    }
    else if (m_hovered == NetworkId::cms_invalid && svc().getTargetNothingUntargets && svc().getTargetNothingUntargets())
    {
        if (svc().setIntendedTarget)
            svc().setIntendedTarget(player, NetworkId::cms_invalid);
    }
}

void SwgCuiHud::selectTargetRadial(bool pressed)
{
    if (!m_pointerEnabled)
        return;
    if (!pressed)
    {
        CuiRadialMenuManager::clear();
        m_radialPending = false;                                                    // the common tail: +0x1c0 = 0
        return;
    }
    const NetworkId player = svc().getPlayerId ? svc().getPlayerId() : NetworkId::cms_invalid;
    const UIPoint mouse = svc().getMouseLocation ? svc().getMouseLocation() : UIPoint(0, 0);
    const float time = now();
    if (getPage().GetWidgetFromPoint(mouse, true) == &getPage() && player != NetworkId::cms_invalid && m_hovered != player)
    {
        if (m_hovered != NetworkId::cms_invalid)
        {
            Object *const target = objectOf(m_hovered);
            if (m_radialPending && m_radialTarget == m_hovered && time - m_radialStamp < kRadialRepeatSeconds)
            {
                CuiRadialMenuManager::clear();
                if (target)
                    CuiRadialMenuManager::performDefaultAction(*target);
                m_radialPending = false;
                return;
            }
            CuiRadialMenuManager::touchCache(m_hovered);
            m_radialTarget = m_hovered;
            m_radialPending = true;
            m_radialStamp = time;
            m_radialRefreshTime = time + kPendingRadialSeconds;
            m_radialPoint = mouse;
            if (svc().setIntendedTarget)
                svc().setIntendedTarget(player, m_hovered);
            return;
        }
        if (svc().getTargetNothingUntargets && svc().getTargetNothingUntargets())
        {
            if (svc().setIntendedTarget)
                svc().setIntendedTarget(player, NetworkId::cms_invalid);
            m_radialPending = false;
            return;
        }
    }
    m_radialPending = false;
}
